#!/usr/bin/env python3
"""
Script: train_mnist_cnn.py
Reproducible training + post-training quantization (PTQ) for the MNIST CNN
used by the reference model (Conv 3x3x16 -> ReLU -> MaxPool 2x2 -> Dense 10).

Recipe (PROJECT_SPECIFICATION.md, section 7.4):
  - Float32 training in pure NumPy (no PyTorch needed), manual backpropagation
  - Adam: lr = 0.003, beta1 = 0.9, beta2 = 0.999, mini-batch 128, 4 epochs
  - 30,000 training images
  - Symmetric per-layer PTQ: weights -> INT8, biases -> INT32
  - Calibration on 500 images to pick the power-of-two output shifts

Output: mnist_weights_int8_retrained.npz (same keys as mnist_weights_int8.npz).
It never overwrites mnist_weights_int8.npz, which is the weight set used by the
firmware, the testbenches and every number in the report.

Usage:  python train_mnist_cnn.py [--seed 0] [--out mnist_weights_int8_retrained.npz]
"""
import argparse
import os
import sys
import time

import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from mnist_dataset import get_mnist  # noqa: E402


def im2col_batch(x):
    """x: (N, 28, 28) -> (N, 9, 784); same column order as im2col.im2col_2d (pad 1, stride 1)."""
    n = x.shape[0]
    xp = np.pad(x, ((0, 0), (1, 1), (1, 1)))
    return np.stack([xp[:, r:r + 28, c:c + 28] for r in range(3) for c in range(3)], axis=1).reshape(n, 9, 784)


def maxpool(a):
    """a: (N, 16, 784) -> pooled (N, 16, 196) and argmax mask for backprop."""
    n = a.shape[0]
    w = a.reshape(n, 16, 14, 2, 14, 2).transpose(0, 1, 2, 4, 3, 5).reshape(n, 16, 14, 14, 4)
    idx = w.argmax(axis=-1)
    pooled = np.take_along_axis(w, idx[..., None], axis=-1)[..., 0]
    return pooled.reshape(n, 16, 196), idx


def maxpool_back(g, idx):
    """g: (N, 16, 196) gradient of pooled output -> (N, 16, 784)."""
    n = g.shape[0]
    w = np.zeros((n, 16, 14, 14, 4), dtype=g.dtype)
    np.put_along_axis(w, idx[..., None], g.reshape(n, 16, 14, 14)[..., None], axis=-1)
    return w.reshape(n, 16, 14, 14, 2, 2).transpose(0, 1, 2, 4, 3, 5).reshape(n, 16, 784)


def forward_float(p, cols):
    z1 = np.einsum('fk,nkp->nfp', p['W1'], cols) + p['b1'][None, :, None]
    a1 = np.maximum(z1, 0)
    pooled, idx = maxpool(a1)
    flat = pooled.reshape(len(cols), -1)
    logits = flat @ p['W2'].T + p['b2']
    return logits, (z1, idx, flat)


def train(x_train, y_train, seed, epochs=4, batch=128, lr=3e-3, b1=0.9, b2=0.999, eps=1e-8):
    rng = np.random.default_rng(seed)
    p = {
        'W1': (rng.standard_normal((16, 9)) * np.sqrt(2 / 9)).astype(np.float32),
        'b1': np.zeros(16, np.float32),
        'W2': (rng.standard_normal((10, 3136)) * np.sqrt(1 / 3136)).astype(np.float32),
        'b2': np.zeros(10, np.float32),
    }
    m = {k: np.zeros_like(v) for k, v in p.items()}
    v = {k: np.zeros_like(v) for k, v in p.items()}
    step = 0
    n = len(x_train)
    for ep in range(epochs):
        order = rng.permutation(n)
        loss_sum, correct = 0.0, 0
        for s in range(0, n, batch):
            ib = order[s:s + batch]
            cols = im2col_batch(x_train[ib])
            yb = y_train[ib]
            logits, (z1, idx, flat) = forward_float(p, cols)
            logits = logits - logits.max(1, keepdims=True)
            prob = np.exp(logits)
            prob /= prob.sum(1, keepdims=True)
            loss_sum += -np.log(prob[np.arange(len(yb)), yb] + 1e-12).sum()
            correct += (prob.argmax(1) == yb).sum()
            g = prob
            g[np.arange(len(yb)), yb] -= 1
            g /= len(yb)
            grads = {'W2': g.T @ flat, 'b2': g.sum(0)}
            gpool = (g @ p['W2']).reshape(len(yb), 16, 196)
            gz1 = maxpool_back(gpool, idx) * (z1 > 0)
            grads['W1'] = np.einsum('nfp,nkp->fk', gz1, cols)
            grads['b1'] = gz1.sum((0, 2))
            step += 1
            for k in p:
                m[k] = b1 * m[k] + (1 - b1) * grads[k]
                v[k] = b2 * v[k] + (1 - b2) * grads[k] ** 2
                mh = m[k] / (1 - b1 ** step)
                vh = v[k] / (1 - b2 ** step)
                p[k] -= (lr * mh / (np.sqrt(vh) + eps)).astype(np.float32)
        print(f"  epoch {ep + 1}/{epochs}: loss {loss_sum / n:.4f}, train acc {correct / n * 100:.2f}%")
    return p


