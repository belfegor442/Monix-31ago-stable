using System.Runtime.InteropServices;
using System.Windows;
using System.Windows.Input;
using System.Windows.Interop;
using System.Windows.Threading;

namespace Monix.Desktop;

public partial class MainWindow : Window
{
    private const double ReferenceWidth = 1536.0;
    private const double ReferenceHeight = 1024.0;
    private const int WmDpiChanged = 0x02E0;

    [DllImport("user32.dll")]
    private static extern uint GetDpiForWindow(IntPtr hWnd);

    public MainWindow()
    {
        InitializeComponent();
    }

    private void Window_Loaded(object sender, RoutedEventArgs e)
    {
        var handle = new WindowInteropHelper(this).Handle;
        HwndSource.FromHwnd(handle)?.AddHook(WindowProcedureHook);
        ApplyReferenceSize();
    }

    private IntPtr WindowProcedureHook(
        IntPtr hwnd,
        int message,
        IntPtr wParam,
        IntPtr lParam,
        ref bool handled)
    {
        if (message == WmDpiChanged)
        {
            // Let WPF process WM_DPICHANGED first, then preserve the reference's
            // physical pixel dimensions on the destination monitor.
            Dispatcher.BeginInvoke(
                new Action(ApplyReferenceSize),
                DispatcherPriority.ApplicationIdle);
        }

        return IntPtr.Zero;
    }

    private void ApplyReferenceSize()
    {
        if (WindowState != WindowState.Normal)
        {
            return;
        }

        var handle = new WindowInteropHelper(this).Handle;
        var dpi = GetDpiForWindow(handle);
        if (dpi == 0)
        {
            return;
        }

        var scale = dpi / 96.0;
        var targetWidth = ReferenceWidth / scale;
        var targetHeight = ReferenceHeight / scale;

        var widthDelta = Width - targetWidth;
        var heightDelta = Height - targetHeight;

        Width = targetWidth;
        Height = targetHeight;
        Left += widthDelta / 2.0;
        Top += heightDelta / 2.0;
    }

    private void TitleBar_MouseLeftButtonDown(object sender, MouseButtonEventArgs e)
    {
        if (e.LeftButton == MouseButtonState.Pressed)
        {
            DragMove();
        }
    }

    private void Minimize_Click(object sender, RoutedEventArgs e)
    {
        WindowState = WindowState.Minimized;
    }

    private void Maximize_Click(object sender, RoutedEventArgs e)
    {
        WindowState = WindowState == WindowState.Maximized
            ? WindowState.Normal
            : WindowState.Maximized;

        if (WindowState == WindowState.Normal)
        {
            ApplyReferenceSize();
        }
    }

    private void Close_Click(object sender, RoutedEventArgs e)
    {
        Close();
    }
}
