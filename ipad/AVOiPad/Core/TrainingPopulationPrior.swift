import Foundation

/// Prior poblacional en la historia (motor 2.0.0-dev49, TRAINING 1.13.0, KB-1 1.40.0): bloque «estado.prior_poblacional»
/// de «avo-training-analysis» con ES1 (V200 del caballo frente a la población de su raza y edad, nunca por sexo, y línea
/// base contraída) y ES3 (pulso máximo frente a la referencia común de 220 ± 8 lpm). Sin calibrar: no cambia el estado.
/// Ficha: equine-intelligence/docs/algoritmos/12_ENTRENAMIENTO.md, §5 decies. Sin dato = nil.
struct TrainingPopulationPrior: Equatable {
    var present: Bool
    var level: String
    var validated: Bool
    var changesState: Bool
    var usesSex: Bool
    var breed: String
    var ageYears: Int?
    /// PSI_2 | PSI_3 | PSI_4_MAS | ARABE_3 | ARABE_4 | ARABE_5_MAS | ""
    var stratum: String
    var young: Bool
    // ES1 · V200
    var v200Available: Bool
    var v200Reason: String
    var v200N: Int
    var v200Mean: Double?
    var v200Shrunk: Double?
    var ownWeight: Double?
    var priorMean: Double?
    var priorTau: Double?
    var priorSource: String
    var sameMethod: Bool
    var percentile: Double?
    /// BAJA | DENTRO | ALTA | ""
    var position: String
    // ES3 · FC máxima
    var hrAvailable: Bool
    var hrPopMean: Double?
    var hrPopSd: Double?
    var hrPeak: Double?
    var hrPercentile: Double?
    /// POR_ENCIMA_DE_LO_PLAUSIBLE | DENTRO | POR_DEBAJO | BAJA_POCOS_RAPIDOS | SIN_DATOS | ""
    var hrPosition: String
    var notes: [String]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        let l = J.str(o, "nivel")
        level = l.isEmpty ? "INFO" : l
        validated = J.bool(o, "validado")
        changesState = J.bool(o, "cambia_estado")
        usesSex = J.bool(o, "usa_sexo")
        breed = J.str(o, "raza")
        ageYears = J.num(o, "edad_anos").map { J.int($0) }
        stratum = J.str(o, "estrato")
        young = J.bool(o, "joven")
        let v = J.obj(o, "v200")
        v200Available = J.bool(v, "disponible")
        v200Reason = J.str(v, "motivo")
        v200N = J.int(J.num(v, "n") ?? 0)
        v200Mean = KbText.finite(J.num(v, "media_propia"))
        v200Shrunk = KbText.finite(J.num(v, "linea_base_contraida"))
        ownWeight = KbText.finite(J.num(v, "peso_propio"))
        let p = J.obj(v, "prior")
        priorMean = KbText.finite(J.num(p, "media"))
        priorTau = KbText.finite(J.num(p, "tau"))
        priorSource = J.str(p, "fuente")
        sameMethod = J.bool(p, "mismo_metodo")
        percentile = KbText.finite(J.num(v, "percentil"))
        position = J.str(v, "posicion")
        let h = J.obj(o, "fcmax")
        hrAvailable = J.bool(h, "disponible")
        let hp = J.obj(h, "poblacion")
        hrPopMean = KbText.finite(J.num(hp, "media"))
        hrPopSd = KbText.finite(J.num(hp, "de"))
        hrPeak = KbText.finite(J.num(h, "pico_propio"))
        hrPercentile = KbText.finite(J.num(h, "percentil"))
        hrPosition = J.str(h, "posicion")
        notes = J.arr(o, "notas").compactMap { $0 as? String }
    }

    var available: Bool { present && (v200Available || hrAvailable) }

    /// «PSI de 2 años», «Árabe de 5 años o más» o «Sin raza o edad».
    var stratumText: String {
        switch stratum {
        case "PSI_2": return "PSI de 2 años"
        case "PSI_3": return "PSI de 3 años"
        case "PSI_4_MAS": return "PSI de 4 años o más"
        case "ARABE_3": return "Árabe de 3 años"
        case "ARABE_4": return "Árabe de 4 años"
        case "ARABE_5_MAS": return "Árabe de 5 años o más"
        default: return "Sin raza o edad"
        }
    }

    /// «Percentil 9 · por debajo de su grupo» o nil sin referencia.
    var positionText: String? {
        guard let p = percentile, !position.isEmpty else { return nil }
        let w = position == "BAJA" ? "por debajo de su grupo" : position == "ALTA" ? "por encima de su grupo" : "dentro de su grupo"
        return "Percentil " + AvoFormat.f(p, 0) + " · " + w
    }

    /// «9,09 m/s (6 sesiones)» o «sin datos».
    var v200Text: String {
        guard let m = v200Mean else { return KbText.noData }
        return AvoFormat.f(m, 2) + " m/s (\(v200N) " + (v200N == 1 ? "sesión" : "sesiones") + ")"
    }

    /// «Referencia 10,95 ± 1,41 m/s · otro método».
    var referenceText: String? {
        guard let m = priorMean, let t = priorTau else { return nil }
        return "Referencia " + AvoFormat.f(m, 2) + " ± " + AvoFormat.f(t, 2) + " m/s" + (sameMethod ? "" : " · otra prueba, orientativo")
    }

    /// «Línea base estabilizada 9,09 m/s (dato propio 100 %)».
    var shrunkText: String? {
        guard let s = v200Shrunk, let w = ownWeight else { return nil }
        return "Línea base estabilizada " + AvoFormat.f(s, 2) + " m/s (dato propio " + AvoFormat.f(w * 100, 0) + " %)"
    }

    /// «221 lpm · percentil 55 de la referencia 220 ± 8» o «sin datos».
    var hrText: String {
        guard let p = hrPeak else { return KbText.noData }
        var t = AvoFormat.f(p, 0) + " lpm"
        if let q = hrPercentile, let m = hrPopMean, let s = hrPopSd {
            t += " · percentil " + AvoFormat.f(q, 0) + " de la referencia " + AvoFormat.f(m, 0) + " ± " + AvoFormat.f(s, 0)
        }
        return t
    }

    var hrPositionText: String {
        switch hrPosition {
        case "POR_ENCIMA_DE_LO_PLAUSIBLE": return "Demasiado alto: revisar la lectura del pulso"
        case "POR_DEBAJO": return "Bajo: quizá aún no ha llegado a su máximo"
        case "BAJA_POCOS_RAPIDOS": return "Bajo, con pocos trabajos rápidos"
        case "DENTRO": return "Dentro de lo habitual"
        default: return "Sin pulso registrado"
        }
    }
}
