using System.Diagnostics;
using System.IO;
using System.Text.Json;
using System.Windows;
using System.Windows.Controls;

namespace LdacConfig;

// Explicit user-mode monitor. Never starts tracking when the settings app opens.
public sealed class HeadTrackingWindow : Window
{
    private readonly TextBlock _state = new() { Text = "Head tracking is off. Audio output is unchanged.", TextWrapping = TextWrapping.Wrap };
    private readonly TextBlock _pose = new() { Text = "Yaw —   Pitch —   Roll —", FontSize = 23, Margin = new Thickness(0, 18, 0, 18) };
    private readonly TextBlock _details = new() { TextWrapping = TextWrapping.Wrap };
    private readonly Button _start = new() { Content = "Start tracking", Padding = new Thickness(12, 6, 12, 6) };
    private Process? _process;
    private bool _closing;

    public HeadTrackingWindow()
    {
        Title = "XM5 head tracking — experimental"; Width = 640; Height = 430;
        MinWidth = 560; MinHeight = 350;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        var panel = new StackPanel { Margin = new Thickness(22) };
        panel.Children.Add(new TextBlock { Text = "Sensor monitor and spatial-pose input", FontSize = 20, Margin = new Thickness(0, 0, 0, 14) });
        panel.Children.Add(_state); panel.Children.Add(_pose); panel.Children.Add(_details);
        var buttons = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 18, 0, 12) };
        _start.Click += async (_, _) => await StartAsync();
        var recenter = new Button { Content = "Recenter", Margin = new Thickness(10, 0, 10, 0), Padding = new Thickness(12, 6, 12, 6) };
        recenter.Click += (_, _) => Send("r");
        var stop = new Button { Content = "Stop", Padding = new Thickness(12, 6, 12, 6) };
        stop.Click += async (_, _) => await StopAsync();
        buttons.Children.Add(_start); buttons.Children.Add(recenter); buttons.Children.Add(stop); panel.Children.Add(buttons);
        panel.Children.Add(new TextBlock { Text = "Face forward before starting. This does not enable a spatial audio effect. Tracking can increase Bluetooth traffic and battery use.", TextWrapping = TextWrapping.Wrap, Opacity = 0.75 });
        Content = new ScrollViewer { Content = panel, VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
        Closed += async (_, _) => { _closing = true; await StopAsync(); };
    }

    private async Task StartAsync()
    {
        if (_process is not null) return;
        string executable = Path.Combine(AppContext.BaseDirectory, "xm5-headtrack.exe");
        if (!File.Exists(executable))
        {
            _state.Text = "Tracking helper is missing. Use a package built with head-tracking support.";
            return;
        }
        _start.IsEnabled = false;
        _state.Text = "Opening the XM5 tracker… No audio settings are changed.";
        var process = new Process { StartInfo = new ProcessStartInfo(executable, "--seconds 0") {
            UseShellExecute = false, CreateNoWindow = true, RedirectStandardInput = true,
            RedirectStandardOutput = true, RedirectStandardError = true
        } };
        _process = process;
        try
        {
            if (!process.Start()) throw new InvalidOperationException("Could not start tracking helper.");
            var output = ReadOutputAsync(process);
            var errors = ReadErrorsAsync(process);
            await process.WaitForExitAsync();
            await Task.WhenAll(output, errors);
            if (!_closing && ReferenceEquals(_process, process))
                _state.Text = process.ExitCode == 0 ? "Head tracking stopped. Audio output is unchanged."
                    : "Tracker unavailable or stopped producing data. Check Windows sensor status; no driver repair was attempted.";
        }
        catch (Exception ex) when (ex is not OutOfMemoryException)
        {
            if (!_closing) _state.Text = "Tracking could not run: " + ex.Message;
        }
        finally
        {
            if (ReferenceEquals(_process, process)) _process = null;
            process.Dispose();
            if (!_closing) _start.IsEnabled = true;
        }
    }

    private async Task ReadOutputAsync(Process process)
    {
        while (await process.StandardOutput.ReadLineAsync() is { } line)
        {
            if (_closing) continue;
            try
            {
                using var json = JsonDocument.Parse(line);
                var root = json.RootElement;
                bool fresh = root.GetProperty("fresh").GetBoolean();
                var angles = root.GetProperty("pose").GetProperty("yprDegrees");
                _pose.Text = $"Yaw {angles[0].GetDouble():F1}°   Pitch {angles[1].GetDouble():F1}°   Roll {angles[2].GetDouble():F1}°";
                _state.Text = fresh ? "Receiving head orientation. Audio output is unchanged." : "Waiting for fresh orientation; spatial pose falls back to center.";
                _details.Text = $"Report age {root.GetProperty("ageMs").GetDouble():F0} ms · Samples {root.GetProperty("accepted").GetUInt64()}";
            }
            catch (Exception ex) when (ex is JsonException or KeyNotFoundException or InvalidOperationException or FormatException)
            { _state.Text = "Invalid tracking telemetry ignored."; }
        }
    }

    private async Task ReadErrorsAsync(Process process)
    {
        // Drain the bounded helper diagnostics without persisting device data.
        while (await process.StandardError.ReadLineAsync() is { } line)
            if (!_closing) _details.Text = line;
    }
    private void Send(string command)
    {
        try { if (_process is { HasExited: false }) { _process.StandardInput.WriteLine(command); _process.StandardInput.Flush(); } }
        catch (Exception ex) when (ex is IOException or InvalidOperationException or ObjectDisposedException) { }
    }
    private async Task StopAsync()
    {
        var process = _process;
        if (process is null) return;
        Send("q");
        try
        {
            // StartAsync owns disposal. Avoid referring to its Process after its
            // completion continuation has disposed it.
            var wait = process.WaitForExitAsync();
            if (await Task.WhenAny(wait, Task.Delay(3000)) != wait && !process.HasExited)
                process.Kill();
        }
        catch (Exception ex) when (ex is InvalidOperationException or System.ComponentModel.Win32Exception or ObjectDisposedException) { }
    }
}
