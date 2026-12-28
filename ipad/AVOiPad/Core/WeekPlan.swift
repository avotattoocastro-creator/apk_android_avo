import Foundation

/// Capa 2 del planificador semanal (motor 2.0.0-dev35, KB-1 1.31.0): propuesta orientativa de la semana siguiente del
/// bloque «estado.planificador.semana_siguiente» de «avo-training-analysis» (P1, P2, P4–P7, RT1–RT3 y DM1–DM4).
/// Sin calibrar: nunca cambia el estado del caballo ni es una predicción; el entrenador decide.
/// Ficha: equine-intelligence/docs/algoritmos/12_ENTRENAMIENTO.md §5 ter. Los campos sin dato quedan nil.
struct WeekPlanDay: Identifiable, Equatable {
    var date: String
    /// RAPIDO | LENTO | SUAVE | LIBRE | CARRERA
    var type: String
    var reason: String
    var fastMaxM: Double?
    var rules: [String]
    /// Día ya pasado de la semana: lo realizado según las sesiones (motor 2.0.0-dev37), no una propuesta.
    var done: Bool
    /// Metros de galope rápido hechos ese día (días pasados con datos de carga; motor 2.0.0-dev38).
    var doneFastM: Double?
    /// Capa 3 (motor 2.0.0-dev59): por qué ese día, con los números, y etiquetas de evidencia de sus reglas. Vacío en
    /// los días realizados y en motores anteriores.
    var why: String
    var evidence: String
    /// Días desde el último rápido o carrera anterior (nil: ninguno o motor anterior).
    var daysSinceHard: Int?
    var id: String { date }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        date = J.str(o, "fecha")
        type = J.str(o, "tipo")
        reason = J.str(o, "motivo")
        fastMaxM = KbText.finite(J.num(o, "rapido_max_m"))
        rules = J.arr(o, "reglas").compactMap { $0 as? String }
        done = J.bool(o, "realizado")
        doneFastM = KbText.finite(J.num(o, "rapido_hecho_m"))
        why = J.str(o, "por_que")
        evidence = J.str(o, "evidencia")
        daysSinceHard = J.num(o, "dias_desde_esfuerzo").map { J.int($0) }
    }

    init(date: String, type: String, reason: String, fastMaxM: Double?, rules: [String]) {
        self.date = date
        self.type = type
        self.reason = reason
        self.fastMaxM = fastMaxM
        self.rules = rules
        self.done = false
        self.doneFastM = nil
        self.why = ""
        self.evidence = ""
        self.daysSinceHard = nil
    }

    var typeText: String { WeekPlan.typeTitle(type) }
}

struct WeekPlanNote: Identifiable, Equatable {
    var rule: String
    var text: String
    var evidence: String
    var id: String { rule + "|" + text }
}

