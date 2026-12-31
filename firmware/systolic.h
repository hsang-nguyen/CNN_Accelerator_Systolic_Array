/*
 * systolic.h - Board support for the PicoRV32 SoC on DE10-Standard
 *
 *   0x0000_0000  BRAM 32 KB (code, data, stack)
 *   0x1000_0000  8x8 systolic GEMM accelerator
 *   0x2000_0000  UART + HEX / LED / switches
 *
 * Contents: MMIO registers, UART console, board I/O, cycle counters,
 * and the accelerator driver (accel_gemm / accel_read_*).
 */
#ifndef SYSTOLIC_H
#define SYSTOLIC_H

#include <stdint.h>
#include <stddef.h>

#define MMIO(addr)  (*(volatile uint32_t *)(addr))
#define ALIGN4      __attribute__((aligned(4)))   /* required by packed MMIO */

#define CLK_MHZ     50

/* ------------------------------------------------------------------ */
/* Accelerator registers                                              */
/* ------------------------------------------------------------------ */
#define ACCEL_BASE          0x10000000u
#define ACCEL_N             8              /* 8x8 array, 64 PEs */
#define ACCEL_MAX_K         16
#define ACCEL_VERSION_ID    0x02080820u    /* Gen-2, 8x8, INT8, INT32 */

#define REG_ACCEL_CTRL      MMIO(ACCEL_BASE + 0x000)
#define REG_ACCEL_STATUS    MMIO(ACCEL_BASE + 0x004)
#define REG_ACCEL_KDIM      MMIO(ACCEL_BASE + 0x008)
#define REG_ACCEL_CYCLES    MMIO(ACCEL_BASE + 0x00C)   /* pure HW cycles of last run */
#define REG_ACCEL_VERSION   MMIO(ACCEL_BASE + 0x010)

/* Legacy buffers: one INT8 per 32-bit word */
#define REG_ACCEL_A(i)      MMIO(ACCEL_BASE + 0x100 + ((i) << 2))  /* 8 x K   */
#define REG_ACCEL_B(i)      MMIO(ACCEL_BASE + 0x300 + ((i) << 2))  /* K x 8   */
#define REG_ACCEL_C(i)      MMIO(ACCEL_BASE + 0x500 + ((i) << 2))  /* 8x8 INT8  */
#define REG_ACCEL_C_ACC(i)  MMIO(ACCEL_BASE + 0x600 + ((i) << 2))  /* 8x8 INT32 */

/* Gen-2 packed buffers: four INT8 per 32-bit word */
#define REG_ACCEL_PACKED_A(w)  MMIO(ACCEL_BASE + 0x700 + ((w) << 2))
#define REG_ACCEL_PACKED_B(w)  MMIO(ACCEL_BASE + 0x780 + ((w) << 2))
#define REG_ACCEL_PACKED_C(w)  MMIO(ACCEL_BASE + 0x800 + ((w) << 2))

#define CTRL_START          (1u << 0)
#define CTRL_BYPASS_RELU    (1u << 1)
#define CTRL_SHIFT_BITS(s)  (((uint32_t)(s) & 0x1F) << 2)

#define STATUS_DONE         (1u << 0)
#define STATUS_BUSY         (1u << 1)
#define STATUS_ERROR        (1u << 2)

/* accel_gemm() return codes */
#define ACCEL_OK            0
#define ACCEL_ERR_K        -1   /* K rejected by hardware guardband */
#define ACCEL_ERR_TIMEOUT  -3   /* DONE never asserted */

/* ------------------------------------------------------------------ */
/* UART and board I/O registers                                       */
/* ------------------------------------------------------------------ */
#define UART_BASE           0x20000000u
#define REG_UART_DATA       MMIO(UART_BASE + 0x000)
#define REG_UART_STATUS     MMIO(UART_BASE + 0x004)
#define REG_UART_HEX        MMIO(UART_BASE + 0x008)
#define REG_UART_LEDS       MMIO(UART_BASE + 0x00C)
#define REG_UART_SW         MMIO(UART_BASE + 0x010)

#define UART_TX_READY       (1u << 0)
#define UART_RX_VALID       (1u << 1)

/* GCC may emit calls to these even with -ffreestanding */
void *memcpy(void *dest, const void *src, size_t n) {
    char *d = (char *)dest;
    const char *s = (const char *)src;
    while (n--) *d++ = *s++;
    return dest;
}

void *memset(void *s, int c, size_t n) {
    char *p = (char *)s;
    while (n--) *p++ = (char)c;
    return s;
}

/* ------------------------------------------------------------------ */
/* Board I/O                                                          */
/* ------------------------------------------------------------------ */
static inline uint32_t board_switches(void)          { return REG_UART_SW & 0x3FF; }
static inline void     board_leds(uint8_t leds)      { REG_UART_LEDS = leds; }
static inline void     board_hex(uint8_t h1, uint8_t h0) {
    REG_UART_HEX = ((uint32_t)(h1 & 0xF) << 4) | (h0 & 0xF);
}

/* RISC-V cycle / retired-instruction counters */
static inline uint32_t get_cycles(void) { uint32_t v; asm volatile ("rdcycle %0"   : "=r"(v)); return v; }
static inline uint32_t get_instrs(void) { uint32_t v; asm volatile ("rdinstret %0" : "=r"(v)); return v; }

