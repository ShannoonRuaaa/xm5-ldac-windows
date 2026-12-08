<#
.SYNOPSIS
  Installs LDAC A2DP: the LdacA2dp driver, the LdacSvc encoder service and the
  LdacConfig settings utility.

.DESCRIPTION
  Run elevated from the unpacked package folder (install.cmd does that).
    1. checks Windows 11 22H2+ (ACX 1.1) and, for a test-signed driver, that
       test signing is on: it never changes boot options itself;
    2. trusts the package's test certificate if there is one;
    3. copies the service and the utility to %ProgramFiles%\LdacA2dp;
    4. installs the driver package (pnputil) on the supported headphones;
    5. registers and starts LdacSvc for the headphones the driver took;
    6. adds a Start menu shortcut and an "Installed apps" entry.
  Uninstall: uninstall.cmd (or Settings > Apps).
#>
param([switch] $Quiet)
$ErrorActionPreference = 'Stop'
$src = $PSScriptRoot
$dst = Join-Path $env:ProgramFiles 'LdacA2dp'
$arpKey = 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\LdacA2dp'
. (Join-Path $src 'profile.ps1')

function Step($m) { Write-Host "==> $m" -ForegroundColor Cyan }

$principal = New-Object Security.Principal.WindowsPrincipal([Security.Principal.WindowsIdentity]::GetCurrent())
if (-not $principal.IsInRole([Security.Principal.WindowsBuiltInRole]::Administrator)) { throw 'Run install.cmd (it asks for administrator rights).' }
& (Join-Path $src 'verify-package.ps1')

foreach ($f in 'driver\LdacA2dp.inf', 'driver\LdacA2dp.sys', 'driver\ldaca2dp.cat', 'ldacsvc.exe', 'LdacConfig.exe', 'uninstall.ps1', 'version.txt') {
    if (-not (Test-Path (Join-Path $src $f))) { throw "The package is incomplete: $f is missing." }
}
$version = (Get-Content (Join-Path $src 'version.txt') -Raw).Trim()

# ---- 1. requirements -----------------------------------------------------------
Step "LDAC A2DP $version"
$build = [Environment]::OSVersion.Version.Build
if ([Environment]::GetEnvironmentVariable('PROCESSOR_ARCHITECTURE', 'Machine') -ne 'AMD64') {
    throw 'This package requires x64 Windows on an Intel/AMD PC. ARM64 is not supported.'
}
if ($build -lt 22621) { throw "Windows 11 22H2 or later is required (ACX 1.1); this is build $build." }

$cert = Join-Path $src 'driver\LdacA2dpTest.cer'
$signer = (Get-AuthenticodeSignature (Join-Path $src 'driver\ldaca2dp.cat')).SignerCertificate
$testSigned = (Test-Path $cert) -or ($signer -and $signer.Subject -eq 'CN=LdacA2dp Test')
if (-not $signer) {
    throw 'This development package is unsigned. Obtain a signed package before installing. No system changes were made.'
}
if ($testSigned) {
    if (-not (Test-Path -LiteralPath $cert)) { throw 'The public test certificate is missing.' }
    $publicCertificate = New-Object Security.Cryptography.X509Certificates.X509Certificate2($cert)
    if ($publicCertificate.Thumbprint -ne $signer.Thumbprint) { throw 'Certificate does not match the catalog signer.' }
    if ($publicCertificate.NotAfter -le (Get-Date)) { throw 'The test certificate has expired.' }
    # Query the active kernel policy, rather than localized BCDEdit output or
    # a setting that might only take effect on the next boot.
    if (-not ('LdacInstallCodeIntegrity' -as [type])) {
        Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class LdacInstallCodeIntegrity {
    [StructLayout(LayoutKind.Sequential)]
    public struct Info { public uint Length; public uint Options; }
    [DllImport("ntdll.dll")]
    private static extern int NtQuerySystemInformation(int c, ref Info i, uint n, out uint r);
    public static bool TestMode() {
        var i = new Info { Length = 8 };
        uint returned;
        int status = NtQuerySystemInformation(103, ref i, 8, out returned);
        if (status != 0) throw new InvalidOperationException("Code integrity query failed: " + status);
        return (i.Options & 2) != 0;
    }
}
'@
    }
    if (-not [LdacInstallCodeIntegrity]::TestMode()) {
        throw @"
This build of the driver is signed with a test certificate, and test signing is off.
Windows will only load it with test signing on. If you accept that on this machine:
    bcdedit /set testsigning on      (administrator command prompt; with Secure Boot on, turn it off in UEFI first)
then restart and run install.cmd again. The installer does not change boot options itself.
"@
    }
}

