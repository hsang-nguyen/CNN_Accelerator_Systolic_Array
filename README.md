# 8×8 Systolic Array CNN Accelerator SoC (DE10-Standard)

An INT8 2D systolic array accelerator integrated into a RISC-V (**PicoRV32 RV32I**) System-on-Chip over **AMBA AXI4-Lite**, synthesized and verified on the **Terasic DE10-Standard** FPGA (`Cyclone V 5CSXFC6D6F31C6`).

The accelerator computes `C = A × B` using an **8×8 Output-Stationary** Processing Element (PE) mesh (64 PEs, 1 Cyclone V 9×9 DSP per PE) with hardware wavefront skewing, 8 parallel ReLU/quantization lanes, and packed 4-INT8 MMIO transfers.

---

## System Architecture

```text
+-----------------------------------------------------------------------------+
|                        SoC Top (50 MHz, Single Clock)                       |
|                                                                             |
|   +------------------+                                                      |
|   |  PicoRV32 (RV32I)|  AXI4-Lite Master (32-bit)                           |
|   +--------+---------+                                                      |
|            |                                                                |
|   +--------+------------------------------------------------------------+   |
|   |              AXI4-Lite Crossbar (1 Master -> 3 Slaves)              |   |
|   +--------+-------------------------+------------------------+---------+   |
|            | M0 (0x0000_0000)        | M1 (0x1000_0000)       | M2 (0x2000) |
|            v                         v                        v             |
|   +-----------------+   +-------------------------+   +-----------------+   |
|   | On-Chip BRAM    |   | Systolic NPU (8x8)      |   | UART & Board IO |   |
|   | 32 KB           |   |  - AXI-Lite CSR/Buffers |   | 115200 8-N-1    |   |
|   | (firmware.hex)  |   |  - 7-State FSM Ctrl     |   | HEX0/1, LEDR, SW|   |
|   +-----------------+   |  - Wavefront Skew Unit  |   +-----------------+   |
|                         |  - 8x8 PE Mesh (64 DSP) |                         |
|                         |  - 8x Quantize/ReLU     |                         |
|                         +-------------------------+                         |
+-----------------------------------------------------------------------------+
```

### Core Datapath Details
- **PE (`RTL/pe_gemm.sv`)**: Signed `INT8 × INT8 → 16-bit`, sign-extended to `32-bit`, accumulated locally in `acc_reg[31:0]` (Output-Stationary).
- **Wavefront Skew (`RTL/systolic_skew_unit.sv`)**: Triangular shift-register array (56 8-bit registers = 448 FFs) delaying row `i` by `i` cycles and column `j` by `j` cycles so operands meet in lockstep.
- **Post-Processing (`RTL/quantize_relu_unit.sv`)**: 8 parallel lanes performing `ReLU (32-bit) → Arithmetic Right Shift (>>> shift) → Saturation Clamp [-128, +127]`.
- **FSM Latency (`RTL/gemm_controller.sv`)**: `core_busy = K + 28` cycles, `REG_ACCEL_CYCLES = K + 29` cycles (`37` cycles for `K = 8`).

---

## Key Results (DE10-Standard, 50 MHz)

### FPGA Synthesis & Timing (`Cyclone V 5CSXFC6D6F31C6`)
| Metric | Value |
| :--- | :--- |
| Logic Utilization | 8,303 / 41,910 ALMs (19.8%) |
| Dedicated Registers | 9,991 |
| DSP Blocks | 64 / 112 (57.1%, 1 DSP per PE) |
| Block Memory (BRAM) | 264,192 bits (4.7%, 32 KB) |
| Clock / Fmax | 50.00 MHz target / 66.28 MHz Fmax |
| Setup / Hold Slack | +4.912 ns / +0.161 ns (TNS = 0.000 ns) |

### 8×8 GEMM Benchmark (`K = 8`, 512 MACs)
| Execution Path | End-to-End Cycles | Latency @ 50 MHz | Speedup |
| :--- | ---: | ---: | ---: |
| Pure Software (PicoRV32 RV32I) | 328,252 | 6.57 ms | 1.0× |
| Accelerator — Legacy Byte MMIO | 6,785 | 135.7 µs | 48.4× |
| **Accelerator — Packed 4-INT8 MMIO** | **2,091** | **41.8 µs** | **157.0×** |
| *Pure NPU Core (`REG_ACCEL_CYCLES`)* | *37* | *0.74 µs* | — |

> **Bottleneck note:** In the 2,091-cycle packed run, ~90.7% of time is spent on CPU MMIO load/store loops and ~1.8% (37 cycles) on the systolic array itself. Adding a DMA engine with AXI4 burst transfers is the natural next step.

### Verification Summary
- **Unit Tests (`verification/tb_unit_modules.sv`)**: 61/61 checks passed (PE, skew, quantize/ReLU, buffers A/B/C, FSM, array core, 7-seg).
- **AXI4-Lite Backpressure (`verification/tb_axi_backpressure.sv`)**: Verified decoupled `AW`/`W` arrival ordering and multi-cycle stall handshakes across all 3 slaves.
- **UVM 1.1c (`verification/uvm/`)**: 88/88 functional coverage bins (100% point & cross coverage), bit-true scoreboard pass.
- **Full-SoC Co-Sim (`verification/tb_soc_top.sv`)**: Runs compiled `firmware.hex` (~1.99M cycles, 0 CPU traps, bit-exact match with golden model).
- **On-Board DE10-Standard**: Verified via UART demos, 100-image MNIST HIL test, and SignalTap II live waveform capture (`37` cycles from `START` to `core_done`).

---