/* ------------------------------------------------------------------ */
/* UART console                                                       */
/* ------------------------------------------------------------------ */
static __attribute__((noinline)) void uart_putc(char c) {
    uint32_t timeout = 500000;               /* never hang on a stuck TX */
    while (!(REG_UART_STATUS & UART_TX_READY))
        if (--timeout == 0) return;
    REG_UART_DATA = (uint8_t)c;
}

static __attribute__((noinline)) uint8_t uart_getc(void) {
    while (!(REG_UART_STATUS & UART_RX_VALID));
    return (uint8_t)REG_UART_DATA;
}

static __attribute__((noinline)) void print_str(const char *s) {
    for (; *s; s++) {
        if (*s == '\n') uart_putc('\r');
        uart_putc(*s);
    }
}

/* Signed decimal, right-aligned to `width` characters (0 = no padding) */
static __attribute__((noinline)) void print_int(int val, int width) {
    char buf[12];
    uint32_t u = (val < 0) ? -(uint32_t)val : (uint32_t)val;
    int len = 0;
    do { buf[len++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (val < 0) buf[len++] = '-';
    for (int i = len; i < width; i++) uart_putc(' ');
    while (len) uart_putc(buf[--len]);
}

static __attribute__((noinline)) void print_hex(uint32_t val, int digits) {
    while (digits--) uart_putc("0123456789ABCDEF"[(val >> (digits * 4)) & 0xF]);
}

/* 8x8 matrix of INT8 (is_i32 = 0) or INT32 (is_i32 = 1) */
static __attribute__((noinline)) void print_matrix(const char *title, const void *m, int is_i32) {
    print_str(title);
    print_str(":\n");
    for (int r = 0; r < ACCEL_N; r++) {
        print_str("  [");
        for (int c = 0; c < ACCEL_N; c++) {
            int i = r * ACCEL_N + c;
            int v = is_i32 ? ((const int32_t *)m)[i] : ((const int8_t *)m)[i];
            print_int(v, is_i32 ? 7 : 5);
            if (c < ACCEL_N - 1) uart_putc(' ');
        }
        print_str(" ]\n");
    }
}

/* ------------------------------------------------------------------ */
/* Accelerator driver                                                 */
/* ------------------------------------------------------------------ */

/*
 * C(8x8) = quantize(A(8xK) * B(Kx8))
 *   A, B   : row-major INT8; must be 4-byte aligned when packed = 1
 *   shift  : arithmetic right shift applied to the INT32 accumulators
 *   packed : 0 = legacy (1 byte per MMIO write), 1 = Gen-2 (4 bytes per write)
 * Out-of-range K is still sent to the hardware so its guardband rejects it,
 * but nothing is written into the tile buffers.
 */
static __attribute__((noinline)) int accel_gemm(const int8_t *A, const int8_t *B,
                                                int k, int shift, int bypass_relu, int packed) {
    REG_ACCEL_KDIM = (uint32_t)k;

    if (k >= 1 && k <= ACCEL_MAX_K) {
        int n = ACCEL_N * k;
        if (packed) {
            const uint32_t *a = (const uint32_t *)A;
            const uint32_t *b = (const uint32_t *)B;
            for (int w = 0; w < n / 4; w++) {
                REG_ACCEL_PACKED_A(w) = a[w];
                REG_ACCEL_PACKED_B(w) = b[w];
            }
        } else {
            for (int i = 0; i < n; i++) {
                REG_ACCEL_A(i) = (uint8_t)A[i];
                REG_ACCEL_B(i) = (uint8_t)B[i];
            }
        }
    }

    REG_ACCEL_CTRL = CTRL_START | CTRL_SHIFT_BITS(shift) | (bypass_relu ? CTRL_BYPASS_RELU : 0);

    uint32_t timeout = 1000000;
    while (!(REG_ACCEL_STATUS & STATUS_DONE)) {
        if (--timeout == 0) {
            board_hex(0xE, 0xE);             /* "EE" = accelerator timeout */
            return ACCEL_ERR_TIMEOUT;
        }
    }
    return (REG_ACCEL_STATUS & STATUS_ERROR) ? ACCEL_ERR_K : ACCEL_OK;
}

/* Quantized INT8 result; `out` must be 4-byte aligned when packed = 1 */
static __attribute__((noinline)) void accel_read_i8(int8_t *out, int packed) {
    if (packed) {
        uint32_t *w = (uint32_t *)out;
        for (int i = 0; i < ACCEL_N * ACCEL_N / 4; i++) w[i] = REG_ACCEL_PACKED_C(i);
    } else {
        for (int i = 0; i < ACCEL_N * ACCEL_N; i++) out[i] = (int8_t)REG_ACCEL_C(i);
    }
}

/* Raw INT32 accumulators */
static __attribute__((noinline)) void accel_read_i32(int32_t *out) {
    for (int i = 0; i < ACCEL_N * ACCEL_N; i++) out[i] = (int32_t)REG_ACCEL_C_ACC(i);
}

#endif /* SYSTOLIC_H */
