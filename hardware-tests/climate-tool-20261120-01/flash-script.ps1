#Requires -Version 5.1
$ErrorActionPreference = 'Stop'

$dir = 'C:\code\car-bot\hardware-tests\climate-tool-20261120-01'
$py  = 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe'
$out = 'C:\code\car-bot\tmp\climate-tool-flash-20261120-stdout.log'
$err = 'C:\code\car-bot\tmp\climate-tool-flash-20261120-stderr.log'

$ports = [System.IO.Ports.SerialPort]::GetPortNames()
if ($ports -notcontains 'COM6') { throw "COM6 not present; ports=$($ports -join ',')" }
Write-Output "PORT=COM6"

$args = @(
    '-m','esptool','--chip','esp32s3','-p','COM6','-b','460800',
    '--before','default-reset','--after','hard-reset',
    'write-flash','--flash-mode','dio','--flash-size','16MB','--flash-freq','80m',
    '0x0', "$dir\bootloader.bin",
    '0x8000', "$dir\partition-table.bin",
    '0xd000', "$dir\ota_data_initial.bin",
    '0x20000', "$dir\xiaozhi.bin",
    '0x800000', "$dir\generated_assets.bin"
)
$p = Start-Process -FilePath $py -ArgumentList $args `
        -NoNewWindow -Wait -PassThru `
        -RedirectStandardOutput $out `
        -RedirectStandardError $err

Write-Output "CHILD_EXIT_CODE=$($p.ExitCode)"
Write-Output "STDERR_BYTES=$((Get-Item $err).Length)"
Write-Output "STDOUT=$out"
Write-Output "STDERR=$err"
Get-Content $out -Tail 12
if ($p.ExitCode -ne 0) { throw "Flash failed: exit=$($p.ExitCode)" }
