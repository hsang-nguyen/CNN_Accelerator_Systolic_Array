/*
 * main.c - UART console firmware for the PicoRV32 + 8x8 systolic SoC (DE10-Standard)
 *
 * Commands:
 *   1  GEMM benchmark: CPU vs legacy MMIO vs Gen-2 packed MMIO
 *   2  MNIST Conv1 layer via im2col (256 outputs checked against golden)
 *   3  Arithmetic / quantization edge cases (6 checks)
 *   4  MNIST digit '7' inference (SW[0] selects CPU or accelerator)
 *   5  SoC info, MMIO registers, LED/HEX sweep
 *   S  Read switches        I  Receive a 28x28 image from the host PC
 *   0/9 Set HEX0            M/H/?  Show menu
 *
 * HEX0 after each demo: 1, 2, 3, predicted digit, 5 (the SoC testbench waits on these).
 */
#include "systolic.h"
#include "mnist_weights.h"
#include "mnist_conv1_weights.h"

static const int8_t tile_a[64] ALIGN4 = {
    12,  -8,  25,  10,  15, -20,  18,   7,
   -15,  30,  18,  -5,  -8,  14, -12,  22,
    22,  14, -32,   8,  10, -18,  25, -11,
     9,  -7,  16,  28, -14,   9,  -6,  19,
   -18,  25,  11, -16,  20, -10,  15, -22,
    14, -12,  20,   6, -15,  28,  -9,  17,
   -10,  19, -15,  24,  12,  -8,  30, -14,
    21,  -9,  17, -13,  16,  22, -18,  15
};

static const int8_t tile_b[64] ALIGN4 = {
    45, -12,  33,   8,  20, -15,  28, -10,
    20,  15, -10,  25, -18,  30, -14,  16,
   -30,  40,  18, -14,  22, -19,  15,  27,
    18,  22,  -9,  31, -12,  24, -20,  18,
    25, -18,  30, -11,  19, -22,  16,  14,
   -14,  28, -16,  22, -15,  18,  25, -19,
    22, -15,  24, -18,  27, -12,  19,  20,
   -19,  26, -13,  20, -17,  25, -16,  22
};

static int8_t img_buf[784];     /* image received from the host PC */

/* ------------------------------------------------------------------ */
/* Output helpers                                                     */
/* ------------------------------------------------------------------ */
static __attribute__((noinline)) void print_rule(void) {
    print_str("--------------------------------------------------------\n");
}

/* "<n> cycles (<i> instrs, <t> us)" - instrs omitted when 0 */
static __attribute__((noinline)) void print_cycles(uint32_t cycles, uint32_t instrs) {
    print_int((int)cycles, 0);
    print_str(" cycles (");
    if (instrs) {
        print_int((int)instrs, 0);
        print_str(" instrs, ");
    }
    print_int((int)(cycles / CLK_MHZ), 0);
    print_str(" us)\n");
}

/* "<num/den with one decimal>x faster" */
static __attribute__((noinline)) void print_speedup(uint32_t num, uint32_t den) {
    int x10 = den ? (int)((num * 10) / den) : 0;
    print_int(x10 / 10, 0);
    uart_putc('.');
    print_int(x10 % 10, 0);
    print_str("x faster\n");
}

