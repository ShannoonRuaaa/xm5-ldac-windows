param([string]$ZipPath = "$PSScriptRoot\..\build\package\XM5-LDAC-0.5.0-Windows-x64.zip")
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression.FileSystem
$zipPath = (Resolve-Path -LiteralPath $ZipPath).Path
$zip = [IO.Compression.ZipFile]::OpenRead($zipPath)
try {
    $manifest = $zip.GetEntry('SHA256SUMS.txt')
    if (-not $manifest) { throw 'ZIP manifest missing.' }
    $reader = New-Object IO.StreamReader($manifest.Open())
    try { $lines = $reader.ReadToEnd() -split '\r?\n' } finally { $reader.Dispose() }
    $expected = @{}
    foreach ($line in $lines) {
        if (-not $line) { continue }
        if ($line -notmatch '^([A-Fa-f0-9]{64})  (.+)$') { throw 'Malformed manifest.' }
        $name = $Matches[2].Replace('\','/')
        if ($expected.ContainsKey($name)) { throw 'Duplicate manifest path.' }
        $expected[$name] = $Matches[1]
    }
    $verified = 0
    $seen = @{}
    foreach ($entry in $zip.Entries) {
        $name = $entry.FullName.Replace('\','/')
        if (-not $entry.Name -or $name -eq 'SHA256SUMS.txt') { continue }
        if ($seen.ContainsKey($name)) { throw 'Duplicate ZIP entry.' }
        $seen[$name] = $true
        if (-not $expected.ContainsKey($name)) { throw "Unexpected ZIP file: $name" }
        if ($name -match '(?i)\.(pfx|p12|key|log|wav|pcm)$') { throw "Unexpected private/runtime artifact: $name" }
        $stream = $entry.Open()
        $sha = [Security.Cryptography.SHA256]::Create()
        try { $actual = ([BitConverter]::ToString($sha.ComputeHash($stream))).Replace('-','') }
        finally { $sha.Dispose(); $stream.Dispose() }
        if ($actual -ne $expected[$name]) { throw "ZIP hash mismatch: $name" }
        $verified++
    }
    if ($verified -ne $expected.Count) { throw 'ZIP is missing manifest files.' }
    $receipt = [ordered]@{
        zip = $zipPath; sha256 = (Get-FileHash -LiteralPath $zipPath).Hash
        bytes = (Get-Item -LiteralPath $zipPath).Length; verifiedFiles = $verified
        privateKeyOrRuntimeArtifacts = $false
        destinationInstallTested = $false
    }
    $receipt | ConvertTo-Json | Set-Content "$zipPath.validation.json" -Encoding UTF8
    $receipt | ConvertTo-Json
} finally { $zip.Dispose() }
