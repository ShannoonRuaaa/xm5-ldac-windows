using System.Windows;

namespace LdacConfig;

public partial class MainWindow : Window
{
    private readonly MainViewModel _vm = new();
    private HeadTrackingWindow? _trackingWindow;
    private SpatialWindow? _spatialWindow;

    public MainWindow()
    {
        InitializeComponent();
        DataContext = _vm;
        // 1160x1000 does not fit a 1366x768 laptop: shrink to the work area, the pages scroll.
        var area = SystemParameters.WorkArea;
        Width = Math.Min(Width, area.Width - 40);
        Height = Math.Min(Height, area.Height - 40);
        MinWidth = Math.Min(MinWidth, Width);
        MinHeight = Math.Min(MinHeight, Height);
        Loaded += async (_, _) => await _vm.RefreshDevicesAsync();
    }

    private async void OnRefresh(object sender, RoutedEventArgs e) => await _vm.RefreshDevicesAsync();
    private void OnAbout(object sender, RoutedEventArgs e) => _vm.Page = Page.About;
    private void OnHeadTracking(object sender, RoutedEventArgs e)
    {
        if (_trackingWindow is not null) { _trackingWindow.Activate(); return; }
        _trackingWindow = new HeadTrackingWindow { Owner = this };
        _trackingWindow.Closed += (_, _) => _trackingWindow = null;
        _trackingWindow.Show();
    }
    private void OnSpatial(object sender, RoutedEventArgs e)
    {
        if (_spatialWindow is not null) { _spatialWindow.Activate(); return; }
        _spatialWindow = new SpatialWindow { Owner = this };
        _spatialWindow.Closed += (_, _) => _spatialWindow = null;
        _spatialWindow.Show();
    }
    private void OnFaq(object sender, RoutedEventArgs e) => _vm.Page = Page.Faq;
    private void OnPreset(object sender, RoutedEventArgs e) => _vm.ApplyPreset();
    private void OnReconnect(object sender, RoutedEventArgs e) => _vm.Reconnect();
}
