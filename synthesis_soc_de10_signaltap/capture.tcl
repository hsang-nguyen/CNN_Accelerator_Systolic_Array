open_session -name gemm.stp
run -hardware_name "DE-SoC \[USB-1\]" -device_name "@2: 5CSEBA6(.|ES)/5CSEMA6/.. (0x02D020DD)" -instance signaltap_megafunction_0 -signal_set signal_set_1 -trigger trigger_1 -data_log log_1 -timeout 40
export_data_log -instance signaltap_megafunction_0 -signal_set signal_set_1 -trigger trigger_1 -data_log log_1 -filename gemm_capture.csv -format csv
close_session