/* ------------------------------------------------------------------ */
/* Demo 1: GEMM benchmark                                             */
/* ------------------------------------------------------------------ */
static __attribute__((noinline)) int demo_gemm_benchmark(void) {
    print_str("\n[1] 8x8 GEMM Benchmark (C = ReLU((A * B) >> 7), K=8)\n");

    int8_t  c_sw[64];
    int8_t  c_leg[64];
    int8_t  c_pak[64] ALIGN4;
    int32_t c_acc[64];

    /* CPU reference */
    uint32_t t0 = get_cycles(), i0 = get_instrs();
    for (int r = 0; r < 8; r++) {
        for (int c = 0; c < 8; c++) {
            int32_t sum = 0;
            for (int k = 0; k < 8; k++)
                sum += (int32_t)tile_a[r * 8 + k] * tile_b[k * 8 + c];
            if (sum < 0) sum = 0;
            sum >>= 7;
            if (sum > 127) sum = 127;
            c_sw[r * 8 + c] = (int8_t)sum;
        }
    }
    uint32_t cyc_sw = get_cycles() - t0, ins_sw = get_instrs() - i0;

    /* Accelerator, legacy MMIO */
    t0 = get_cycles(); i0 = get_instrs();
    int err_leg = accel_gemm(tile_a, tile_b, 8, 7, 0, 0) ? 1 : 0;
    uint32_t hw_leg = REG_ACCEL_CYCLES;
    accel_read_i8(c_leg, 0);
    uint32_t cyc_leg = get_cycles() - t0, ins_leg = get_instrs() - i0;
    accel_read_i32(c_acc);

    /* Accelerator, Gen-2 packed MMIO */
    t0 = get_cycles(); i0 = get_instrs();
    int err_pak = accel_gemm(tile_a, tile_b, 8, 7, 0, 1) ? 1 : 0;
    uint32_t hw_pak = REG_ACCEL_CYCLES;
    accel_read_i8(c_pak, 1);
    uint32_t cyc_pak = get_cycles() - t0, ins_pak = get_instrs() - i0;

    for (int i = 0; i < 64; i++) {
        if (c_sw[i] != c_leg[i]) err_leg++;
        if (c_sw[i] != c_pak[i]) err_pak++;
    }

    print_matrix("Matrix A (8x8 INT8)", tile_a, 0);
    print_matrix("Matrix B (8x8 INT8)", tile_b, 0);
    print_matrix("Output C (8x8 INT8)", c_pak, 0);
    print_matrix("Accumulators (8x8 INT32)", c_acc, 1);

    print_rule();
    print_str("Timing (@ 50 MHz, 512 MACs / 1024 ops):\n");
    print_str("  CPU Software          : "); print_cycles(cyc_sw, ins_sw);
    print_str("  Legacy End-to-End     : "); print_cycles(cyc_leg, ins_leg);
    print_str("  Gen-2 End-to-End Time : "); print_cycles(cyc_pak, ins_pak);
    print_str("  Legacy Pure HW Cycles : "); print_int((int)hw_leg, 0); print_str(" cycles\n");
    print_str("  Gen-2 Pure HW Cycles  : "); print_int((int)hw_pak, 0); print_str(" cycles (");
    print_int((int)(hw_pak * (1000 / CLK_MHZ)), 0); print_str(" ns)\n");
    print_str("  Gen-2 vs Legacy       : "); print_speedup(cyc_leg, cyc_pak);
    print_str("  Speedup vs CPU        : "); print_speedup(cyc_sw, cyc_pak);
    if (hw_pak) {
        print_str("  Pure Core Speedup     : "); print_int((int)(cyc_sw / hw_pak), 0); print_str("x\n");
        print_str("  Core Throughput       : "); print_int((int)(1024 * CLK_MHZ / hw_pak), 0); print_str(" MOPS\n");
    }

    print_str("  Verification          : ");
    int ok = (err_leg == 0 && err_pak == 0);
    if (ok) {
        print_str("PASS (0 errors, 64/64 matched)\n");
        board_hex(0, 1);
        board_leds(0x01);
    } else {
        print_str("FAIL (legacy="); print_int(err_leg, 0);
        print_str(", packed="); print_int(err_pak, 0); print_str(")\n");
        board_hex(0xE, 0x5);
        board_leds(0xFF);
    }
    print_rule();
    return ok ? 0 : -1;
}

