param(
    [switch]$TestSign,
    [switch]$SkipBuild,
    [string]$Version = '0.5.4',
    [string]$DriverDirectory,
    [string]$UtilityPath
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..").Path
function Run($Exe, [string[]]$Arguments) {
    & $Exe @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Exe failed ($LASTEXITCODE)" }
}
if ($Version -notmatch '^\d+\.\d+\.\d+$') { throw 'Use a numeric major.minor.patch version.' }
if (-not $SkipBuild) {
    & "$root\spatial\restore-openal.ps1"
    Run "$root\build.cmd" @()
    if (-not (Test-Path "$root\driver\packages\Microsoft.Windows.WDK.x64.10.0.28000.3231")) {
        & "$PSScriptRoot\restore-wdk.ps1"
    }
    Run "$PSScriptRoot\build-driver.cmd" @()
    Run dotnet @('publish', "$root\ui\LdacConfig", '-c', 'Release', '-r', 'win-x64',
        '--self-contained', 'true', '-p:PublishSingleFile=true',
        '-p:IncludeNativeLibrariesForSelfExtract=true', '-o', "$root\build\xm5-ui", '--nologo')
}
if (-not $DriverDirectory) { $DriverDirectory = "$root\build\xm5-driver" }
if (-not $UtilityPath) { $UtilityPath = "$root\build\xm5-ui\LdacConfig.exe" }
$out = "$root\build\package\XM5-LDAC-$Version-Windows-x64"
if (Test-Path -LiteralPath $out) { throw 'Output exists; move it aside before building another release.' }
New-Item -ItemType Directory -Path "$out\driver" -Force | Out-Null
foreach ($file in 'LdacA2dp.sys','LdacA2dp.inf','ldaca2dp.cat') {
    Copy-Item -LiteralPath (Join-Path $DriverDirectory $file) -Destination "$out\driver\$file"
}
if ($TestSign) {
    $subject = 'CN=LdacA2dp Test'
    $certificate = Get-ChildItem Cert:\CurrentUser\My | Where-Object {
        $_.Subject -eq $subject -and $_.HasPrivateKey -and $_.NotAfter -gt (Get-Date).AddDays(1)
    } | Sort-Object NotAfter -Descending | Select-Object -First 1
    if (-not $certificate) {
        $certificate = New-SelfSignedCertificate -Subject $subject -Type CodeSigningCert -KeyAlgorithm RSA `
            -KeyLength 3072 -HashAlgorithm SHA256 -CertStoreLocation Cert:\CurrentUser\My -NotAfter (Get-Date).AddYears(1)
    }
    $signtool = "$root\driver\packages\Microsoft.Windows.SDK.CPP.10.0.28000.3231\c\bin\10.0.28000.0\x64\signtool.exe"
    Run $signtool @('sign','/fd','SHA256','/sha1',$certificate.Thumbprint,'/s','My',"$out\driver\LdacA2dp.sys")
    $inf2cat = Get-ChildItem "$root\driver\packages\Microsoft.Windows.WDK.x64.10.0.28000.3231" -Recurse -Filter Inf2Cat.exe | Select-Object -First 1 -ExpandProperty FullName
    Run $inf2cat @("/driver:$out\driver",'/os:10_GE_X64')
    Run $signtool @('sign','/fd','SHA256','/sha1',$certificate.Thumbprint,'/s','My',"$out\driver\ldaca2dp.cat")
    Export-Certificate -Cert $certificate -FilePath "$out\driver\LdacA2dpTest.cer" | Out-Null
} elseif (Test-Path -LiteralPath (Join-Path $DriverDirectory 'LdacA2dpTest.cer')) {
    Copy-Item -LiteralPath (Join-Path $DriverDirectory 'LdacA2dpTest.cer') -Destination "$out\driver"
}
Copy-Item "$root\build\ldacsvc.exe" $out
if (Test-Path "$root\build\xm5-headtrack.exe") { Copy-Item "$root\build\xm5-headtrack.exe" $out }
foreach($file in 'xm5-spatial.exe','xm5-sensor-recovery.exe','soft_oal.dll') {
    if(-not(Test-Path "$root\build\$file")){throw "Missing spatial runtime $file; build/restore first"}
    Copy-Item "$root\build\$file" $out
}
if((Get-FileHash "$out\soft_oal.dll").Hash -ne '3963B06E319180700BE0BCC0D027336664BB3A4975876B4A5442F10746FAB5B4') {
    throw 'Release DLL differs from pinned OpenAL runtime; validate corresponding source before redistribution'
}
Copy-Item -LiteralPath $UtilityPath -Destination "$out\LdacConfig.exe"
Get-ChildItem "$root\installer" -File | Copy-Item -Destination $out
Copy-Item "$root\installer\README.txt" "$out\README.txt" -Force
foreach ($file in 'LICENSE','NOTICE','SAFETY.md') { Copy-Item "$root\$file" $out }
Copy-Item "$root\docs\HEAD-TRACKING.md" "$out\HEAD-TRACKING.md"
Copy-Item "$root\docs\SPATIAL-AUDIO.md" "$out\SPATIAL-AUDIO.md"
Copy-Item "$root\docs\SPATIAL-STATUS.md" "$out\SPATIAL-STATUS.md"
foreach ($library in 'libldac','sbc_encoder','sony_head_tracker','openal_soft') {
    New-Item -ItemType Directory "$out\third-party-licenses\$library" -Force | Out-Null
    Get-ChildItem "$root\third_party\$library" -File | Where-Object { $_.Name -match '^(LICENSE|NOTICE|SOURCE.md|COPYING|LICENSE-pffft)$' } |
        Copy-Item -Destination "$out\third-party-licenses\$library"
}
$openalSource="$root\build\openal-soft\openal-soft-1.25.2-source.zip"
if(-not(Test-Path $openalSource) -or (Get-FileHash $openalSource).Hash -ne '47E22C066DFFA2F65A1747272978344DB845DCEF9C7EE118449EC560A44ADC8F') {
    throw 'Missing/mismatched corresponding OpenAL source; restore before packaging'
}
New-Item -ItemType Directory "$out\third-party-source" -Force | Out-Null
Copy-Item $openalSource "$out\third-party-source\openal-soft-1.25.2-source.zip"
$profile = Get-Content "$PSScriptRoot\settings.json" -Raw | ConvertFrom-Json
$template = $profile.devices.PSObject.Properties | Select-Object -First 1 -ExpandProperty Value
@{profile=$template} | ConvertTo-Json -Depth 10 | Set-Content "$out\settings.xm5.json" -Encoding UTF8
Set-Content "$out\version.txt" "$Version.0" -Encoding ascii
$signer = (Get-AuthenticodeSignature "$out\driver\ldaca2dp.cat").SignerCertificate
$commit = (& git -C $root rev-parse HEAD) -join ''
@{
    packageVersion=$Version; architecture='x64'; minimumWindowsBuild=22621
    sourceCommit=$commit; serviceSha256=(Get-FileHash "$out\ldacsvc.exe").Hash
    spatialRenderer='OpenAL Soft 1.25.2 HRTF, optional fixed/head/bypass'
    spatialControls='Input master volume/mute applied after FIFO; fail closed on read errors; optional 200 Hz bass-preserving crossover'
    sourceMachineMusicFeedback='Listener confirmed Windows/XM5 volume controls, bass close to bypass and noticeably less delayed head response. No measured motion latency or full tonal-transparency qualification.'
    openalSha256=(Get-FileHash "$out\soft_oal.dll").Hash
    sourceMachineHeadAnchoringConfirmed=$true
    headAnchoringValidationScope='One prepared source-PC listener confirmed a quiet front source stayed in the room during left/right head turns; not calibrated axes, drift, latency or another-PC validation.'
    upstream='https://github.com/yariktop133/ldac-a2dp-windows'
    upstreamCommit='b616e01a514af840e99d454051175b4a50518f54'
    certificateThumbprint=if($signer){$signer.Thumbprint}else{$null}
    certificateExpiryUtc=if($signer){$signer.NotAfter.ToUniversalTime().ToString('o')}else{$null}
    validation='Fixed probe audible with front/back ambiguity. Prepared head-turn test: listener confirmed room anchoring; 554 fresh reports, zero rejects/discards/underruns, one startup capture gap. No second-PC or HLK qualification.'
} | ConvertTo-Json -Depth 5 | Set-Content "$out\package-info.json" -Encoding UTF8
Get-ChildItem -LiteralPath $out -Recurse -File | Sort-Object FullName | ForEach-Object {
    '{0}  {1}' -f (Get-FileHash -LiteralPath $_.FullName).Hash,$_.FullName.Substring($out.Length+1)
} | Set-Content "$out\SHA256SUMS.txt" -Encoding ascii
& "$out\verify-package.ps1"
Compress-Archive -Path "$out\*" -DestinationPath "$out.zip" -CompressionLevel Optimal
Get-FileHash "$out.zip" | ForEach-Object {'{0}  {1}' -f $_.Hash,[IO.Path]::GetFileName($_.Path)} |
    Set-Content "$out.zip.sha256" -Encoding ascii
& "$PSScriptRoot\verify-portable-zip.ps1" -ZipPath "$out.zip"
Write-Host "Package: $out.zip"
