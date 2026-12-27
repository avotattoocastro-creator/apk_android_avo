import Foundation

/// Simetría de la señal de la cincha al trote en la historia (SY1; motor 2.0.0-dev76, TRAINING 1.34.0, KB-1 1.63.0):
/// bloque «estado.simetria_tendencia» de «avo-training-analysis». La última sesión frente a lo habitual del propio caballo
/// en la misma superficie (z robusto). INFO y sin calibrar: nunca cambia el estado, no indica lado ni extremidad y no es un
/// diagnóstico. Ficha: equine-intelligence/docs/algoritmos/12_ENTRENAMIENTO.md (SY1). Sin dato = nil.
struct SymmetryTrendPoint: Identifiable, Equatable {
    var index: Int
    var id: String
    /// z de la amplitud frente a sus comparables (nil si no tenía bastantes).
    var zAmplitude: Double?
    var zTiming: Double?
}

struct TrainingSymmetryTrend: Equatable {
    var present: Bool
    var active: Bool
    var hasData: Bool
    var level: String
    var validated: Bool
    /// SIN_DATOS | POCOS_DATOS | ESTABLE | CAMBIO_PUNTUAL | CAMBIO_PERSISTENTE
    var state: String
    var surface: String
    var zAmplitude: Double?
    var zTiming: Double?
    var comparables: Int
    var coincidesNote: Bool
    var text: String
    var series: [SymmetryTrendPoint]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        active = J.bool(o, "activo")
        hasData = J.bool(o, "disponible")
        let l = J.str(o, "nivel")
        level = l.isEmpty ? "INFO" : l
        validated = J.bool(o, "validado")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATOS" : s
        surface = J.str(J.obj(o, "ultima"), "superficie")
        zAmplitude = KbText.finite(J.num(J.obj(o, "amplitud"), "z"))
        zTiming = KbText.finite(J.num(J.obj(o, "temporal"), "z"))
        comparables = J.arr(o, "comparables").count
        coincidesNote = J.bool(o, "coincide_valoracion")
        text = J.str(o, "texto")
        var pts: [SymmetryTrendPoint] = []
        for p in J.objs(o, "serie") {
            pts.append(SymmetryTrendPoint(index: pts.count, id: J.str(p, "id"),
                                          zAmplitude: KbText.finite(J.num(p, "z_amplitud")), zTiming: KbText.finite(J.num(p, "z_temporal"))))
        }
        series = pts
    }

    var available: Bool { present && active && hasData }

    var isChange: Bool { state == "CAMBIO_PUNTUAL" || state == "CAMBIO_PERSISTENTE" }

    var stateText: String {
        switch state {
        case "CAMBIO_PERSISTENTE": return "Distinta a lo habitual, repetido"
        case "CAMBIO_PUNTUAL": return "Distinta a lo habitual una vez"
        case "ESTABLE": return "Como siempre"
        case "POCOS_DATOS": return "Pocas sesiones"
        default: return KbText.noData
        }
    }

    /// «z 6,5».
    static func zText(_ z: Double?) -> String {
        guard let z = z else { return KbText.noData }
        return "z " + (z < 0 ? "−" : "") + AvoFormat.f(abs(z), 1)
    }

    /// «5 sesiones en ARENA».
    var caption: String {
        guard comparables > 0 else { return "Sin sesiones comparables" }
        return "\(comparables) sesiones" + (surface.isEmpty ? "" : " en " + surface)
    }
}
