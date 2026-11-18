param(
    [string]$OutLog  = 'C:\esp\xiaozhi-esp32\build_screen.log',
    [string]$ErrLog  = 'C:\esp\xiaozhi-esp32\build_screen_err.log'
)

$ErrorActionPreference = 'Continue'

# 官方 eim 激活脚本：设 IDF_PATH / IDF_PYTHON_ENV_PATH / 全套工具链 PATH
. 'C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1'

# MSYSTEM 存在时 idf.py 不进 main()，静默退出 0 —— 必须在起子进程前清掉
Remove-Item Env:MSYSTEM -Force -ErrorAction SilentlyContinue

Write-Output ("IDF_PATH=[" + $env:IDF_PATH + "]")
Write-Output ("MSYSTEM_AT_LAUNCH=[" + $env:MSYSTEM + "]")

Set-Location 'C:\esp\xiaozhi-esp32'

$py  = 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe'
$idf = 'C:\esp\v6.1\esp-idf\tools\idf.py'

# 子进程单独起，退出码以它为准（PowerShell 会把 python 的 stderr 当异常，别用它判断）
$p = Start-Process -FilePath $py -ArgumentList @($idf, 'build') `
        -NoNewWindow -Wait -PassThru `
        -RedirectStandardOutput $OutLog -RedirectStandardError $ErrLog

Write-Output "CHILD_EXIT_CODE=$($p.ExitCode)"
