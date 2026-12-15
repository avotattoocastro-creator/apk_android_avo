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
    /// SO3 (motor 2.0.0-dev52): peso esperado por la tendencia de crecimiento y desvío frente a ella (nil fuera del tramo).
    var trendKg: Double?
    var trendDevPct: Double?
    var id: String { date + origin }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        date = J.str(o, "fecha")
        kg = KbText.finite(J.num(o, "kg"))
        origin = J.str(o, "origen")
        status = J.str(o, "estado")
        refKg = KbText.finite(J.num(o, "referencia_kg"))
        devPct = KbText.finite(J.num(o, "desvio_pct"))
        trendKg = KbText.finite(J.num(o, "tendencia_kg"))
        trendDevPct = KbText.finite(J.num(o, "desvio_tendencia_pct"))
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

/// SO3 (motor 2.0.0-dev52, TRAINING 1.16.0, KB-1 1.43.0): en potros (≤ 2 años) el último pesaje válido frente a su
/// tendencia propia de crecimiento (recta de 56 días que acaba 7 días antes). Sin calibrar: no cambia el estado.
/// Ficha: equine-intelligence/docs/algoritmos/12_ENTRENAMIENTO.md, §5 terdecies.
struct WeightGrowth: Equatable {
    var present: Bool
    var applies: Bool
    var evaluated: Bool
    var ageYears: Int?
    var reason: String
    var fitPoints: Int
    var slopeKgWeek: Double?
    var slopeClamped: Bool
    var expectedKg: Double?
    var devPct: Double?
    /// NORMAL | AVISO | ALTO | SIN_DATOS
    var grade: String
    /// BAJA | SUBE | ""
    var direction: String
    var mornings: Int

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        applies = J.bool(o, "aplica")
        evaluated = J.bool(o, "evaluado")
        ageYears = J.num(o, "edad_anos").map { J.int($0) }
        reason = J.str(o, "motivo")
        fitPoints = J.int(J.num(J.obj(o, "ajuste"), "pesajes") ?? 0)
        slopeKgWeek = KbText.finite(J.num(o, "pendiente_kg_semana"))
        slopeClamped = J.bool(o, "pendiente_recortada")
        expectedKg = KbText.finite(J.num(o, "esperado_kg"))
        devPct = KbText.finite(J.num(o, "desvio_pct"))
        let g = J.str(o, "grado")
        grade = g.isEmpty ? "SIN_DATOS" : g
        let p = J.obj(o, "persistencia")
        direction = J.str(p, "direccion")
        mornings = J.int(J.num(p, "mananas") ?? 0)
    }

    /// «−2,1 % (esperado 422 kg)» o «sin datos».
    var deviationText: String {
        guard let d = devPct else { return KbText.noData }
        return (d > 0 ? "+" : "") + AvoFormat.f(d, 1) + " %" + (expectedKg.map { " (esperado " + AvoFormat.f($0, 0) + " kg)" } ?? "")
    }

    /// «+3,5 kg/semana» o «sin datos».
    var slopeText: String {
        guard let s = slopeKgWeek else { return KbText.noData }
        return (s > 0 ? "+" : "") + AvoFormat.f(s, 1) + " kg/semana" + (slopeClamped ? " (bajaba: se espera estable)" : "")
    }

    var gradeText: String {
        switch grade {
        case "ALTO": return direction == "SUBE" ? "Muy por encima de su tendencia" : "Muy por debajo de su tendencia"
        case "AVISO": return direction == "SUBE" ? "Por encima de su tendencia" : "Por debajo de su tendencia"
        case "NORMAL": return "Sigue su tendencia"
        default: return KbText.noData
        }
    }
}

/// PE4 (motor 2.0.0-dev63, TRAINING 1.23.0, KB-1 1.51.0): error típico propio del peso con pares de pesajes válidos
/// consecutivos (≤ 2 días, últimos 60 días, ≥ 6 pares): TE = DE de las diferencias / √2 (Hopkins 2000) y cambio mínimo
/// detectable al 95 % (1,96·√2·TE). Si el aviso del 2 % queda por debajo, el aviso está dentro del ruido del caballo.
/// Sin calibrar: no cambia el estado. Ficha: equine-intelligence/docs/algoritmos/12_ENTRENAMIENTO.md, §5 vicies.
struct WeightTypicalError: Equatable {
    var present: Bool
    var evaluated: Bool
    var reason: String
    var pairs: Int
    var teKg: Double?
    var tePct: Double?
    var mdcPct: Double?
    var warnPct: Double?
    /// true: el aviso de PE2 queda dentro del ruido propio; nil sin evaluar.
    var warnInNoise: Bool?

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        evaluated = J.bool(o, "evaluado")
        reason = J.str(o, "motivo")
        pairs = J.int(J.num(o, "pares") ?? 0)
        teKg = KbText.finite(J.num(o, "te_kg"))
        tePct = KbText.finite(J.num(o, "te_pct"))
        mdcPct = KbText.finite(J.num(o, "cambio_minimo_detectable_pct"))
        warnPct = KbText.finite(J.num(o, "aviso_pct"))
        warnInNoise = (o?["aviso_dentro_del_ruido"] as? Bool)
    }

    /// «±0,3 % (1,6 kg)» o «sin datos».
    var valueText: String {
        guard evaluated, let p = tePct else { return KbText.noData }
        return "±" + AvoFormat.f(p, 1) + " %" + (teKg.map { " (" + AvoFormat.f($0, 1) + " kg)" } ?? "")
    }

    /// «Cambio real desde 0,9 % · 7 pares» o el motivo.
    var captionText: String {
        guard evaluated, let m = mdcPct else { return reason.isEmpty ? "Faltan pesajes seguidos" : KbText.sentence(reason) }
        let base = "Cambio real desde " + AvoFormat.f(m, 1) + " % · \(pairs) pares"
        return warnInNoise == true ? base + " · el aviso del " + AvoFormat.f(warnPct ?? 2, 0) + " % queda dentro de la variación" : base
    }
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
    var growth: WeightGrowth
    var typicalError: WeightTypicalError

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
        growth = WeightGrowth(J.obj(o, "crecimiento"))
        typicalError = WeightTypicalError(J.obj(o, "error_tipico"))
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
