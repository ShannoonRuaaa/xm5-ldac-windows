# Pure profile/address helpers, shared by the installer and fixture tests.
function Get-LdacAddress([string]$InstanceId) {
    if ($InstanceId -match '[&_\\]([0-9A-Fa-f]{12})_C[0-9A-Fa-f]+$') {
        return (($Matches[1].ToUpperInvariant() -split '(..)' | Where-Object { $_ }) -join ':')
    }
}

function Merge-LdacProfile($Settings, $Profile, [string[]]$Addresses) {
    if (-not $Settings -or -not $Settings.devices -or $Settings.devices -isnot [pscustomobject]) {
        throw 'Settings must contain a devices object.'
    }
    if ($Profile.profile) {
        foreach ($address in $Addresses) {
            if ($address -notmatch '^([0-9A-F]{2}:){5}[0-9A-F]{2}$') { throw 'Invalid headset address.' }
            if (-not $Settings.devices.PSObject.Properties[$address]) {
                $copy = $Profile.profile | ConvertTo-Json -Depth 12 | ConvertFrom-Json
                $Settings.devices | Add-Member -MemberType NoteProperty -Name $address -Value $copy
            }
        }
    } else {
        # Backward-compatible device-keyed packages; retain user customizations.
        foreach ($device in $Profile.devices.PSObject.Properties) {
            if (-not $Settings.devices.PSObject.Properties[$device.Name]) {
                $Settings.devices | Add-Member -MemberType NoteProperty -Name $device.Name -Value $device.Value
            }
        }
    }
    return $Settings
}
