Write-Output ("before=[" + $env:MSYSTEM + "]")
Remove-Item Env:MSYSTEM -Force -ErrorAction SilentlyContinue
Write-Output ("after=[" + $env:MSYSTEM + "]")
& 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe' -c "import os; print('child_has_MSYSTEM=', 'MSYSTEM' in os.environ)"
Write-Output ("py_exit=" + $LASTEXITCODE)
