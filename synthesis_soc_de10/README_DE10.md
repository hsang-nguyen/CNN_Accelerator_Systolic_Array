# DE10-Standard Synthesis Project — 8×8 Systolic Array SoC

## Mục Đích
Project này hiện thực kiến trúc **$8 \times 8$ Systolic Array (64 PEs, 64 DSP Blocks)** trên bo mạch **Terasic DE10-Standard** (Intel Cyclone V `5CSXFC6D6F31C6N`).

---

## Thông Tin Chip Mục Tiêu (DE10-Standard — Cyclone V)

| Thông Số | Giá Trị |
|---|---|
| **Device** | `5CSXFC6D6F31C6N` |
| **Logic Elements** | 85,000 LEs (41,910 ALMs) |
| **DSP Blocks** | 112 (18-bit) |
| **Block RAM** | 5,662 Kbits |
| **PLLs** | 6 |

## Cấu Hình SoC (soc_top_de10.sv)

| Tham Số | Giá Trị | Ghi Chú |
|---|---|---|
| `ARRAY_SIZE` | **8** | 8×8 = 64 PEs |
| `MEM_WORDS` | 8192 | 32 KB BRAM firmware |
| `UART_CLKS_PER_BIT` | 434 | 50 MHz / 115200 baud |
| Clock | 50 MHz | CLOCK_50[0] — Pin AF14 |
| Reset | KEY[0] | Active-low — Pin AJ4 |

## Sơ Đồ Kết Nối UART (GPIO_0 Header J1 — Khớp với soc_top_de10.qsf)

```
Host PC (USB-to-UART Adapter)         DE10-Standard GPIO_0 (Header J1)
┌─────────────────────┐               ┌───────────────────────────────┐
│  CP2102 / CH340G    │               │   J1 Header (40-pin)          │
│                     │               │                               │
│  TXD ──────────────────────────────► GPIO_0[1] = Pin AK2 (Header P2)│  uart_rx
│  RXD ◄──────────────────────────────  GPIO_0[0] = Pin W15 (Header P1)│  uart_tx
│  GND ──────────────────────────────── GND         (Header P12/P30)  │
└─────────────────────┘               └───────────────────────────────┘
```

## Mapping LED (DE10 chỉ có LEDR, không có LEDG)

| LEDR | Nguồn | Ý Nghĩa |
|---|---|---|
| `LEDR[0]` | `ledr[0]` | CPU Trap error |
| `LEDR[1]` | `ledr[1]` | Systolic Array busy |
| `LEDR[9:2]` | Thanh ghi LED `0x2000_000C` | Do firmware ghi: POST 01 = `LEDR[2]`, POST 06 = `LEDR[3:2]`, lỗi E5 = toàn bộ, Demo 4 = `LEDR[2+chữ số]` |

## Yêu Cầu Quartus Version

> ⚠️ **Quartus II 13.0 SP1 KHÔNG hỗ trợ dòng chip Cyclone V 5CSXFC6D6F31C6N.**
> Cần sử dụng **Quartus Prime Lite 20.1.1** (hoặc tối thiểu Quartus Prime 17.1 trở lên).
> Repo và script build hiện tại được chuẩn hóa và tổng hợp bằng **Quartus Prime Lite 20.1.1 Build 720**.
>
> **Quartus Prime Lite** — Miễn phí, tải tại:
> https://www.intel.com/content/www/us/en/collections/products/fpga/software/downloads.html

## Cách Chạy

```bat
rem 1. Kiểm tra / chỉnh đường dẫn Quartus trong compile_soc_de10.bat
rem    SET QUARTUS_BIN=C:\intelFPGA_lite\20.1\quartus\bin64

rem 2. Chạy compilation
cd synthesis_soc_de10
.\compile_soc_de10.bat
rem 3. Kết quả: soc_top_de10.sof (bitstream nạp vào DE10-Standard)
```