struct WeekPlan: Equatable {
    var present: Bool
    var available: Bool
    var reason: String
    var from: String
    var to: String
    /// NORMAL | POTRO_2_ANOS | REINCORPORACION_LENTA | REINCORPORACION_RAPIDO
    var phase: String
    var limited: Bool
    var ageYears: Int?
    var ageOrigin: String
    var fastTarget: Int
    var fastPlanned: Int
    /// Rápidos ya hechos en los días pasados de la semana (semana natural, motor 2.0.0-dev37).
    var fastDone: Int
    var calendarWeek: Bool
    /// Primer día planificado (AAAA-MM-DD): hoy si aún no hay sesión, si no mañana.
    var planFrom: String
    var fastRefM: Double?
    var fastMaxM: Double?
    var p5MeanM: Double?
    var p5P75M: Double?
    var daysSinceBreak: Int?
    var days: [WeekPlanDay]
    var notes: [WeekPlanNote]
    var validated: Bool
    var note: String
    /// Capa 3 (motor 2.0.0-dev59): confianza, proyección de A1/A2 con la semana propuesta y guarda de la V200.
    var explanation: WeekPlanExplanation
    /// EX10 (motor 2.0.0-dev77): propuesto frente a hecho en las semanas cerradas; `present` false con motores anteriores.
    var adherence: WeekPlanAdherence

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        available = J.bool(o, "disponible")
        reason = J.str(o, "motivo")
        from = J.str(o, "desde")
        to = J.str(o, "hasta")
        phase = J.str(o, "fase")
        limited = J.bool(o, "limitada")
        ageYears = J.num(o, "edad_anos").map { J.int($0) }
        ageOrigin = J.str(o, "edad_origen")
        fastTarget = J.int(J.num(o, "rapidos_objetivo") ?? 0)
        fastPlanned = J.int(J.num(o, "rapidos_propuestos") ?? 0)
        fastDone = J.int(J.num(o, "rapidos_hechos") ?? 0)
        calendarWeek = J.bool(o, "semana_calendario")
        planFrom = J.str(o, "planifica_desde")
        fastRefM = KbText.finite(J.num(o, "rapido_ref_m"))
        fastMaxM = KbText.finite(J.num(o, "rapido_max_m"))
        p5MeanM = KbText.finite(J.num(o, "p5_media_60d_m"))
        p5P75M = KbText.finite(J.num(o, "p5_p75_m"))
        daysSinceBreak = J.num(o, "dias_desde_descanso").map { J.int($0) }
        days = J.objs(o, "dias").map { WeekPlanDay($0) }
        notes = J.objs(o, "pautas").map { WeekPlanNote(rule: J.str($0, "regla"), text: J.str($0, "texto"), evidence: J.str($0, "evidencia")) }
        validated = J.bool(o, "validado")
        note = J.str(o, "nota")
        explanation = WeekPlanExplanation(J.obj(o, "explicacion"))
        adherence = WeekPlanAdherence(J.obj(o, "cumplimiento"))
    }

    var phaseText: String {
        switch phase {
        case "NORMAL": return "Semana normal"
        case "POTRO_2_ANOS": return "Potro de 2 años"
        case "REINCORPORACION_LENTA": return "Vuelta al trabajo: fase lenta"
        case "REINCORPORACION_RAPIDO": return "Vuelta al trabajo rápido"
        default: return phase.isEmpty ? KbText.noData : phase
        }
    }

    /// «2 de 2 rápidos» (hechos + propuestos) o «1 de 2 rápidos (no caben más)».
    var fastText: String {
        let total: Int = fastDone + fastPlanned
        let base: String = "\(total) de \(fastTarget) rápido\(fastTarget == 1 ? "" : "s")"
        return total < fastTarget ? base + " (no caben más)" : base
    }

    /// «1 hecho · 1 propuesto» (semana natural) o «≥ 72 h entre rápidos».
    var fastCaption: String {
        guard calendarWeek else { return "≥ 72 h entre rápidos" }
        return "\(fastDone) hecho\(fastDone == 1 ? "" : "s") · \(fastPlanned) propuesto\(fastPlanned == 1 ? "" : "s") · ≥ 72 h entre rápidos"
    }

    /// Día de la semana corto de una fecha AAAA-MM-DD («lun», «mar»…), en Europe/Madrid.
    static func weekdayShort(_ day: String) -> String {
        let f: DateFormatter = AvoTime.formatter("yyyy-MM-dd")
        guard let d = f.date(from: String(day.prefix(10))) else { return "" }
        return AvoTime.formatter("EEE").string(from: d).replacingOccurrences(of: ".", with: "")
    }

    static func typeTitle(_ t: String) -> String {
        switch t {
        case "RAPIDO": return "Rápido"
        case "LENTO": return "Lento"
        case "SUAVE": return "Suave"
        case "LIBRE": return "Libre"
        case "CARRERA": return "Carrera"
        default: return t
        }
    }

    /// Nombre corto de la regla para la interfaz («PLANIFICADOR_P4» → «P4», «RECUPERACION_RT2» → «RT2»).
    static func ruleTitle(_ r: String) -> String {
        if let i = r.lastIndex(of: "_") { return String(r[r.index(after: i)...]) }
        return r
    }
}

