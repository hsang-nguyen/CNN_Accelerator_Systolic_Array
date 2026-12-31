@echo off
cd /d "%~dp0"
echo [*] Compiling start.s...
riscv-none-elf-gcc -march=rv32i -mabi=ilp32 -Os -ffreestanding -nostdlib -Wall -Wextra -c start.s -o start.o
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo [*] Compiling main.c...
riscv-none-elf-gcc -march=rv32i -mabi=ilp32 -Os -ffreestanding -nostdlib -Wall -Wextra -c main.c -o main.o
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo [*] Linking firmware.elf...
riscv-none-elf-gcc -march=rv32i -mabi=ilp32 -Os -ffreestanding -nostdlib -T link.ld -Wl,--no-warn-rwx-segments start.o main.o -lgcc -o firmware.elf
if %ERRORLEVEL% neq 0 exit /b %ERRORLEVEL%

echo [*] Generating firmware.hex and firmware.dis...
riscv-none-elf-objcopy -O verilog --verilog-data-width=4 firmware.elf firmware.hex
riscv-none-elf-objdump -d firmware.elf > firmware.dis

echo [SUCCESS] Firmware compilation complete!
dir firmware.*
