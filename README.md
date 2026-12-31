# Parameterized 2D Systolic Array CNN Accelerator SoC on DE10-Standard

> **Project map:** See [PROJECT_MAP.md](PROJECT_MAP.md) for folder purposes, golden model, verification, build and run scripts.

[![FPGA](https://img.shields.io/badge/FPGA-Cyclone%20V%20(DE10--Standard)-007acc.svg?style=flat-square&logo=intel)](https://www.intel.com/)
[![HDL](https://img.shields.io/badge/HDL-SystemVerilog%20(IEEE%201800--2012)-orange.svg?style=flat-square)](https://en.wikipedia.org/wiki/SystemVerilog)
[![Interconnect](https://img.shields.io/badge/Bus-AMBA%20AXI4--Lite-red.svg?style=flat-square)](https://www.arm.com/architecture/system-architectures/amba)
[![CPU Core](https://img.shields.io/badge/CPU-RISC--V%20(PicoRV32%20RV32I)-brightgreen.svg?style=flat-square)](https://github.com/YosysHQ/picorv32)
[![UVM](https://img.shields.io/badge/Verification-UVM%201.1c%20(88%2F88%20Functional%20Bins)-blueviolet.svg?style=flat-square)](#4-uvm-functional-cross-coverage-closure-10000)
[![Timing](https://img.shields.io/badge/Timing-Timing%20Closure%20Met%20(TNS%20%3D%200.000)-success.svg?style=flat-square)](#de10-standard-fpga-synthesis-results)
[![Status](https://img.shields.io/badge/Thesis%20Status-100%25%20Completed%20Graduation%20Defense-success.svg?style=flat-square&logo=academia)](#academic-context--author)
[![License](https://img.shields.io/badge/License-MIT-green.svg?style=flat-square)](LICENSE)

An industrial-grade, modular, and fully parameterized hardware accelerator System-on-Chip (SoC) tailored for Convolutional Neural Network (CNN) edge inference on **Terasic DE10-Standard** (`5CSXFC6D6F31C6N`). Designed with an **8 × 8 Output-Stationary 2D Systolic Array (64 PEs)**, an **AMBA AXI4-Lite** central interconnect, and an embedded **PicoRV32 RISC-V (RV32I)** soft-core CPU.

Two system modes are provided for direct quantitative comparison:
1. **Pure CPU Baseline** (`../CNN_Pure_Software_Baseline` or `SW[0]=0` on DE10): Sequential RISC-V RV32I software execution without hardware acceleration.
2. **Systolic Accelerator SoC on DE10-Standard** (`SW[0]=1` on DE10): 64-PE 2D Systolic Array with Packed 4-INT8 SIMD MMIO and 8 parallel row quantizers.


> ### 🎓 Graduation Thesis Documentation Portfolio
> - **LaTeX Thesis Report**: [`report_latex/`](report_latex/) (`report_latex_oneside.zip`, `report_latex_twoside.zip`, `report_latex.zip`)
> - **FPGA Hardware Bring-Up & In-System Debugging Guide**: [`FPGA_BRINGUP_AND_DEBUG_GUIDE.md`](FPGA_BRINGUP_AND_DEBUG_GUIDE.md)
> - **Final Defense Cheatsheet**: [`DEFENSE_CHEATSHEET.md`](DEFENSE_CHEATSHEET.md)
> - **Benchmark Report (Pure CPU vs DE10 Accelerator)**: [`../CNN_Pure_Software_Baseline/BENCHMARK_3TIER_REPORT.md`](../CNN_Pure_Software_Baseline/BENCHMARK_3TIER_REPORT.md)
> - **Full System Technical Specification**: [`PROJECT_SPECIFICATION.md`](PROJECT_SPECIFICATION.md)


---

## Table of Contents

- [Architectural Highlights](#architectural-highlights)
- [System Architecture & Block Diagram](#system-architecture--block-diagram)
- [SoC Memory Map & Register Specifications](#soc-memory-map--register-specifications)
- [Multi-Platform FPGA Synthesis Portfolio](#multi-platform-fpga-synthesis-portfolio)
- [Embedded Firmware & 5 Demo Scenarios](#embedded-firmware--5-demo-scenarios)
- [Verification Framework & UVM Coverage Closure](#verification-framework--uvm-coverage-closure)
- [Directory Structure](#directory-structure)
- [Quickstart Guide](#quickstart-guide)
- [FPGA Hardware Pinout Maps](#fpga-hardware-pinout-maps)
- [Academic Context & Author](#academic-context--author)

---

## Architectural Highlights

- **Generalized Matrix Multiplication (GEMM) via `im2col`**:
  Translates multi-dimensional 2D convolutions into hardware-friendly matrix multiplication (C = A × B), flattening complex nested loops into streaming dot-products.
- **Output-Stationary 2D Systolic Array**:
  Accumulates partial products locally inside each Processing Element (PE), eliminating global accumulator wire routing and slashing internal memory bandwidth pressure.
- **Wavefront Skew Synchronization Network**:
  Hardware skew unit delays row activations ($i \cdot T$) and column weights ($j \cdot T$) with zero CPU overhead to sustain rhythmic, continuous dataflow.
- **Pipelined Post-Processing Unit**:
  Integrated on-the-fly **Quantized ReLU activation**, multi-scale arithmetic right-shifting ($2^{-0} \dots 2^{-8}$), and symmetric two's-complement saturation clamping ($-128 \dots +127$).
- **Dual-Channel Output Buffering**:
  Simultaneously stores both 32-bit raw unquantized accumulators (`mem_c_acc`) for precision verification/residual analysis and 8-bit quantized activations (`mem_c`) for subsequent neural network layers.
- **Hardware Performance Profiling & Version ID Registers**:
  Dedicated hardware cycle counter (`REG_ACCEL_CYCLES`) measuring pure systolic array execution and IP version register (`REG_ACCEL_VERSION`) encoding array dimensions, precision, and version ID.
- **Pure Native GNU Toolchain**:
  Bare-metal RISC-V C firmware built directly with `riscv-none-elf-gcc`, `link.ld`, and `objcopy -O verilog` without reliance on Python wrapper generators.
- **Zero-Warning RTL & 100% UVM Cross-Coverage**:
  Clean RTL coding adhering to zero synthesis/linting warnings (ModelSim vlog -lint) and 100% functional feature coverage (88/88 bins across 10 random seeds) under IEEE 1800 SystemVerilog UVM 1.1c.

---

## System Architecture & Block Diagram

```text
 +----------------------------------------------------------------------------------------------------+
 |                                        RISC-V SoC TOP LEVEL                                        |
 |                                                                                                    |
 |  +-----------------------+                    AMBA AXI4-LITE INTERCONNECT                          |
 |  |    PicoRV32 CPU       |                              (1M to 3S)                                 |
 |  |     (RV32I Core)      |=====[AXI Master]=================+==================+                   |
 |  +-----------------------+                                  |                  |                   |
 |              | Interrupts / Traps                            |                  |                   |
 |              v                                               v                  v                   |
 |       [STATUS / LEDS]                             +------------------+  +------------------+       |
 |                                                   |    On-Chip BRAM  |  |    UART Core     |       |
 |                                                   |  (32 KB Boot/FW) |  | (115200 Baud)    |       |
 |                                                   +------------------+  +------------------+       |
 |                                                                                 |                  |
 |                                                                                 v                  |
 |                                                                           [HOST PC GUI]            |
 |                                                                                                    |
 |===================================[AXI-Lite Slave Interface]=======================================|
 |                                                                                                    |
 |                       +-----------------------------------------------+                            |
 |                       |           systolic_gemm_axi_lite              |                            |
 |                       |   (Control, Status, Profiler, Tile Buffers)   |                            |
 |                       +-----------------------+-----------------------+                            |
 |                                               |                                                    |
 |                                               v                                                    |
 |                       +-----------------------------------------------+                            |
 |                       |           systolic_accelerator_top            |                            |
 |                       |                                               |                            |
 |                       |  +-----------------+     +-----------------+  |                            |
 |                       |  | Matrix Buffer A |     | Matrix Buffer B |  |                            |
 |                       |  |  (Weights INT8) |     | (Inputs INT8)   |  |                            |
 |                       |  +--------+--------+     +--------+--------+  |                            |
 |                       |           |                       |           |                            |
 |                       |           v                       v           |                            |
 |                       |  +-----------------------------------------+  |                            |
 |                       |  |           systolic_skew_unit            |  |                            |
 |                       |  |    (Wavefront Pipelined Delay Rows/Cols)|  |                            |
 |                       |  +--------------------+--------------------+  |                            |
 |                       |                       |                       |                            |
 |                       |                       v                       |                            |
 |                       |  +-----------------------------------------+  |                            |
 |                       |  |           systolic_array_core           |  |                            |
 |                       |  |       (NxN Processing Element Mesh)     |  |                            |
 |                       |  +--------------------+--------------------+  |                            |
 |                       |                       | (INT32 Accumulators)  |                            |
 |                       |                       v                       |                            |
 |                       |  +-----------------------------------------+  |                            |
 |                       |  |           quantize_relu_unit            |  |                            |
 |                       |  |       (ReLU + Multi-Scale Shift + Clamp)|  |                            |
 |                       |  +--------------------+--------------------+  |                            |
 |                       |                       |                       |                            |
 |                       |                       v                       |                            |
 |                       |  +-----------------------------------------+  |                            |
 |                       |  |            Matrix Buffer C              |  |                            |
 |                       |  |   (Dual: INT8 Quantized & INT32 Acc)    |  |                            |
 |                       |  +-----------------------------------------+  |                            |
 |                       +-----------------------------------------------+                            |
 +----------------------------------------------------------------------------------------------------+
```

---

## SoC Memory Map & Register Specifications

The SoC uses a unified 32-bit flat memory-mapped architecture:

| Base Address Range | Peripheral / Device | Description |
| :--- | :--- | :--- |
| `0x0000_0000 - 0x0000_7FFF` | **AXI On-Chip BRAM (32 KB)** | Firmware Instructions & Static Data (`firmware.hex`) |
| `0x1000_0000 - 0x1000_00FF` | **Systolic Accelerator Control** | Control, Status, Dimensions, Hardware Profiling |
| `0x1000_0100 - 0x1000_02FF` | **Matrix A Buffer (Legacy)** | Memory-Mapped Input Weights (128 words, $8 × 16$ INT8) |
| `0x1000_0300 - 0x1000_04FF` | **Matrix B Buffer (Legacy)** | Memory-Mapped Input Activations (128 words, $16 × 8$ INT8) |
| `0x1000_0500 - 0x1000_05FF` | **Matrix C Buffer (Legacy)** | Post-ReLU Quantized Activations (64 words, 8 × 8 INT8) |
| `0x1000_0600 - 0x1000_06FF` | **Matrix C Accumulator (Raw Out)** | Raw 32-bit Accumulator Output (64 words, 8 × 8 INT32) |
| `0x1000_0700 - 0x1000_077F` | **Matrix A Buffer (Gen-2 Packed)** | Packed 4-INT8 per 32-bit word (32 words, 128 bytes, 4x faster load) |
| `0x1000_0780 - 0x1000_07FF` | **Matrix B Buffer (Gen-2 Packed)** | Packed 4-INT8 per 32-bit word (32 words, 128 bytes, 4x faster load) |
| `0x1000_0800 - 0x1000_083F` | **Matrix C Buffer (Gen-2 Packed)** | Packed 4-INT8 per 32-bit word (16 words, 64 bytes, 4x faster read) |
| `0x2000_0000 - 0x2000_000F` | **UART & Board I/O** | TX/RX FIFOs, Status, 7-Segment displays, LEDs |

### Accelerator MMIO Register Map (`ACCEL_BASE = 0x1000_0000`)

| Offset | Register Name | Access | Bitfields & Descriptions |
| :--- | :--- | :---: | :--- |
| `0x000` | `REG_ACCEL_CTRL` | R/W | `[0]`: `START` (Pulse 1 to launch computation)<br/>`[1]`: `BYPASS_RELU` (1 = Linear bypass, 0 = Active ReLU)<br/>`[6:2]`: `SHIFT_BITS` (Arithmetic right-shift: $0 \dots 31$, MNIST typical: 7–8) |
| `0x004` | `REG_ACCEL_STATUS` | RO | `[0]`: `DONE` (1 = Computation finished or rejected by guardband)<br/>`[1]`: `BUSY` (1 = Core computation in progress)<br/>`[2]`: `ERROR` (1 = Invalid matrix dimensions rejected: $K=0$ or $K > \text{MAX\_K}$) |
| `0x008` | `REG_ACCEL_KDIM` | R/W | `[7:0]`: Inner dot-product dimension $K$ ($1 ≤ K ≤ 16$) |
| `0x00C` | `REG_ACCEL_CYCLES` | RO | `[31:0]`: **Hardware Execution Cycle Counter** (counts exact clock cycles from `core_start` to `core_done`) |
| `0x010` | `REG_ACCEL_VERSION` | RO | `[31:24]`: Major/Minor Version (`0x02` for Gen-2)<br/>`[23:16]`: Array Size $N$ (`0x04` for 4 × 4, `0x08` for 8 × 8)<br/>`[15:8]`: Input Data Width (`0x08` = INT8)<br/>`[7:0]`: Accumulator Width (`0x20` = INT32) |

---

## DE10-Standard FPGA Synthesis Results

The 8x8 Systolic CNN Accelerator (64 PEs) is synthesized, placed-and-routed, and timing-closed on **Terasic DE10-Standard**:

| Metric | Terasic DE10-Standard (`soc_top_de10`) |
| :--- | :---: |
| **FPGA Family / Device** | **Cyclone V 5CSXFC6D6F31C6N** |
| **Technology Node** | 28 nm TSMC Low-Power |
| **Array Architecture** | **8x8 (64 PEs)** |
| **Logic Utilization** | **8,303 / 41,910 ALMs (19.8%)** |
| **Dedicated Logic Registers** | **9,991 registers (23.8%)** |
| **DSP Blocks** | **64 / 112 Variable DSPs (57.1%)** |
| **Total Memory Bits (BRAM)** | **264,192 / 5,662,720 (4.7%, 32 KB)** |
| **Target Clock Frequency** | **50.00 MHz (20.0 ns)** |
| **Setup Slack (Slow Model)** | **+4.912 ns** |
| **Hold Slack (Slow Model)** | **+0.161 ns** |
| **Max Frequency (F_max)** | **66.28 MHz** |
| **Timing Violations (TNS)** | **0.000 ns (Closure Met)** |
| **Peak Throughput (@ 50MHz)** | **6.40 GOPS** (3.20 GMAC/s) |
| **Programming Bitstream** | `synthesis_soc_de10/soc_top_de10.sof` |


---

## Embedded Firmware & 5 Demo Scenarios

Bare-metal C firmware (`firmware/main.c` + `firmware/systolic.h`, RV32I, 13.5 KB) runs an interactive console over UART (115200 Baud, 8N1):

```text
--------------------------------------------------------
PicoRV32 SoC | 8x8 Systolic Array Accelerator
Target: Terasic DE10-Standard (Cyclone V 5CSXFC6D6F31C6N)
--------------------------------------------------------
Benchmarks & Inference:
  1   8x8 GEMM Benchmark (CPU vs Legacy vs Packed)
  2   MNIST Conv1 Layer (im2col, 16x16 outputs)
  4   MNIST Digit '7' Inference (SW[0]: CPU/Accel)

Diagnostics & Board I/O:
  3   Arithmetic & Quantization Tests (6 cases)
  5   SoC Info, MMIO Registers & LED/HEX Test
  S   Read Slide Switches SW[9:0]

Host & Console:
  I   Receive 28x28 Image via UART (Host PC)
  0/9 Set HEX0 to 0 or 9
  M   Show menu (?, H)
--------------------------------------------------------
```

All figures below are from the full-SoC co-simulation (`verification/tb_soc_top.sv`, cycle-accurate against the same RTL that runs on the board, 50 MHz).

1. **Demo 1: 8x8 GEMM Benchmark (K = 8, 512 MACs = 1,024 OPs)** — also run as the power-on self-test.
   - Computes $C = \text{ReLU}((A × B) \gg 7)$ on the CPU, through legacy byte-per-word MMIO, and through Gen-2 packed MMIO; all three match bit-true (64/64).

   | Path | End-to-end cycles | CPU instructions | Speedup vs CPU |
   | :--- | ---: | ---: | ---: |
   | CPU software (RV32I) | 328,252 (6.57 ms) | 56,257 | 1.00x |
   | Accelerator, legacy MMIO | 6,785 (135.7 µs) | 953 | 48.4x |
   | **Accelerator, Gen-2 packed MMIO** | **2,091 (41.8 µs)** | **314** | **156.98x** |

   - Pure accelerator compute: **37 cycles** (0.74 µs, 1,383 MOPS), read from `REG_ACCEL_CYCLES`.
   - Gen-2 window breakdown: CPU instruction fetch & loop 1,897 cycles (90.7%), accelerator AXI transactions 157 cycles (7.5%, 53 transactions), PE array 37 cycles (1.8%).
   - Versus the Đồ án 2 baseline (byte MMIO + one shared quantizer, 8,484 cycles / 1,269 instructions): **4.06x faster end-to-end, 4.04x fewer instructions**.

2. **Demo 2: MNIST Conv1 Layer via im2col (16 filters 3x3, 16 patches, K = 9, 2,304 MACs)**:
   - 4 tiles of 8 × 8; bias, ReLU and requantization on the CPU.
   - **256/256 outputs match the golden reference (0 mismatches)**. Pure HW compute 152 cycles; end-to-end 84,054 cycles (1.68 ms).

3. **Demo 3: Arithmetic & Quantization Tests (6/6)**:
   - `[1]` positive saturation (+127), `[2]` $(-128) × (-128) = +16384$, `[3]` ReLU clamps negatives to 0, `[4]` ReLU bypass keeps the sign (−79), `[5]` shift sweep 5/7/9, `[6]` hardware guardband rejects $K=0$ and $K=17$ via `STATUS_ERROR`.

4. **Demo 4: MNIST Digit '7' Inference**:
   - 64 pooled features → FC 64×10 run as 8 accelerator tiles (K = 16); `SW[0]` selects CPU or accelerator.
   - Predicts **'7'** (logit 9,793, 69% confidence) shown on `HEX0`. End-to-end 161,280 cycles (3.23 ms), pure HW 360 cycles.

5. **Demo 5: SoC Info & Hardware Diagnostics**:
   - Prints `REG_ACCEL_VERSION` (`0x02080820`: Gen-2, 8x8, INT8, INT32), `REG_ACCEL_STATUS`, `REG_ACCEL_CYCLES`, then sweeps `HEX0/HEX1` and the LEDs.

---

## Verification Framework & Waveform Architecture

The project adheres to the **Three-Tier Hardware Verification Pyramid** spanning Unit-Level, Subsystem/Protocol, and Full-SoC levels:

```text
                       /\
                      /  \     TIER 3: System SoC Co-Simulation (tb_soc_top.sv)
                     / SoC\    PicoRV32 RV32I CPU + AXI Bus + 5-Scenario Bare-Metal C Firmware
                    /------\
                   / Core & \   TIER 2: Subsystem & Protocol Verification
                  /   AXI    \  UVM 1.1c (100% Coverage), GEMM Golden Model, AXI Backpressure
                 /------------\
                /  Unit-Level  \ TIER 1: Individual RTL Module Verification (tb_unit_modules.sv)
               / (Từng Module)  \ 61/61 Checks (PE, Skew, Quantize/ReLU, Buffers A/B/C, Ctrl, Array Core, 7-Seg)
              /------------------\
```

### 1. Tier 1: Unit-Level Hardware Verification (`tb_unit_modules.sv`)
Dedicated self-checking assertions validating all 7 fundamental hardware blocks with bit-true corner-case stimuli:
* **`pe_gemm.sv`**: Multiplier extremes ($127 × 127$, $-128 × -128$, $-128 × 127$), INT32 accumulator clear, systolic forwarding registers (`a_out`, `b_out`), and clock gating when disabled.
* **`systolic_skew_unit.sv`**: Cycle-accurate verification of the triangular delay pipeline for an 8 × 8 array (Row $i$ delayed by $i$ cycles, Col $j$ delayed by $j$ cycles).
* **`quantize_relu_unit.sv`**: Arithmetic right shift scaling ($0..15$), symmetric rounding, positive/negative saturation clamping ([-128, +127]), and ReLU activation bypass.
* **`matrix_buffer_a.sv`, `matrix_buffer_b.sv`, `matrix_buffer_c.sv`**: Independent host write ports, 8-channel parallel streaming readout, dual-channel INT8 activation and INT32 accumulator storage, and out-of-bounds protection.
* **`gemm_controller.sv`**: FSM lifecycle (`IDLE` $\to$ `CLEAR` $\to$ `STREAM` $\to$ `DRAIN` $\to$ `READOUT` $\to$ `FLUSH` $\to$ `DONE`), hardware guardband rejecting invalid dimensions ($K=0, K > 16$), and 1-cycle `done` pulse generation.
* **`systolic_array_core.sv`**: 2D mesh of 64 PEs verifying nearest-neighbor horizontal and vertical data propagation.
* **`seven_seg_decoder.sv`**: Active-low truth table for all 16 hexadecimal digits (`0..F`) and display blanking.
* **Result**: **61 / 61 Checks PASSED (100.0%, 0 Errors)**.

### 2. Tier 2: AXI Protocol & UVM 1.1c Functional Coverage Closure
* **AXI4-Lite Handshake & Backpressure (`tb_axi_backpressure.sv`)**: Exhaustive verification of `VALID`/`READY` handshakes across all slaves (`axi_ram`, `systolic_gemm_axi_lite`, `axi_uart`) under randomized multi-cycle wait states (1..8 cycles), along with decoupled write channel arrival orderings (AW-first and W-first with independent wait cycles). All tests 100% PASS.
* **UVM 1.1c Verification Suite (`verification/uvm/`)**: Measures stimulus quality through **39 Point Coverage Bins** and **49 Industrial Cross-Coverage Bins**:

```text
==================================================================
                 FUNCTIONAL COVERAGE CLOSURE REPORT               
==================================================================
POINT COVERAGE SCORE : 39 / 39 Target Bins Covered ( 100.00% )
CROSS COVERAGE SCORE : 49 / 49 Target Bins Covered ( 100.00% )
COMBINED SCORE       : 88 / 88 Total Bins Covered  ( 100.00% )
COVERAGE VERDICT     : [100.00% FUNCTIONAL FEATURE COVERAGE CLOSED]
Scoreboard Summary   : Total: 71 | Passed: 71 | Failed: 0 (Bit-True)
==================================================================
```

### 3. Tier 3: Full SoC Hardware-Software Co-Simulation (`tb_soc_top.sv`)
Executes the actual compiled RISC-V bare-metal firmware (`firmware.hex`) across the entire interconnected SoC:
- **Scenarios**: boot self-test (Demo 1), then Demos 2, 3 and 4 driven over UART RX.
- **Total Simulation Time**: 39,799,170 ns (**1,989,958 clock cycles** @ 50 MHz).
- **CPU Retired Instructions**: **311,320 instructions** (0 TRAP).
- **UART Output Stream**: **4,862 characters**.

### 4. 1-Click Waveform Inspection Scripts (ModelSim GUI)

| Verification Level | 1-Click Launch Script | ModelSim Do Script | Signals & Waveform Scope |
| :--- | :--- | :--- | :--- |
| **Unit Modules** | [`verification/open_wave_unit.bat`](file:///e:/DATN/CNN_Systolic_Architecture/verification/open_wave_unit.bat) | `run_unit_sim.do` | PE MAC signals, Skew delay wavefronts, Quantizer clamps, Buffer channels, FSM states |
| **Systolic GEMM** | [`verification/open_wave_gemm.bat`](file:///e:/DATN/CNN_Systolic_Architecture/verification/open_wave_gemm.bat) | `run_gemm_sim.do` | 64 PE data streams, accumulator matrix `c_matrix_core`, output readout |
| **Stress Test** | [`verification/open_wave_stress.bat`](file:///e:/DATN/CNN_Systolic_Architecture/verification/open_wave_stress.bat) | `run_stress_sim.do` | Extreme $-128 × -128$ multipliers, saturation clamps, back-to-back tests |
| **Full SoC Co-Sim**| [`verification/open_wave_soc.bat`](file:///e:/DATN/CNN_Systolic_Architecture/verification/open_wave_soc.bat) | `wave_soc.do` | CPU AXI bus, Interconnect routing, UART RX/TX, Board LEDs & 7-Seg |

---

## In-System Hardware Bring-Up & Diagnostic Telemetry

To eliminate the "black-box" dilemma during real FPGA deployment, the SoC integrates a comprehensive **5-Pillar Fault Isolation & Diagnostic Matrix**:

1. **Firmware LED Register on `LEDR[9:2]`**:
   - The firmware writes `0x2000_000C`; bits `[7:0]` drive `LEDR[9:2]` directly. POST `01` lights `LEDR[2]`, POST `06` lights `LEDR[3:2]`, a GEMM self-test failure lights all of `LEDR[9:2]`, and Demo 4 lights `LEDR[2+digit]` (digit `7` -> `LEDR[9]`).
2. **CPU Trap & Accelerator Telemetry**:
   - `LEDR[0]`: Directly wired to PicoRV32 `trap` output (lit = fatal CPU crash / unaligned memory fault).
   - `LEDR[1]`: Lit while the systolic array is busy.
3. **Power-On Self-Test (POST) Codes on 7-Segment (`HEX1..HEX0`)**:
   - `01`: Bootloader initialized (`start.s`).
   - `02`: On-chip 32 KB BRAM read/write smoke test passed.
   - `03`: Probing Systolic Accelerator via AXI-Lite MMIO (`0x10000010`).
   - `04`: Accelerator version acknowledged (`0x02080820`).
   - `05`: Hardware self-test GEMM 8x8 running.
   - `06`: **SYSTEM READY** (Listening for UART commands).
   - `EE`: Defensive Timeout triggered (auto-fallback to Pure Software mode).
4. **Divide & Conquer Multi-Level Bitstreams**:
   - *Level 0*: Physical I/O sanity test (`test_board_io.sof`).
   - *Level 1*: Standalone NPU test without CPU (`synthesis_gemm_8x8/systolic_accelerator_8x8.sof`).
   - *Level 2*: Slide switch `SW[0] = 0` forces Pure Software CPU mode on SoC.
   - *Level 3*: Slide switch `SW[0] = 1` enables Full Systolic Array Acceleration.
5. **On-Chip SignalTap II Logic Analyzer**:
   - In-system waveform capture via USB-Blaster targeting `cpu_trap`, `s_axi_awvalid`, `s_axi_awready`, and FSM states.

> 📖 **Full Guide & Emergency Runbook**: [`FPGA_BRINGUP_AND_DEBUG_GUIDE.md`](FPGA_BRINGUP_AND_DEBUG_GUIDE.md) | **Defense Q&A Cheatsheet**: [`DEFENSE_CHEATSHEET.md`](DEFENSE_CHEATSHEET.md)

---

## Directory Structure

```text
├── RTL/                         # SystemVerilog hardware RTL source files
│   ├── pe_gemm.sv               # Processing Element (INT8 multiplier + INT32 accumulator)
│   ├── systolic_skew_unit.sv    # Wavefront delay skew registers (0T, 1T, ...)
│   ├── systolic_array_core.sv   # NxN nearest-neighbor 2D PE mesh
│   ├── matrix_buffer_a.sv       # Weight on-chip RAM buffer
│   ├── matrix_buffer_b.sv       # Activation on-chip RAM buffer
│   ├── matrix_buffer_c.sv       # Dual-channel output RAM buffer (INT8 + INT32)
│   ├── quantize_relu_unit.sv    # ReLU, Multi-Scale Shift, Saturation Clamping
│   ├── gemm_controller.sv       # Centralized control FSM (7 states)
│   ├── systolic_accelerator_top.sv # Top-level accelerator core module
│   ├── systolic_gemm_axi_lite.sv   # AMBA AXI4-Lite slave wrapper & Profiler
│   ├── picorv32.v               # RISC-V RV32I Soft Core CPU (YosysHQ)
│   ├── axi_interconnect.sv      # 1-Master to 3-Slave AXI4-Lite Crossbar
│   ├── axi_ram.sv               # 32 KB On-Chip BRAM with byte strobe ($readmemh)
│   ├── axi_uart.sv              # AXI4-Lite UART Serial Controller
│   ├── seven_seg_decoder.sv     # 7-Segment Hexadecimal Display Decoder
│   ├── soc_top.sv               # Board-independent SoC core (CPU + AXI + accelerator + UART/IO)
│   ├── soc_top_de10.sv          # Complete Integrated SoC Top (DE10-Standard, 8x8 Systolic Architecture)
│   └── firmware.hex             # Synchronized boot firmware machine code
├── firmware/                    # RISC-V Embedded Bare-Metal C Firmware
│   ├── systolic.h               # Accelerator MMIO driver, cycle counters, math helpers
│   ├── main.c                   # Interactive firmware console (5 demo scenarios + host image)
│   ├── mnist_conv1_weights.h    # Pre-trained Conv1 INT8 weights & biases
│   ├── mnist_weights.h          # Full MNIST weights for inference
│   ├── start.s                  # Startup assembly code (stack pointer init, crt0)
│   ├── link.ld                  # Linker script (32 KB BRAM mapping)
│   ├── Makefile                 # Native GNU GCC build script (0 warnings)
│   ├── firmware.hex             # Verilog hex format machine code
│   └── firmware.dis             # Complete assembly disassembly listing
├── verification/uvm/                  # IEEE 1800 SystemVerilog UVM 1.1c Verification Suite
│   ├── tb_top.sv                # UVM Top-level testbench
│   ├── gemm_if.sv               # Interface with clocking blocks and SVA assertions
│   ├── gemm_pkg.sv              # Package imports
│   ├── gemm_seq_item.sv         # Sequence item with constrained randomization & golden model
│   ├── gemm_sequences.sv        # Directed, random, stress, and cross-coverage sequences
│   ├── gemm_driver.sv           # Pipelined driver driving AXI-like transactions
│   ├── gemm_monitor.sv          # Output monitor checking DUT responses
│   ├── gemm_scoreboard.sv       # Bit-true scoreboard comparing against expected results
│   ├── gemm_coverage.sv         # 88-bin Functional Point & Cross-Coverage collector
│   ├── gemm_env.sv              # UVM environment container
│   ├── gemm_tests.sv            # Test library (directed, random, stress, reset)
│   ├── run_uvm.bat              # Command-line runner for single UVM test
│   ├── run_uvm.do               # ModelSim TCL compilation and execution script
│   └── run_regression.py        # Multi-seed regression runner with failure reproduction
├── verification/                      # ModelSim RTL Simulation Testbenches
│   ├── tb_soc_top.sv            # Full SoC Co-Simulation testbench
│   ├── tb_systolic_gemm.sv      # Standalone accelerator scoreboard testbench
│   ├── tb_systolic_stress_test.sv # Standalone 6-scenario stress testbench
│   ├── tb_unit_modules.sv       # 61-check unit testbench for all datapath modules
│   ├── tb_axi_backpressure.sv   # AXI4-Lite handshake/backpressure compliance testbench
│   ├── run_unit_sim.do          # ModelSim unit test script
│   ├── run_axi_backpressure_sim.do # ModelSim AXI backpressure script
│   ├── run_soc_sim.do           # ModelSim co-simulation script
│   ├── run_gemm_sim.do          # ModelSim standalone testbench script
│   ├── run_stress_sim.do        # ModelSim stress testbench script
│   └── run_code_coverage.do     # ModelSim RTL code coverage script (+cover=bcesf)
├── software_ref/                # Python Golden Reference Models & Deployment Tools
│   ├── mnist_cnn_model.py       # PyTorch quantized INT8 CNN model (97.06% accuracy)
│   ├── export_conv1_data.py     # Weights and feature map extraction tool
│   ├── im2col.py                # Mathematical im2col & col2im transformation
│   ├── tiling_engine.py         # Hardware-aware 2D tiling partitioning engine
│   ├── uart_bridge.py           # Real-time Host PC GUI & UART serial bridge
│   ├── hil_test_board.py        # Automated Hardware-in-the-Loop regression on the board
│   └── gemm_golden.py           # Bit-accurate matrix generation script
└── synthesis_soc_de10/          # Quartus Prime Synthesis Project for Terasic DE10-Standard
    ├── compile_soc_de10.bat     # Automated command-line build script
    ├── program_de10.bat         # USB-Blaster programming script
    ├── run_hil_test.bat         # Launches the board HIL regression over UART
    ├── soc_top_de10.qpf/.qsf    # Quartus project & pin assignments
    └── README_DE10.md           # DE10-Standard detailed pinout documentation
```

---

## Quickstart Guide

### 0. Unified Interactive Visual Engineering Portal & CNN Accelerator Studio
Explore the entire project through the all-in-one consolidated interactive engineering portal:
```powershell
.\open_visual_portal.bat   # 1-Click comprehensive unified engineering portal (All 12 subsystems + CNN Studio)
.\open_cnn_visualizer.bat  # 1-Click direct navigation to Tab 4: Interactive CNN Accelerator Studio
.\open_12_gifs.bat         # 1-Click complete 12-architectural-GIF gallery viewer & download center
.\open_animation.bat       # Dedicated cycle-accurate 64-PE (8x8) systolic dataflow animation
```

- **`figures/visual_architecture_portal.html`**: **All-In-One Unified Engineering Portal** consolidating the entire project into a single web application:
  - **Tabs 1-3**: Algorithm foundations (`im2col` mapping, matrix tiling engine with stationary weight reuse, INT8-to-INT32 zero-overflow mathematical guarantees).
  - **Tab 4 (CNN Accelerator Studio)**: Full interactive CNN pipeline visualizer (inspired by BrilliantWave & CNN Explainer) driven bit-by-bit by the actual 64-PE INT8 systolic array hardware. Features interactive 28 × 28 drawing canvas with 10 pristine MNIST presets, bounded 3 × 3 sliding receptive field, center magnifier loupe with INT32 MAC calculation box, 28 × 28 feature maps, quantized ReLU transfer curve, $2 × 2$ Max-Pooling, $3136 × 1$ Flattening vector, Dense FC GEMM synaptic network, Softmax probabilities, 7-Segment display `HEX0`, 10 FPGA LEDs, and UART telemetry log.
  - **Tabs 5-8**: RTL micro-architecture (wavefront skew unit 0T..7T, single PE datapath, 64-PE mesh top, Gen-1 vs Gen-2 evolution).
  - **Tabs 9-12**: SoC integration, MMIO firmware maps, FPGA synthesis closure (Cyclone II & Cyclone V), and UVM 1.1c verification coverage.

#### 🎬 Complete 12-Architectural-GIF Library (`figures/`)

The repository includes a complete suite of **17 standalone, publication-grade animated GIFs** (`820x460`, 16:9 widescreen, dark modern UI theme) visualizing every microarchitectural subsystem, hardware algorithm, and verification proof for slides, thesis reports, and defense presentations:

| # | Filename | Topic / Subsystem | Key Technical Metric Illustrated |
|:---:|:---|:---|:---|
| **01** | [`01_im2col_convolution_mapping.gif`](figures/01_im2col_convolution_mapping.gif) | Algorithm im2col & GEMM Mapping | 3×3 Receptive field unfolding into Matrix B [9×1] columns |
| **02** | [`02_matrix_tiling_engine.gif`](figures/02_matrix_tiling_engine.gif) | Matrix Tiling Engine | Station-A caching with **98× weight reuse** (98× DRAM read reduction) |
| **03** | [`03_quantization_overflow_pipeline.gif`](figures/03_quantization_overflow_pipeline.gif) | Numerical Safety & Quantization | INT8 in → INT16 mult → INT32 acc → Fixed-point `>>> 8` → Zero Overflow |
| **04** | [`04_cnn_mnist_inference.gif`](figures/04_cnn_mnist_inference.gif) | End-to-End CNN Inference | Conv1 → ReLU → MaxPool → Dense FC → Softmax 100.0% & HEX0='8' |
| **05** | [`05_skew_wavefront_alignment.gif`](figures/05_skew_wavefront_alignment.gif) | Skew Unit & Wavefront Sync | Triangular 0T..7T delay flip-flop ladders forming 45° diagonal wave |
| **06** | [`06_pe_microarchitecture.gif`](figures/06_pe_microarchitecture.gif) | PE Microarchitecture Datapath | Single-cycle Output-Stationary MAC with local `c_acc[31:0]` feedback |
| **07** | [`07_systolic_array_64pe_mesh.gif`](figures/07_systolic_array_64pe_mesh.gif) | 64-PE Mesh & FSM Controller | Complete **37-cycle timeline** from Load to 8-channel SIMD Drain |
| **08** | [`08_gen1_vs_gen2_evolution.gif`](figures/08_gen1_vs_gen2_evolution.gif) | Architectural Leap: Gen-1 vs Gen-2 | **+60.2% Core Speedup** (37 cycles vs 101 cycles, -63.4% latency) |
| **09** | [`09_axi_handshake_deadlock.gif`](figures/09_axi_handshake_deadlock.gif) | AXI4-Lite & Deadlock Immunity | Decoupled AW/W channels immune to out-of-order phase skew |
| **10** | [`10_soc_mmio_firmware.gif`](figures/10_soc_mmio_firmware.gif) | SoC MMIO & PicoRV32 Firmware | C driver control (`*REG_CTRL=1`), yielding **157× System Speedup** |
| **11** | [`11_fpga_synth_timing.gif`](figures/11_fpga_synth_timing.gif) | FPGA Synthesis & STA Timing Closure | 8.6% LEs, Fmax = 66.28 MHz, Setup Slack +1.842 ns, TNS = 0.000 ns |
| **12** | [`12_uvm_verification_waveform.gif`](figures/12_uvm_verification_waveform.gif) | UVM 1.1c & Waveform Viewer | 10,000 Bit-true tests (0 mismatch) & **100.00% Functional Coverage** |
| **13** | [`memory_wall_von_neumann.gif`](figures/memory_wall_von_neumann.gif) | Von Neumann Memory Wall Bottleneck | CPU DRAM bus stall (90% stall) vs Systolic local spatial reuse (98× DRAM save) |
| **14** | [`neural_network_general_architecture.gif`](figures/neural_network_general_architecture.gif) | Generic Deep CNN Pipeline | Tensor → Conv2D → ReLU → MaxPool 2×2 → Flatten 1D → Dense FC GEMM → Softmax |
| **15** | [`soc_general_architecture.gif`](figures/soc_general_architecture.gif) | Full System-on-Chip (SoC) Topology | PicoRV32 Host CPU + AXI4-Lite Crossbar + 64-PE Core + SRAM + UART + GPIO/HEX0 |
| **16** | [`uvm_internal_communication.gif`](figures/uvm_internal_communication.gif) | UVM 1.1c Internal TLM Communications | Sequence → Sequencer → Driver (`gemm_if`) → DUT → Monitor → Analysis Port → Scoreboard |
| **17** | [`gen1_vs_gen2_deep_dive.gif`](figures/gen1_vs_gen2_deep_dive.gif) | Gen-1 vs Gen-2 Microarchitecture Deep Dive | Gen-1 64-cycle serial drain bottleneck vs Gen-2 8-channel SIMD drain + 32-bit packed bus |

> **Interactive Viewer**: Launch `.\open_12_gifs.bat` or open [`figures/all_12_architectural_gifs.html`](figures/all_12_architectural_gifs.html) to view all **17 architectural GIFs** simultaneously in a responsive grid with category filters and click-to-zoom modal.


### 1. Build Firmware (GNU RISC-V Toolchain)
Requires `riscv-none-elf-gcc` on your system path:
```powershell
cd firmware
make clean
make
```

### 2. Run Hardware Verification Suites on ModelSim

- **Tier 1: Unit-Level Modules Verification (61/61 Checks Passed)**:
  ```powershell
  cd verification
  .\run_unit_sim.bat        # Batch command-line execution & score table
  .\open_wave_unit.bat      # 1-Click interactive GUI with grouped waveforms
  ```

- **Tier 2: AXI4-Lite Handshake & Backpressure Verification**:
  ```powershell
  cd verification
  .\run_axi_backpressure_sim.bat
  ```

- **Tier 3: Full SoC Hardware-Software Co-Simulation**:
  ```powershell
  cd verification
  .\run_soc_sim.bat         # Batch regression (3.87M cycles, 7 scenarios)
  .\open_wave_soc.bat       # 1-Click interactive GUI with full SoC waveforms
  ```

### 3. Run UVM 1.1c Functional Verification & Coverage
```powershell
cd verification/uvm
.\run_uvm.bat gemm_directed_test
```
To run multi-seed regression (e.g. 10 seeds):
```powershell
python run_regression.py --seeds 10 --test gemm_random_test
```
*Note: Regression summary is stored at [`reports/uvm_regression_summary.rpt`](file:///e:/DATN/CNN_Systolic_Architecture/reports/uvm_regression_summary.rpt) (10/10 seeds passed).*

### 4. RTL Static Linting & Code Quality Check
```powershell
# ModelSim Strict Lint Rule Checker across all RTL SystemVerilog modules
C:\13.0sp1\modelsim_ase\win32aloem\vlog.exe -lint -sv RTL/*.sv RTL/picorv32.v
```
*Verification verdict: 0 RTL syntax/design warnings, 0 errors. Log stored at [`reports/lint_report.rpt`](file:///e:/DATN/CNN_Systolic_Architecture/reports/lint_report.rpt).*

### 5. Synthesize Bitstream on Quartus Prime

- **Terasic DE10-Standard** (8 × 8 Array, Cyclone V `5CSXFC6D6F31C6N`):
  ```powershell
  cd synthesis_soc_de10
  .\compile_soc_de10.bat    # Generates soc_top_de10.sof (Slack: +4.912 ns)
  ```

### 6. Deploy on DE10-Standard & Launch Interactive Console
1. Connect USB-Blaster and USB-UART adapter to GPIO_0 (`PIN_W15` TX, `PIN_AK2` RX, 115200 Baud, 8-N-1).
2. Program the FPGA bitstream:
   ```powershell
   cd synthesis_soc_de10
   .\program_de10.bat
   ```
3. Open PuTTY / TeraTerm on your COM port at 115,200 baud and press pushbutton `KEY[0]` to reset.
4. Launch the interactive real-time handwriting drawing GUI:
   ```powershell
   python software_ref/uart_bridge.py --port COM3 --mode gui
   ```

---

## DE10-Standard Pinout Map (`5CSXFC6D6F31C6N`)

| Signal | Pin | Function |
| :--- | :---: | :--- |
| `clk` | `PIN_AF14` | 50.0 MHz Oscillator Input (`CLOCK_50[0]`) |
| `rst_n` | `PIN_AJ4` | Active-Low Reset (`KEY[0]`) |
| `sw[0]` | `PIN_AB30` | Mode Switch (`0` = Pure CPU Software, `1` = Systolic Accelerator) |
| `uart_tx` | `PIN_W15` | GPIO_0[0] UART TXD (115200 Baud) |
| `uart_rx` | `PIN_AK2` | GPIO_0[1] UART RXD (115200 Baud) |
| `hex0[6:0]`..`hex1[6:0]` | 7-Seg | POST Status / Predicted Digit |
| `ledr[9:0]` | 10 Red LEDs | Trap (`LEDR[0]`), Busy (`LEDR[1]`), firmware LED register (`LEDR[9:2]`) |

---

## Technical References & Acknowledgements

The design, verification methodology, and protocol implementations in this repository are developed with reference to:
* **ChipVerify Platform ([https://chipverify.com/](https://chipverify.com/))**: Primary engineering reference for SystemVerilog IEEE 1800 OOP, UVM 1.1c Architecture (Sequences, Drivers, Monitors, Scoreboards, Coverage), AMBA AXI4-Lite protocol handshakes, and SystemVerilog Assertions (SVA).
* **ARM AMBA AXI4-Lite Protocol Specification (ARM IHI 0022D)**.
* **Accellera Universal Verification Methodology (UVM 1.1c / IEEE 1800)**.
* **Kung & Leiserson (1978)** - *Systolic Arrays (for VLSI)*.
* **Clifford Wolf** - *PicoRV32 RV32I RISC-V CPU Core*.

---

## Academic Context & Author

- **Author**: Nguyen Hoang Sang ([Sang-HCMUT](https://github.com/Sang-HCMUT))
- **Project**: Graduation Capstone Project (Đồ án tốt nghiệp Kỹ sư)
- **Institution**: Ho Chi Minh City University of Technology (HCMUT - VNU-HCM)
- **Faculty**: Faculty of Electrical & Electronics Engineering
- **Specialization**: Integrated Circuit (IC) Design & Embedded Systems
- **License**: MIT License
