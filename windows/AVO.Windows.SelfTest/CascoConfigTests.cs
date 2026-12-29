using Avo.Windows.Core;

namespace Avo.Windows.SelfTest;

/// <summary>Configuración del casco 5.1.0 (CASCO_CFG v1): mismos vectores que Android y el iPad, y «AVO1 CCFG» por USB.</summary>
internal static class CascoConfigTests
{
    private const string DefaultsHex = "013464000a0000010600d007b80b0000ff0000ff0000003cff003cff00ff0000ff00ff460000ff0000ff00ff0000ffffff000000";
    private const string CustomHex = "01342803070104060200dc0594111e00ff0000ff0000003cff003cff12345600ff00ff460000ff0000ff00ff0000ffffff000000";

    /// <summary>Casco simulado: guarda el blob como el firmware (decodifica, corrige y responde lo guardado).</summary>
    private sealed class SimCasco : IChestLink
    {
        private CascoConfig _cfg = new();
        private readonly Queue<string> _out = new();
        public void WriteLine(string line)
        {
            var t = line.Split(' ');
            if (t.Length >= 3 && t[1] == "CCFG")
            {
                if (t[2] == "SET")
                {
                    var b = t.Length == 4 ? CascoConfig.Unhex(t[3]) : null;
                    var c = b is null ? null : CascoConfig.Decode(b);
                    if (c is null) { _out.Enqueue("#AVO1 ERR CCFG format"); return; }
                    _cfg = c;
                }
                else if (t[2] == "RESET") _cfg = new CascoConfig();
                _out.Enqueue("[AVO CASCO] log antes de la respuesta");
                _out.Enqueue("#AVO1 CCFG " + CascoConfig.Hex(_cfg.Encode()));
            }
            else _out.Enqueue("#AVO1 ERR " + (t.Length > 1 ? t[1] : "?") + " cmd");
        }
        public string? ReadLine(TimeSpan timeout) => _out.Count > 0 ? _out.Dequeue() : null;
        public void Dispose() { }
    }

    private sealed class OldChest : IChestLink
    {
        private bool _asked;
        public void WriteLine(string line) => _asked = true;
        public string? ReadLine(TimeSpan timeout) { if (!_asked) return null; _asked = false; return "#AVO1 ERR CCFG cmd"; }
        public void Dispose() { }
    }

    public static void Run(Action<bool, string> assert)
    {
        assert(CascoConfig.Hex(new CascoConfig().Encode()) == DefaultsHex, "casco: valores de fábrica = mismos bytes que el firmware 5.1.0");
        var colors = (int[])CascoConfig.DefaultColors.Clone();
        colors[4] = 0x123456;
        var custom = new CascoConfig { Brightness = 40, Pattern = 3, SpeedDs = 7, Ring = 1, Tap1 = 4, Tap2 = 6, Tap3 = 2, OnHoldMs = 1500, OffHoldMs = 4500, AutoOffMin = 30, Colors = colors };
        assert(CascoConfig.Hex(custom.Encode()) == CustomHex, "casco: vector compartido con Android y el iPad");
        assert(CascoConfig.Decode(CascoConfig.Unhex(CustomHex)!)!.ContentEquals(custom), "casco: ida y vuelta del blob");
        assert(new CascoConfig { Tap1 = 1, Tap2 = 3, Tap3 = 0 }.Sanitized().Tap3 == CascoConfig.TapPair, "casco: siempre queda «Conectar móvil»");
        var cl = new CascoConfig { Brightness = 0, SpeedDs = 99, OnHoldMs = 100, OffHoldMs = 60000, AutoOffMin = 999 }.Sanitized();
        assert(cl.Brightness == 5 && cl.SpeedDs == 50 && cl.OnHoldMs == 500 && cl.OffHoldMs == 8000 && cl.AutoOffMin == 240, "casco: rangos corregidos como el firmware");
        assert(CascoConfig.Decode(new byte[10]) is null, "casco: blob corto rechazado");

        using var sim = new SimCasco();
        var usb = new ChestUsbClient(sim);
        assert(CascoConfig.Hex(usb.CascoCfg("GET").Encode()) == DefaultsHex, "casco USB: CCFG GET");
        assert(usb.CascoCfg("SET", custom).ContentEquals(custom), "casco USB: CCFG SET devuelve lo guardado");
        assert(usb.CascoCfg("RESET").ContentEquals(new CascoConfig()), "casco USB: CCFG RESET");
        bool rejected = false;
        try { new ChestUsbClient(new OldChest()).CascoCfg("GET"); } catch (ChestUsbException e) { rejected = e.Message.Contains("5.1.0"); }
        assert(rejected, "casco USB: un pecho sin CCFG da un mensaje claro");
    }
}
