$ErrorActionPreference = 'Stop'
$root = (Resolve-Path "$PSScriptRoot\..").Path
$tools = "$root\build\tools"
New-Item -ItemType Directory -Path $tools -Force | Out-Null
$nuget = "$tools\nuget.exe"
if (-not (Test-Path -LiteralPath $nuget)) {
    Invoke-WebRequest 'https://dist.nuget.org/win-x86-commandline/v6.14.0/nuget.exe' -OutFile $nuget
}
$signature = Get-AuthenticodeSignature -LiteralPath $nuget
if ($signature.Status -ne 'Valid' -or $signature.SignerCertificate.Subject -notmatch 'O=Microsoft Corporation') {
    throw 'The downloaded NuGet client must have a valid Microsoft signature.'
}
& $nuget restore "$root\driver\packages.config" -PackagesDirectory "$root\driver\packages" -NonInteractive
if ($LASTEXITCODE -ne 0) { throw "WDK restore failed ($LASTEXITCODE)" }