## Memory Map & MMIO Registers

| Address Range | Slave | Description |
| :--- | :--- | :--- |
| `0x0000_0000 – 0x0000_7FFF` | `axi_ram` | 32 KB On-Chip BRAM (`firmware.hex`) |
| `0x1000_0000 – 0x1000_00FF` | `systolic_gemm_axi_lite` | Control, Status, `K_DIM`, Cycle Counter, Version |
| `0x1000_0100 – 0x1000_06FF` | `systolic_gemm_axi_lite` | Legacy Buffers A, B, C (INT8) & C_ACC (INT32) |
| `0x1000_0700 – 0x1000_083F` | `systolic_gemm_axi_lite` | Packed 4-INT8 Buffers A, B, C (4× fewer bus writes) |
| `0x2000_0000 – 0x2000_000F` | `axi_uart` | UART TX/RX, Status, `HEX0/1`, `LEDR`, `SW` |

| Offset (`0x1000_0000 +`) | Register | Access | Fields |
| :--- | :--- | :---: | :--- |
| `0x000` | `CTRL` | R/W | `[0]` `START`, `[1]` `BYPASS_RELU`, `[6:2]` `SHIFT_BITS` (`0..31`) |
| `0x004` | `STATUS` | RO | `[0]` `DONE`, `[1]` `BUSY`, `[2]` `ERROR` (`K=0` or `K>16`) |
| `0x008` | `K_DIM` | R/W | `[7:0]` Inner dimension `K` (`1..16`) |
| `0x00C` | `CYCLES` | RO | `[31:0]` Hardware cycle count (`start` → `done`) |
| `0x010` | `VERSION` | RO | `0x02080820` (Gen-2, 8×8, INT8, INT32) |

---

## Repository Structure

```text
├── RTL/                           # SystemVerilog/Verilog RTL (NPU + PicoRV32 SoC)
├── firmware/                      # Bare-metal RV32I C firmware, linker script, Makefile
├── verification/                  # ModelSim testbenches (.sv, .do, .bat) & UVM suite (uvm/)
├── software_ref/                  # Python golden models, MNIST training/inference, UART & HIL scripts
├── synthesis_soc_de10/            # Quartus Prime project & bitstream for DE10-Standard
└── synthesis_soc_de10_signaltap/  # SignalTap II project (gemm.stp) & instrumented bitstream
```

---

## Quickstart

### 1. RTL Simulation (ModelSim / Questa)
```powershell
.\run_unit_test.bat       # Tier 1: Unit tests (61/61 checks)
.\run_axi_test.bat        # Tier 2: AXI4-Lite backpressure & AW/W decoupling
.\open_wave_soc.bat       # Tier 3: Full-SoC co-simulation waveform
```
For UVM 1.1c:
```powershell
cd verification\uvm
.\run_uvm.bat gemm_directed_test
```

### 2. Build Firmware (Optional — prebuilt `firmware.hex` included)
Requires `riscv-none-elf-gcc` in `PATH`:
```powershell
cd firmware
.\compile_firmware.bat
```

### 3. Program & Run on Terasic DE10-Standard
DE10-Standard exposes two JTAG devices (`@1: SOCVHPS`, `@2: 5CSXFC6D6`). Always program the FPGA at **`@2`**:

```powershell
# Standard SoC bitstream
quartus_pgm -c "DE-SoC [USB-1]" -m JTAG -o "p;synthesis_soc_de10\soc_top_de10.sof@2"

# SignalTap II bitstream (for live waveform capture with gemm.stp)
quartus_pgm -c "DE-SoC [USB-1]" -m JTAG -o "p;synthesis_soc_de10_signaltap\output_files\soc_top_de10.sof@2"
```

- **Without UART**: Press `KEY[0]` (reset). Firmware runs the power-on self-test (8×8 GEMM CPU vs NPU). `HEX0 = 6` confirms 100% pass.
- **With SignalTap II**: Open `synthesis_soc_de10_signaltap/gemm.stp`, select device `@2`, click **Run Analysis (`F5`)**, then press `KEY[0]` on the board.
- **With UART (`115200 8-N-1`, `GPIO_0[0]` TX / `GPIO_0[1]` RX)**: Open PuTTY/TeraTerm for the interactive menu (`1` GEMM benchmark, `2` Conv1 `im2col`, `3` arithmetic tests, `4` MNIST inference, `5` SoC info), or run the host bridge:
  ```powershell
  python software_ref/uart_bridge.py --port COM4 --mode gui
  ```

---

## DE10-Standard Pinout Summary

| Signal | Pin | Function |
| :--- | :---: | :--- |
| `clk` | `PIN_AF14` | 50 MHz clock (`CLOCK_50`) |
| `rst_n` | `PIN_AJ4` | Active-low reset (`KEY[0]`) |
| `sw[0]` | `PIN_AB30` | Engine select (`0` = CPU, `1` = NPU) |
| `uart_tx` / `uart_rx` | `PIN_W15` / `PIN_AK2` | `GPIO_0[0]` / `GPIO_0[1]` (115200 8-N-1) |
| `hex0`, `hex1` | 7-Seg | POST code (`6` = ready) / predicted digit |
| `ledr[9:0]` | LEDs | `LEDR[0]` CPU trap, `LEDR[1]` NPU busy, `LEDR[9:2]` status |

---

## Author & License

- **Author:** Nguyen Hoang Sang ([hsang-nguyen](https://github.com/hsang-nguyen)) — Faculty of Electrical & Electronics Engineering, Ho Chi Minh City University of Technology (HCMUT – VNU-HCM).
- **License:** [MIT](LICENSE)
