open_session -name gemm.stp
export_data_log -instance signaltap_megafunction_0 -signal_set signal_set_1 -trigger trigger_1 -data_log log_1 -filename gemm_capture.vcd -format vcd
close_session
