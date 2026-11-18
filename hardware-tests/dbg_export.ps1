$env:PATH = 'C:\Espressif\tools\python\v6.1\venv\Scripts;' + $env:PATH
$env:IDF_TOOLS_PATH = 'C:\Espressif\tools'
$env:IDF_PYTHON_ENV_PATH = 'C:\Espressif\tools\python\v6.1\venv'
$env:IDF_PATH = 'C:\esp\v6.1\esp-idf'
Remove-Item Env:MSYSTEM -Force -ErrorAction SilentlyContinue
$out = & 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe' 'C:\esp\v6.1\esp-idf\tools\activate.py' --export 2>&1
Write-Output ("EXIT=" + $LASTEXITCODE)
Write-Output ("LINES=" + ($out | Measure-Object).Count)
$out | Select-Object -First 12
