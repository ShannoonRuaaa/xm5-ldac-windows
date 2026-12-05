# Portable x64 Release build using official WDK NuGet headers, libraries and
# validation tools. Run through build-driver.cmd for the MSVC environment.
# Does not install a driver, create certificates, or change boot settings.
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..").Path
$version = '10.0.28000.3231'
$kit = '10.0.28000.0'
$wdk = "$root\driver\packages\Microsoft.Windows.WDK.x64.$version\c"
$sdk = "$root\driver\packages\Microsoft.Windows.SDK.CPP.$version\c"
$sdk64 = "$root\driver\packages\Microsoft.Windows.SDK.CPP.x64.$version\c"
$out = "$root\build\xm5-driver"
$obj = "$out\obj"
function Run($exe, [string[]]$arguments) {
    & $exe @arguments
    if ($LASTEXITCODE -ne 0) { throw "$exe failed ($LASTEXITCODE)" }
}
if (-not $env:VCToolsInstallDir) { throw 'Run xm5\build-driver.cmd.' }
if (-not (Test-Path "$wdk\Include\$kit\km\ntddk.h")) {
    throw 'Restore driver\packages.config first (see xm5\README.md).'
}
New-Item -ItemType Directory -Force $obj | Out-Null
$includes = @("$wdk\Include\$kit\km", "$wdk\Include\$kit\km\crt",
    "$wdk\Include\$kit\shared", "$sdk\Include\$kit\shared",
    "$sdk\Include\$kit\um", "$wdk\Include\wdf\kmdf\1.31",
    "$wdk\Include\$kit\km\acx\km\1.1", "$root\avdtp\include")
$flags = @('/nologo', '/c', '/kernel', '/Zl', '/O2', '/Oi', '/GS', '/Gy', '/GF',
    '/W4', '/WX', '/wd4324', '/utf-8', '/Zp8', '/d2epilogunwind', '/D_AMD64_', '/DAMD64',
    '/D_WIN64', '/DWINNT=1', '/DWINVER=0x0A00',
    '/D_WIN32_WINNT=0x0A00', '/DNTDDI_VERSION=0x0A00000C', '/DDEPRECATE_DDK_FUNCTIONS=1',
    '/DKMDF_VERSION_MAJOR=1', '/DKMDF_VERSION_MINOR=31', '/DACX_VERSION_MAJOR=1', '/DACX_VERSION_MINOR=1')
$flags += $includes | ForEach-Object { '/I"' + $_ + '"' }
$sources = @('driver', 'l2cap', 'avdtp_glue', 'ioctl', 'audio', 'avrcp_glue') |
    ForEach-Object { "$root\driver\LdacA2dp\$_.c" }
$sources += @('avdtp_msg', 'a2dp_codec', 'avdtp_source', 'avdtp_media', 'avrcp') |
    ForEach-Object { "$root\avdtp\src\$_.c" }
$objects = @()
foreach ($source in $sources) {
    $object = "$obj\$([IO.Path]::GetFileNameWithoutExtension($source)).obj"
    $rsp = "$obj\compile.rsp"
    @($flags; '/Fo"' + $object + '"'; '"' + $source + '"') | Set-Content $rsp -Encoding ascii
    Run cl.exe @("@$rsp")
    $objects += '"' + $object + '"'
}
$libs = "$wdk\Lib\$kit\km\x64"
$link = @('/NOLOGO', '/DRIVER', '/KERNEL', '/SUBSYSTEM:NATIVE,10.00', '/OSVERSION:10.0',
    '/ENTRY:FxDriverEntry', '/MACHINE:X64', '/NODEFAULTLIB', '/MANIFEST:NO', '/INCREMENTAL:NO',
    '/DYNAMICBASE', '/NXCOMPAT', '/OPT:REF', '/OPT:ICF', '/RELEASE', '/SECTION:INIT,d',
    ('/OUT:"' + "$out\LdacA2dp.sys" + '"'), ('/LIBPATH:"' + $libs + '"'),
    ('/LIBPATH:"' + "$wdk\Lib\wdf\kmdf\x64\1.31" + '"'),
    'ntoskrnl.lib', 'hal.lib', 'wmilib.lib', 'BufferOverflowFastFailK.lib',
    'WdfLdr.lib', 'WdfDriverEntry.lib', 'ksguid.lib', 'vhfkm.lib',
    ('"' + "$libs\acx\km\1.1\acxstub.lib" + '"'))
@($link; $objects) | Set-Content "$obj\link.rsp" -Encoding ascii
Run link.exe @("@$obj\link.rsp")
Copy-Item "$root\driver\LdacA2dp\LdacA2dp.inx" "$out\LdacA2dp.inf" -Force
Run "$wdk\bin\$kit\x64\stampinf.exe" @('-f', "$out\LdacA2dp.inf", '-a', 'amd64',
    '-k', '1.31', '-d', [DateTime]::UtcNow.ToString('MM/dd/yyyy'), '-v', '0.3.0.0')
$infverif = "$wdk\tools\$kit\x64\infverif.exe"
if (-not (Test-Path $infverif)) {
    $infverif = (Get-ChildItem $wdk -Recurse -Filter infverif.exe | Select-Object -First 1).FullName
}
Run $infverif @('/w', "$out\LdacA2dp.inf")
$inf2cat = (Get-ChildItem $wdk -Recurse -Filter inf2cat.exe | Select-Object -First 1).FullName
Run $inf2cat @("/driver:$out", '/os:10_GE_X64')
Write-Host "Unsigned driver built and INF validated: $out"
