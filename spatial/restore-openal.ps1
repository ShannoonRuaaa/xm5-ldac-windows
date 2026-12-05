$ErrorActionPreference='Stop'
$root=(Resolve-Path "$PSScriptRoot\..").Path
$tools=Join-Path $root 'build\openal-soft'
New-Item -ItemType Directory -Path $tools -Force | Out-Null
$zip=Join-Path $tools 'openal-soft-1.25.2-bin.zip'
$hash='67A0C4B800BD860C93C04F38CAF8CBE4875F9C84700AC430EFC451F70E265434'
if(-not(Test-Path -LiteralPath $zip)) {
    Invoke-WebRequest 'https://github.com/kcat/openal-soft/releases/download/1.25.2/openal-soft-1.25.2-bin.zip' -OutFile $zip
}
if((Get-FileHash -LiteralPath $zip).Hash -ne $hash){throw 'OpenAL binary archive hash mismatch'}
$expanded=Join-Path $tools 'binary'
if(-not(Test-Path "$expanded\openal-soft-1.25.2-bin\bin\Win64\soft_oal.dll")) {
    Expand-Archive -LiteralPath $zip -DestinationPath $expanded -Force
}
$dll=Join-Path $expanded 'openal-soft-1.25.2-bin\bin\Win64\soft_oal.dll'
Copy-Item -LiteralPath $dll -Destination (Join-Path $root 'build\soft_oal.dll') -Force
$source=Join-Path $tools 'openal-soft-1.25.2-source.zip'
if(-not(Test-Path -LiteralPath $source)) {
    Invoke-WebRequest 'https://github.com/kcat/openal-soft/archive/refs/tags/1.25.2.zip' -OutFile $source
}
if((Get-FileHash -LiteralPath $source).Hash -ne '47E22C066DFFA2F65A1747272978344DB845DCEF9C7EE118449EC560A44ADC8F') {
    throw 'OpenAL corresponding source archive hash mismatch'
}
Write-Host 'Restored official replaceable OpenAL Soft 1.25.2 x64 runtime.'
