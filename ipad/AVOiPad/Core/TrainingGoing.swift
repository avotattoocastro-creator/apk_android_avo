import Foundation

/// Going y estado del terreno en la historia (motor 2.0.0-dev53, TRAINING 1.17.0, KB-1 1.44.0): bloque «estado.going»
/// de «avo-training-analysis». GO2: zancada ajustada por el going (¿es fatiga o es la pista blanda?); GO3: de dónde sale
/// el going; GO4: mejora en suelo firme. Sin calibrar: informativo, nunca es una predicción de lesiones.
/// Ficha: equine-intelligence/docs/algoritmos/12_ENTRENAMIENTO.md, § 5 quaterdecies.
struct TrainingGoing: Equatable {
    var present: Bool
    var active: Bool
    var level: String
    var validated: Bool
    var sessionDate: String
    var going: String
    // GO2
    /// EXPLICADA_POR_GOING | PERSISTE_TRAS_AJUSTE | SIN_CAIDA | SIN_MODELO | SIN_DATOS
    var go2State: String
    /// PROPIO | PRIOR_CESPED | SIN_MODELO
    var go2Model: String
    var stride: Double?
    var baseline: Double?
    var diff: Double?
    var diffAdj: Double?
    var goingEffect: Double?
    var slope: Double?
    var go2Text: String
    // GO3
    var source: String
    var go3Warn: Bool
    var go3Text: String
    // GO4
    /// MEJORA_EN_FIRME | SIN_MEJORA | NO_FIRME | SIN_COMPARABLES | SIN_DATOS
    var go4State: String
    var v600: Double?
    var v600Baseline: Double?
    var gain: Double?
    var fast30d: Int
    var firm30d: Int
    var go4Text: String

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        active = J.bool(o, "activa")
        let l = J.str(o, "nivel")
        level = l.isEmpty ? "INFO" : l
        validated = J.bool(o, "validado")
        sessionDate = J.str(o, "fecha")
        going = J.str(o, "going")
        let a = J.obj(o, "go2")
        let s2 = J.str(a, "estado")
        go2State = s2.isEmpty ? "SIN_DATOS" : s2
        let m = J.str(a, "modelo")
        go2Model = m.isEmpty ? "SIN_MODELO" : m
        stride = KbText.finite(J.num(a, "zancada_m"))
        baseline = KbText.finite(J.num(a, "linea_base_m"))
        diff = KbText.finite(J.num(a, "diferencia_m"))
        diffAdj = KbText.finite(J.num(a, "diferencia_ajustada_m"))
        goingEffect = KbText.finite(J.num(a, "efecto_going_m"))
        slope = KbText.finite(J.num(a, "pendiente_m"))
        go2Text = J.str(a, "texto")
        let b = J.obj(o, "go3")
        source = J.str(b, "fuente")
        go3Warn = J.bool(b, "aviso")
        go3Text = J.str(b, "texto")
        let d = J.obj(o, "go4")
        let s4 = J.str(d, "estado")
        go4State = s4.isEmpty ? "SIN_DATOS" : s4
        v600 = KbText.finite(J.num(d, "v_ultimos_600m"))
        v600Baseline = KbText.finite(J.num(d, "linea_base_no_firme"))
        gain = KbText.finite(J.num(d, "mejora_m_s"))
        let cf = J.obj(d, "carga_firme")
        fast30d = J.int(J.num(cf, "rapidos") ?? 0)
        firm30d = J.int(J.num(cf, "en_firme") ?? 0)
        go4Text = J.str(d, "texto")
    }

    var available: Bool { present && active && !sessionDate.isEmpty }

    /// «Bueno-blando», «Firme»… o «Sin anotar».
    static func goingName(_ g: String) -> String {
        switch g {
        case "FIRME": return "Firme"
        case "BUENO_FIRME": return "Bueno-firme"
        case "BUENO": return "Bueno"
        case "BUENO_BLANDO": return "Bueno-blando"
        case "BLANDO": return "Blando"
        case "PESADO": return "Pesado"
        default: return "Sin anotar"
        }
    }

    var goingText: String {
        var t = TrainingGoing.goingName(going)
        switch source {
        case "OFICIAL": t += " (oficial)"
        case "JINETE": t += " (jinete)"
        case "MEDIDO": t += " (medido)"
        default: break
        }
        return t
    }

    /// Valor corto de GO2.
    var go2Value: String {
        switch go2State {
        case "EXPLICADA_POR_GOING": return "Es el terreno"
        case "PERSISTE_TRAS_AJUSTE": return "No es el terreno"
        case "SIN_CAIDA": return "Sin bajada"
        case "SIN_MODELO": return "Sin modelo del terreno"
        default: return KbText.noData
        }
    }

    /// «−0,13 m · a igual terreno −0,04 m».
    var go2Caption: String {
        guard let d = diff else { return go2Text.isEmpty ? KbText.noData : go2Text }
        var t = (d >= 0 ? "+" : "−") + AvoFormat.f(abs(d), 2) + " m frente a su habitual"
        if let a = diffAdj { t += " · a igual terreno " + (a >= 0 ? "+" : "−") + AvoFormat.f(abs(a), 2) + " m" }
        return t
    }

    var go4Value: String {
        switch go4State {
        case "MEJORA_EN_FIRME": return "Mejora en firme"
        case "SIN_MEJORA": return "Sin mejora"
        case "NO_FIRME": return "No era firme"
        case "SIN_COMPARABLES": return "Pocos trabajos"
        default: return KbText.noData
        }
    }

    /// «+0,29 m/s · 1 de 9 rápidos en firme (30 d)».
    var go4Caption: String {
        var v: [String] = []
        if let g = gain { v.append((g >= 0 ? "+" : "−") + AvoFormat.f(abs(g), 2) + " m/s en los últimos 600 m") }
        if fast30d > 0 { v.append("\(firm30d) de \(fast30d) rápidos en firme (30 d)") }
        return v.isEmpty ? KbText.noData : v.joined(separator: " · ")
    }
}
