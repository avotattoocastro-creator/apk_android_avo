import Foundation

/// Peso corporal en la historia (motor 2.0.0-dev43, TRAINING 1.8.0, KB-1 1.35.0): bloque «estado.peso» de
/// «avo-training-analysis» con PE1 (solo pesajes matinales en ayunas y nunca < 12 h tras un trabajo rápido), PE2 (desvío
/// frente a la mediana propia de 7 días que persiste ≥ 3 mañanas: AVISO ≥ 2 %, ALTO ≥ 4 %), PE3 (gracia de 3 días tras un
/// transporte) y SO1 (coincidencia con A9). Sin calibrar: no cambia el estado del caballo y no es un diagnóstico.
/// Ficha: equine-intelligence/docs/algoritmos/12_ENTRENAMIENTO.md, §5 septies. Sin dato = nil.
struct WeightPoint: Identifiable, Equatable {
    var date: String
    var kg: Double?
    var origin: String
    /// VALIDO | NO_MATINAL | TRAS_RAPIDO | GRACIA_TRANSPORTE
    var status: String
    var refKg: Double?
    var devPct: Double?
    var id: String { date + origin }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        date = J.str(o, "fecha")
        kg = KbText.finite(J.num(o, "kg"))
        origin = J.str(o, "origen")
        status = J.str(o, "estado")
        refKg = KbText.finite(J.num(o, "referencia_kg"))
        devPct = KbText.finite(J.num(o, "desvio_pct"))
    }

    static func statusTitle(_ code: String) -> String {
        switch code {
        case "VALIDO": return "Válido"
        case "NO_MATINAL": return "No matinal"
        case "TRAS_RAPIDO": return "Tras un rápido"
        case "GRACIA_TRANSPORTE": return "Tras transporte"
        default: return KbText.noData
        }
    }
}

struct WeightTransportInfo: Identifiable, Equatable {
    var date: String
    var hours: Double?
    var expectedPct: Double?
    var expectedKg: Double?
    var firstDevPct: Double?
    var id: String { date }

    /// «4 h · esperada 2,0 % (10 kg) · observada −1,5 %».
    var text: String {
        var p: [String] = [hours.map { AvoFormat.f($0, 1) + " h" } ?? KbText.noData]
        if let e = expectedPct { p.append("esperada " + AvoFormat.f(e, 1) + " %" + (expectedKg.map { " (" + AvoFormat.f($0, 0) + " kg)" } ?? "")) }
        if let o = firstDevPct { p.append("observada " + AvoFormat.f(o, 1) + " %") }
        return p.joined(separator: " · ")
    }
}

struct WeightMark: Identifiable, Equatable {
    var date: String
    var rule: String
    var level: String
    var text: String
    var evidence: String
    var id: String { date + rule + text }
}

struct TrainingBodyWeight: Equatable {
    var present: Bool
    var available: Bool
    var level: String
    var validated: Bool
    var changesState: Bool
    var reason: String
    var refKg: Double?
    var lastDate: String
    var lastKg: Double?
    var lastDevPct: Double?
    /// NORMAL | AVISO | ALTO | SIN_DATOS
    var grade: String
    /// BAJA | SUBE | ""
    var direction: String
    var mornings: Int
    var since: String
    var coincidesA9: Bool
    var valid: Int
    var excluded: Int
    var series: [WeightPoint]
    var transports: [WeightTransportInfo]
    var marks: [WeightMark]
    var notes: [String]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        available = J.bool(o, "disponible")
        let l = J.str(o, "nivel")
        level = l.isEmpty ? "INFO" : l
        validated = J.bool(o, "validado")
        changesState = J.bool(o, "cambia_estado")
        reason = J.str(o, "motivo")
        refKg = KbText.finite(J.num(o, "referencia_kg"))
        let u = J.obj(o, "ultimo")
        lastDate = J.str(u, "fecha")
        lastKg = KbText.finite(J.num(u, "kg"))
        lastDevPct = KbText.finite(J.num(u, "desvio_pct"))
        let g = J.str(o, "grado")
        grade = g.isEmpty ? "SIN_DATOS" : g
        let p = J.obj(o, "persistencia")
        direction = J.str(p, "direccion")
        mornings = J.int(J.num(p, "mananas") ?? 0)
        since = J.str(p, "desde")
        coincidesA9 = J.bool(o, "coincide_a9")
        valid = J.int(J.num(o, "pesajes_validos") ?? 0)
        excluded = J.int(J.num(o, "pesajes_excluidos") ?? 0)
        series = J.objs(o, "serie").map { WeightPoint($0) }
        transports = J.objs(o, "transportes").map {
            WeightTransportInfo(date: J.str($0, "fecha"), hours: KbText.finite(J.num($0, "horas")),
                                expectedPct: KbText.finite(J.num($0, "perdida_esperada_pct")),
                                expectedKg: KbText.finite(J.num($0, "perdida_esperada_kg")),
                                firstDevPct: KbText.finite(J.num($0, "primer_pesaje_desvio_pct")))
        }
        marks = J.objs(o, "marcas").map {
            WeightMark(date: J.str($0, "fecha"), rule: J.str($0, "regla"), level: J.str($0, "nivel"),
                       text: J.str($0, "texto"), evidence: J.str($0, "evidencia"))
        }
        notes = J.arr(o, "notas").compactMap { $0 as? String }
    }

    /// «488 kg» o «sin datos».
    var lastText: String { lastKg.map { AvoFormat.f($0, 0) + " kg" } ?? KbText.noData }

    /// «−2,4 % frente a 500 kg» o «sin datos».
    var deviationText: String {
        guard let d = lastDevPct else { return KbText.noData }
        return (d > 0 ? "+" : "") + AvoFormat.f(d, 1) + " %"
    }

    var gradeText: String {
        switch grade {
        case "ALTO": return direction == "SUBE" ? "Subida alta" : "Bajada alta"
        case "AVISO": return direction == "SUBE" ? "Subida" : "Bajada"
        case "NORMAL": return "Estable"
        default: return KbText.noData
        }
    }

    /// «3 mañanas seguidas» o «sin persistencia».
    var persistenceText: String {
        direction.isEmpty ? "Sin persistencia" : (mornings == 1 ? "1 mañana" : "\(mornings) mañanas seguidas")
    }
}