## Kết Quả Đo Đạc Thực Tế Trên Quartus Prime (Cấu hình 8×8)

| Tài Nguyên Phần Cứng | Số Lượng Sử Dụng | Giới Hạn Cyclone V | Tỉ Lệ Chiếm Dụng |
|---|:---:|:---:|:---:|
| **Logic ALMs** | **8,303** | 41,910 | **19.8%** |
| **Dedicated Logic Registers** | **9,991** | -- | **23.8%** |
| **DSP Blocks** | **64** | 112 | **57.1%** |
| **Block RAM (M10K)** | **264,192 bits** (32 KB BRAM) | 5,662,720 bits | **4.7%** |
| **Clock Danh Định** | **50.00 MHz** (20.0 ns) | -- | CLOCK_50[0] |
| **Worst-Case Setup Slack** | **+4.912 ns** | -- | Timing Closure Met (Slack dương an toàn) |
| **Worst-Case Hold Slack** | **+0.161 ns** | -- | TNS = 0.000 ns, THNS = 0.000 ns |
| **Tần Số Cực Đại ($F_{max}$)**| **66.28 MHz** | -- | Vượt trần 50 MHz danh định |
| **Peak Throughput** | **6.40 GOPS** (3.20 GMAC/s) | -- | 64 PEs @ 50 MHz |

### Báo Cáo Đo Đạc Tái Lập (Reproducible Report Artifacts)
Toàn bộ các báo cáo tổng hợp và phân tích thời gian tĩnh chi tiết được lưu trữ trực tiếp trong thư mục này để phục vụ kiểm toán và đối soát độc lập:
- [soc_top_de10.sta.summary](soc_top_de10.sta.summary): Báo cáo tóm tắt Setup/Hold Slack trên tất cả các mô hình nhiệt độ (Slow 85C, Slow 0C, Fast 85C).
- [soc_top_de10.sta.rpt](soc_top_de10.sta.rpt): Báo cáo chi tiết TimeQuest STA (đường trễ critical path, clock transfers, TNS = 0.000 ns).
- [soc_top_de10.fit.summary](soc_top_de10.fit.summary): Báo cáo Fitter phân bổ tài nguyên ALM, DSP, M10K và chân I/O.
- [soc_top_de10.flow.rpt](soc_top_de10.flow.rpt): Báo cáo tiến trình biên dịch dòng lệnh qua Quartus Prime.

## Quy Trình Chẩn Đoán & Khám Bệnh Trên Bo Mạch DE10-Standard

Khi nạp file `soc_top_de10.sof` qua Quartus Programmer, quan sát ngay các chỉ thị viễn trắc phần cứng:

1. **LED `LEDR[3:2]`**: Phải sáng sau khi boot xong (POST 06). Nếu tất cả tối: kiểm tra nguồn, xung nhịp hoặc nút `KEY[0]` bị giữ.
2. **LED `LEDR[0]` (CPU Trap)**: Phải TẮT. Nếu sáng đỏ: CPU PicoRV32 bị crash do file `firmware.hex` chưa đồng bộ.
3. **LED 7-Đoạn `HEX1..HEX0` (Mã POST)**:
   - Khi boot: nhảy tuần tự `01` -> `02` -> `03` -> `04` -> `05` -> `06`.
   - Khi hiện **`06`**: Hệ thống đã sẵn sàng 100%! Nếu màn hình PC không hiện menu, chỉ cần kiểm tra cáp UART (chân AK2/W15) hoặc cổng COM.
   - Nếu hiện **`EE`**: Lỗi timeout phần cứng (CPU tự động chuyển về chế độ Pure Software).
4. **Công Tắc Gạt `SW[0]`**:
   - Gạt `SW[0] = 0`: Ép hệ thống chạy Pure Software trên CPU PicoRV32 (dùng để cô lập lỗi NPU).
   - Gạt `SW[0] = 1`: Chạy bộ tăng tốc phần cứng Systolic NPU 64 PE.
