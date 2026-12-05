param([string]$Executable = "$PSScriptRoot\..\build\xm5-headtrack.exe")
$ErrorActionPreference = 'Stop'
$Executable = (Resolve-Path -LiteralPath $Executable).Path
function Launch([string]$Arguments) {
    $info = New-Object Diagnostics.ProcessStartInfo
    $info.FileName = $Executable; $info.Arguments = $Arguments
    $info.UseShellExecute = $false; $info.CreateNoWindow = $true
    $info.RedirectStandardInput = $true; $info.RedirectStandardOutput = $true; $info.RedirectStandardError = $true
    $process = New-Object Diagnostics.Process
    $process.StartInfo = $info
    if (-not $process.Start()) { throw 'Helper did not start' }
    return $process
}
function Frame($Process) {
    $line = $Process.StandardOutput.ReadLineAsync()
    if (-not $line.Wait(2000) -or -not $line.Result) { throw 'Missing telemetry' }
    return ($line.Result | ConvertFrom-Json)
}
$process = Launch '--simulate --seconds 0'
try {
    $errors = $process.StandardError.ReadToEndAsync()
    for ($i=0; $i -lt 12; $i++) { $frame = Frame $process }
    if ($frame.source -ne 'simulated' -or -not $frame.fresh -or $frame.schema -ne 'xm5.pose.v2') { throw 'Invalid simulation label/schema' }
    if ($frame.orientationConvention -ne 'head-to-recentered-world;X-right,Y-forward,Z-up') { throw 'Invalid pose convention' }
    if ($frame.pose.yprDegrees[0] -lt 5 -or $frame.front[0] -lt 0) { throw 'Android-to-audio yaw direction is inverted' }
    if ([Math]::Abs($frame.pose.yprDegrees[0]) -lt 5) { throw 'Simulation did not move' }
    $before = $frame.accepted
    $process.StandardInput.WriteLine('r'); $process.StandardInput.Flush()
    $recentered = $false
    for ($i=0; $i -lt 8; $i++) {
        $frame = Frame $process
        if ($frame.accepted -gt $before -and [Math]::Abs($frame.pose.yprDegrees[0]) -lt 3) { $recentered = $true; break }
    }
    if (-not $recentered) { throw 'Pipe recenter command did not reset forward' }
    $process.StandardInput.WriteLine('q'); $process.StandardInput.Flush()
    if (-not $process.WaitForExit(3000) -or $process.ExitCode -ne 0) { throw 'Pipe stop command failed' }
} finally {
    if (-not $process.HasExited) { $process.Kill(); $process.WaitForExit() }
    $process.Dispose()
}
$udp = New-Object Net.Sockets.UdpClient(0)
$process = $null
try {
    $port = $udp.Client.LocalEndPoint.Port
    $process = Launch "--simulate --seconds 0.25 --udp-port $port"
    $output = $process.StandardOutput.ReadToEndAsync(); $errors = $process.StandardError.ReadToEndAsync()
    $received = $udp.ReceiveAsync()
    if (-not $received.Wait(2000)) { throw 'Missing loopback telemetry' }
    $packet = $received.Result
    $frame = [Text.Encoding]::UTF8.GetString($packet.Buffer) | ConvertFrom-Json
    if ($frame.source -ne 'simulated' -or $frame.schema -ne 'xm5.pose.v2' -or
        -not $packet.RemoteEndPoint.Address.Equals([Net.IPAddress]::Loopback)) { throw 'Invalid loopback source/schema' }
    if (-not $process.WaitForExit(3000) -or $process.ExitCode -ne 0) { throw 'UDP simulation failed' }
} finally {
    if ($process) { if (-not $process.HasExited) { $process.Kill(); $process.WaitForExit() }; $process.Dispose() }
    $udp.Dispose()
}
foreach ($arguments in @('--predict-ms 31','--udp-port 65536','--seconds NaN','--backend invalid','--index -1')) {
    $process = Launch $arguments
    try {
        $output = $process.StandardOutput.ReadToEndAsync(); $errors = $process.StandardError.ReadToEndAsync()
        if (-not $process.WaitForExit(2000) -or $process.ExitCode -ne 2) { throw "Invalid option accepted: $arguments" }
    } finally {
        if (-not $process.HasExited) { $process.Kill(); $process.WaitForExit() }; $process.Dispose()
    }
}
Write-Host 'Tracking telemetry, pipe recenter/stop, loopback and option tests passed. No hardware or audio used.'
