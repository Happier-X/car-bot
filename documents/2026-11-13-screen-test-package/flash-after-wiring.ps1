param(
    [string]$Port = 'COM6',
    [switch]$WiringChecked,
    [switch]$DryRun
)
$ErrorActionPreference = 'Stop'
$fw = Join-Path $PSScriptRoot 'firmware'
$m = Get-Content (Join-Path $fw 'manifest.json') -Raw | ConvertFrom-Json
foreach ($item in $m.files) {
    $file = Join-Path $fw $item.file
    if ((Get-Item $file).Length -ne $item.bytes) { throw "Size mismatch: $file" }
    if ((Get-FileHash $file -Algorithm SHA256).Hash.ToLower() -ne $item.sha256) { throw "SHA256 mismatch: $file" }
}
if ($DryRun) { Write-Output 'DRY_RUN_OK: file hashes and sizes checked; no serial port opened.'; exit 0 }
if (-not $WiringChecked) { throw 'Stop: verify wiring/photo first, then rerun with -WiringChecked. No port opened.' }
. 'C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1' | Out-Null
Remove-Item Env:\MSYSTEM -ErrorAction SilentlyContinue
$cfg = Get-Content (Join-Path $fw 'flasher_args.json') -Raw | ConvertFrom-Json
$flashArgs = @('-m','esptool','--chip','esp32s3','--port',$Port,'--baud','115200',
    '--before','default-reset','--after','hard-reset','write-flash')
$flashArgs += @($cfg.write_flash_args)
foreach ($item in $m.files) { $flashArgs += @($item.offset, (Join-Path $fw $item.file)) }
Write-Output "Flashing $Port. This replaces the existing application and resets the board."
& python @flashArgs
$rc=$LASTEXITCODE
Write-Output "FLASH_RC=$rc"
exit $rc
