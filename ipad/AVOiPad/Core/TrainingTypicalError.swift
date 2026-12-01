import Foundation

/// Error típico propio en la historia (motor 2.0.0-dev46, TRAINING 1.10.0, KB-1 1.37.0): bloque «estado.error_tipico» de
/// «avo-training-analysis» con RB1 (TE propio por métrica en bloques de ≥ 3 sesiones comparables con ≤ 7 d entre ellas),
/// TE2 (TE por defecto de V200: 3 % estandarizada, 4,5 % no) y MV1 (solo dentro del mismo método). Dice cuánto varía la
/// medida de este caballo entre días parecidos. Sin calibrar: no cambia el estado del caballo.
/// Ficha: equine-intelligence/docs/algoritmos/15_ECG_V200.md, §7 quater. Sin dato = nil.
struct TypicalErrorMetric: Identifiable, Equatable {
    /// V200 | VHRMAX | RECUPERACION_FC_1MIN | ZANCADA_V_REF_1 | V_ULTIMOS_600M | V_ULTIMOS_200M
    var metric: String
    var unit: String
    var group: String
    var method: String
    var lastValue: Double?
    var comparables: Int
    var blocks: Int
    var sessionsInBlocks: Int
    /// PROPIO | POR_DEFECTO_TE2_ESTANDAR | POR_DEFECTO_TE2_NO_ESTANDAR | SIN_TE
    var origin: String
    var tePct: Double?
    var te: Double?
    var mdcPct: Double?
    var mdc: Double?
    var fixedRule: String
    var fixedValue: Double?
    /// POR_ENCIMA_DEL_RUIDO | DENTRO_DEL_RUIDO | ""
    var fixedClass: String
    var id: String { metric }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        metric = J.str(o, "metrica")
        unit = J.str(o, "unidad")
        group = J.str(o, "grupo")
        method = J.str(o, "metodo")
        lastValue = KbText.finite(J.num(J.obj(o, "ultima"), "valor"))
        comparables = J.int(J.num(o, "comparables") ?? 0)
        blocks = J.int(J.num(o, "bloques") ?? 0)
        sessionsInBlocks = J.int(J.num(o, "sesiones_en_bloques") ?? 0)
        let g = J.str(o, "origen")
        origin = g.isEmpty ? "SIN_TE" : g
        tePct = KbText.finite(J.num(o, "te_pct"))
        te = KbText.finite(J.num(o, "te"))
        mdcPct = KbText.finite(J.num(o, "cambio_minimo_detectable_pct"))
        mdc = KbText.finite(J.num(o, "cambio_minimo_detectable"))
        let f = J.obj(o, "umbral_fijo")
        fixedRule = J.str(f, "regla")
        fixedValue = KbText.finite(J.num(f, "valor"))
        fixedClass = J.str(f, "clase")
    }

    var title: String {
        switch metric {
        case "V200": return "V200"
        case "VHRMAX": return "VHRmax"
        case "RECUPERACION_FC_1MIN": return "Pulso a 1 min de parar"
        case "ZANCADA_V_REF_1": return "Zancada a velocidad de referencia"
        case "V_ULTIMOS_600M": return "Últimos 600 m"
        case "V_ULTIMOS_200M": return "Último 200 m"
        default: return metric
        }
    }

    private var decimals: Int { unit == "m" ? 2 : unit == "lpm" ? 0 : 2 }
    private func fmt(_ v: Double) -> String {
        unit == "m" ? AvoFormat.f(v * 100, 0) + " cm" : AvoFormat.f(v, decimals) + " " + unit
    }

    /// «± 0,09 m/s (1,0 %)» o «sin datos».
    var teText: String {
        guard let t = te else { return KbText.noData }
        return "± " + fmt(t) + (tePct.map { " (" + AvoFormat.f($0, 1) + " %)" } ?? "")
    }

    /// «Cambio real a partir de 0,25 m/s» o «Sin error típico».
    var mdcText: String {
        guard let m = mdc else { return "Sin error típico de referencia" }
        return "Cambio real a partir de " + fmt(m)
    }

    var originText: String {
        switch origin {
        case "PROPIO": return "Propio · \(blocks) " + (blocks == 1 ? "bloque" : "bloques") + ", \(sessionsInBlocks) sesiones"
        case "POR_DEFECTO_TE2_ESTANDAR": return "Por defecto (sesión estandarizada)"
        case "POR_DEFECTO_TE2_NO_ESTANDAR": return "Por defecto (sesión no estandarizada)"
        default: return "Faltan sesiones repetidas"
        }
    }

    /// Solo zancada (A7) y últimos 600 m (A8) con TE propio.
    var fixedText: String? {
        guard !fixedRule.isEmpty, let v = fixedValue, !fixedClass.isEmpty else { return nil }
        let rule = fixedRule == "A7" ? "Aviso de zancada" : "Aviso de velocidad final"
        return fixedClass == "DENTRO_DEL_RUIDO" ? rule + " (" + fmt(v) + ") dentro de su variación habitual"
                                                 : rule + " (" + fmt(v) + ") por encima de su variación habitual"
    }
}

struct TrainingTypicalError: Equatable {
    var present: Bool
    var available: Bool
    var level: String
    var validated: Bool
    var changesState: Bool
    var reason: String
    var metrics: [TypicalErrorMetric]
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
        metrics = J.objs(o, "metricas").map { TypicalErrorMetric($0) }
        notes = J.arr(o, "notas").compactMap { $0 as? String }
    }

    func metric(_ id: String) -> TypicalErrorMetric? { metrics.first { $0.metric == id } }
}