/// Capa 3 del planificador (motor 2.0.0-dev59, TRAINING 1.22.0): proyección de la ventana de 30 d de A1 (canter) o A2
/// (galope rápido) con lo hecho más lo propuesto esta semana (EX1). Informativa y sin calibrar.
struct WeekPlanProjection: Identifiable, Equatable {
    var rule: String
    /// CANTER | GALOPE
    var metric: String
    var from: String
    var to: String
    var doneM: Double?
    var plannedM: Double?
    var projectedM: Double?
    var limitM: Double?
    var watchM: Double?
    /// DENTRO | CERCA | SUPERA | SIN_DATOS
    var state: String
    var reason: String
    var id: String { rule }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        rule = J.str(o, "regla")
        metric = J.str(o, "metrica")
        from = J.str(o, "desde")
        to = J.str(o, "hasta")
        doneM = KbText.finite(J.num(o, "realizado_m"))
        plannedM = KbText.finite(J.num(o, "propuesto_m"))
        projectedM = KbText.finite(J.num(o, "proyectado_m"))
        limitM = KbText.finite(J.num(o, "umbral_m"))
        watchM = KbText.finite(J.num(o, "cerca_m"))
        state = J.str(o, "estado")
        reason = J.str(o, "motivo")
    }

    var title: String { metric == "CANTER" ? "Canter en 30 días con el plan" : "Galope rápido en 30 días con el plan" }

    /// «5,6 de 6 km» o «sin datos».
    var valueText: String {
        guard let p = projectedM, let l = limitM else { return KbText.noData }
        return "\(AvoFormat.f(p / 1000, 1)) de \(AvoFormat.f(l / 1000, 0)) km"
    }

    var stateText: String {
        switch state {
        case "DENTRO": return "Dentro de la pauta"
        case "CERCA": return "Cerca del límite"
        case "SUPERA": return "Por encima del límite"
        default: return "Sin datos para proyectar"
        }
    }

    var flagged: Bool { state == "CERCA" || state == "SUPERA" }
}

/// Capa 3 ampliada (motor 2.0.0-dev72, TRAINING 1.30.0): proyección de 60 d con la semana propuesta (EX4 A3, EX5 P5,
/// EX6 A6C y A5/A6). Informativa y sin calibrar: no cambia la propuesta ni el estado del caballo.
struct WeekPlanLongProjection: Identifiable, Equatable {
    /// A3_RAMPA | PLANIFICADOR_P5 | A6C_COCIENTE_GALOPE | A5A6_VUELTA
    var rule: String
    var from: String
    var to: String
    var value: Double?
    var limit: Double?
    var watch: Double?
    /// COCIENTE | M_DIA | DIAS
    var unit: String
    var roomM: Double?
    /// DENTRO | CERCA | SUPERA | SIN_DATOS
    var state: String
    var reason: String
    var text: String
    var id: String { rule }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        rule = J.str(o, "regla")
        from = J.str(o, "desde")
        to = J.str(o, "hasta")
        value = KbText.finite(J.num(o, "valor"))
        limit = KbText.finite(J.num(o, "umbral"))
        watch = KbText.finite(J.num(o, "cerca"))
        unit = J.str(o, "unidad")
        roomM = KbText.finite(J.num(o, "margen_m"))
        state = J.str(o, "estado")
        reason = J.str(o, "motivo")
        text = J.str(o, "texto")
    }

    var title: String {
        switch rule {
        case "A3_RAMPA": return "Subida del rápido (30 d) con el plan"
        case "PLANIFICADOR_P5": return "Rápido acumulado en 60 d con el plan"
        case "A6C_COCIENTE_GALOPE": return "Frecuencia del galope con el plan"
        case "A5A6_VUELTA": return "Días sin rápido hasta el plan"
        default: return WeekPlan.ruleTitle(rule)
        }
    }

    /// «1,83 (límite 1,4)», «165 m/día (P75 60)», «1,70 (aviso ≤ 1,6)», «71 días» o «sin datos».
    var valueText: String {
        guard let v = value else { return KbText.noData }
        switch unit {
        case "COCIENTE":
            guard let l = limit else { return AvoFormat.f(v, 2) }
            return rule == "A6C_COCIENTE_GALOPE" ? "\(AvoFormat.f(v, 2)) (aviso ≤ \(AvoFormat.f(l, 1)))"
                                                 : "\(AvoFormat.f(v, 2)) (límite \(AvoFormat.f(l, 1)))"
        case "M_DIA":
            guard let l = limit else { return "\(AvoFormat.f(v, 0)) m/día" }
            return "\(AvoFormat.f(v, 0)) m/día (P75 \(AvoFormat.f(l, 0)))"
        case "DIAS": return "\(AvoFormat.f(v, 0)) días"
        default: return AvoFormat.f(v, 2)
        }
    }

    var stateText: String {
        switch state {
        case "DENTRO": return "Dentro de la pauta"
        case "CERCA": return rule == "A5A6_VUELTA" ? "Vuelta tras ≥ 60 días" : "Cerca del límite"
        case "SUPERA": return rule == "A5A6_VUELTA" ? "Vuelta tras ≥ 90 días" : "La regla se activaría"
        default: return "Sin datos para proyectar"
        }
    }

    /// Caption: estado y, si hay, metros que aún caben («caben 100 m más»).
    var caption: String {
        guard let r = roomM, rule == "A3_RAMPA" || rule == "PLANIFICADOR_P5", state != "SIN_DATOS" else { return stateText }
        return "\(stateText) · caben \(AvoFormat.f(r, 0)) m más"
    }

    var flagged: Bool { state == "CERCA" || state == "SUPERA" }
}