/* ------------------------------------------------------------------ */
/* Demo 2: MNIST Conv1 via im2col                                     */
/*   16 filters x 16 patches, K = 9 -> 2 x 2 tiles of 8x8             */
/* ------------------------------------------------------------------ */
static __attribute__((noinline)) void demo_conv2d_im2col(void) {
    print_str("\n[2] MNIST Conv1 Layer (16 filters 3x3, 16 patches, K=9)\n");

    /* im2col: patches[k][p] = pixel k of the 3x3 window around patch p */
    int8_t patches[9 * 16];
    for (int p = 0; p < 16; p++) {
        int pr = conv1_bench_patch_indices[p] / 28;
        int pc = conv1_bench_patch_indices[p] % 28;
        for (int dr = -1, k = 0; dr <= 1; dr++) {
            for (int dc = -1; dc <= 1; dc++, k++) {
                int r = pr + dr, c = pc + dc;
                int inside = (r >= 0 && r < 28 && c >= 0 && c < 28);
                patches[k * 16 + p] = inside ? mnist_sample0_img28x28[r * 28 + c] : (int8_t)-128;
            }
        }
    }

    int8_t  tw[8 * 9], tp[9 * 8];
    int32_t acc[64];
    int errors = 0, checksum = 0;
    uint32_t hw_cycles = 0;
    uint32_t t0 = get_cycles();

    for (int fb = 0; fb < 16; fb += 8) {          /* filter block */
        for (int pb = 0; pb < 16; pb += 8) {      /* patch block  */
            for (int r = 0; r < 8; r++)
                for (int k = 0; k < 9; k++)
                    tw[r * 9 + k] = conv1_weights[(fb + r) * 9 + k];
            for (int k = 0; k < 9; k++)
                for (int c = 0; c < 8; c++)
                    tp[k * 8 + c] = patches[k * 16 + pb + c];

            if (accel_gemm(tw, tp, 9, 8, 1, 0) != ACCEL_OK)
                print_str("Error: Conv1 tile failed\n");
            hw_cycles += REG_ACCEL_CYCLES;
            accel_read_i32(acc);

            /* bias + ReLU + requantize on the CPU, then compare with golden */
            for (int r = 0; r < 8; r++) {
                int f = fb + r;
                for (int c = 0; c < 8; c++) {
                    int32_t q = acc[r * 8 + c] + conv1_biases[f];
                    if (q < 0) q = 0;
                    q >>= CONV1_SHIFT_BITS;
                    if (q > 127) q = 127;
                    if ((int8_t)q != conv1_bench_gold_out[f * 16 + pb + c]) errors++;
                    checksum += q;
                }
            }
        }
    }
    uint32_t cyc = get_cycles() - t0;

    print_rule();
    print_str("  Verified Outputs : 256 / 256 elements\n");
    print_str("  Errors           : "); print_int(errors, 0); print_str(" mismatches\n");
    print_str("  Output Checksum  : "); print_int(checksum, 0); print_str("\n");
    print_str("  Pure HW Compute  : "); print_int((int)hw_cycles, 0); print_str(" cycles (");
    print_int((int)(hw_cycles / CLK_MHZ), 0); print_str(" us)\n");
    if (hw_cycles) {
        print_str("  Core Throughput  : "); print_int((int)(4608 * CLK_MHZ / hw_cycles), 0); print_str(" MOPS\n");
    }
    print_str("  End-to-End Time  : "); print_cycles(cyc, 0);
    print_str(errors == 0 ? "  Status           : PASS\n" : "  Status           : FAIL\n");
    print_rule();

    board_hex(0, 2);
    board_leds(0x02);
}

/* ------------------------------------------------------------------ */
/* Demo 3: arithmetic and quantization edge cases                     */
/* ------------------------------------------------------------------ */
static int8_t  diag_a[64], diag_b[64], diag_c[64];
static int32_t diag_acc[64];

/* Fill A and B with constants (A[0], B[0] may differ), run K=8, read back */
static __attribute__((noinline)) int diag_run(int8_t a, int8_t b, int8_t a0, int8_t b0,
                                              int shift, int bypass) {
    for (int i = 0; i < 64; i++) { diag_a[i] = a; diag_b[i] = b; }
    diag_a[0] = a0;
    diag_b[0] = b0;
    int st = accel_gemm(diag_a, diag_b, 8, shift, bypass, 0);
    accel_read_i8(diag_c, 0);
    accel_read_i32(diag_acc);
    return st;
}

