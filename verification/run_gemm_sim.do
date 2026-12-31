# ModelSim Script: run_gemm_sim.do
# Compiles and executes SystemVerilog 8x8 Systolic Array GEMM verification (64 PEs).

# 1. Initialize work library
vlib work
vmap work work

# 2. Compile SystemVerilog RTL source files
vlog -sv -work work ../RTL/pe_gemm.sv
vlog -sv -work work ../RTL/systolic_skew_unit.sv
vlog -sv -work work ../RTL/systolic_array_core.sv
vlog -sv -work work ../RTL/systolic_array_gemm.sv
vlog -sv -work work ../RTL/matrix_buffer_a.sv
vlog -sv -work work ../RTL/matrix_buffer_b.sv
vlog -sv -work work ../RTL/matrix_buffer_c.sv
vlog -sv -work work ../RTL/quantize_relu_unit.sv
vlog -sv -work work ../RTL/gemm_controller.sv
vlog -sv -work work ../RTL/systolic_accelerator_top.sv

# 3. Compile automated Scoreboard testbench (8x8, 64 PEs)
vlog -sv -work work tb_systolic_gemm.sv
vlog -sv -work work tb_systolic_stress_test.sv

# 4. Launch simulation
vsim -voptargs=+acc work.tb_systolic_gemm

# 5. Configure Waveform window
view wave
delete wave *

# Global Control & Clock
add wave -divider "Control & Clock"
add wave -color "Yellow" /tb_systolic_gemm/clk
add wave -color "Red"    /tb_systolic_gemm/rst_n
add wave                 /tb_systolic_gemm/start
add wave                 /tb_systolic_gemm/busy
add wave -color "Green"  /tb_systolic_gemm/done

# Wavefront Skew feeder (8x8)
add wave -divider "Systolic Array Feeder (8 Rows & 8 Cols)"
add wave -radix decimal  /tb_systolic_gemm/dut/u_skew_unit/a_row_skew
add wave -radix decimal  /tb_systolic_gemm/dut/u_skew_unit/b_col_skew

# Internal 2D Accumulators (8x8 = 64 PEs)
add wave -divider "Internal 2D Accumulators (8x8 = 64 PEs)"
add wave -radix decimal  /tb_systolic_gemm/dut/c_matrix_core

# Gen-2 Parallel Row Readout (8 parallel quantizers)
add wave -divider "Gen-2 Parallel Row Readout (8 Quantizers)"
add wave -color "Cyan"                 /tb_systolic_gemm/dut/u_controller/wr_row_en
add wave -color "Magenta" -radix dec   /tb_systolic_gemm/dut/u_controller/wr_row_idx
add wave -color "Green"   -radix dec   /tb_systolic_gemm/dut/u_buffer_c/wr_row_data_int8

# Quantization & Output Readout
add wave -divider "Host Output Buffer C Readout"
add wave -color "White"   -radix dec   /tb_systolic_gemm/rd_c_addr
add wave -color "Yellow"  -radix dec   /tb_systolic_gemm/rd_c_acc_data
add wave -color "Green"   -radix dec   /tb_systolic_gemm/rd_c_data

# 6. Execute full simulation
run -all
wave zoomfull
