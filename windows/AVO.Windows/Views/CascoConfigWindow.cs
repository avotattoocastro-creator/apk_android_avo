using System;
using System.Collections.Generic;
using System.IO;
using System.Threading.Tasks;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Shapes;
using Avo.Windows.Core;
using Avo.Windows.ViewModels;

namespace Avo.Windows.Views;

/// <summary>
/// «Configuración del casco» por USB (casco V5, firmware 5.1.0+): brillo, 11 colores, animación, toques, tiempos y
/// apagado automático, con «AVO1 CCFG». Mismo contrato que Android y el iPad (CASCO_CFG v1).
/// </summary>
public sealed class CascoConfigWindow : Window
{
    /// <summary>Mientras está abierta, la descarga automática por USB no abre el puerto.</summary>
    public static bool IsOpen { get; private set; }

    private CascoConfig _cfg = new();
    private bool _loading;
    private readonly TextBlock _status = new() { TextWrapping = TextWrapping.Wrap, Margin = new Thickness(0, 0, 0, 10) };
    private readonly StackPanel _body = new();
    private readonly Slider _bright = MakeSlider(5, 100, 1);
    private readonly TextBlock _brightTxt = new() { Width = 52, TextAlignment = TextAlignment.Right };
    private readonly ComboBox _pattern = new(), _ring = new(), _t1 = new(), _t2 = new(), _t3 = new();
    private readonly Slider _speed = MakeSlider(2, 50, 1), _on = MakeSlider(500, 5000, 100), _off = MakeSlider(1000, 8000, 100), _auto = MakeSlider(0, 240, 5);
    private readonly TextBlock _speedTxt = new(), _onTxt = new(), _offTxt = new(), _autoTxt = new();
    private readonly List<(Rectangle Swatch, TextBox Hex)> _colors = [];
    private readonly List<Button> _buttons = [];

    private static Slider MakeSlider(double min, double max, double step) =>
        new() { Minimum = min, Maximum = max, TickFrequency = step, IsSnapToTickEnabled = true, Width = 320, VerticalAlignment = VerticalAlignment.Center };

    private Brush Res(string key) => (Brush)(TryFindResource(key) ?? Brushes.Gray);

