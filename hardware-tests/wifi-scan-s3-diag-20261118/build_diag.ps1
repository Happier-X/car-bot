$ErrorActionPreference = 'Stop'
. 'C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1' | Out-Null
Remove-Item Env:\MSYSTEM -Force -ErrorAction SilentlyContinue
Set-Location -LiteralPath $PSScriptRoot

$python = 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe'
$idf = 'C:\esp\v6.1\esp-idf\tools\idf.py'
$process = Start-Process -FilePath $python -ArgumentList @($idf, '-DIDF_TARGET=esp32s3', 'build') `
    -WorkingDirectory $PSScriptRoot -NoNewWindow -Wait -PassThru `
    -RedirectStandardOutput (Join-Path $PSScriptRoot 'build-stdout.log') `
    -RedirectStandardError (Join-Path $PSScriptRoot 'build-stderr.log')
Write-Output "CHILD_EXIT_CODE=$($process.ExitCode)"
exit $process.ExitCode
