$ErrorActionPreference = 'Stop'
$shell = New-Object -ComObject WScript.Shell
$shortcut = Join-Path ([Environment]::GetFolderPath('Programs')) 'Luma Monitor.lnk'
if (Test-Path -LiteralPath $shortcut) { Remove-Item -LiteralPath $shortcut -Force }
Remove-ItemProperty -Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run' -Name LumaMonitor -ErrorAction SilentlyContinue
Remove-Item -Path 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\LumaMonitor' -Recurse -Force -ErrorAction SilentlyContinue
Write-Host 'Luma Monitor shortcut and registration removed. Project files were kept.'
