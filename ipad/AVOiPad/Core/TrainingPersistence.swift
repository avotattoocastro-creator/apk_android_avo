import Foundation

/// Persistencia de las alertas de zancada y velocidad final (NV1) y señales coincidentes de sobrecarga (SO1) en la
/// historia (motor 2.0.0-dev51, TRAINING 1.15.0, KB-1 1.42.0): bloque «estado.persistencia» de «avo-training-analysis».
/// A7/A8 solo suben el estado si la caída se repite en las 3 últimas sesiones comparables seguidas. Sin calibrar:
/// informativo, no es una predicción. Ficha: equine-intelligence/docs/algoritmos/12_ENTRENAMIENTO.md, §5 duodecies.
struct TrainingPersistenceMetric: Equatable {
    /// A7 | A8
    var rule: String
    /// zancada_v1_m | zancada_v2_m | v_ultimos_600m
    var metric: String
    var value: Double?
    var baseline: Double?
    var threshold: Double?
    var window: Int
    var below: Int?
    var streak: Int?
    var missing: Int?
    var persistent: Bool
    /// PERSISTENTE | PARCIAL | SIN_CAIDA | SIN_LINEA_BASE | SIN_DATO
    var state: String

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        rule = J.str(o, "regla")
        metric = J.str(o, "metrica")
        value = KbText.finite(J.num(o, "valor"))
        baseline = KbText.finite(J.num(o, "linea_base"))
        threshold = KbText.finite(J.num(o, "umbral"))
        window = J.int(J.num(o, "ventana") ?? 0)
        below = J.num(o, "bajo_umbral").map { J.int($0) }
        streak = J.num(o, "racha").map { J.int($0) }
        missing = J.num(o, "faltan").map { J.int($0) }
        persistent = J.bool(o, "persistente")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATO" : s
    }

    var name: String {
        switch metric {
        case "zancada_v1_m": return "Zancada (1.ª velocidad)"
        case "zancada_v2_m": return "Zancada (2.ª velocidad)"
        case "v_ultimos_600m": return "Últimos 600 m"
        default: return metric
        }
    }

    var unit: String { rule == "A8" ? " m/s" : " m" }

    /// «6,22 m · habitual 6,41 m».
    var valueText: String {
        guard let v = value else { return KbText.noData }
        let d = 2
        var t = AvoFormat.f(v, d) + unit
        if let b = baseline { t += " · habitual " + AvoFormat.f(b, d) + unit }
        return t
    }

    /// «2 de 3 seguidas: falta 1».
    var streakText: String {
        switch state {
        case "PERSISTENTE": return "Se repite en las \(window) últimas"
        case "SIN_CAIDA": return "Sin bajada"
        case "SIN_LINEA_BASE": return "Pocas sesiones comparables"
        case "SIN_DATO": return KbText.noData
        default:
            let r = streak ?? 0, f = missing ?? 0
            return "\(r) de \(window) seguidas: " + (f == 1 ? "falta 1" : "faltan \(f)")
        }
    }
}

struct TrainingPersistence: Equatable {
    var present: Bool
    var active: Bool
    var level: String
    var validated: Bool
    var sessionDate: String
    var metrics: [TrainingPersistenceMetric]
    var signals: Int
    var a9: Bool
    var weight: Bool
    /// nil si la señal de comportamiento está desactivada
    var behaviour: Bool?
    var behaviourSessions: Int
    var marks: [String]
    var coincide: Bool
    var so1Text: String
    var notes: [String]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        active = J.bool(o, "activa")
        let l = J.str(o, "nivel")
        level = l.isEmpty ? "INFO" : l
        validated = J.bool(o, "validado")
        sessionDate = J.str(o, "fecha")
        metrics = J.objs(o, "metricas").map { TrainingPersistenceMetric($0) }
        let so = J.obj(o, "so1")
        signals = J.int(J.num(so, "senales") ?? 0)
        a9 = J.bool(so, "a9")
        weight = J.bool(so, "peso")
        let cb: Any? = so?["comportamiento"]
        behaviour = (cb as? NSNumber) == nil ? nil : J.bool(so, "comportamiento")
        behaviourSessions = J.int(J.num(so, "sesiones_comportamiento") ?? 0)
        marks = J.arr(so, "anotaciones").compactMap { $0 as? String }
        coincide = J.bool(so, "coinciden")
        so1Text = J.str(so, "texto")
        notes = J.arr(o, "notas").compactMap { $0 as? String }
    }

    var available: Bool { present && (!metrics.isEmpty || signals > 0 || behaviourSessions > 0) }

    /// «1 de 3 señales» (pérdida de forma, peso y comportamiento).
    var signalsText: String { "\(signals) de 3 señales" }

    var signalsCaption: String {
        var v: [String] = []
        if a9 { v.append("forma") }
        if weight { v.append("peso") }
        if behaviour == true { v.append("comportamiento") }
        if v.isEmpty { return behaviourSessions > 0 ? "\(behaviourSessions) anotación de comportamiento en 14 días" : "ninguna coincide" }
        return v.joined(separator: " · ")
    }
}
