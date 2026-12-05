$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\..\installer\profile.ps1"
function Assert($Condition, $Message) { if (-not $Condition) { throw $Message } }
$actual = 'BTHENUM\{0000110B-0000-1000-8000-00805F9B34FB}_VID&0002054C_PID&0DF0\7&37907B21&0&102030405060_C00000000'
Assert ((Get-LdacAddress $actual) -eq '10:20:30:40:50:60') 'PnP address extraction failed'
Assert ((Get-LdacAddress ($actual.ToLowerInvariant())) -eq '10:20:30:40:50:60') 'Lowercase address failed'
Assert ($null -eq (Get-LdacAddress 'BTHENUM\invalid')) 'Invalid PnP ID accepted'
$settings = '{"devices":{"AA:BB:CC:DD:EE:FF":{"quality":"MQ"},"10:20:30:40:50:60":{"quality":"SQ"}}}' | ConvertFrom-Json
$profile = '{"profile":{"quality":"HQ","adaptive":true}}' | ConvertFrom-Json
$result = Merge-LdacProfile $settings $profile @('10:20:30:40:50:60','11:22:33:44:55:66')
Assert ($result.devices.'10:20:30:40:50:60'.quality -eq 'SQ') 'Overwrote existing headset profile'
Assert ($result.devices.'AA:BB:CC:DD:EE:FF'.quality -eq 'MQ') 'Changed another device'
Assert ($result.devices.'11:22:33:44:55:66'.quality -eq 'HQ') 'Did not apply template to destination headset'
Assert (@($result.devices.PSObject.Properties).Count -eq 3) 'Missing devices'
$empty = '{"devices":{}}' | ConvertFrom-Json
$result = Merge-LdacProfile $empty $profile @()
Assert (@($result.devices.PSObject.Properties).Count -eq 0) 'No-headset install invented an address'
$result = Merge-LdacProfile $empty $profile @('11:22:33:44:55:66','12:23:34:45:56:67')
$result.devices.'11:22:33:44:55:66'.quality = 'MQ'
Assert ($result.devices.'12:23:34:45:56:67'.quality -eq 'HQ') 'Shared profile object between devices'
Write-Host 'Portable headset detection/profile fixtures passed.'
