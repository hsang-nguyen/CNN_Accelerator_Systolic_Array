@echo off
cd /d "%~dp0"
echo ========================================================
echo   OPENING MODELSIM GUI: AXI4-LITE BACKPRESSURE WAVEFORM
echo ========================================================
C:\13.0sp1\modelsim_ase\win32aloem\vsim.exe -do wave_axi_backpressure.do
