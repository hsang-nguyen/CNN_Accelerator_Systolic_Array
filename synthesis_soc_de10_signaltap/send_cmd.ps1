# Send one command character to the board over UART after a delay, and save what the board prints.
param([string]$Cmd = '1', [int]$DelayMs = 4000, [string]$Port = 'COM4', [string]$Out = 'uart_during_capture.txt')
Start-Sleep -Milliseconds $DelayMs
$p = New-Object System.IO.Ports.SerialPort $Port, 115200, 'None', 8, 'One'
$p.Open()
$null = $p.ReadExisting()
$p.Write($Cmd)
$txt = ''
$t = [DateTime]::Now
while (([DateTime]::Now - $t).TotalSeconds -lt 6) { Start-Sleep -Milliseconds 200; $txt += $p.ReadExisting(); if ($txt -match 'cmd> $') { break } }
$p.Close()
$txt | Out-File -Encoding utf8 $Out
