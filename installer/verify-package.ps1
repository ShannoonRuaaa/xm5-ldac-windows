param([string]$PackageRoot = $PSScriptRoot)
$ErrorActionPreference = 'Stop'
$base = [IO.Path]::GetFullPath($PackageRoot).TrimEnd('\') + '\'
$manifest = Join-Path $base 'SHA256SUMS.txt'
if (-not (Test-Path -LiteralPath $manifest)) { throw 'SHA256SUMS.txt is missing.' }
$seen = @{}
foreach ($line in Get-Content -LiteralPath $manifest) {
    if ($line -notmatch '^([0-9A-Fa-f]{64})  (.+)$') { throw 'Malformed package manifest.' }
    $hash = $Matches[1]; $relative = $Matches[2]
    $full = [IO.Path]::GetFullPath((Join-Path $base $relative))
    if (-not $full.StartsWith($base, [StringComparison]::OrdinalIgnoreCase)) { throw 'Manifest path escapes package.' }
    if ($seen.ContainsKey($full)) { throw 'Duplicate manifest entry.' }
    $seen[$full] = $true
    if ((Get-FileHash -LiteralPath $full -Algorithm SHA256).Hash -ne $hash) { throw "Package hash mismatch: $relative" }
}
foreach ($file in Get-ChildItem -LiteralPath $base -Recurse -File) {
    if ($file.FullName -ne $manifest -and -not $seen.ContainsKey($file.FullName)) {
        throw "File not covered by manifest: $($file.Name)"
    }
}
Write-Host "Verified $($seen.Count) package files."
