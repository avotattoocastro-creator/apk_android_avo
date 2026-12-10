import Foundation

/// Coste cardíaco a velocidad submáxima en la historia (CC1; motor 2.0.0-dev56, TRAINING 1.19.0, KB-1 1.46.0): bloque
/// «estado.coste_cardiaco» de «avo-training-analysis». Latidos por km al trote, a canter y a galope medio frente a lo
/// habitual del propio caballo a la misma velocidad. INFO y sin calibrar: nunca cambia el estado ni es un diagnóstico.
/// Ficha: equine-intelligence/docs/algoritmos/15_ECG_V200.md, § 7 quinquies. Sin dato = nil.
struct CardiacCostPoint: Identifiable, Equatable {
    var index: Int
    var date: String
    /// Latidos por km llevados a la velocidad de la última sesión.
    var adjusted: Double
    var id: Int { index }
}

struct CardiacCostBand: Identifiable, Equatable {
    /// TROTE | CANTER | GALOPE_MEDIO
    var band: String
    /// SIN_DATOS | SIN_LINEA_BASE | DENTRO_DEL_RUIDO | SUBE | BAJA | SUBE_SOSTENIDO | MEJORA_SOSTENIDA
    var state: String
    var lastDate: String
    var beatsPerKm: Double?
    var speed: Double?
    var comparables: Int
    var baseline: Double?
    var changeBpm: Double?
    var sustainedBpm: Double?
    var ownError: Bool
    var series: [CardiacCostPoint]
    var id: String { band }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        band = J.str(o, "banda")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATOS" : s
        let u = J.obj(o, "ultima")
        lastDate = J.str(u, "fecha")
        beatsPerKm = KbText.finite(J.num(u, "latidos_por_km"))
        speed = KbText.finite(J.num(u, "velocidad_media_m_s"))
        comparables = J.int(J.num(o, "comparables") ?? 0)
        baseline = KbText.finite(J.num(o, "linea_base_latidos_por_km"))
        changeBpm = KbText.finite(J.num(o, "cambio_lpm"))
        sustainedBpm = KbText.finite(J.num(J.obj(o, "sostenido"), "cambio_lpm"))
        ownError = J.str(o, "te_origen") == "PROPIO"
        var pts: [CardiacCostPoint] = []
        for p in J.objs(o, "serie") {
            if let a = KbText.finite(J.num(p, "ajustado_latidos_por_km")) {
                pts.append(CardiacCostPoint(index: pts.count, date: J.str(p, "fecha"), adjusted: a))
            }
        }
        series = pts
    }

    var hasData: Bool { beatsPerKm != nil }

    var title: String {
        switch band {
        case "TROTE": return "Al trote"
        case "CANTER": return "A canter"
        case "GALOPE_MEDIO": return "A galope medio"
        default: return band
        }
    }

    /// «281 latidos/km».
    var valueText: String { beatsPerKm.map { AvoFormat.f($0, 0) + " latidos/km" } ?? KbText.noData }

    var stateText: String {
        switch state {
        case "MEJORA_SOSTENIDA": return "Le cuesta menos"
        case "SUBE_SOSTENIDO": return "Le cuesta más"
        case "SUBE": return "Más alto una vez"
        case "BAJA": return "Más bajo una vez"
        case "DENTRO_DEL_RUIDO": return "Como siempre"
        case "SIN_LINEA_BASE": return "Pocas sesiones"
        default: return KbText.noData
        }
    }

    /// «Le cuesta menos · −14 lpm a 8,0 m/s».
    var caption: String {
        guard hasData else { return "Sin tramo estable" }
        let sustained = state == "MEJORA_SOSTENIDA" || state == "SUBE_SOSTENIDO"
        var t = stateText
        if let c = sustained ? sustainedBpm : changeBpm {
            let sign = c > 0 ? "+" : c < 0 ? "−" : ""
            t += " · " + sign + AvoFormat.f(abs(c), 0) + " lpm"
        }
        if let v = speed { t += (t == stateText ? " · " : " ") + "a " + AvoFormat.f(v, 1) + " m/s" }
        return t
    }
}

struct TrainingCardiacCost: Equatable {
    var present: Bool
    var active: Bool
    var hasData: Bool
    var level: String
    var validated: Bool
    var state: String
    var mainBand: String
    var text: String
    var bands: [CardiacCostBand]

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
        mainBand = J.str(o, "banda_principal")
        text = J.str(o, "texto")
        bands = J.objs(o, "bandas").map { CardiacCostBand($0) }
    }

    var available: Bool { present && active && hasData }
    var main: CardiacCostBand? { bands.first { $0.band == mainBand } }
}