def quantize(p, x_calib_int8):
    """Symmetric per-layer PTQ. Input pixels are INT8 = x_float * 128."""
    s_w1 = 127.0 / np.abs(p['W1']).max()
    W1_q = np.clip(np.round(p['W1'] * s_w1), -128, 127).astype(np.int8)
    acc_scale1 = s_w1 * 128.0                      # INT32 accumulator = z1 * acc_scale1
    b1_q = np.round(p['b1'] * acc_scale1).astype(np.int32)

    cols = im2col_batch(x_calib_int8.astype(np.int64))
    acc1 = np.einsum('fk,nkp->nfp', W1_q.astype(np.int64), cols) + b1_q[None, :, None]
    peak1 = np.percentile(np.maximum(acc1, 0), 99.99)
    shift_conv = int(max(0, np.ceil(np.log2(max(peak1, 1) / 127.0))))

    s_w2 = 127.0 / np.abs(p['W2']).max()
    W2_q = np.clip(np.round(p['W2'] * s_w2), -128, 127).astype(np.int8)
    act_scale = acc_scale1 / (1 << shift_conv)      # INT8 activation = a1 * act_scale
    b2_q = np.round(p['b2'] * s_w2 * act_scale).astype(np.int32)

    q1 = np.clip(np.maximum(acc1, 0) >> shift_conv, 0, 127)
    pooled = q1.reshape(len(cols), 16, 14, 2, 14, 2).max(axis=(3, 5)).reshape(len(cols), -1)
    logits = pooled @ W2_q.T.astype(np.int64) + b2_q
    peak2 = np.percentile(np.abs(logits), 99.99)
    shift_fc = int(max(0, np.ceil(np.log2(max(peak2, 1) / 127.0))))
    return W1_q.reshape(16, 1, 3, 3), b1_q, shift_conv, W2_q, b2_q, shift_fc


def eval_int8(W1_q, b1_q, shift_conv, W2_q, b2_q, x_int8, y, chunk=1000):
    correct = 0
    W1 = W1_q.reshape(16, 9).astype(np.int64)
    for s in range(0, len(x_int8), chunk):
        cols = im2col_batch(x_int8[s:s + chunk].astype(np.int64))
        acc1 = np.einsum('fk,nkp->nfp', W1, cols) + b1_q.astype(np.int64)[None, :, None]
        q1 = np.clip(np.maximum(acc1, 0) >> shift_conv, 0, 127)
        pooled = q1.reshape(len(cols), 16, 14, 2, 14, 2).max(axis=(3, 5)).reshape(len(cols), -1)
        logits = pooled @ W2_q.T.astype(np.int64) + b2_q.astype(np.int64)
        correct += (logits.argmax(1) == y[s:s + chunk]).sum()
    return correct / len(x_int8) * 100


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--seed', type=int, default=0)
    ap.add_argument('--out', default='mnist_weights_int8_retrained.npz')
    args = ap.parse_args()
    out = os.path.join(HERE, os.path.basename(args.out))
    if os.path.basename(out) == 'mnist_weights_int8.npz':
        sys.exit("Refusing to overwrite mnist_weights_int8.npz (the deployed weight set).")

    X_train, y_train, X_test, y_test = get_mnist()
    X_train, X_test = X_train.reshape(-1, 28, 28), X_test.reshape(-1, 28, 28)
    rng = np.random.default_rng(args.seed)
    sub = rng.permutation(len(X_train))[:30000]
    x_tr = X_train[sub].astype(np.float32) / 128.0

    t0 = time.time()
    print("Training float32 CNN (NumPy, Adam lr=0.003, batch 128, 4 epochs, 30,000 images)...")
    p = train(x_tr, y_train[sub], args.seed)
    calib = X_train[rng.permutation(len(X_train))[:500]]
    W1_q, b1_q, sc, W2_q, b2_q, sf = quantize(p, calib)

    fl_logits, _ = forward_float(p, im2col_batch(X_test.astype(np.float32) / 128.0))
    acc_float = (fl_logits.argmax(1) == y_test).mean() * 100
    acc_int8 = eval_int8(W1_q, b1_q, sc, W2_q, b2_q, X_test, y_test)
    print(f"Float32 test accuracy: {acc_float:.2f}%")
    print(f"INT8 bit-true test accuracy: {acc_int8:.2f}%  (shift_conv={sc}, shift_fc={sf})")
    np.savez(out, W1_int8=W1_q, b1_int32=b1_q, shift_bits_conv=np.int64(sc),
             W2_int8=W2_q, b2_int32=b2_q, shift_bits_fc=np.int64(sf),
             test_accuracy=np.float64(round(acc_int8, 2)))
    print(f"Saved {out}  ({time.time() - t0:.0f} s)")


if __name__ == '__main__':
    main()