/// EX8 (motor 2.0.0-dev73, TRAINING 1.31.0): horizonte de varias semanas repitiendo la semana tipo. Primera semana en
/// que cada regla de carga (A1, A2, A3, P5, A6B, A6C) quedaría cerca o se activaría. Informativo y sin calibrar.
struct WeekPlanHorizonRule: Identifiable, Equatable {
    var rule: String
    var watchWeek: Int?
    var overWeek: Int?
    var overTo: String
    var id: String { rule }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        rule = J.str(o, "regla")
        watchWeek = J.num(o, "cerca").map { J.int($0) }
        overWeek = J.num(o, "supera").map { J.int($0) }
        overTo = J.str(o, "supera_hasta")
    }

    var shortName: String {
        switch rule {
        case "A1_CANTER_30D": return "canter 30 d"
        case "A2_GALOPE_30D": return "galope 30 d"
        case "A3_RAMPA": return "subida del rápido"
        case "PLANIFICADOR_P5": return "rápido en 60 d"
        case "A6B_POCO_GALOPE_60D": return "poco galope en 60 d"
        case "A6C_COCIENTE_GALOPE": return "frecuencia del galope"
        default: return rule
        }
    }
}

/// EX9 (motor 2.0.0-dev75, TRAINING 1.33.0): última sesión frente a su línea base de A7 (zancada a velocidad de
/// referencia) y A8 (últimos 600 m), con las mismas comparables y umbrales. Informativo y sin calibrar.
struct WeekPlanBaselineMetric: Identifiable, Equatable {
    var rule: String
    var metric: String
    var unit: String
    var change: Double?
    var threshold: Double?
    /// SIN_LINEA_BASE | DENTRO | POR_ENCIMA | BAJO_UMBRAL | ALERTA_ACTIVA
    var state: String
    var id: String { metric }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        rule = J.str(o, "regla")
        metric = J.str(o, "metrica")
        unit = J.str(o, "unidad")
        change = KbText.finite(J.num(o, "cambio"))
        threshold = KbText.finite(J.num(o, "umbral"))
        state = J.str(o, "estado")
    }

    var shortName: String {
        switch metric {
        case "zancada_v1_m": return "Zancada (1.ª velocidad)"
        case "zancada_v2_m": return "Zancada (2.ª velocidad)"
        case "v_ultimos_600m": return "Últimos 600 m"
        default: return metric
        }
    }

    /// «−0,15 m» o «+0,10 m/s»; «sin línea base».
    var changeText: String {
        guard let c = change else { return "sin línea base" }
        return (c < 0 ? "−" : "+") + DotNetFormat.custom(abs(c), "0.00", spanish: true) + " " + unit
    }

    var flagged: Bool { state == "BAJO_UMBRAL" || state == "ALERTA_ACTIVA" }
}

struct WeekPlanBaseline: Equatable {
    var present: Bool
    /// DISPONIBLE | SIN_DATOS | DESACTIVADO
    var state: String
    var date: String
    var reason: String
    var metrics: [WeekPlanBaselineMetric]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        state = J.str(o, "estado")
        date = J.str(o, "fecha")
        reason = J.str(o, "motivo")
        metrics = J.objs(o, "metricas").map { WeekPlanBaselineMetric($0) }
    }

    var available: Bool { state == "DISPONIBLE" && !metrics.isEmpty }
    var flagged: Bool { metrics.contains { $0.flagged } }

    /// «Zancada (1.ª velocidad) −0,15 m · Últimos 600 m +0,10 m/s».
    var valueText: String {
        guard available else { return KbText.noData }
        return metrics.map { "\($0.shortName) \($0.changeText)" }.joined(separator: " · ")
    }

    var caption: String {
        guard available else { return reason.isEmpty ? "Sin sesión reciente con datos de pista" : KbText.sentence(reason) }
        let base: String = "Última sesión frente a lo habitual del caballo · sin calibrar"
        return flagged ? "Revisar al caballo antes del rápido · " + base : base
    }
}

