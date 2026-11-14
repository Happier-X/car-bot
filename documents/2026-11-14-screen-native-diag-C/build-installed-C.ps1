$ErrorActionPreference = 'Stop'
. 'C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1' | Out-Null
Remove-Item Env:\MSYSTEM -ErrorAction SilentlyContinue
Set-Location 'C:\esp\screen-test-native-diag-C'
if (-not (Select-String -Path sdkconfig -Pattern '^CONFIG_IDF_TARGET="esp32s3"$' -Quiet)) {
    throw 'Expected esp32s3 configuration; refusing target reset.'
}
$idfPy = Join-Path $env:IDF_PATH 'tools\idf.py'
Write-Output "IDF_PATH=$env:IDF_PATH"
$python = (Get-Command python).Source
$process = Start-Process -FilePath $python -ArgumentList @($idfPy, 'build') -WorkingDirectory (Get-Location).Path -NoNewWindow -Wait -PassThru -RedirectStandardOutput 'diag-C-build.log' -RedirectStandardError 'diag-C-build.stderr.log'
$buildRc = $process.ExitCode
Get-Content 'diag-C-build.log' -Tail 45
Get-Content 'diag-C-build.stderr.log' -Tail 15
Write-Output "BUILD_RC=$buildRc"
exit $buildRc
