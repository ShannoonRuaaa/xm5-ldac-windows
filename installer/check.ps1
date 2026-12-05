# Read-only compatibility report. Does not change device, trust or boot settings.
$ErrorActionPreference = 'Stop'
& "$PSScriptRoot\verify-package.ps1"
. "$PSScriptRoot\profile.ps1"
$architecture = [Environment]::GetEnvironmentVariable('PROCESSOR_ARCHITECTURE', 'Machine')
Write-Host "Windows build: $([Environment]::OSVersion.Version.Build); architecture: $architecture"
if ($architecture -ne 'AMD64' -or [Environment]::OSVersion.Version.Build -lt 22621) {
    throw 'Requires x64 Windows 11 22H2+; this PC is not supported.'
}
try { Write-Host "Secure Boot enabled: $(Confirm-SecureBootUEFI)" }
catch { Write-Host 'Secure Boot status unavailable (run this report as administrator, or check UEFI).' }
Write-Host 'Current boot configuration (testsigning must be enabled and active after reboot):'
& bcdedit.exe /enum
if ($LASTEXITCODE -ne 0) { Write-Host 'Boot configuration unavailable; rerun check.cmd as administrator.' }
Write-Host 'Present supported WH-1000XM5 profile devices:'
Get-PnpDevice -PresentOnly | Where-Object {
    $_.InstanceId -match '^BTHENUM\\\{0000110[BCE].*_VID&0002054C_PID&0DF0'
} | Select-Object FriendlyName,Status,@{n='Address';e={Get-LdacAddress $_.InstanceId}} | Format-Table
Write-Host 'No settings were changed. Pair/connect the WH-1000XM5 before installation.'
