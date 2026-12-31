`timescale 1ns / 1ps

// Module: soc_top_de10.sv
// DE10-Standard Board Wrapper for RISC-V SoC CNN Accelerator.
// Target: Terasic DE10-Standard (Intel Cyclone V 5CSXFC6D6F31C6)
//
// Features:
// - Standardized 8x8 Systolic Array (64 PEs, 64 DSP blocks) matching unified 8x8 firmware.
// - Scaled for Cyclone V SoC (112 DSP blocks available, 64 used = 57.1%).
// - No LEDG on DE10-Standard: LEDR[1:0] = trap/busy, LEDR[9:2] = firmware LED register.
// - UART: mapped to GPIO_0 header (GPIO_0[0]=TX Pin W15, GPIO_0[1]=RX Pin AK2).
// - Clock: 50 MHz CLOCK_50 (Pin AF14).
// - Reset: KEY[0] active-low push-button (Pin AJ4).

module soc_top_de10 #(
    parameter ARRAY_SIZE        = 8,         // Standardized 8x8: 64 PEs, matches 8x8 firmware suite
    parameter DATA_WIDTH        = 8,
    parameter ACC_WIDTH         = 32,
    parameter MEM_WORDS         = 8192,
    parameter UART_CLKS_PER_BIT = 434
)(
    // Clock & Reset & Switches
    input  logic       clk,        // CLOCK_50[0] — 50 MHz crystal oscillator
    input  logic       rst_n,      // KEY[0] — active-low push-button reset
    input  logic [9:0] sw,         // SW[9:0] slide switches (SW[0]: 0=Pure SW, 1=HW Accel)

    // UART (mapped to GPIO_0 header)
    input  logic       uart_rx,    // GPIO_0[1] — Receive from Host PC
    output logic       uart_tx,    // GPIO_0[0] — Transmit to Host PC

    // 7-Segment Displays (Active-Low, same polarity as DE1)
    output logic [6:0] hex0,       // HEX0 — Units digit of AI prediction
    output logic [6:0] hex1,       // HEX1 — Tens digit of AI prediction
    output logic [6:0] hex2,       // HEX2 — Tied OFF (1111111) — reserved
    output logic [6:0] hex3,       // HEX3 — Tied OFF — reserved
    output logic [6:0] hex4,       // HEX4 — Tied OFF — reserved
    output logic [6:0] hex5,       // HEX5 — Tied OFF — reserved

    // Red LEDs (DE10-Standard has only LEDR, 10 total)
    //   LEDR[0]   = CPU trap            (must stay OFF)
    //   LEDR[1]   = accelerator busy
    //   LEDR[9:2] = firmware LED register (0x2000_000C bits [7:0])
    output logic [9:0] ledr
);

    // soc_top already drives ledr[0]=trap, ledr[1]=busy, ledr[9:2]=LED register.
    // Pass it straight through so every firmware LED pattern is visible on the board.
    logic [7:0] soc_ledg;   // done / UART RX flags: no spare LEDs left on DE10-Standard

    // Unused HEX displays: blank (Active-Low: 7'b1111111 = all segments OFF)
    assign hex2 = 7'b111_1111;
    assign hex3 = 7'b111_1111;
    assign hex4 = 7'b111_1111;
    assign hex5 = 7'b111_1111;

    // SoC Core Instantiation
    soc_top #(
        .ARRAY_SIZE         (ARRAY_SIZE),
        .DATA_WIDTH         (DATA_WIDTH),
        .ACC_WIDTH          (ACC_WIDTH),
        .MEM_WORDS          (MEM_WORDS),
        .MEM_INIT_FILE      ("firmware.hex"),
        .UART_CLKS_PER_BIT  (UART_CLKS_PER_BIT)
    ) u_soc (
        .clk        (clk),
        .rst_n      (rst_n),
        .sw         (sw),
        .uart_rx    (uart_rx),
        .uart_tx    (uart_tx),
        .hex0       (hex0),
        .hex1       (hex1),
        .ledr       (ledr),
        .ledg       (soc_ledg)
    );     

endmodule
