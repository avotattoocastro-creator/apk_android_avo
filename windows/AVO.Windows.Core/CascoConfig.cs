using System.Globalization;

namespace Avo.Windows.Core;

/// <summary>
/// Configuración del casco V5 (firmware casco 5.1.0+). Contrato CASCO_CFG v1: blob de 52 B, igual que Android
/// (core/.../casco/CascoConfig.kt), el iPad (ipad/AVOiPad/Core/CascoConfig.swift) y el firmware
/// (firmware/back/V5_0_0_CASCO/src/casco_cfg.cpp). Por USB: «AVO1 CCFG GET | SET &lt;hex&gt; | RESET» → «#AVO1 CCFG &lt;hex&gt;».
/// </summary>
public sealed record CascoConfig
{
    public const int Version = 1;
    public const int BlobLen = 52;

    public static readonly string[] Patterns = ["Alterno", "Fijo", "Giro", "Respiración"];
    public static readonly string[] RingModes = ["Siempre encendido", "Apagado mientras graba", "Apagado (solo avisos)"];
    public static readonly string[] TapActions =
        ["Nada", "Cambiar brillo (25/50/75/100 %)", "Empezar / parar grabación", "Poner una marca", "Ver batería", "Encender / apagar el anillo", "Conectar móvil"];
    public const int TapPair = 6;
    public static readonly string[] ColorNames =
        ["GPS sin datos", "GPS sin posición", "GPS 3D", "GPS RTK float", "GPS RTK fix", "Color acompañante (alterno)", "Cargando",
         "Carga completa", "Encendido", "Apagado", "Base al mantener pulsado"];
    public static readonly int[] DefaultColors =
        [0xFF0000, 0xFF0000, 0x003CFF, 0x003CFF, 0x00FF00, 0x00FF00, 0xFF4600, 0x00FF00, 0x00FF00, 0xFF0000, 0xFFFFFF];

    public int Brightness { get; init; } = 100;
    public int Pattern { get; init; }
    public int SpeedDs { get; init; } = 10;
    public int Ring { get; init; }
    public int Tap1 { get; init; }
    public int Tap2 { get; init; } = 1;
    public int Tap3 { get; init; } = TapPair;
    public int OnHoldMs { get; init; } = 2000;
    public int OffHoldMs { get; init; } = 3000;
    public int AutoOffMin { get; init; }
    public int[] Colors { get; init; } = (int[])DefaultColors.Clone();

    private static int Clamp(int v, int lo, int hi) => v < lo ? lo : (v > hi ? hi : v);

    /// <summary>Corrige igual que el casco: rangos y siempre una forma de conectar un móvil (3 toques).</summary>
    public CascoConfig Sanitized()
    {
        int t1 = Tap1 is >= 0 and <= 6 ? Tap1 : 0, t2 = Tap2 is >= 0 and <= 6 ? Tap2 : 0, t3 = Tap3 is >= 0 and <= 6 ? Tap3 : 0;
        if (t1 != TapPair && t2 != TapPair && t3 != TapPair) t3 = TapPair;
        var colors = new int[DefaultColors.Length];
        for (int i = 0; i < colors.Length; i++) colors[i] = (i < Colors.Length ? Colors[i] : DefaultColors[i]) & 0xFFFFFF;
        return this with
        {
            Brightness = Clamp(Brightness, 5, 100), Pattern = Pattern is >= 0 and <= 3 ? Pattern : 0, SpeedDs = Clamp(SpeedDs, 2, 50),
            Ring = Ring is >= 0 and <= 2 ? Ring : 0, Tap1 = t1, Tap2 = t2, Tap3 = t3, OnHoldMs = Clamp(OnHoldMs, 500, 5000),
            OffHoldMs = Clamp(OffHoldMs, 1000, 8000), AutoOffMin = Clamp(AutoOffMin, 0, 240), Colors = colors,
        };
    }

    public byte[] Encode()
    {
        var c = Sanitized();
        var b = new byte[BlobLen];
        b[0] = Version; b[1] = BlobLen;
        b[2] = (byte)c.Brightness; b[3] = (byte)c.Pattern; b[4] = (byte)c.SpeedDs; b[5] = (byte)c.Ring;
        b[6] = (byte)c.Tap1; b[7] = (byte)c.Tap2; b[8] = (byte)c.Tap3;
        Put16(b, 10, c.OnHoldMs); Put16(b, 12, c.OffHoldMs); Put16(b, 14, c.AutoOffMin);
        for (int i = 0; i < c.Colors.Length; i++)
        {
            b[16 + i * 3] = (byte)(c.Colors[i] >> 16); b[17 + i * 3] = (byte)(c.Colors[i] >> 8); b[18 + i * 3] = (byte)c.Colors[i];
        }
        return b;
    }

    private static void Put16(byte[] b, int o, int v) { b[o] = (byte)v; b[o + 1] = (byte)(v >> 8); }

    /// <summary>null si no es un blob CASCO_CFG; una versión mayor se lee con los campos conocidos.</summary>
    public static CascoConfig? Decode(byte[] b)
    {
        if (b.Length < 49 || b[0] < 1 || b[1] < 49 || b[1] > b.Length) return null;
        var colors = new int[DefaultColors.Length];
        for (int i = 0; i < colors.Length; i++) colors[i] = (b[16 + i * 3] << 16) | (b[17 + i * 3] << 8) | b[18 + i * 3];
        return new CascoConfig
        {
            Brightness = b[2], Pattern = b[3], SpeedDs = b[4], Ring = b[5], Tap1 = b[6], Tap2 = b[7], Tap3 = b[8],
            OnHoldMs = b[10] | (b[11] << 8), OffHoldMs = b[12] | (b[13] << 8), AutoOffMin = b[14] | (b[15] << 8), Colors = colors,
        }.Sanitized();
    }

    public static string Hex(byte[] b) => Convert.ToHexString(b).ToLowerInvariant();

    public static byte[]? Unhex(string s)
    {
        if (s.Length % 2 != 0) return null;
        var b = new byte[s.Length / 2];
        for (int i = 0; i < b.Length; i++)
            if (!byte.TryParse(s.AsSpan(i * 2, 2), NumberStyles.HexNumber, CultureInfo.InvariantCulture, out b[i])) return null;
        return b;
    }

    public bool ContentEquals(CascoConfig o) => Encode().AsSpan().SequenceEqual(o.Encode());
}