# ---- 2. certificate -----------------------------------------------------------------
if (Test-Path $cert) {
    if (-not $Quiet) {
        Write-Host 'Read SAFETY.md: kernel crashes, machine-wide trust, boot-policy and BitLocker recovery risks.' -ForegroundColor Yellow
        Write-Host 'This installs an experimental kernel driver and trusts its test certificate in LocalMachine Root and TrustedPublisher.'
        Write-Host "Certificate: $($signer.Subject); fingerprint $($signer.Thumbprint)"
        if ((Read-Host 'Type INSTALL to accept on this PC') -cne 'INSTALL') { throw 'Installation cancelled before certificate or driver changes.' }
    }
    Step 'Trusting the package test certificate (LocalMachine Root + TrustedPublisher)'
    Import-Certificate -FilePath $cert -CertStoreLocation Cert:\LocalMachine\Root | Out-Null
    Import-Certificate -FilePath $cert -CertStoreLocation Cert:\LocalMachine\TrustedPublisher | Out-Null
}

# ---- 3. files -------------------------------------------------------------------------
Step "Copying files to $dst"
if (Get-Service LdacSvc -ErrorAction SilentlyContinue) {
    Stop-Service LdacSvc -Force -ErrorAction SilentlyContinue   # an upgrade: free ldacsvc.exe
}
Get-Process LdacConfig -ErrorAction SilentlyContinue | Stop-Process -Force
New-Item -ItemType Directory -Force -Path $dst | Out-Null
foreach ($f in 'ldacsvc.exe', 'LdacConfig.exe', 'xm5-headtrack.exe', 'xm5-spatial.exe', 'soft_oal.dll', 'xm5-sensor-recovery.exe', 'uninstall.ps1', 'uninstall.cmd', 'version.txt', 'README.txt', 'HEAD-TRACKING.md', 'SPATIAL-AUDIO.md', 'SAFETY.md', 'LICENSE', 'NOTICE') {
    if (Test-Path (Join-Path $src $f)) { Copy-Item (Join-Path $src $f) $dst -Force }
}
Copy-Item (Join-Path $src 'driver') $dst -Recurse -Force
if (Test-Path (Join-Path $src 'third-party-licenses')) {
    Copy-Item (Join-Path $src 'third-party-licenses') $dst -Recurse -Force
}
if (Test-Path (Join-Path $src 'third-party-source')) {
    Copy-Item (Join-Path $src 'third-party-source') $dst -Recurse -Force
}

# ---- 4. driver ------------------------------------------------------------------------------
Step 'Installing the driver package'
$out = pnputil /add-driver (Join-Path $src 'driver\LdacA2dp.inf') /install | Out-String
$driverInstallExitCode = $LASTEXITCODE
Write-Host $out.Trim()
if ($driverInstallExitCode -ne 0 -and $driverInstallExitCode -ne 3010 -and $driverInstallExitCode -ne 259) { throw "pnputil failed ($driverInstallExitCode)" }
# 259: added, but no device took it (headphones not paired yet, or already on this version)
Start-Sleep -Seconds 5

$a2dp = @(Get-PnpDevice -PresentOnly | Where-Object {
    $_.InstanceId -match '^BTHENUM\\\{0000110B' -and
    (Get-PnpDeviceProperty -InstanceId $_.InstanceId -KeyName DEVPKEY_Device_Service -ErrorAction SilentlyContinue).Data -eq 'LdacA2dp' })
$addresses = @($a2dp | ForEach-Object { Get-LdacAddress $_.InstanceId } | Select-Object -Unique)
if ($addresses.Count -eq 0) {
    Write-Warning 'No paired headphones use the driver yet. Pair them (Settings > Bluetooth), then run install.cmd again or "pnputil /scan-devices".'
}

