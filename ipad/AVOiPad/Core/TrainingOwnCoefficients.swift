import Foundation

/// Coeficientes propios de temperatura y de peso del jinete en la historia (TC5 y PC4; motor 2.0.0-dev57, TRAINING
/// 1.20.0, KB-1 1.47.0): bloque «estado.coeficientes_propios» de «avo-training-analysis». Cuánto mueve el calor la V200 y
/// el pulso a canter de este caballo, y cuánto el peso o el jinete sus últimos 600 m y su zancada, con su propia historia.
/// INFO, sin calibrar y nunca aplicado: no corrige nada ni cambia el estado. Ficha: equine-intelligence/docs/algoritmos/
/// 12_ENTRENAMIENTO.md, § 5 sexdecies. Sin dato = nil.
struct OwnCoefficientFit: Identifiable, Equatable {
    var rule: String
    /// V200 | FC_CANTER | V_ULTIMOS_600 | ZANCADA_V_REF_1
    var metric: String
    /// TEMPERATURA | WBGT | PESO_JINETE
    var covariate: String
    /// SIN_DATOS | RANGO_INSUFICIENTE | ESTIMADO
    var state: String
    var n: Int
    var rangeLow: Double?
    var rangeHigh: Double?
    var slope: Double?
    var slopePct: Double?
    var clear: Bool?
    var coherent: Bool?
    var confounded: Bool
    var lastAtRef: Double?
    var text: String
    var id: String { metric }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        rule = J.str(o, "regla")
        metric = J.str(o, "metrica")
        covariate = J.str(o, "covariable")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATOS" : s
        n = J.int(J.num(o, "n") ?? 0)
        let r = J.doubles(o, "rango")
        rangeLow = r.count == 2 ? KbText.finite(r[0]) : nil
        rangeHigh = r.count == 2 ? KbText.finite(r[1]) : nil
        slope = KbText.finite(J.num(o, "pendiente"))
        slopePct = KbText.finite(J.num(o, "pendiente_pct"))
        clear = Self.optBool(o, "efecto_claro")
        coherent = Self.optBool(o, "signo_coherente")
        confounded = J.bool(o, "confusion_fecha")
        lastAtRef = KbText.finite(J.num(J.obj(o, "ultima"), "v200_a_temperatura_ref"))
        text = J.str(o, "texto")
    }

    static func optBool(_ o: [String: Any]?, _ k: String) -> Bool? {
        guard let n = o?[k] as? NSNumber, CFGetTypeID(n) == CFBooleanGetTypeID() else { return nil }
        return n.boolValue
    }

    var estimated: Bool { state == "ESTIMADO" && slope != nil }

    var title: String {
        switch metric {
        case "V200": return "V200 con el calor"
        case "FC_CANTER": return "Pulso a canter con el calor"
        case "V_ULTIMOS_600": return "Últimos 600 m con más peso"
        case "ZANCADA_V_REF_1": return "Zancada con más peso"
        default: return metric
        }
    }

    private static func signed(_ v: Double, _ d: Int) -> String {
        let m = AvoFormat.f(abs(v), d)
        if Double(m.replacingOccurrences(of: ",", with: ".")) == 0 { return m }
        return (v < 0 ? "−" : "+") + m
    }

    private var per: String { covariate == "PESO_JINETE" ? "por kg" : "por °C" }

    /// «−0,89 % por °C», «+0,75 lpm por °C», «−0,048 m/s por kg», «0,0 cm por kg».
    var valueText: String {
        guard estimated, let b = slope else { return KbText.noData }
        switch metric {
        case "V200": return Self.signed(slopePct ?? 100 * (exp(b) - 1), 2) + " % " + per
        case "FC_CANTER": return Self.signed(b, 2) + " lpm " + per
        case "V_ULTIMOS_600": return Self.signed(b, 3) + " m/s " + per
        default: return Self.signed(100 * b, 1) + " cm " + per
        }
    }

    /// «Efecto claro · 6 sesiones», «Aún no se distingue de cero · 6 sesiones», «Falta rango: 10–15 °C», «Pocas sesiones (5)».
    var caption: String {
        switch state {
        case "ESTIMADO":
            var t: String
            if clear == true { t = coherent == false ? "Signo inesperado: revisar fichas" : "Efecto claro" }
            else { t = "Aún no se distingue de cero" }
            if confounded { t += " · estación y forma mezcladas" }
            return t + " · \(n) sesiones"
        case "RANGO_INSUFICIENTE":
            let u = covariate == "PESO_JINETE" ? " kg" : " °C"
            if let a = rangeLow, let b = rangeHigh { return "Falta rango: " + AvoFormat.f(a, 0) + "–" + AvoFormat.f(b, 0) + u }
            return "Falta rango"
        default:
            return n > 0 ? "Pocas sesiones (\(n))" : KbText.noData
        }
    }
}

struct OwnRiderDiff: Identifiable, Equatable {
    var metric: String
    var riderA: String
    var riderB: String
    var nA: Int
    var nB: Int
    var diff: Double?
    var clear: Bool?
    var id: String { metric }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        metric = J.str(o, "metrica")
        riderA = J.str(o, "jinete_a")
        riderB = J.str(o, "jinete_b")
        nA = J.int(J.num(o, "n_a") ?? 0)
        nB = J.int(J.num(o, "n_b") ?? 0)
        diff = KbText.finite(J.num(o, "diferencia"))
        clear = OwnCoefficientFit.optBool(o, "efecto_claro")
    }

    /// «ANA frente a BEA: +0,19 m/s en los últimos 600 m (3 y 3 sesiones; claro)».
    var text: String {
        guard let d = diff else { return riderA + " frente a " + riderB + ": " + KbText.noData }
        let what = metric == "V_ULTIMOS_600" ? AvoFormat.f(abs(d), 2) + " m/s en los últimos 600 m"
                                             : AvoFormat.f(abs(100 * d), 1) + " cm de zancada"
        let sign = d > 0.0005 ? "+" : d < -0.0005 ? "−" : ""
        let verdict = clear == true ? "claro" : "no distinguible"
        return riderA + " frente a " + riderB + ": " + sign + what + " (\(nA) y \(nB) sesiones; " + verdict + ")"
    }
}

struct TrainingOwnCoefficients: Equatable {
    var present: Bool
    var active: Bool
    var hasData: Bool
    var level: String
    var validated: Bool
    var applied: Bool
    var state: String
    var fits: [OwnCoefficientFit]
    var riders: [OwnRiderDiff]
    var notes: [String]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        active = J.bool(o, "activa")
        hasData = J.bool(o, "disponible")
        let l = J.str(o, "nivel")
        level = l.isEmpty ? "INFO" : l
        validated = J.bool(o, "validado")
        applied = J.bool(o, "aplicado")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATOS" : s
        fits = J.objs(o, "coeficientes").map { OwnCoefficientFit($0) }
        riders = J.objs(o, "jinetes").map { OwnRiderDiff($0) }
        notes = J.arr(o, "notas").compactMap { $0 as? String }
    }

    var available: Bool { present && active && hasData }
    func fit(_ metric: String) -> OwnCoefficientFit? { fits.first { $0.metric == metric } }
}
