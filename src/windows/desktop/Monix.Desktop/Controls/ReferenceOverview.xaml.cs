using System.Windows;
using System.Windows.Controls;
using System.Windows.Media.Media3D;

namespace Monix.Desktop.Controls;

public partial class ReferenceOverview : UserControl
{
    public ReferenceOverview()
    {
        InitializeComponent();
        CrtOverlaySurface.Geometry = CreateCrtSurfaceGeometry(1536, 1024, 0.0125);
    }

    private static MeshGeometry3D CreateCrtSurfaceGeometry(double width, double height, double curvature)
    {
        const int columns = 64;
        const int rows = 44;
        var mesh = new MeshGeometry3D();

        for (var row = 0; row <= rows; row++)
        {
            var v = row / (double)rows;
            var ny = (v - 0.5) * 2.0;
            for (var column = 0; column <= columns; column++)
            {
                var u = column / (double)columns;
                var nx = (u - 0.5) * 2.0;
                var radiusSquared = nx * nx + ny * ny;
                var lensScale = 1.0 + curvature * radiusSquared;

                mesh.Positions.Add(new Point3D(
                    nx * width * 0.5 * lensScale,
                    -ny * height * 0.5 * lensScale,
                    0));
                mesh.TextureCoordinates.Add(new Point(u, v));
            }
        }

        for (var row = 0; row < rows; row++)
        {
            for (var column = 0; column < columns; column++)
            {
                var topLeft = row * (columns + 1) + column;
                var topRight = topLeft + 1;
                var bottomLeft = topLeft + columns + 1;
                var bottomRight = bottomLeft + 1;

                mesh.TriangleIndices.Add(topLeft);
                mesh.TriangleIndices.Add(bottomLeft);
                mesh.TriangleIndices.Add(topRight);

                mesh.TriangleIndices.Add(topRight);
                mesh.TriangleIndices.Add(bottomLeft);
                mesh.TriangleIndices.Add(bottomRight);
            }
        }

        mesh.Freeze();
        return mesh;
    }

    private void Navigate_Click(object sender, RoutedEventArgs e)
    {
        if (sender is FrameworkElement { Tag: string page } &&
            Window.GetWindow(this) is MainWindow window)
        {
            window.NavigateToPage(page);
        }
    }

    private void ViewAllProcesses_Click(object sender, RoutedEventArgs e)
    {
        if (Window.GetWindow(this) is MainWindow window)
            window.NavigateToPage("Processes");
    }

    private void ViewAllEvents_Click(object sender, RoutedEventArgs e)
    {
        if (Window.GetWindow(this) is MainWindow window)
            window.NavigateToPage("WindowsEvents");
    }

    private void Minimize_Click(object sender, RoutedEventArgs e)
    {
        if (Window.GetWindow(this) is MainWindow window)
            window.WindowState = WindowState.Minimized;
    }

    private void Maximize_Click(object sender, RoutedEventArgs e)
    {
        if (Window.GetWindow(this) is MainWindow window)
        {
            window.WindowState = window.WindowState == WindowState.Maximized
                ? WindowState.Normal
                : WindowState.Maximized;
        }
    }

    private void Close_Click(object sender, RoutedEventArgs e)
    {
        if (Window.GetWindow(this) is MainWindow window)
            window.Close();
    }
}
