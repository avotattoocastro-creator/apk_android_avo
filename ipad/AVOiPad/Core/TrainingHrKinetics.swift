import Foundation

/// Cinética de la FC en la historia (motor 2.0.0-dev40, TRAINING 1.6.0, KB-1 1.33.0): bloque «estado.cinetica_fc» de
/// «avo-training-analysis» con CF2 (τ de recuperación), RC1 (THR100), FW1 (FC del tramo fijo del calentamiento) y WU3
/// (comparables con calentamiento parecido). Siempre INFO y sin calibrar: no cambia el estado del caballo y no es un
/// diagnóstico. Ficha: equine-intelligence/docs/algoritmos/15_ECG_V200.md §7 ter. Sin dato = nil.
struct HrKineticsMetric: Identifiable, Equatable {
    /// TAU_RECUPERACION | THR100 | FC_TRAMO_FIJO
    var metric: String
    var rule: String
    var unit: String
    var value: Double?
    var median: Double?
    var n: Int
    var change: Double?
    /// «%» o «lpm»
    var changeUnit: String
    var comparable: String
    var marked: Bool
    /// RB1-CF (motor 2.0.0-dev74, TRAINING 1.32.0): origen del TE (PROPIO | REFERENCIA_HUMANA | SIN_TE; vacío con motores
    /// anteriores), cambio mínimo detectable al 95 % en la unidad del cambio y clase de ruido del cambio.
    var teOrigin: String
    var teBlocks: Int
    var mdc: Double?
    /// DENTRO_DEL_RUIDO | FUERA_DEL_RUIDO | vacío
    var noise: String
    var suppressed: Bool
    var id: String { metric }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        metric = J.str(o, "metrica")
        rule = J.str(o, "regla")
        unit = J.str(o, "unidad")
        value = KbText.finite(J.num(o, "valor"))
        median = KbText.finite(J.num(o, "mediana"))
        n = J.int(J.num(o, "n") ?? 0)
        change = KbText.finite(J.num(o, "cambio"))
        changeUnit = J.str(o, "cambio_unidad")
        comparable = J.str(o, "comparables")
        marked = J.bool(o, "marcada")
        let te = J.obj(o, "error_tipico")
        teOrigin = J.str(te, "origen")
        teBlocks = J.int(J.num(te, "bloques") ?? 0)
        mdc = KbText.finite(J.num(te, "cambio_minimo_detectable"))
        noise = J.str(te, "ruido")
        suppressed = J.bool(te, "marca_suprimida")
    }

    /// «Dentro de su variación habitual (±29 %)», «Fuera de su variación habitual (±5,5 lpm)», con referencia de personas
    /// «(±37 %, referencia sin validar en caballos)», o vacío si no hay error típico.
    var noiseText: String {
        guard let d = mdc, !noise.isEmpty else { return "" }
        let u = changeUnit == "%" ? " %" : " lpm"
        let amount = "±" + AvoFormat.f(d, changeUnit == "%" ? 0 : 1) + u
        let head = noise == "DENTRO_DEL_RUIDO" ? "Dentro de su variación habitual" : "Fuera de su variación habitual"
        return head + " (" + amount + (teOrigin == "PROPIO" ? ")" : ", referencia sin validar en caballos)")
    }

    /// Texto bajo la métrica: el cambio y, si hay error típico, la clase de ruido.
    var caption: String { noiseText.isEmpty ? changeText : changeText + " · " + noiseText }

    var title: String {
        switch metric {
        case "TAU_RECUPERACION": return "Recuperación (τ)"
        case "THR100": return "Tiempo hasta 100 lpm"
        case "FC_TRAMO_FIJO": return "FC del trote fijo"
        default: return metric
        }
    }

    /// «117 s» / «109 lpm» o «sin datos».
    var valueText: String { value.map { AvoFormat.f($0, 0) + " " + unit } ?? KbText.noData }

    /// «+30 % sobre su mediana (90 s, 4 ses.)» o el motivo de que no haya comparación.
    var changeText: String {
        guard value != nil else { return "Sin dato en la última sesión" }
        guard let c = change, let m = median else { return "Pocas sesiones comparables (\(n))" }
        let sign = c > 0 ? "+" : c < 0 ? "−" : ""
        let u = changeUnit == "%" ? " %" : " lpm"
        return sign + AvoFormat.f(abs(c), 0) + u + " sobre su mediana (" + AvoFormat.f(m, 0) + " " + unit + ", \(n) ses.)"
    }
}

