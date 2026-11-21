#Requires -Version 5.1
$ErrorActionPreference = 'Stop'

$repo = 'C:\code\car-bot\firmware\xiaozhi-esp32'
$py   = 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe'
$idf  = 'C:\code\car-bot\hardware-tests\v6.1\esp-idf\tools\idf.py'
$out  = 'C:\code\car-bot\tmp\climate-tool-build-20261120-stdout.log'
$err  = 'C:\code\car-bot\tmp\climate-tool-build-20261120-stderr.log'

$env:IDF_TOOLS_PATH = 'C:\Espressif\tools'
$env:IDF_PATH = 'C:\code\car-bot\hardware-tests\v6.1\esp-idf'
$env:IDF_PYTHON_ENV_PATH = 'C:\Espressif\tools\python\v6.1\venv'
$env:ESP_IDF_VERSION = '6.1.0'
$env:IDF_VERSION = '6.1.0'
$env:PYTHONUTF8 = '1'
$env:ESP_ROM_ELF_DIR = 'C:\Espressif\tools\esp-rom-elfs\20241011/'
$env:OPENOCD_SCRIPTS = 'C:\Espressif\tools\openocd-esp32\v0.12.0-esp32-20260703\openocd-esp32\share\openocd\scripts'
$env:ESP_CLANG_LIBS_PATH = 'C:\Espressif\tools\esp-clang-libs\esp-21.1.3_20260408\esp-clang\lib'
$env:PATH = 'C:\Espressif\tools\ccache\4.12.1\ccache-4.12.1-windows-x86_64;C:\Espressif\tools\cmake\4.0.3\bin;C:\Espressif\tools\dfu-util\0.11\dfu-util-0.11-win64;C:\Espressif\tools\esp-clang\esp-21.1.3_20260408\esp-clang\bin;C:\Espressif\tools\esp-clangd\esp-21.1.3_20260408\esp-clangd\bin;C:\Espressif\tools\esp-rom-elfs\20241011\;C:\Espressif\tools\esp32ulp-elf\2.38_20240113\esp32ulp-elf\bin;C:\Espressif\tools\idf-exe\1.0.3\;C:\Espressif\tools\ninja\1.12.1\;C:\Espressif\tools\openocd-esp32\v0.12.0-esp32-20260703\openocd-esp32\bin;C:\Espressif\tools\riscv32-esp-elf\esp-15.2.0_20251204\riscv32-esp-elf\bin;C:\Espressif\tools\xtensa-esp-elf\esp-15.2.0_20251204\xtensa-esp-elf\bin;C:\Espressif\tools\python\v6.1\venv\Scripts;' + $env:PATH
Remove-Item Env:\MSYSTEM -Force -ErrorAction SilentlyContinue
Set-Location $repo

foreach ($p in @($py, $idf)) {
    if (-not (Test-Path $p)) { throw "Missing tool: $p" }
}

$p = Start-Process -FilePath $py -ArgumentList @($idf, 'build') `
        -NoNewWindow -Wait -PassThru `
        -RedirectStandardOutput $out `
        -RedirectStandardError $err

$text = Get-Content $out -Raw
$stderrBytes = (Get-Item $err).Length
$stderrLines = (Get-Content $err | Measure-Object -Line).Lines
Write-Output "CHILD_EXIT_CODE=$($p.ExitCode)"
Write-Output "BUILD_COMPLETE=$($text -match 'Project build complete')"
Write-Output "STDERR_BYTES=$stderrBytes"
Write-Output "STDERR_LINES=$stderrLines"
Write-Output "STDOUT=$out"
Write-Output "STDERR=$err"
if ($p.ExitCode -ne 0 -or -not ($text -match 'Project build complete')) {
    throw "Build failed: exit=$($p.ExitCode)"
}
