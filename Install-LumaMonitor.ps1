param([switch]$DisableStartup)

$ErrorActionPreference = 'Stop'
$app = Join-Path $PSScriptRoot 'build-qt\LumaMonitor.exe'
if (-not (Test-Path -LiteralPath $app)) {
    throw "LumaMonitor.exe not found at $app. Build the app first."
}

$shell = New-Object -ComObject WScript.Shell
$programs = [Environment]::GetFolderPath('Programs')
$link = $shell.CreateShortcut((Join-Path $programs 'Luma Monitor.lnk'))
$link.TargetPath = $app
$link.WorkingDirectory = Split-Path -Parent $app
$link.Description = 'Luma Monitor system widget'
$link.Save()

$runKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Run'
if (-not (Test-Path $runKey)) { New-Item -Path $runKey -Force | Out-Null }
if ($DisableStartup) {
    Remove-ItemProperty -Path $runKey -Name LumaMonitor -ErrorAction SilentlyContinue
} else {
    Set-ItemProperty -Path $runKey -Name LumaMonitor -Value ('"' + $app + '"')
}

$uninstallKey = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Uninstall\LumaMonitor'
if (-not (Test-Path $uninstallKey)) { New-Item -Path $uninstallKey -Force | Out-Null }
$uninstaller = Join-Path $PSScriptRoot 'Uninstall-LumaMonitor.ps1'
$powershell = Join-Path $PSHOME 'powershell.exe'
Set-ItemProperty -Path $uninstallKey -Name DisplayName -Value 'Luma Monitor'
Set-ItemProperty -Path $uninstallKey -Name DisplayVersion -Value '0.1.0'
Set-ItemProperty -Path $uninstallKey -Name Publisher -Value 'Luma Monitor'
Set-ItemProperty -Path $uninstallKey -Name InstallLocation -Value (Split-Path -Parent $app)
Set-ItemProperty -Path $uninstallKey -Name DisplayIcon -Value $app
Set-ItemProperty -Path $uninstallKey -Name UninstallString -Value ('"' + $powershell + '" -NoProfile -ExecutionPolicy Bypass -File "' + $uninstaller + '"')
Set-ItemProperty -Path $uninstallKey -Name NoModify -Value 1 -Type DWord
Set-ItemProperty -Path $uninstallKey -Name NoRepair -Value 1 -Type DWord

Write-Host 'Start menu shortcut installed.'
if ($DisableStartup) { Write-Host 'Automatic startup disabled.' }
else { Write-Host 'Automatic startup enabled for this Windows user.' }
