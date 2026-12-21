import Foundation

/// Modelo óseo con adaptación y reparación (OB2–OB3; motor 2.0.0-dev69, TRAINING 1.28.0, KB-1 1.57.0): bloque
/// «estado.modelo_oseo_b» de «avo-training-analysis». Lo acumulado frente a lo reparado en 28 días y cómo quedaría con
/// distintas opciones de trabajo y descanso. En sombra, INFO y sin calibrar: nunca cambia el estado del caballo ni es una
/// predicción de lesiones. Ficha: equine-intelligence/docs/algoritmos/14_BASE_CIENTIFICA.md §3 septvicies. Sin dato = nil.
struct BoneScenario: Identifiable, Equatable {
    /// SEGUIR_IGUAL | SOLO_CANTER | DESCANSO
    var name: String
    var days: Int
    var index: Double?
    var changePct: Double?
    var id: String { name + "-\(days)" }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        name = J.str(o, "escenario")
        days = J.int(J.num(o, "dias") ?? 0)
        index = KbText.finite(J.num(o, "indice"))
        changePct = KbText.finite(J.num(o, "cambio_pct"))
    }

    var title: String {
        switch name {
        case "SEGUIR_IGUAL": return "Seguir igual \(days) días"
        case "SOLO_CANTER": return "Solo canter \(days) días"
        case "DESCANSO": return "Descanso \(days) días"
        default: return name
        }
    }

    /// «−24 %» frente al índice de hoy.
    var valueText: String {
        guard let c = changePct else { return KbText.noData }
        let r = c.rounded()
        return (r > 0 ? "+" : r < 0 ? "−" : "") + AvoFormat.f(abs(r), 0) + " %"
    }
}

struct BoneWeek: Identifiable, Equatable {
    var number: Int
    var date: String
    var index: Double
    var id: Int { number }
}

struct TrainingBoneModel: Equatable {
    var present: Bool
    var available: Bool
    var validated: Bool
    /// SIN_DATOS | DESACTIVADO | INICIANDO | ACUMULA | EQUILIBRIO | REPARA
    var state: String
    var index: Double?
    var indexMin: Double?
    var indexMax: Double?
    var startForgotten: Bool
    var windowDays: Int
    var sessionDays: Int
    var formed: Double?
    var repaired: Double?
    var ratio: Double?
    var scenarios: [BoneScenario]
    var weeks: [BoneWeek]
    var notes: [String]
    var text: String

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        available = J.bool(o, "disponible")
        validated = J.bool(o, "validado")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATOS" : s
        index = KbText.finite(J.num(o, "indice"))
        indexMin = KbText.finite(J.num(o, "indice_min"))
        indexMax = KbText.finite(J.num(o, "indice_max"))
        startForgotten = J.bool(o, "arranque_olvidado")
        let w = J.obj(o, "ventana")
        windowDays = J.int(J.num(w, "dias") ?? 0)
        sessionDays = J.int(J.num(w, "dias_con_sesion") ?? 0)
        formed = KbText.finite(J.num(w, "formado"))
        repaired = KbText.finite(J.num(w, "reparado"))
        ratio = KbText.finite(J.num(w, "razon"))
        scenarios = J.objs(J.obj(o, "proyeccion"), "escenarios").map { BoneScenario($0) }
        var ws: [BoneWeek] = []
        for (i, p) in J.objs(o, "serie_semanal").enumerated() {
            if let v = KbText.finite(J.num(p, "indice")) { ws.append(BoneWeek(number: i + 1, date: J.str(p, "fecha"), index: v)) }
        }
        weeks = ws
        notes = J.arr(o, "notas").compactMap { $0 as? String }
        text = J.str(o, "texto")
    }

    var stateTitle: String {
        switch state {
        case "ACUMULA": return "Acumula"
        case "EQUILIBRIO": return "En equilibrio"
        case "REPARA": return "Repara"
        case "INICIANDO": return "Pocos días de historia"
        default: return KbText.noData
        }
    }

    /// «0,23 acumulado · 0,13 reparado en 28 días».
    var balanceText: String {
        guard let f = formed, let r = repaired else { return "Hacen falta \(windowDays) días" }
        return AvoFormat.f(f, 2) + " acumulado · " + AvoFormat.f(r, 2) + " reparado en \(windowDays) días"
    }

    /// «0,84–1,14 según el punto de partida».
    var rangeText: String {
        guard let a = indexMin, let b = indexMax else { return KbText.noData }
        return AvoFormat.f(a, 2) + "–" + AvoFormat.f(b, 2) + " según el punto de partida"
    }
}
