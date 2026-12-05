using System.Diagnostics;
using System.IO;
using System.Text.Json;
using System.Windows;
using System.Windows.Controls;

namespace LdacConfig;

// Explicit virtual-playback-loopback route. No default output or driver changes.
public sealed class SpatialWindow : Window
{
    private sealed record Endpoint(string Name, string Id) { public override string ToString() => Name; }
    private readonly ComboBox _input = new() { MinWidth = 390, Margin = new Thickness(0, 5, 0, 12) };
    private readonly ComboBox _output = new() { MinWidth = 390, Margin = new Thickness(0, 5, 0, 12) };
    private readonly ComboBox _mode = new() { ItemsSource = new[] { "Fixed virtual speakers", "Head tracked", "Bypass / downmix" }, SelectedIndex = 0, Margin = new Thickness(0, 5, 0, 12) };
    private readonly CheckBox _bass = new() { Content = "Preserve music bass (below 200 Hz stays with your head)", IsChecked = true, Margin = new Thickness(0, 0, 0, 12) };
    private readonly TextBlock _state = new() { Text = "Spatial route is stopped. Direct playback is unchanged.", TextWrapping = TextWrapping.Wrap };
    private readonly TextBlock _details = new() { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 8, 0, 12) };
    private readonly Button _start = new() { Content = "Start route", Padding = new Thickness(12, 6, 12, 6) };
    private readonly Button _refresh = new() { Content = "Refresh devices", Padding = new Thickness(12, 6, 12, 6), Margin = new Thickness(8, 0, 0, 0) };
    private Process? _process;
    private bool _closing;
    private string Helper => Path.Combine(AppContext.BaseDirectory, "xm5-spatial.exe");

    public SpatialWindow()
    {
        Title = "XM5 spatial audio — experimental"; Width = 720; Height = 640; MinWidth = 590; MinHeight = 480;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        var panel = new StackPanel { Margin = new Thickness(22) };
        panel.Children.Add(new TextBlock { Text = "Fixed and head-tracked binaural audio", FontSize = 21, Margin = new Thickness(0, 0, 0, 12) });
        panel.Children.Add(new TextBlock { Text = "Apps must play to the selected virtual input, usually CABLE Input. Select the XM5 headphones as the destination. This window never changes the Windows default output.", TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 0, 14) });
        panel.Children.Add(new TextBlock { Text = "Capture playback endpoint (loopback, not microphone)" }); panel.Children.Add(_input);
        panel.Children.Add(new TextBlock { Text = "Headphone destination" }); panel.Children.Add(_output);
        panel.Children.Add(new TextBlock { Text = "Listening mode" }); panel.Children.Add(_mode);
        panel.Children.Add(_bass);
        _mode.SelectionChanged += (_, _) => Send(_mode.SelectedIndex == 0 ? "f" : _mode.SelectedIndex == 1 ? "h" : "b");
        var row = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 0, 0, 14) };
        _start.Click += async (_, _) => await StartAsync();
        var stop = new Button { Content = "Stop route", Padding = new Thickness(12, 6, 12, 6), Margin = new Thickness(8, 0, 0, 0) };
        stop.Click += async (_, _) => await StopAsync();
        var recenter = new Button { Content = "Recenter", Padding = new Thickness(12, 6, 12, 6), Margin = new Thickness(8, 0, 0, 0) };
        recenter.Click += (_, _) => Send("r");
        _refresh.Click += async (_, _) => await RefreshAsync();
        row.Children.Add(_start); row.Children.Add(stop); row.Children.Add(recenter); row.Children.Add(_refresh); panel.Children.Add(row);
        panel.Children.Add(_state); panel.Children.Add(_details);
        panel.Children.Add(new TextBlock { Text = "Start with low volume. Output has −18 dB headroom. Generic HRTF placement varies by listener; rear can sound like front. Missing/stale tracking falls back to fixed orientation. This is not Sony 360 Reality Audio decoding or ear personalization. For bypass with full normal level, stop the route and select the headphones directly in Windows.", TextWrapping = TextWrapping.Wrap, Opacity = 0.8 });
        Content = new ScrollViewer { Content = panel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
        Loaded += async (_, _) => await RefreshAsync();
        Closed += async (_, _) => { _closing = true; await StopAsync(); };
    }
    private async Task RefreshAsync()
    {
        if (_process is not null) return;
        if (!File.Exists(Helper)) { _state.Text = "Spatial helper is missing. Use a spatial-enabled development package."; return; }
        _refresh.IsEnabled = false;
        try
        {
            using var process = new Process { StartInfo = new ProcessStartInfo(Helper, "--list-json") {
                UseShellExecute = false, CreateNoWindow = true, RedirectStandardOutput = true, RedirectStandardError = true
            } };
            process.Start(); var text = process.StandardOutput.ReadToEndAsync(); var errors = process.StandardError.ReadToEndAsync();
            using var timeout = new CancellationTokenSource(TimeSpan.FromSeconds(10));
            try { await process.WaitForExitAsync(timeout.Token); }
            catch (OperationCanceledException) { process.Kill(); throw new IOException("Endpoint discovery timed out."); }
            string output = await text; string error = await errors;
            if (process.ExitCode != 0) throw new IOException(error.Trim());
            using var json = JsonDocument.Parse(output);
            var endpoints = json.RootElement.EnumerateArray().Select(item => new Endpoint(item.GetProperty("name").GetString() ?? "Unnamed", item.GetProperty("id").GetString() ?? "")).ToList();
            if (_closing) return;
            _input.ItemsSource = endpoints; _output.ItemsSource = endpoints;
            _input.SelectedItem = endpoints.FirstOrDefault(endpoint => endpoint.Name.StartsWith("CABLE Input", StringComparison.OrdinalIgnoreCase));
            _output.SelectedItem = endpoints.FirstOrDefault(endpoint => endpoint.Name.StartsWith("Headphones", StringComparison.OrdinalIgnoreCase) && endpoint.Name.Contains("WH-1000XM5", StringComparison.OrdinalIgnoreCase));
            _state.Text = "Choose distinct endpoints and press Start. Apps must play to the selected virtual input.";
        }
        catch (Exception ex) when (ex is not OutOfMemoryException) { if (!_closing) _state.Text = "Cannot list endpoints: " + ex.Message; }
        finally { if (!_closing) _refresh.IsEnabled = true; }
    }
    private async Task StartAsync()
    {
        if (_process is not null) return;
        if (_input.SelectedItem is not Endpoint input || _output.SelectedItem is not Endpoint output || input.Id == output.Id)
        { _state.Text = "Select two distinct playback endpoints to prevent feedback."; return; }
        var info = new ProcessStartInfo(Helper) { UseShellExecute = false, CreateNoWindow = true, RedirectStandardInput = true, RedirectStandardOutput = true, RedirectStandardError = true };
        foreach (string argument in new[] { "--capture-endpoint", input.Id, "--render-endpoint", output.Id, "--mode", _mode.SelectedIndex == 1 ? "head" : _mode.SelectedIndex == 2 ? "bypass" : "fixed", "--seconds", "0" }) info.ArgumentList.Add(argument);
        if (_bass.IsChecked == true) info.ArgumentList.Add("--preserve-bass");
        var process = new Process { StartInfo = info }; _process = process;
        _start.IsEnabled = _refresh.IsEnabled = _input.IsEnabled = _output.IsEnabled = _bass.IsEnabled = false;
        _state.Text = "Starting binaural route…";
        try
        {
            process.Start();
            var stdout = ReadAsync(process, false); var stderr = ReadAsync(process, true);
            await process.WaitForExitAsync(); await Task.WhenAll(stdout, stderr);
            if (!_closing) _state.Text = process.ExitCode == 0 ? "Route stopped. Select headphones directly if apps still target the virtual input." : "Route stopped after an error. Direct headphone output is available; see diagnostics below.";
        }
        catch (Exception ex) when (ex is not OutOfMemoryException) { if (!_closing) _state.Text = "Spatial route failed: " + ex.Message; }
        finally
        {
            if (ReferenceEquals(_process, process)) _process = null;
            process.Dispose();
            if (!_closing) _start.IsEnabled = _refresh.IsEnabled = _input.IsEnabled = _output.IsEnabled = _bass.IsEnabled = true;
        }
    }
    private async Task ReadAsync(Process process, bool error)
    {
        var reader = error ? process.StandardError : process.StandardOutput;
        while (await reader.ReadLineAsync() is { } line)
        {
            if (_closing) continue;
            if (error || !line.StartsWith('{')) { _details.Text = line; continue; }
            try
            {
                using var json = JsonDocument.Parse(line); var root = json.RootElement;
                string mode = root.GetProperty("mode").GetString() ?? "unknown";
                bool fresh = root.GetProperty("trackingFresh").GetBoolean();
                _state.Text = mode == "head" ? fresh ? "Head-tracked binaural route is active." : "Head mode requested; tracking unavailable/stale — using fixed orientation."
                    : mode == "fixed" ? "Fixed binaural route is active." : "Spatial processing bypassed; stereo/downmix retains safety headroom.";
                _details.Text = $"Queued {root.GetProperty("queued").GetUInt64()} frames · Discarded {root.GetProperty("discarded").GetUInt64()} · Underruns {root.GetProperty("underruns").GetUInt64()} · Capture gaps {root.GetProperty("captureGaps").GetUInt64()}";
                if (root.TryGetProperty("masterMuted", out var muted) && root.TryGetProperty("masterDb", out var db))
                    _details.Text += muted.GetBoolean() ? "\nWindows input volume: muted" : $"\nWindows input volume: {db.GetSingle():0.0} dB";
                if (root.TryGetProperty("masterReadOk", out var valid) && !valid.GetBoolean())
                    _details.Text += "\nCannot read Windows volume — output silenced.";
            }
            catch (Exception ex) when (ex is JsonException or KeyNotFoundException or InvalidOperationException or FormatException) { _details.Text = "Invalid route telemetry ignored."; }
        }
    }
    private void Send(string command)
    {
        try { if (_process is { HasExited: false }) { _process.StandardInput.WriteLine(command); _process.StandardInput.Flush(); } }
        catch (Exception ex) when (ex is IOException or InvalidOperationException or ObjectDisposedException) { }
    }
    private async Task StopAsync()
    {
        var process = _process; if (process is null) return; Send("q");
        try { var wait = process.WaitForExitAsync(); if (await Task.WhenAny(wait, Task.Delay(3000)) != wait && !process.HasExited) process.Kill(); }
        catch (Exception ex) when (ex is InvalidOperationException or System.ComponentModel.Win32Exception or ObjectDisposedException) { }
    }
}