/// WU3B (motor 2.0.0-dev67, TRAINING 1.26.0, KB-1 1.55.0): intensidad del calentamiento de la última sesión (velocidad
/// media) frente a la mediana de sus comparables con distancia parecida; ±20 % sin calibrar (Mukai 2010 da la dirección).
struct WarmupIntensity: Equatable {
    var present: Bool
    var speed: Double?
    var hr: Double?
    var median: Double?
    var n: Int
    var changePct: Double?
    /// PARECIDA | MAS_INTENSA | MENOS_INTENSA | SIN_BASE | SIN_DATO
    var state: String

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        speed = KbText.finite(J.num(o, "velocidad_media_m_s"))
        hr = KbText.finite(J.num(o, "fc_media_lpm"))
        median = KbText.finite(J.num(o, "mediana_comparables_m_s"))
        n = J.int(J.num(o, "n") ?? 0)
        changePct = KbText.finite(J.num(o, "cambio_pct"))
        state = J.str(o, "estado")
    }

    var title: String {
        switch state {
        case "PARECIDA": return "Parecida a la habitual"
        case "MAS_INTENSA": return "Más intensa que la habitual"
        case "MENOS_INTENSA": return "Más suave que la habitual"
        case "SIN_BASE": return "Pocas sesiones comparables"
        default: return KbText.noData
        }
    }

    /// «4,10 m/s · +28 % sobre 3,20 m/s (4 ses.)» o «3,30 m/s».
    var caption: String {
        guard let v = speed else { return "Sin velocidad del calentamiento" }
        var t = AvoFormat.f(v, 2) + " m/s"
        if let c = changePct, let m = median {
            let sign = c > 0 ? "+" : c < 0 ? "−" : ""
            t += " · " + sign + AvoFormat.f(abs(c), 0) + " % sobre " + AvoFormat.f(m, 2) + " m/s (\(n) ses.)"
        }
        return t
    }
}

struct HrKineticsMark: Identifiable, Equatable {
    var date: String
    var sessionId: String
    var rule: String
    var text: String
    var evidence: String
    var id: String { date + sessionId + rule }
}

struct TrainingHrKinetics: Equatable {
    var present: Bool
    var available: Bool
    var level: String
    var validated: Bool
    var reason: String
    var ecgSessions: Int
    var lastId: String
    var lastDate: String
    var cooldown: String
    var warmupM: Double?
    var warmupS: Double?
    var metrics: [HrKineticsMetric]
    /// WU3B (motor 2.0.0-dev67); `present == false` con motores anteriores
    var intensity: WarmupIntensity
    var marks: [HrKineticsMark]
    var notes: [String]
    /// RB1-CF (motor 2.0.0-dev74): marcas quitadas por estar dentro del ruido (solo con la opción del motor)
    var marksSuppressed: Int

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        available = J.bool(o, "disponible")
        let l = J.str(o, "nivel")
        level = l.isEmpty ? "INFO" : l
        validated = J.bool(o, "validado")
        reason = J.str(o, "motivo")
        ecgSessions = J.int(J.num(o, "sesiones_ecg") ?? 0)
        let u = J.obj(o, "ultima")
        lastId = J.str(u, "id")
        lastDate = J.str(u, "fecha")
        cooldown = J.str(u, "vuelta_calma")
        warmupM = KbText.finite(J.num(u, "calentamiento_m"))
        warmupS = KbText.finite(J.num(u, "calentamiento_s"))
        metrics = J.objs(u, "metricas").map { HrKineticsMetric($0) }
        intensity = WarmupIntensity(J.obj(u, "calentamiento_intensidad"))
        marks = J.objs(o, "marcas").map {
            HrKineticsMark(date: J.str($0, "fecha"), sessionId: J.str($0, "id"), rule: J.str($0, "regla"),
                           text: J.str($0, "texto"), evidence: J.str($0, "evidencia"))
        }
        notes = J.arr(o, "notas").compactMap { $0 as? String }
        marksSuppressed = J.int(J.num(o, "marcas_suprimidas_ruido") ?? 0)
    }

    static func cooldownTitle(_ code: String) -> String {
        switch code {
        case "PARADO": return "Parado"
        case "PASO": return "Al paso"
        case "TROTE": return "Al trote"
        default: return KbText.noData
        }
    }
}
