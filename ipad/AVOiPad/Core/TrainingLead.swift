import Foundation

/// Mano de galope en curva en la historia (ML1; motor 2.0.0-dev54, TRAINING 1.18.0, KB-1 1.45.0): bloque
/// «estado.mano_galope» de «avo-training-analysis». % de zancadas en mano de fuera en las curvas de la última sesión frente
/// a la mediana de sus comparables (mismo sentido de pista y signo de la mano fijado). EXPERIMENTAL: la mano sale de la
/// cincha y no está validada con vídeo; nunca cambia el estado ni es un riesgo de lesión.
/// Ficha: equine-intelligence/docs/algoritmos/13_TRABAJO_PISTA.md, § C bis.
struct TrainingLead: Equatable {
    var present: Bool
    var active: Bool
    var level: String
    var validated: Bool
    /// SIN_DATOS | NO_APTA | SIN_LINEA_BASE | SIN_CAMBIO | MAS_MANO_DE_FUERA | MENOS_MANO_DE_FUERA | DESACTIVADO
    var state: String
    var hasLast: Bool
    var sessionDate: String
    /// ANTIHORARIO | HORARIO | ""
    var direction: String
    var directionSource: String
    var outsidePct: Double?
    var outsideLeftPct: Double?
    var outsideRightPct: Double?
    var asymPp: Double?
    var straightCounterPct: Double?
    var timeLeftPct: Double?
    var comparables: Int
    var baselinePct: Double?
    var changePp: Double?
    var suggestedSign: Double?
    var text: String

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        active = J.bool(o, "activo")
        let l = J.str(o, "nivel")
        level = l.isEmpty ? "INFO" : l
        validated = J.bool(o, "validado")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATOS" : s
        let u = J.obj(o, "ultima")
        hasLast = u != nil
        sessionDate = J.str(u, "fecha")
        direction = J.str(u, "sentido_pista")
        directionSource = J.str(u, "sentido_fuente")
        outsidePct = KbText.finite(J.num(u, "mano_de_fuera_curva_pct"))
        outsideLeftPct = KbText.finite(J.num(u, "mano_de_fuera_curva_izquierda_pct"))
        outsideRightPct = KbText.finite(J.num(u, "mano_de_fuera_curva_derecha_pct"))
        asymPp = KbText.finite(J.num(u, "asimetria_curvas_pp"))
        straightCounterPct = KbText.finite(J.num(u, "recta_mano_contraria_pct"))
        timeLeftPct = KbText.finite(J.num(u, "tiempo_izquierda_pct"))
        comparables = J.int(J.num(o, "comparables") ?? 0)
        baselinePct = KbText.finite(J.num(o, "linea_base_mano_de_fuera_curva_pct"))
        changePp = KbText.finite(J.num(o, "cambio_pp"))
        suggestedSign = KbText.finite(J.num(o, "signo_sugerido"))
        text = J.str(o, "texto")
    }

    var available: Bool { present && active && hasLast && !sessionDate.isEmpty }

    var directionText: String {
        var t: String
        switch direction {
        case "ANTIHORARIO": t = "Antihoraria (a izquierdas)"
        case "HORARIO": t = "Horaria (a derechas)"
        default: return "Sentido sin anotar"
        }
        if directionSource == "DEDUCIDO" { t += " · deducido" }
        return t
    }

    /// Valor corto del estado.
    var stateValue: String {
        switch state {
        case "MAS_MANO_DE_FUERA": return "Más mano de fuera"
        case "MENOS_MANO_DE_FUERA": return "Menos mano de fuera"
        case "SIN_CAMBIO": return "Como siempre"
        case "SIN_LINEA_BASE": return "Pocas sesiones"
        case "NO_APTA": return "Mano sin fijar"
        default: return KbText.noData
        }
    }

    /// «40 % en curva · habitual 25 % (+15 pp)».
    var outsideCaption: String {
        guard let p = outsidePct else { return KbText.noData }
        var t = AvoFormat.f(p, 0) + " % en curva"
        if let b = baselinePct { t += " · habitual " + AvoFormat.f(b, 0) + " %" }
        if let c = changePp { t += " (" + (c >= 0 ? "+" : "−") + AvoFormat.f(abs(c), 0) + " pp)" }
        return t
    }

    /// «Curvas a izquierda 40 % · a derecha 40 %».
    var sidesCaption: String {
        var v: [String] = []
        if let a = outsideLeftPct { v.append("curvas a izquierda " + AvoFormat.f(a, 0) + " %") }
        if let b = outsideRightPct { v.append("a derecha " + AvoFormat.f(b, 0) + " %") }
        return v.isEmpty ? KbText.noData : v.joined(separator: " · ")
    }

    /// Signo sugerido para fijar la mano («+1» / «−1»), si lo hay.
    var signText: String? {
        guard let s = suggestedSign, s != 0 else { return nil }
        return s > 0 ? "+1" : "−1"
    }
}