static __attribute__((noinline)) int diag_report(const char *name, int pass) {
    print_str(name);
    print_str(pass ? "PASS\n" : "FAIL\n");
    return pass;
}

static __attribute__((noinline)) void demo_diagnostics(void) {
    print_str("\n[3] Arithmetic & Quantization Tests (8x8)\n");
    int passed = 0;

    diag_run(100, 100, 100, 100, 5, 0);                 /* 80000 >> 5 saturates */
    passed += diag_report("  [1] Positive clamp (+127)    : ",
                          diag_c[0] == 127 && diag_c[63] == 127);

    diag_run(0, 0, -128, -128, 7, 0);                   /* single extreme product */
    passed += diag_report("  [2] (-128)*(-128) = +16384   : ",
                          diag_acc[0] == 16384 && diag_c[0] == 127);

    diag_run(-50, 50, -50, 50, 7, 0);                   /* -20000 -> ReLU -> 0 */
    passed += diag_report("  [3] ReLU clamp (<0 -> 0)     : ",
                          diag_acc[0] == -20000 && diag_c[0] == 0);

    diag_run(-50, 50, -50, 50, 8, 1);                   /* bypass keeps sign: -20000 >> 8 */
    int p4 = (diag_c[0] == -78 || diag_c[0] == -79);
    print_str("  [4] ReLU bypass (signed out) : ");
    print_str(p4 ? "PASS (" : "FAIL (");
    print_int(diag_c[0], 0);
    print_str(")\n");
    passed += p4;

    /* 16*16*8 = 2048 -> >>5 = 64, >>7 = 16, >>9 = 4 */
    int s5 = diag_run(16, 16, 16, 16, 5, 0); int v5 = diag_c[0];
    int s7 = diag_run(16, 16, 16, 16, 7, 0); int v7 = diag_c[0];
    int s9 = diag_run(16, 16, 16, 16, 9, 0); int v9 = diag_c[0];
    passed += diag_report("  [5] Shift scale (5/7/9)      : ",
                          !s5 && !s7 && !s9 && v5 == 64 && v7 == 16 && v9 == 4);

    int e0  = accel_gemm(diag_a, diag_b, 0, 7, 0, 0);
    int e17 = accel_gemm(diag_a, diag_b, 17, 7, 0, 0);
    passed += diag_report("  [6] K guardband (K=0, K=17)  : ",
                          e0 == ACCEL_ERR_K && e17 == ACCEL_ERR_K);

    print_str("Summary: "); print_int(passed, 0); print_str("/6 tests passed.\n\n");
    board_hex(0, 3);
    board_leds(passed == 6 ? 0xFF : 0x0F);
}

/* ------------------------------------------------------------------ */
/* MNIST classifier: 28x28 image -> 64 pooled features -> FC 64x10    */
/* ------------------------------------------------------------------ */

/* 8x8 grid of 3x3 average pools over the image centre */
static __attribute__((noinline)) void extract_features(const int8_t *img, int8_t *feats) {
    for (int pr = 0; pr < 8; pr++) {
        for (int pc = 0; pc < 8; pc++) {
            int32_t s = 0;
            for (int dr = 0; dr < 3; dr++)
                for (int dc = 0; dc < 3; dc++)
                    s += img[(2 + pr * 3 + dr) * 28 + (2 + pc * 3 + dc)];
            feats[pr * 8 + pc] = (int8_t)(s / 9);
        }
    }
}

/*
 * scores[cls] = sum_k W[k][cls] * feats[k]
 *   HW: rows = classes (2 blocks of 8), K = 64 split into 4 chunks of 16,
 *       only column 0 of B is used.
 * Returns the predicted class; *conf is a 50..99 % heuristic.
 */
