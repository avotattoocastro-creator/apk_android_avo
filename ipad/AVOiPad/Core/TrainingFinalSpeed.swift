import Foundation

/// Velocidad final relativa en la historia (motor 2.0.0-dev45, TRAINING 1.9.0, KB-1 1.36.0): bloque
/// «estado.velocidad_final» de «avo-training-analysis» con VF1 (FS % = v final / v media × 100 del trabajo rápido más
/// veloz, al estilo de la Finishing Speed % de Timeform), VF2 (par propio del caballo en trabajos comparables) y VF3
/// (último parcial de 200 m junto a su dispersión propia). Sin calibrar: no cambia el estado del caballo.
/// Ficha: equine-intelligence/docs/algoritmos/13_TRABAJO_PISTA.md, §VF. Sin dato = nil.
struct FinalSpeedPar: Identifiable, Equatable {
    /// FS_200_PCT | FS_600_PCT | V_ULTIMOS_200M
    var metric: String
    var rule: String
    var unit: String
    var value: Double?
    var par: Double?
    var sd: Double?
    var n: Int
    var diff: Double?
    var diffSd: Double?
    /// DENTRO_DEL_RANGO | POR_ENCIMA | POR_DEBAJO | SIN_PAR
    var cls: String
    var id: String { metric }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        metric = J.str(o, "metrica")
        rule = J.str(o, "regla")
        unit = J.str(o, "unidad")
        value = KbText.finite(J.num(o, "valor"))
        par = KbText.finite(J.num(o, "par"))
        sd = KbText.finite(J.num(o, "de_usada"))
        n = J.int(J.num(o, "n") ?? 0)
        diff = KbText.finite(J.num(o, "diferencia"))
        diffSd = KbText.finite(J.num(o, "diferencia_de"))
        let c = J.str(o, "clase")
        cls = c.isEmpty ? "SIN_PAR" : c
    }

    var title: String {
        switch metric {
        case "FS_200_PCT": return "Final relativo (último 200 m)"
        case "FS_600_PCT": return "Final relativo (últimos 600 m)"
        case "V_ULTIMOS_200M": return "Último 200 m"
        default: return metric
        }
    }

    private var decimals: Int { unit == "m/s" ? 2 : 1 }
    private func fmt(_ v: Double) -> String { AvoFormat.f(v, decimals) + (unit == "m/s" ? " m/s" : " %") }

    /// «95,0 %» o «sin datos».
    var valueText: String { value.map { fmt($0) } ?? KbText.noData }

    /// «Par 102,0 % ± 1,6 (5)» o «Sin par propio (2 de 4)».
    var parText: String {
        guard let p = par else { return "Sin par propio (\(n) comparables)" }
        return "Par " + fmt(p) + (sd.map { " ± " + AvoFormat.f($0, decimals) } ?? "") + " · \(n) trabajos"
    }

    var clsText: String {
        switch cls {
        case "POR_DEBAJO": return metric == "V_ULTIMOS_200M" ? "Más lento que su par" : "Aflojó más que de costumbre"
        case "POR_ENCIMA": return metric == "V_ULTIMOS_200M" ? "Más rápido que su par" : "Terminó mejor que de costumbre"
        case "DENTRO_DEL_RANGO": return "Dentro de lo habitual"
        default: return "Sin par propio"
        }
    }
}

struct FinalSpeedMark: Identifiable, Equatable {
    var date: String
    var rule: String
    var text: String
    var evidence: String
    var id: String { date + rule + text }
}

struct FinalSpeedPoint: Identifiable, Equatable {
    var date: String
    var session: String
    var distanceM: Double?
    var fs200: Double?
    var fs600: Double?
    var v200: Double?
    var id: String { session + date }
}

struct TrainingFinalSpeed: Equatable {
    var present: Bool
    var available: Bool
    var level: String
    var validated: Bool
    var changesState: Bool
    var reason: String
    var lastDate: String
    var surface: String
    var type: String
    var distanceM: Double?
    var vMean: Double?
    var comparables: Int
    /// GN1 (motor 2.0.0-dev47): geometría del último 200 m (RECTA | CURVA | MIXTA; vacío si no se conoce) y trabajos
    /// comparables que quedaron fuera del par del 200 m por tener otra geometría.
    var geometry200: String
    var geometryExcluded: Int
    var pars: [FinalSpeedPar]
    var series: [FinalSpeedPoint]
    var marks: [FinalSpeedMark]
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
        let u = J.obj(o, "ultima")
        lastDate = J.str(u, "fecha")
        surface = J.str(u, "superficie")
        type = J.str(u, "tipo")
        distanceM = KbText.finite(J.num(u, "distancia_trabajo_m"))
        vMean = KbText.finite(J.num(u, "v_media"))
        comparables = J.int(J.num(u, "comparables") ?? 0)
        geometry200 = J.str(u, "geometria_ultimos_200m")
        geometryExcluded = J.int(J.num(u, "excluidas_por_geometria") ?? 0)
        pars = J.objs(u, "par").map { FinalSpeedPar($0) }
        series = J.objs(o, "serie").map {
            FinalSpeedPoint(date: J.str($0, "fecha"), session: J.str($0, "sesion"),
                            distanceM: KbText.finite(J.num($0, "distancia_trabajo_m")),
                            fs200: KbText.finite(J.num($0, "fs_200_pct")), fs600: KbText.finite(J.num($0, "fs_600_pct")),
                            v200: KbText.finite(J.num($0, "v_ultimos_200m")))
        }
        marks = J.objs(o, "marcas").map {
            FinalSpeedMark(date: J.str($0, "fecha"), rule: J.str($0, "regla"), text: J.str($0, "texto"), evidence: J.str($0, "evidencia"))
        }
        notes = J.arr(o, "notas").compactMap { $0 as? String }
    }

    func par(_ metric: String) -> FinalSpeedPar? { pars.first { $0.metric == metric } }

    /// «Último 200 m en recta» (GN1); nil si el motor no da la geometría.
    var geometryText: String? {
        switch geometry200 {
        case "RECTA": return "Último 200 m en recta"
        case "CURVA": return "Último 200 m en curva"
        case "MIXTA": return "Último 200 m entre recta y curva"
        default: return nil
        }
    }

    /// «1200 m a 15,00 m/s» o «sin datos».
    var effortText: String {
        guard let d = distanceM else { return KbText.noData }
        return AvoFormat.f(d, 0) + " m" + (vMean.map { " a " + AvoFormat.f($0, 2) + " m/s" } ?? "")
    }
}
