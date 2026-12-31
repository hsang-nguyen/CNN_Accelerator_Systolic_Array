# ModelSim Waveform Script: wave_axi_backpressure.do
# Compiles RTL & launches GUI simulation to visualize AXI4-Lite Backpressure & Decoupled Handshakes.

vlib work
vmap work work

# 1. Compile RTL Design Files
vlog -sv -work work ../RTL/pe_gemm.sv
vlog -sv -work work ../RTL/systolic_skew_unit.sv
vlog -sv -work work ../RTL/systolic_array_core.sv
vlog -sv -work work ../RTL/quantize_relu_unit.sv
vlog -sv -work work ../RTL/matrix_buffer_a.sv
vlog -sv -work work ../RTL/matrix_buffer_b.sv
vlog -sv -work work ../RTL/matrix_buffer_c.sv
vlog -sv -work work ../RTL/gemm_controller.sv
vlog -sv -work work ../RTL/systolic_accelerator_top.sv
vlog -sv -work work ../RTL/systolic_gemm_axi_lite.sv
vlog -sv -work work ../RTL/axi_ram.sv
vlog -sv -work work ../RTL/axi_uart.sv
vlog -sv -work work ../RTL/axi_interconnect.sv

# 2. Compile Testbench
vlog -sv -work work tb_axi_backpressure.sv

# 3. Launch Simulation with full accessibility
vsim -voptargs="+acc" work.tb_axi_backpressure

# 4. Configure Waveform Window
view wave
delete wave *

# Divider 1: Clock & Reset
add wave -divider "System Clock & Reset"
add wave -color "Yellow" /tb_axi_backpressure/clk
add wave -color "Red"    /tb_axi_backpressure/rst_n

# Divider 2: Master AXI Write Channel (AW & W & B)
add wave -divider "Master AXI Write Channel (Decoupled & Backpressure)"
add wave -color "Orange"  -radix hex     /tb_axi_backpressure/s_axi_awaddr
add wave -color "Cyan"                   /tb_axi_backpressure/s_axi_awvalid
add wave -color "Green"                  /tb_axi_backpressure/s_axi_awready
add wave -color "Magenta" -radix hex     /tb_axi_backpressure/s_axi_wdata
add wave -color "White"   -radix bin     /tb_axi_backpressure/s_axi_wstrb
add wave -color "Cyan"                   /tb_axi_backpressure/s_axi_wvalid
add wave -color "Green"                  /tb_axi_backpressure/s_axi_wready
add wave -color "Yellow"                 /tb_axi_backpressure/s_axi_bvalid
add wave -color "Red"                    /tb_axi_backpressure/s_axi_bready
add wave -color "White"   -radix hex     /tb_axi_backpressure/s_axi_bresp

# Divider 3: Master AXI Read Channel (AR & R)
add wave -divider "Master AXI Read Channel (Backpressure & Stable RDATA)"
add wave -color "Orange"  -radix hex     /tb_axi_backpressure/s_axi_araddr
add wave -color "Cyan"                   /tb_axi_backpressure/s_axi_arvalid
add wave -color "Green"                  /tb_axi_backpressure/s_axi_arready
add wave -color "Yellow"                 /tb_axi_backpressure/s_axi_rvalid
add wave -color "Red"                    /tb_axi_backpressure/s_axi_rready
add wave -color "Magenta" -radix hex     /tb_axi_backpressure/s_axi_rdata
add wave -color "White"   -radix hex     /tb_axi_backpressure/s_axi_rresp

# Divider 4: Accelerator Wrapper AXI Slave State & Controls
add wave -divider "Accelerator AXI Slave FSM & Registers"
add wave -color "Cyan"                   /tb_axi_backpressure/u_accel/wr_state
add wave -color "Orange"  -radix hex     /tb_axi_backpressure/u_accel/latched_awaddr
add wave -color "Magenta" -radix hex     /tb_axi_backpressure/u_accel/latched_wdata
add wave -color "White"   -radix hex     /tb_axi_backpressure/u_accel/control_reg
add wave -color "Green"   -radix hex     /tb_axi_backpressure/u_accel/status_reg
add wave -color "Yellow"  -radix dec     /tb_axi_backpressure/u_accel/k_dim_reg
add wave -color "Green"                  /tb_axi_backpressure/u_accel/core_start
add wave -color "Orange"                 /tb_axi_backpressure/u_accel/core_busy
add wave -color "Cyan"                   /tb_axi_backpressure/u_accel/core_done

# Divider 5: Gen-2 Packed 4-INT8 Transfers
add wave -divider "Accelerator Gen-2 Packed MMIO (4x INT8 / Word)"
add wave -color "White"                  /tb_axi_backpressure/u_accel/core_wr_packed_a_en
add wave -color "Orange"  -radix dec     /tb_axi_backpressure/u_accel/core_wr_packed_a_addr
add wave -color "Green"   -radix hex     /tb_axi_backpressure/u_accel/core_wr_packed_a_data
add wave -color "White"                  /tb_axi_backpressure/u_accel/core_wr_packed_b_en
add wave -color "Orange"  -radix dec     /tb_axi_backpressure/u_accel/core_wr_packed_b_addr
add wave -color "Green"   -radix hex     /tb_axi_backpressure/u_accel/core_wr_packed_b_data
add wave -color "White"   -radix dec     /tb_axi_backpressure/u_accel/core_rd_c_packed_addr
add wave -color "Cyan"    -radix hex     /tb_axi_backpressure/u_accel/core_rd_c_packed_int8

# 5. Run simulation and zoom full
run -all
wave zoomfull
