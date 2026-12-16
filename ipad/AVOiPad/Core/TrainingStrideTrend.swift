import Foundation

/// Tendencia propia de la longitud de zancada por tramos (ZT2; motor 2.0.0-dev64, TRAINING 1.24.0, KB-1 1.52.0): bloque
/// «estado.zancada_tendencia» de «avo-training-analysis». Longitud de zancada por tramos de 200 m (ZT1) al trote y al galope
/// frente a lo habitual del propio caballo a la misma velocidad. INFO y sin calibrar: nunca cambia el estado ni es una
/// predicción de lesiones. Ficha: equine-intelligence/docs/algoritmos/13_TRABAJO_PISTA.md (ZT2). Sin dato = nil.
struct StrideTrendPoint: Identifiable, Equatable {
    var index: Int
    var date: String
    /// Longitud llevada a la velocidad de la última sesión (m).
    var adjusted: Double
    var id: Int { index }
}

struct StrideTrendGait: Identifiable, Equatable {
    /// TROTE | GALOPE
    var gait: String
    /// SIN_DATOS | SIN_LINEA_BASE | DENTRO_DEL_RUIDO | MAS_LARGA | MAS_CORTA | MAS_LARGA_SOSTENIDA | MAS_CORTA_SOSTENIDA
    var state: String
    var lastDate: String
    var length: Double?
    var speed: Double?
    var segments: Int
    var comparables: Int
    var baseline: Double?
    var changeCm: Double?
    var sustainedCm: Double?
    var ownError: Bool
    /// PROPIA | PUBLICADA
    var slopeOrigin: String
    var series: [StrideTrendPoint]
    var id: String { gait }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        gait = J.str(o, "aire")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATOS" : s
        let u = J.obj(o, "ultima")
        lastDate = J.str(u, "fecha")
        length = KbText.finite(J.num(u, "longitud_zancada_m"))
        speed = KbText.finite(J.num(u, "velocidad_m_s"))
        segments = J.int(J.num(u, "tramos") ?? 0)
        comparables = J.int(J.num(o, "comparables") ?? 0)
        baseline = KbText.finite(J.num(o, "linea_base_m"))
        changeCm = KbText.finite(J.num(o, "cambio_cm"))
        sustainedCm = KbText.finite(J.num(J.obj(o, "sostenido"), "cambio_cm"))
        ownError = J.str(o, "te_origen") == "PROPIO"
        slopeOrigin = J.str(J.obj(o, "pendiente"), "origen")
        var pts: [StrideTrendPoint] = []
        for p in J.objs(o, "serie") {
            if let a = KbText.finite(J.num(p, "ajustada_m")) {
                pts.append(StrideTrendPoint(index: pts.count, date: J.str(p, "fecha"), adjusted: a))
            }
        }
        series = pts
    }

    var hasData: Bool { length != nil }

    var title: String { gait == "TROTE" ? "Al trote" : gait == "GALOPE" ? "Al galope" : gait }

    /// «6,29 m».
    var valueText: String { length.map { AvoFormat.f($0, 2) + " m" } ?? KbText.noData }

    var stateText: String {
        switch state {
        case "MAS_CORTA_SOSTENIDA": return "Más corta"
        case "MAS_LARGA_SOSTENIDA": return "Más larga"
        case "MAS_CORTA": return "Más corta una vez"
        case "MAS_LARGA": return "Más larga una vez"
        case "DENTRO_DEL_RUIDO": return "Como siempre"
        case "SIN_LINEA_BASE": return "Pocas sesiones"
        default: return KbText.noData
        }
    }

    /// «Más corta · −20 cm a 15,0 m/s».
    var caption: String {
        guard hasData else { return "Sin tramos de 200 m" }
        let sustained = state == "MAS_CORTA_SOSTENIDA" || state == "MAS_LARGA_SOSTENIDA"
        var t = stateText
        if let c = sustained ? sustainedCm : changeCm {
            let sign = c > 0 ? "+" : c < 0 ? "−" : ""
            t += " · " + sign + AvoFormat.f(abs(c), 0) + " cm"
        }
        if let v = speed { t += (t == stateText ? " · " : " ") + "a " + AvoFormat.f(v, 1) + " m/s" }
        return t
    }
}

struct TrainingStrideTrend: Equatable {
    var present: Bool
    var active: Bool
    var hasData: Bool
    var level: String
    var validated: Bool
    var state: String
    var mainGait: String
    var text: String
    var gaits: [StrideTrendGait]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        active = J.bool(o, "activo")
        hasData = J.bool(o, "disponible")
        let l = J.str(o, "nivel")
        level = l.isEmpty ? "INFO" : l
        validated = J.bool(o, "validado")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATOS" : s
        mainGait = J.str(o, "aire_principal")
        text = J.str(o, "texto")
        gaits = J.objs(o, "aires").map { StrideTrendGait($0) }
    }

    var available: Bool { present && active && hasData }
    var main: StrideTrendGait? { gaits.first { $0.gait == mainGait } }
}
