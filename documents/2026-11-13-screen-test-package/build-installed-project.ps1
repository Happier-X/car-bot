$ErrorActionPreference = 'Stop'
. 'C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1' | Out-Null
Remove-Item Env:\MSYSTEM -ErrorAction SilentlyContinue
Set-Location 'C:\esp\screen-test'
if (-not (Select-String -Path sdkconfig -Pattern '^CONFIG_IDF_TARGET="esp32s3"$' -Quiet)) {
    throw 'Existing target must be esp32s3. Refusing automatic set-target/config reset.'
}
$idfPy = Join-Path $env:IDF_PATH 'tools\idf.py'
Write-Output "IDF_PATH=$env:IDF_PATH"
& python $idfPy build *> 'st_build.out.log'
$buildRc = $LASTEXITCODE
Get-Content 'st_build.out.log' -Tail 45
Write-Output "BUILD_RC=$buildRc"
exit $buildRc