static __attribute__((noinline)) int mnist_classify(const int8_t *feats, int use_hw,
                                                    int32_t *scores, int *conf, uint32_t *hw_cycles) {
    uint32_t hw = 0;

    if (use_hw) {
        int8_t  ta[8 * 16], tb[16 * 8];
        int32_t acc[64];
        for (int i = 0; i < 10; i++) scores[i] = 0;
        for (int i = 0; i < 16 * 8; i++) tb[i] = 0;

        for (int cb = 0; cb < 16; cb += 8) {
            for (int k0 = 0; k0 < 64; k0 += 16) {
                for (int r = 0; r < 8; r++)
                    for (int k = 0; k < 16; k++)
                        ta[r * 16 + k] = (cb + r < 10) ? mnist_w64x10[(k0 + k) * 10 + cb + r] : 0;
                for (int k = 0; k < 16; k++)
                    tb[k * 8] = feats[k0 + k];

                if (accel_gemm(ta, tb, 16, 0, 1, 0) != ACCEL_OK)
                    print_str("Error: MNIST GEMM failed\n");
                hw += REG_ACCEL_CYCLES;
                accel_read_i32(acc);

                for (int r = 0; r < 8 && cb + r < 10; r++)
                    scores[cb + r] += acc[r * 8];
            }
        }
    } else {
        for (int cls = 0; cls < 10; cls++) {
            int32_t sum = 0;
            for (int k = 0; k < 64; k++)
                sum += (int32_t)mnist_w64x10[k * 10 + cls] * feats[k];
            scores[cls] = sum;
        }
    }
    if (hw_cycles) *hw_cycles = hw;

    int best = 0;
    for (int i = 1; i < 10; i++)
        if (scores[i] > scores[best]) best = i;

    int32_t sum_pos = 0;
    for (int i = 0; i < 10; i++)
        if (scores[i] > 0) sum_pos += scores[i] / 64;
    int c = 90;
    if (sum_pos > 0 && scores[best] > 0) c = (int)((scores[best] / 64) * 100 / sum_pos);
    *conf = (c > 99) ? 99 : (c < 50) ? 50 : c;

    return best;
}

/* ------------------------------------------------------------------ */
/* Demo 4: built-in digit '7'                                         */
/* ------------------------------------------------------------------ */
static __attribute__((noinline)) void demo_mnist_builtin(void) {
    print_str("\n[4] MNIST Digit '7' Inference (64-Feature Pooling -> 8 Tiles)\n");
    print_str("    ##########  \n    ##########  \n           ###  \n          ###   \n"
              "         ###    \n        ###     \n       ###      \n      ###       \n\n");

    int use_hw = board_switches() & 0x01;
    print_str(use_hw ? "  Mode (SW[0]=1) : Hardware Accelerator\n"
                     : "  Mode (SW[0]=0) : Pure Software CPU\n");

    int32_t scores[10];
    int conf;
    uint32_t hw_cycles;
    uint32_t t0 = get_cycles();
    int pred = mnist_classify(sample_digit7_feats, use_hw, scores, &conf, &hw_cycles);
    uint32_t cyc = get_cycles() - t0;

    print_str("  Logits:\n");
    for (int i = 0; i < 10; i++) {
        print_str("    Class "); print_int(i, 0); print_str(": ");
        print_int((int)scores[i], 8);
        print_str(i == pred ? "  *\n" : "\n");
    }
    print_rule();
    print_str("  Predicted Digit : "); print_int(pred, 0); print_str("\n");
    print_str("  Confidence      : "); print_int(conf, 0); print_str("%\n");
    print_str("  Total Latency   : "); print_cycles(cyc, 0);
    print_str("  Pure HW Compute : "); print_int((int)hw_cycles, 0); print_str(" cycles\n");
    print_rule();

    board_hex(0, (uint8_t)pred);
    board_leds((uint8_t)(1 << pred));
}