struct WeekPlanHorizon: Equatable {
    var present: Bool
    var available: Bool
    var weeks: Int
    /// DENTRO | CERCA | SUPERA | SIN_DATOS
    var state: String
    var text: String
    var reason: String
    var rules: [WeekPlanHorizonRule]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        available = J.bool(o, "disponible")
        weeks = J.int(J.num(o, "semanas_horizonte") ?? 0)
        state = J.str(o, "estado")
        text = J.str(o, "texto")
        reason = J.str(o, "motivo")
        rules = J.objs(o, "primera_semana").map { WeekPlanHorizonRule($0) }
    }

    /// Regla que salta antes (la primera de la lista si empatan).
    var firstOver: WeekPlanHorizonRule? {
        rules.filter { $0.overWeek != nil }.min { ($0.overWeek ?? 99) < ($1.overWeek ?? 99) }
    }

    /// «Semana 3: subida del rápido» o «Nada salta en 4 semanas».
    var valueText: String {
        guard available else { return KbText.noData }
        if let f = firstOver, let w = f.overWeek { return "Semana \(w): \(f.shortName)" }
        return "Nada salta en \(weeks) semanas"
    }

    var caption: String {
        guard available else { return reason.isEmpty ? "Sin datos para proyectar" : KbText.sentence(reason) }
        let near: [String] = rules.filter { $0.overWeek == nil && $0.watchWeek != nil }.map { "\($0.shortName) (semana \($0.watchWeek ?? 0))" }
        let base: String = "Repitiendo esta semana · sin calibrar"
        return near.isEmpty ? base : base + " · cerca: " + near.joined(separator: ", ")
    }

    var flagged: Bool { state == "CERCA" || state == "SUPERA" }
}

/// EX10 (motor 2.0.0-dev77, TRAINING 1.35.0): cumplimiento del plan en las semanas cerradas. La propuesta de cada
/// semana se rehace el domingo anterior y se compara con lo realizado. Informativo y sin calibrar: no juzga al entrenador.
struct WeekPlanAdherenceWeek: Identifiable, Equatable {
    var from: String
    var to: String
    /// SIGUE | DIFIERE | INCOMPLETA | SIN_SESIONES | SIN_PLAN
    var state: String
    var reason: String
    var fastPlanned: Int
    var fastDone: Int
    var fastMatched: Int
    var adherencePct: Double?
    var planned: [String]
    var done: [String]
    var id: String { from }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        from = J.str(o, "desde")
        to = J.str(o, "hasta")
        state = J.str(o, "estado")
        reason = J.str(o, "motivo")
        fastPlanned = J.int(J.num(o, "rapidos_propuestos") ?? 0)
        fastDone = J.int(J.num(o, "rapidos_hechos") ?? 0)
        fastMatched = J.int(J.num(o, "rapidos_coinciden") ?? 0)
        adherencePct = KbText.finite(J.num(o, "cumplimiento_pct"))
        planned = J.arr(o, "propuesta").compactMap { $0 as? String }
        done = J.arr(o, "hecho").compactMap { $0 as? String }
    }

    var evaluated: Bool { state == "SIGUE" || state == "DIFIERE" }
}

struct WeekPlanAdherence: Equatable {
    var present: Bool
    /// SIN_DATOS | POCAS_SEMANAS | SIGUE | DIFIERE | DESACTIVADO
    var state: String
    var text: String
    var weeksEvaluated: Int
    var weeksFollow: Int
    var weeksToCalibrate: Int
    var meanPct: Double?
    var medianDone: Double?
    var medianTarget: Double?
    /// MAS_RAPIDOS | MENOS_RAPIDOS | COMO_LA_PAUTA | "" (sin comparación)
    var practice: String
    var weeks: [WeekPlanAdherenceWeek]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        state = J.str(o, "estado")
        text = J.str(o, "texto")
        weeksEvaluated = J.int(J.num(o, "semanas_evaluadas") ?? 0)
        weeksFollow = J.int(J.num(o, "semanas_sigue") ?? 0)
        weeksToCalibrate = J.int(J.num(o, "semanas_para_calibrar") ?? 0)
        meanPct = KbText.finite(J.num(o, "cumplimiento_medio_pct"))
        medianDone = KbText.finite(J.num(o, "rapidos_semana_hechos_mediana"))
        medianTarget = KbText.finite(J.num(o, "rapidos_semana_objetivo_mediana"))
        practice = J.str(o, "practica")
        weeks = J.objs(o, "semanas").map { WeekPlanAdherenceWeek($0) }
    }

    var visible: Bool { present && state != "DESACTIVADO" }
    var flagged: Bool { state == "DIFIERE" || practice == "MAS_RAPIDOS" || practice == "MENOS_RAPIDOS" }

    /// «3 de 5 semanas · 80 % de rápidos en su día»
    var valueText: String {
        guard weeksEvaluated > 0 else { return KbText.noData }
        let pct: String = meanPct.map { AvoFormat.f($0, 0) + " %" } ?? KbText.noData
        return "\(weeksFollow) de \(weeksEvaluated) semanas · \(pct) de rápidos en su día"
    }

    var caption: String {
        guard weeksEvaluated > 0 else { return "Sin semanas cerradas con datos de carga GNSS" }
        var parts: [String] = []
        switch practice {
        case "MAS_RAPIDOS", "MENOS_RAPIDOS":
            parts.append("La cuadra hace \(AvoFormat.f(medianDone ?? 0, 0)) rápidos por semana; la pauta propone \(AvoFormat.f(medianTarget ?? 0, 0))")
        default: break
        }
        if state == "POCAS_SEMANAS" { parts.append("Pocas semanas para valorar") }
        if weeksToCalibrate > 0 { parts.append("faltan \(weeksToCalibrate) para calibrar") }
        parts.append("sin calibrar")
        return parts.joined(separator: " · ")
    }
}

