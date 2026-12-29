import Foundation

/// Configuración del casco V5 (firmware casco 5.1.0+). Contrato CASCO_CFG v1: blob de 52 B, igual que
/// core/.../casco/CascoConfig.kt (Android), windows/AVO.Windows.Core/CascoConfig.cs y
/// firmware/back/V5_0_0_CASCO/src/casco_cfg.cpp. Mensaje BLE 0x65: acción 1 leer · 2 escribir + blob · 3 fábrica.
struct CascoConfig: Equatable {
    enum Pattern: Int, CaseIterable, Identifiable {
        case alterno = 0, fijo, giro, respiracion
        var id: Int { rawValue }
        var texto: String { ["Alterno", "Fijo", "Giro", "Respiración"][rawValue] }
    }

    enum RingMode: Int, CaseIterable, Identifiable {
        case siempre = 0, apagadoGrabando, apagado
        var id: Int { rawValue }
        var texto: String { ["Siempre encendido", "Apagado mientras graba", "Apagado (solo avisos)"][rawValue] }
    }

    enum TapAction: Int, CaseIterable, Identifiable {
        case nada = 0, brillo, grabar, marca, bateria, anillo, conectarMovil
        var id: Int { rawValue }
        var texto: String {
            ["Nada", "Cambiar brillo (25/50/75/100 %)", "Empezar / parar grabación", "Poner una marca", "Ver batería",
             "Encender / apagar el anillo", "Conectar móvil"][rawValue]
        }
    }

    enum LedColor: Int, CaseIterable, Identifiable {
        case gpsSinDatos = 0, gpsSinFix, gps3D, gpsFloat, gpsFix, acompanante, cargando, cargada, encendido, apagado, basePulsacion
        var id: Int { rawValue }
        var texto: String {
            ["GPS sin datos", "GPS sin posición", "GPS 3D", "GPS RTK float", "GPS RTK fix", "Color acompañante (alterno)",
             "Cargando", "Carga completa", "Encendido", "Apagado", "Base al mantener pulsado"][rawValue]
        }
        var defaultRGB: Int {
            [0xFF0000, 0xFF0000, 0x003CFF, 0x003CFF, 0x00FF00, 0x00FF00, 0xFF4600, 0x00FF00, 0x00FF00, 0xFF0000, 0xFFFFFF][rawValue]
        }
    }

    static let version: UInt8 = 1
    static let blobLen = 52
    static let actionRead: UInt8 = 1
    static let actionWrite: UInt8 = 2
    static let actionDefaults: UInt8 = 3

    var brightness = 100
    var pattern = Pattern.alterno
    var speedDs = 10
    var ring = RingMode.siempre
    var tap1 = TapAction.nada
    var tap2 = TapAction.brillo
    var tap3 = TapAction.conectarMovil
    var onHoldMs = 2000
    var offHoldMs = 3000
    var autoOffMin = 0
    var colors: [Int] = LedColor.allCases.map { $0.defaultRGB }

    /// Corrige igual que el casco: rangos y siempre una forma de conectar un móvil (3 toques).
    func sanitized() -> CascoConfig {
        var c = self
        c.brightness = min(max(brightness, 5), 100)
        c.speedDs = min(max(speedDs, 2), 50)
        if tap1 != .conectarMovil && tap2 != .conectarMovil && tap3 != .conectarMovil { c.tap3 = .conectarMovil }
        c.onHoldMs = min(max(onHoldMs, 500), 5000)
        c.offHoldMs = min(max(offHoldMs, 1000), 8000)
        c.autoOffMin = min(max(autoOffMin, 0), 240)
        c.colors = (0..<LedColor.allCases.count).map { i in (i < colors.count ? colors[i] : LedColor.allCases[i].defaultRGB) & 0xFFFFFF }
        return c
    }

    func encode() -> [UInt8] {
        let c = sanitized()
        var b = [UInt8](repeating: 0, count: CascoConfig.blobLen)
        b[0] = CascoConfig.version; b[1] = UInt8(CascoConfig.blobLen)
        b[2] = UInt8(c.brightness); b[3] = UInt8(c.pattern.rawValue); b[4] = UInt8(c.speedDs); b[5] = UInt8(c.ring.rawValue)
        b[6] = UInt8(c.tap1.rawValue); b[7] = UInt8(c.tap2.rawValue); b[8] = UInt8(c.tap3.rawValue)
        func put16(_ o: Int, _ v: Int) { b[o] = UInt8(v & 0xFF); b[o + 1] = UInt8((v >> 8) & 0xFF) }
        put16(10, c.onHoldMs); put16(12, c.offHoldMs); put16(14, c.autoOffMin)
        for (i, rgb) in c.colors.enumerated() {
            b[16 + i * 3] = UInt8((rgb >> 16) & 0xFF); b[17 + i * 3] = UInt8((rgb >> 8) & 0xFF); b[18 + i * 3] = UInt8(rgb & 0xFF)
        }
        return b
    }

    /// nil si no es un blob CASCO_CFG; una versión mayor se lee con los campos conocidos.
    static func decode(_ b: [UInt8]) -> CascoConfig? {
        guard b.count >= 49, b[0] >= 1, b[1] >= 49, Int(b[1]) <= b.count else { return nil }
        func u16(_ o: Int) -> Int { Int(b[o]) | (Int(b[o + 1]) << 8) }
        var c = CascoConfig()
        c.brightness = Int(b[2])
        c.pattern = Pattern(rawValue: Int(b[3])) ?? .alterno
        c.speedDs = Int(b[4])
        c.ring = RingMode(rawValue: Int(b[5])) ?? .siempre
        c.tap1 = TapAction(rawValue: Int(b[6])) ?? .nada
        c.tap2 = TapAction(rawValue: Int(b[7])) ?? .nada
        c.tap3 = TapAction(rawValue: Int(b[8])) ?? .nada
        c.onHoldMs = u16(10); c.offHoldMs = u16(12); c.autoOffMin = u16(14)
        c.colors = (0..<LedColor.allCases.count).map { i in (Int(b[16 + i * 3]) << 16) | (Int(b[17 + i * 3]) << 8) | Int(b[18 + i * 3]) }
        return c.sanitized()
    }

    static func readRequest() -> [UInt8] { [actionRead] }
    static func defaultsRequest() -> [UInt8] { [actionDefaults] }
    static func writeRequest(_ c: CascoConfig) -> [UInt8] { [actionWrite] + c.encode() }

    static func hex(_ b: [UInt8]) -> String { b.map { String(format: "%02x", $0) }.joined() }
    static func unhex(_ s: String) -> [UInt8]? {
        guard s.count % 2 == 0 else { return nil }
        var out: [UInt8] = []
        var i = s.startIndex
        while i < s.endIndex {
            let j = s.index(i, offsetBy: 2)
            guard let v = UInt8(s[i..<j], radix: 16) else { return nil }
            out.append(v); i = j
        }
        return out
    }
}

extension AvoClient {
    /// CASCO_CFG (0x65). Devuelve la respuesta completa (UNKNOWN_TYPE = no es un casco 5.1.0+).
    func cascoConfig(_ req: [UInt8]) async throws -> BleMessage {
        try await request(.cascoCfg, req, stateChanging: req.first != CascoConfig.actionRead, timeoutMs: 5000)
    }
}