/* ------------------------------------------------------------------ */
/* Demo 5: SoC info and board I/O                                     */
/* ------------------------------------------------------------------ */
static __attribute__((noinline)) void demo_soc_info(void) {
    print_str("\n[5] SoC Info & Hardware Diagnostics\n");
    print_rule();
    print_str("  Board      : Terasic DE10-Standard (Cyclone V 5CSXFC6D6F31C6N)\n");
    print_str("  Array      : 8x8 INT8 Systolic (64 PEs, 6.40 GOPS @ 50 MHz)\n");
    print_str("  BRAM       : 32 KB\n");

    uint32_t ver = REG_ACCEL_VERSION;
    uint32_t st  = REG_ACCEL_STATUS;
    print_str("  REG_ACCEL_VERSION : 0x"); print_hex(ver, 8);
    print_str(" (v");    print_int((int)(ver >> 24), 0);
    print_str(", ");     print_int((int)((ver >> 16) & 0xFF), 0);
    print_str("x");      print_int((int)((ver >> 16) & 0xFF), 0);
    print_str(", INT");  print_int((int)((ver >> 8) & 0xFF), 0);
    print_str("/INT");   print_int((int)(ver & 0xFF), 0); print_str(")\n");
    print_str("  REG_ACCEL_STATUS  : 0x"); print_hex(st, 8);
    print_str(" (DONE="); print_int((int)(st & 1), 0);
    print_str(" BUSY=");  print_int((int)((st >> 1) & 1), 0);
    print_str(" ERR=");   print_int((int)((st >> 2) & 1), 0); print_str(")\n");
    print_str("  REG_ACCEL_CYCLES  : "); print_int((int)REG_ACCEL_CYCLES, 0); print_str(" cycles\n");
    print_str("  REG_UART_STATUS   : 0x"); print_hex(REG_UART_STATUS, 8); print_str("\n");
    print_rule();

    print_str("Running LED/HEX sweep...\n");
    for (int step = 0; step < 8; step++) {
        board_hex((uint8_t)step, (uint8_t)(7 - step));
        board_leds((uint8_t)(1 << step));
        uint32_t t = get_cycles();
        while (get_cycles() - t < 1500000);      /* 30 ms */
    }
    board_hex(0, 5);
    board_leds(0xFF);
    print_str("Done.\n\n");
}

/* ------------------------------------------------------------------ */
/* Console commands                                                   */
/* ------------------------------------------------------------------ */
static __attribute__((noinline)) void print_menu(void) {
    print_str("\n");
    print_rule();
    print_str("PicoRV32 SoC | 8x8 Systolic Array Accelerator\n"
              "Target: Terasic DE10-Standard (Cyclone V 5CSXFC6D6F31C6N)\n");
    print_rule();
    print_str("Benchmarks & Inference:\n"
              "  1   8x8 GEMM Benchmark (CPU vs Legacy vs Packed)\n"
              "  2   MNIST Conv1 Layer (im2col, 16x16 outputs)\n"
              "  4   MNIST Digit '7' Inference (SW[0]: CPU/Accel)\n\n"
              "Diagnostics & Board I/O:\n"
              "  3   Arithmetic & Quantization Tests (6 cases)\n"
              "  5   SoC Info, MMIO Registers & LED/HEX Test\n"
              "  S   Read Slide Switches SW[9:0]\n\n"
              "Host & Console:\n"
              "  I   Receive 28x28 Image via UART (Host PC)\n"
              "  0/9 Set HEX0 to 0 or 9\n"
              "  M   Show menu (?, H)\n");
    print_rule();
}

static void cmd_switches(void) {
    uint32_t sw = board_switches();
    print_str("\nSwitches SW[9:0] = 0x"); print_hex(sw, 4); print_str("\n");
    print_str((sw & 0x01) ? "  SW[0] Engine    : 1 (Hardware Accelerator)\n"
                          : "  SW[0] Engine    : 0 (Pure Software CPU)\n");
    print_str((sw & 0x02) ? "  SW[1] Dual Mode : 1 (Enabled)\n\n"
                          : "  SW[1] Dual Mode : 0 (Disabled)\n\n");
}

/*
 * Host protocol after 'I': [pc_pred][pc_conf][784 image bytes]
 * SW[1]=1 runs CPU and accelerator and shows both; otherwise SW[0] picks one.
 * uart_bridge.py parses the "Predicted Digit: N" line.
 */