/// Capa 3: confianza de la propuesta (EX2) según las semanas con datos de carga y la cobertura GNSS de 28 d, con tope
/// mientras las pautas no estén calibradas; y la V200 (EX3), que nunca autoriza por sí sola subir la carga.
struct WeekPlanExplanation: Equatable {
    var present: Bool
    var available: Bool
    /// ALTA | MEDIA | BAJA
    var confidence: String
    var dataConfidence: String
    var limitedBy: [String]
    var text: String
    var weeksWindow: Int
    var weeksWithData: Int
    var coverage: Double?
    var projections: [WeekPlanProjection]
    /// EX4–EX6 (motor 2.0.0-dev72): vacía si el motor es anterior o la proyección de 60 d está apagada
    var longProjections: [WeekPlanLongProjection]
    /// EX7: carreras previstas de la semana con distancia (entran como galope)
    var racesWithDistance: Int
    /// EX8 (motor 2.0.0-dev73): horizonte de varias semanas; `present` false si el motor es anterior o está apagado
    var horizon: WeekPlanHorizon
    /// EX9 (motor 2.0.0-dev75): `present` false con motores anteriores
    var baseline: WeekPlanBaseline
    /// SUBE | ESTABLE | BAJA | SIN_DATOS
    var v200State: String
    var v200ChangePct: Double?
    var authorizesLoad: Bool
    var validated: Bool

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        available = J.bool(o, "disponible")
        confidence = J.str(o, "confianza")
        dataConfidence = J.str(o, "confianza_datos")
        limitedBy = J.arr(o, "limitada_por").compactMap { $0 as? String }
        text = J.str(o, "texto")
        weeksWindow = J.int(J.num(o, "semanas_ventana") ?? 0)
        weeksWithData = J.int(J.num(o, "semanas_con_datos") ?? 0)
        coverage = KbText.finite(J.num(o, "cobertura_carga_28d"))
        projections = J.objs(o, "proyeccion_30d").map { WeekPlanProjection($0) }
        longProjections = J.objs(o, "proyeccion_60d").map { WeekPlanLongProjection($0) }
        racesWithDistance = J.int(J.num(o, "carreras_con_distancia") ?? 0)
        horizon = WeekPlanHorizon(J.obj(o, "proyeccion_semanas"))
        baseline = WeekPlanBaseline(J.obj(o, "desviacion_linea_base"))
        let v: [String: Any]? = J.obj(o, "v200")
        v200State = J.str(v, "estado")
        v200ChangePct = KbText.finite(J.num(v, "cambio_pct"))
        authorizesLoad = J.bool(v, "autoriza_subir_carga")
        validated = J.bool(o, "validado")
    }

    var confidenceText: String {
        switch confidence {
        case "ALTA": return "Alta"
        case "MEDIA": return "Media"
        case "BAJA": return "Baja"
        default: return KbText.noData
        }
    }

    /// «6 de 8 semanas con datos · sin calibrar»
    var confidenceCaption: String {
        let base: String = "\(weeksWithData) de \(weeksWindow) semanas con datos"
        return limitedBy.contains("SIN_CALIBRAR") ? base + " · sin calibrar" : base
    }
}
