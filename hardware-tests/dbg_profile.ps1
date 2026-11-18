. 'C:\Espressif\tools\Microsoft.v6.1.PowerShell_profile.ps1'
Write-Output ("IDF_PATH=[" + $env:IDF_PATH + "]")
Write-Output ("MSYSTEM=" + $env:MSYSTEM)
Remove-Item Env:MSYSTEM -Force -ErrorAction SilentlyContinue
& 'C:\Espressif\tools\python\v6.1\venv\Scripts\python.exe' -c "import os; print('child_msystem=', os.environ.get('MSYSTEM')); print('child_idf_path=', os.environ.get('IDF_PATH'))"
