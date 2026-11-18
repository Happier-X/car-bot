$env:IDF_TOOLS_PATH = 'C:\Espressif\tools'
$env:IDF_PATH = 'C:\esp\v6.1\esp-idf'
Remove-Item Env:MSYSTEM -Force -ErrorAction SilentlyContinue
& 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe' 'C:\esp\v6.1\esp-idf\tools\idf_tools.py' export --format key-value 2>&1 | Select-Object -First 25
Write-Output ("EXIT=" + $LASTEXITCODE)
