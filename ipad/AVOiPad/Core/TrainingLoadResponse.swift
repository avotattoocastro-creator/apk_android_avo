import Foundation

/// Respuesta propia a la carga (FF1; motor 2.0.0-dev78, TRAINING 1.36.0, KB-1 1.65.0): bloque «estado.respuesta_carga» de
/// «avo-training-analysis». Modelo forma–fatiga de Banister ajustado a la V200 del propio caballo: V200 prevista mañana y
/// día del pico previsto si se afloja la carga. INFO y sin calibrar (τ humanas): nunca cambia el estado ni el plan y no es
/// una predicción de carrera. Ficha: equine-intelligence/docs/algoritmos/12_ENTRENAMIENTO.md (FF1). Sin dato = nil.
struct LoadResponsePoint: Identifiable, Equatable {
    var index: Int
    var id: String
    var v200: Double?
    var fitted: Double?
}

struct LoadResponseProjection: Identifiable, Equatable {
    var id: Int { days }
    var days: Int
    var v200: Double?
}

struct TrainingLoadResponse: Equatable {
    var present: Bool
    var active: Bool
    var hasData: Bool
    /// DESACTIVADO | SIN_DATOS | POCOS_DATOS | NO_IDENTIFICABLE | AJUSTADO
    var state: String
    /// TRIMP | CARGA_EXTERNA
    var loadSource: String
    var points: Int
    var r2: Double?
    var v200Next: Double?
    var v200Last: Double?
    var peakDays: Int?
    var v200Peak: Double?
    var peakGain: Double?
    var text: String
    var series: [LoadResponsePoint]
    var projection: [LoadResponseProjection]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        active = J.bool(o, "activo")
        hasData = J.bool(o, "disponible")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATOS" : s
        loadSource = J.str(o, "fuente_carga")
        points = J.int(J.num(o, "v200_puntos") ?? 0)
        r2 = KbText.finite(J.num(o, "r2"))
        v200Next = KbText.finite(J.num(o, "v200_prevista_m_s"))
        v200Last = KbText.finite(J.num(o, "v200_ultima_m_s"))
        let pk = J.obj(o, "pico_sin_carga")
        peakDays = J.num(pk, "dias").map { J.int($0) }
        v200Peak = KbText.finite(J.num(pk, "v200_m_s"))
        peakGain = KbText.finite(J.num(pk, "ganancia_m_s"))
        text = J.str(o, "texto")
        var pts: [LoadResponsePoint] = []
        for p in J.objs(o, "serie") {
            pts.append(LoadResponsePoint(index: pts.count, id: J.str(p, "id"),
                                         v200: KbText.finite(J.num(p, "v200_m_s")), fitted: KbText.finite(J.num(p, "ajustada_m_s"))))
        }
        series = pts
        var pr: [LoadResponseProjection] = []
        for p in J.objs(o, "proyeccion") {
            pr.append(LoadResponseProjection(days: J.int(J.num(p, "dias") ?? 0), v200: KbText.finite(J.num(p, "v200_m_s"))))
        }
        projection = pr
    }

    /// La tarjeta sale con el bloque presente y activo, aunque falten datos (dice cuántas V200 faltan).
    var available: Bool { present && active && state != "DESACTIVADO" }
    var fitted: Bool { hasData && state == "AJUSTADO" }

    var stateText: String {
        switch state {
        case "AJUSTADO": return "Ajustado al caballo"
        case "NO_IDENTIFICABLE": return "Carga poco variada"
        case "POCOS_DATOS": return "Pocas V200"
        default: return KbText.noData
        }
    }

    /// «TRIMP (ECG)» o «Carga GNSS».
    var sourceText: String {
        switch loadSource {
        case "TRIMP": return "TRIMP (ECG)"
        case "CARGA_EXTERNA": return "Carga GNSS"
        default: return KbText.noData
        }
    }

    /// «9,58 m/s».
    static func speedText(_ v: Double?) -> String {
        guard let v = v else { return KbText.noData }
        return AvoFormat.f(v, 2) + " m/s"
    }

    /// «en 9 días (+0,11 m/s)».
    var peakText: String {
        guard fitted, let d = peakDays, let g = peakGain else { return KbText.noData }
        return "en \(d) " + (d == 1 ? "día" : "días") + " (" + (g < 0 ? "−" : "+") + AvoFormat.f(abs(g), 2) + " m/s)"
    }
}