# ---- 5. service ---------------------------------------------------------------------------------
# Apply the bundled XM5 profile without deleting settings for other devices.
# Back up the previous document before replacing it atomically.
$profilePath = Join-Path $src 'settings.xm5.json'
if (Test-Path -LiteralPath $profilePath) {
    $dataDir = Join-Path $env:ProgramData 'LdacA2dp'
    $settingsPath = Join-Path $dataDir 'settings.json'
    $settings = [pscustomobject]@{ devices = [pscustomobject]@{} }
    if (Test-Path -LiteralPath $settingsPath) {
        $settings = Get-Content -LiteralPath $settingsPath -Raw | ConvertFrom-Json
        if (-not $settings.devices) { throw 'Existing settings.json has no devices object; restore it before installing.' }
        Copy-Item -LiteralPath $settingsPath -Destination "$settingsPath.$([Guid]::NewGuid().ToString('N')).bak"
    }
    $profile = Get-Content -LiteralPath $profilePath -Raw | ConvertFrom-Json
    $settings = Merge-LdacProfile $settings $profile $addresses
    New-Item -ItemType Directory -Path $dataDir -Force | Out-Null
    $temporarySettings = Join-Path $dataDir "settings.$([Guid]::NewGuid().ToString('N')).tmp"
    $settings | ConvertTo-Json -Depth 12 | Set-Content -LiteralPath $temporarySettings -Encoding UTF8
    Move-Item -LiteralPath $temporarySettings -Destination $settingsPath -Force
}
Step 'Registering the LdacSvc service'
$svcArgs = @('install')
if ($addresses.Count -eq 1) {
    $mac = $addresses[0]
    $svcArgs += @('--address', $mac)
    Write-Host "Headphones: $mac"
} elseif ($addresses.Count -gt 1) {
    Write-Warning "Several headphones use the driver ($($addresses -join ', ')); the service serves the first one it finds."
}
& (Join-Path $dst 'ldacsvc.exe') @svcArgs
if ($LASTEXITCODE -ne 0) { throw "ldacsvc install failed ($LASTEXITCODE)" }

# ---- 6. shortcut and Installed apps entry -------------------------------------------------------
Step 'Start menu shortcut and the Installed apps entry'
$programs = Join-Path $env:ProgramData 'Microsoft\Windows\Start Menu\Programs'
$shell = New-Object -ComObject WScript.Shell
$lnk = $shell.CreateShortcut((Join-Path $programs 'LDAC A2DP.lnk'))
$lnk.TargetPath = Join-Path $dst 'LdacConfig.exe'
$lnk.WorkingDirectory = $dst
$lnk.Description = 'LDAC A2DP settings'
$lnk.Save()

New-Item -Path $arpKey -Force | Out-Null
$size = [int]((Get-ChildItem $dst -Recurse | Measure-Object Length -Sum).Sum / 1KB)
$values = @{
    DisplayName = 'LDAC A2DP'; DisplayVersion = $version; Publisher = 'LDAC A2DP Project'
    InstallLocation = $dst; DisplayIcon = (Join-Path $dst 'LdacConfig.exe')
    UninstallString = "`"$dst\uninstall.cmd`""
    QuietUninstallString = "powershell.exe -NoProfile -ExecutionPolicy Bypass -File `"$dst\uninstall.ps1`" -Quiet"
}
foreach ($k in $values.Keys) { New-ItemProperty -Path $arpKey -Name $k -Value $values[$k] -PropertyType String -Force | Out-Null }
New-ItemProperty -Path $arpKey -Name EstimatedSize -Value $size -PropertyType DWord -Force | Out-Null
New-ItemProperty -Path $arpKey -Name NoModify -Value 1 -PropertyType DWord -Force | Out-Null
New-ItemProperty -Path $arpKey -Name NoRepair -Value 1 -PropertyType DWord -Force | Out-Null

Step 'Done'
$previousPreference = $ErrorActionPreference
try {
    # A successfully installed device can require a reboot before publishing
    # its interface. Native stderr must not turn that into a failed install.
    $ErrorActionPreference = 'Continue'
    $probeOutput = & (Join-Path $dst 'ldacsvc.exe') status 2>&1
    $probeExitCode = $LASTEXITCODE
} finally {
    $ErrorActionPreference = $previousPreference
}
if ($probeExitCode -eq 0) { $probeOutput | Out-Host }
else { Write-Warning 'Driver installed, but its interface is not ready. Restart Windows and reconnect the headphones.' }
@{ installed = $true; rebootRequired = ($driverInstallExitCode -eq 3010);
   interfaceReady = ($probeExitCode -eq 0) } | ConvertTo-Json |
    Set-Content -LiteralPath (Join-Path $env:ProgramData 'LdacA2dp\install-result.json') -Encoding UTF8
if (-not $Quiet) {
    Write-Host ''
    Write-Host 'LDAC A2DP is installed. Settings: Start menu > LDAC A2DP. Service log: %ProgramData%\LdacA2dp\ldacsvc.log'
}