static void cmd_host_image(void) {
    uint8_t pc_pred = uart_getc();
    uint8_t pc_conf = uart_getc();
    for (int i = 0; i < 784; i++) img_buf[i] = (int8_t)uart_getc();

    uint32_t sw = board_switches();
    int8_t feats[64];
    int32_t scores[10];
    int conf, pred;
    uint32_t t0, cyc;
    extract_features(img_buf, feats);

    if (sw & 0x02) {
        t0 = get_cycles();
        int pred_sw = mnist_classify(feats, 0, scores, &conf, 0);
        uint32_t cyc_sw = get_cycles() - t0;
        t0 = get_cycles();
        pred = mnist_classify(feats, 1, scores, &conf, 0);
        cyc = get_cycles() - t0;

        print_str("\nDual Mode (SW[1]=1):\n");
        print_str("  CPU : Digit "); print_int(pred_sw, 0); print_str(" | "); print_cycles(cyc_sw, 0);
        print_str("  HW  : Digit "); print_int(pred, 0);    print_str(" | "); print_cycles(cyc, 0);
    } else {
        t0 = get_cycles();
        pred = mnist_classify(feats, sw & 0x01, scores, &conf, 0);
        cyc = get_cycles() - t0;
    }

    board_hex(0, (uint8_t)pred);
    board_leds((uint8_t)(1 << (pred % 8)));

    print_str("\nImage received (784 B).\n");
    print_str("Predicted Digit: "); print_int(pred, 0);
    print_str(" (Conf: "); print_int(conf, 0); print_str("%)\n");
    print_str("Host PC Reference: "); print_int(pc_pred, 0);
    print_str(" (Conf: "); print_int(pc_conf, 0); print_str("%)\n");
    print_str("FPGA Latency: "); print_cycles(cyc, 0);
    print_str("\n");
}

/* ------------------------------------------------------------------ */
/* Boot: power-on self test codes shown on HEX0 (HEX1 = E on failure) */
/*   1 C runtime  2 BRAM ok  3/4 accelerator probe  5 GEMM self-test  6 ready */
/* ------------------------------------------------------------------ */
int main(void) {
    board_hex(0, 1);
    board_leds(0x01);

    volatile uint32_t *probe = (volatile uint32_t *)0x00007FE0;
    *probe = 0xA5C35A3C;
    if (*probe != 0xA5C35A3C) {
        board_hex(0xE, 1);
        while (1);
    }
    board_hex(0, 2);

    board_hex(0, 3);
    if (REG_ACCEL_VERSION == ACCEL_VERSION_ID) board_hex(0, 4);
    else                                       board_hex(0xE, 3);   /* keep going, menu still works */

    print_menu();

    board_hex(0, 5);
    if (demo_gemm_benchmark() != 0) {
        board_hex(0xE, 5);
        board_leds(0xFF);
        while (1);
    }

    board_hex(0, 6);
    board_leds(0x03);

    while (1) {
        print_str("cmd> ");
        char cmd;
        do { cmd = (char)uart_getc(); } while (cmd == '\r' || cmd == '\n' || cmd == ' ' || cmd == '\t');

        switch (cmd) {
        case '1': case 'T': case 't': demo_gemm_benchmark(); break;
        case '2':                     demo_conv2d_im2col();  break;
        case '3':                     demo_diagnostics();    break;
        case '4':                     demo_mnist_builtin();  break;
        case '5':                     demo_soc_info();       break;
        case 'S': case 's':           cmd_switches();        break;
        case 'I':                     cmd_host_image();      break;
        case 'M': case 'm': case 'H': case 'h': case '?':
                                      print_menu();          break;
        case '0': case '9':
            board_hex(0, (uint8_t)(cmd - '0'));
            board_leds((uint8_t)(1 << ((cmd - '0') % 8)));
            print_str("HEX0 = "); uart_putc(cmd); print_str("\n");
            break;
        default:
            print_str("Unknown command '"); uart_putc(cmd); print_str("' (M for menu)\n");
            break;
        }
    }
}
