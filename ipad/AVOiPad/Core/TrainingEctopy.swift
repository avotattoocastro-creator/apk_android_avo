import Foundation

/// Latidos adelantados por fase en la historia (EC1; motor 2.0.0-dev58, TRAINING 1.21.0, KB-1 1.48.0): bloque
/// «estado.ectopia» de «avo-training-analysis». Candidatos por 1000 latidos en la recuperación (lectura más fiable) y en
/// el galope (lectura poco fiable) frente a lo habitual en el propio caballo. INFO y sin calibrar: nunca cambia el estado
/// ni es un diagnóstico. Ficha: equine-intelligence/docs/algoritmos/15_ECG_V200.md, § 6 bis. Sin dato = nil.
struct EctopyPoint: Identifiable, Equatable {
    var index: Int
    var per1000: Double
    var id: Int { index }
}

struct EctopyGroup: Identifiable, Equatable {
    /// RECUPERACION | MAXIMA
    var group: String
    /// MEDIA_ALTA | BAJA
    var reliability: String
    /// SIN_DATOS | SIN_LINEA_BASE | HABITUAL | POR_ENCIMA | REPETIDO
    var state: String
    var lastDate: String
    var beats: Int?
    var candidates: Int?
    var per1000: Double?
    var baselinePer1000: Double?
    var baselineSessions: Int
    var expected: Double?
    var recentSessions: Int
    var recentAbove: Int
    var recentComplex: Int
    var series: [EctopyPoint]
    var id: String { group }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        group = J.str(o, "grupo")
        reliability = J.str(o, "fiabilidad_lectura")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATOS" : s
        let u = J.obj(o, "ultima")
        lastDate = J.str(u, "fecha")
        beats = J.num(u, "latidos").map { J.int($0) }
        candidates = J.num(u, "candidatos").map { J.int($0) }
        per1000 = KbText.finite(J.num(u, "por_1000_latidos"))
        let b = J.obj(o, "linea_base")
        baselinePer1000 = KbText.finite(J.num(b, "por_1000_latidos"))
        baselineSessions = J.int(J.num(b, "sesiones") ?? 0)
        expected = KbText.finite(J.num(o, "esperados"))
        let r = J.obj(o, "recientes")
        recentSessions = J.int(J.num(r, "sesiones") ?? 0)
        recentAbove = J.int(J.num(r, "por_encima") ?? 0)
        recentComplex = J.int(J.num(r, "con_complejos") ?? 0)
        var pts: [EctopyPoint] = []
        for p in J.objs(o, "serie") {
            if let v = KbText.finite(J.num(p, "por_1000_latidos")) { pts.append(EctopyPoint(index: pts.count, per1000: v)) }
        }
        series = pts
    }

    var hasData: Bool { per1000 != nil }

    var title: String { group == "MAXIMA" ? "En el galope" : "Tras el trabajo" }

    /// «8 por 1000 latidos».
    var valueText: String { per1000.map { AvoFormat.f($0, 1) + " por 1000 latidos" } ?? KbText.noData }

    var stateText: String {
        switch state {
        case "REPETIDO": return "Más de lo habitual, repetido"
        case "POR_ENCIMA": return "Más de lo habitual una vez"
        case "HABITUAL": return "Como siempre"
        case "SIN_LINEA_BASE": return "Pocas sesiones"
        default: return KbText.noData
        }
    }

    /// «Más de lo habitual, repetido · suele 2,9» (y «lectura poco fiable» en el galope).
    var caption: String {
        guard hasData else { return group == "MAXIMA" ? "Sin galope con pulso legible" : "Sin recuperación grabada" }
        var t = stateText
        if let b = baselinePer1000 { t += " · suele " + AvoFormat.f(b, 1) }
        if group == "MAXIMA" { t += " · lectura poco fiable" }
        return t
    }

    var flagged: Bool { state == "REPETIDO" || state == "POR_ENCIMA" }
}

struct TrainingEctopy: Equatable {
    var present: Bool
    var active: Bool
    var hasData: Bool
    var level: String
    var validated: Bool
    var changesState: Bool
    var state: String
    var text: String
    var groups: [EctopyGroup]
    var notes: [String]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        active = J.bool(o, "activo")
        hasData = J.bool(o, "disponible")
        let l = J.str(o, "nivel")
        level = l.isEmpty ? "INFO" : l
        validated = J.bool(o, "validado")
        changesState = J.bool(o, "cambia_estado")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATOS" : s
        text = J.str(o, "texto")
        groups = J.objs(o, "grupos").map { EctopyGroup($0) }
        notes = ((o?["notas"] as? [Any]) ?? []).compactMap { $0 as? String }
    }

    var available: Bool { present && active && hasData }
    var recovery: EctopyGroup? { groups.first { $0.group == "RECUPERACION" } }
    var gallop: EctopyGroup? { groups.first { $0.group == "MAXIMA" } }
}