    public CascoConfigWindow()
    {
        Title = "Configuración del casco (USB)";
        Width = 640; Height = 820;
        WindowStartupLocation = WindowStartupLocation.CenterOwner;
        Background = Res("AvoBg");
        Foreground = Res("AvoText");
        foreach (var c in new[] { _pattern, _ring, _t1, _t2, _t3 }) { c.Width = 320; c.Margin = new Thickness(0, 2, 0, 2); }
        foreach (var s in CascoConfig.Patterns) _pattern.Items.Add(s);
        foreach (var s in CascoConfig.RingModes) _ring.Items.Add(s);
        foreach (var cb in new[] { _t1, _t2, _t3 }) foreach (var s in CascoConfig.TapActions) cb.Items.Add(s);

        _body.Children.Add(Section("Brillo de los LED (100 % = máximo seguro del casco)"));
        _body.Children.Add(Row("Brillo", _bright, _brightTxt));
        _body.Children.Add(Section("Colores (#RRGGBB)"));
        for (int i = 0; i < CascoConfig.ColorNames.Length; i++)
        {
            var sw = new Rectangle { Width = 22, Height = 22, RadiusX = 11, RadiusY = 11, Stroke = Res("AvoLine"), Margin = new Thickness(0, 0, 8, 0) };
            var hex = new TextBox { Width = 90, Margin = new Thickness(8, 2, 0, 2) };
            int idx = i;
            hex.TextChanged += (_, _) => { if (!_loading) ColorChanged(idx); };
            _colors.Add((sw, hex));
            var row = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 2, 0, 2) };
            row.Children.Add(sw);
            row.Children.Add(new TextBlock { Text = CascoConfig.ColorNames[i], Width = 220, VerticalAlignment = VerticalAlignment.Center });
            row.Children.Add(hex);
            _body.Children.Add(row);
        }
        _body.Children.Add(Section("Animación del estado"));
        _body.Children.Add(Row("Patrón", _pattern, null));
        _body.Children.Add(Row("Velocidad", _speed, _speedTxt));
        _body.Children.Add(Row("Anillo", _ring, null));
        _body.Children.Add(Section("Toques en el táctil (siempre queda «Conectar móvil» en alguno)"));
        _body.Children.Add(Row("1 toque", _t1, null));
        _body.Children.Add(Row("2 toques", _t2, null));
        _body.Children.Add(Row("3 toques", _t3, null));
        _body.Children.Add(Section("Encendido y apagado"));
        _body.Children.Add(Row("Mantener para encender", _on, _onTxt));
        _body.Children.Add(Row("Mantener para apagar", _off, _offTxt));
        _body.Children.Add(Row("Apagado automático", _auto, _autoTxt));

        foreach (var s in new[] { _bright, _speed, _on, _off, _auto }) s.ValueChanged += (_, _) => { if (!_loading) Collect(); };
        foreach (var c in new[] { _pattern, _ring, _t1, _t2, _t3 }) c.SelectionChanged += (_, _) => { if (!_loading) Collect(); };

        var buttons = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 14, 0, 0) };
        buttons.Children.Add(MakeButton("Leer del casco", "GET", true));
        buttons.Children.Add(MakeButton("Guardar en el casco", "SET", true));
        buttons.Children.Add(MakeButton("Valores de fábrica", "RESET", false));
        _body.Children.Add(buttons);

        var root = new StackPanel { Margin = new Thickness(20) };
        root.Children.Add(new TextBlock { Text = "Conecta el casco por USB-C (cable de datos). La descarga automática se pausa mientras esta ventana está abierta.",
                                          TextWrapping = TextWrapping.Wrap, Foreground = Res("AvoTextDim"), Margin = new Thickness(0, 0, 0, 8) });
        root.Children.Add(_status);
        root.Children.Add(_body);
        Content = new ScrollViewer { Content = root, VerticalScrollBarVisibility = ScrollBarVisibility.Auto };
        ShowCfg(_cfg);
        Loaded += async (_, _) => await RunAsync("GET");
        IsOpen = true;
        Closed += (_, _) => IsOpen = false;
    }

    private Button MakeButton(string text, string action, bool primary)
    {
        var b = new Button { Content = text, Padding = new Thickness(12, 5, 12, 5), Margin = new Thickness(0, 0, 8, 0) };
        if (primary && TryFindResource("AvoPrimaryButton") is Style st && action == "SET") b.Style = st;
        b.Click += async (_, _) =>
        {
            if (action == "RESET" && MessageBox.Show(this, "¿Volver a los valores de fábrica del casco?", "Casco", MessageBoxButton.YesNo) != MessageBoxResult.Yes) return;
            await RunAsync(action);
        };
        _buttons.Add(b);
        return b;
    }

    private TextBlock Section(string t) => new() { Text = t.ToUpperInvariant(), Foreground = Res("AvoRed"), FontWeight = FontWeights.Bold, Margin = new Thickness(0, 14, 0, 4) };

    private static StackPanel Row(string label, FrameworkElement control, TextBlock? value)
    {
        var p = new StackPanel { Orientation = Orientation.Horizontal, Margin = new Thickness(0, 2, 0, 2) };
        p.Children.Add(new TextBlock { Text = label, Width = 170, VerticalAlignment = VerticalAlignment.Center });
        p.Children.Add(control);
        if (value is not null) { value.Margin = new Thickness(10, 0, 0, 0); value.VerticalAlignment = VerticalAlignment.Center; p.Children.Add(value); }
        return p;
    }

    private static Color ToColor(int v) => Color.FromRgb((byte)(v >> 16), (byte)(v >> 8), (byte)v);

    private void ColorChanged(int idx)
    {
        string s = _colors[idx].Hex.Text.Trim().TrimStart('#');
        if (s.Length == 6 && int.TryParse(s, System.Globalization.NumberStyles.HexNumber, null, out int v)) { _colors[idx].Swatch.Fill = new SolidColorBrush(ToColor(v)); Collect(); }
    }

    private void ShowCfg(CascoConfig c)
    {
        _loading = true;
        _bright.Value = c.Brightness; _pattern.SelectedIndex = c.Pattern; _speed.Value = c.SpeedDs; _ring.SelectedIndex = c.Ring;
        _t1.SelectedIndex = c.Tap1; _t2.SelectedIndex = c.Tap2; _t3.SelectedIndex = c.Tap3;
        _on.Value = c.OnHoldMs; _off.Value = c.OffHoldMs; _auto.Value = c.AutoOffMin;
        for (int i = 0; i < _colors.Count; i++) { _colors[i].Hex.Text = "#" + c.Colors[i].ToString("X6"); _colors[i].Swatch.Fill = new SolidColorBrush(ToColor(c.Colors[i])); }
        _loading = false;
        Texts();
    }

    private void Texts()
    {
        _brightTxt.Text = $"{(int)_bright.Value} %";
        _speedTxt.Text = $"{_speed.Value / 10:0.0} s";
        _onTxt.Text = $"{_on.Value / 1000:0.0} s";
        _offTxt.Text = $"{_off.Value / 1000:0.0} s";
        _autoTxt.Text = _auto.Value == 0 ? "Nunca" : $"{(int)_auto.Value} min";
    }

    private void Collect()
    {
        var colors = new int[_colors.Count];
        for (int i = 0; i < colors.Length; i++)
        {
            string s = _colors[i].Hex.Text.Trim().TrimStart('#');
            colors[i] = s.Length == 6 && int.TryParse(s, System.Globalization.NumberStyles.HexNumber, null, out int v) ? v : _cfg.Colors[i];
        }
        _cfg = new CascoConfig
        {
            Brightness = (int)_bright.Value, Pattern = Math.Max(0, _pattern.SelectedIndex), SpeedDs = (int)_speed.Value, Ring = Math.Max(0, _ring.SelectedIndex),
            Tap1 = Math.Max(0, _t1.SelectedIndex), Tap2 = Math.Max(0, _t2.SelectedIndex), Tap3 = Math.Max(0, _t3.SelectedIndex),
            OnHoldMs = (int)_on.Value, OffHoldMs = (int)_off.Value, AutoOffMin = (int)_auto.Value, Colors = colors,
        };
        Texts();
    }

    private async Task RunAsync(string action)
    {
        foreach (var b in _buttons) b.IsEnabled = false;
        _status.Foreground = Res("AvoCyan");
        _status.Text = action == "GET" ? "Leyendo la configuración del casco…" : "Guardando en el casco…";
        var send = _cfg;
        try
        {
            var result = await Task.Run(() =>
            {
                var ports = ChestPortFinder.Find();
                if (ports.Count == 0) throw new InvalidOperationException("No se detecta el casco por USB (VID 303A / PID 1001). Usa un cable USB-C de datos.");
                using var link = new SerialChestLink(ports[0]);
                var client = new ChestUsbClient(link);
                client.Drain();
                var hello = client.Hello();
                var cfg = client.CascoCfg(action, action == "SET" ? send : null);
                return (hello, cfg);
            });
            _cfg = result.cfg;
            ShowCfg(_cfg);
            _status.Text = $"Casco {result.hello.Device[^4..].ToUpperInvariant()} · firmware {result.hello.Firmware}: " +
                           (action == "GET" ? "configuración leída" : action == "SET" ? "guardado" : "valores de fábrica restablecidos");
        }
        catch (Exception ex) when (ex is ChestUsbException or InvalidOperationException or IOException or UnauthorizedAccessException or TimeoutException)
        {
            _status.Foreground = Res("AvoBad");
            _status.Text = ex is UnauthorizedAccessException ? "El puerto USB está ocupado por otro programa (¿AVO Update o un monitor serie?)." : ex.Message;
        }
        finally { foreach (var b in _buttons) b.IsEnabled = true; }
    }
}
