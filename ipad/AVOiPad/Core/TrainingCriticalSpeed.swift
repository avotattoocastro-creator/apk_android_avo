import Foundation

/// Velocidad crítica aparente (VD2; motor 2.0.0-dev80, TRAINING 1.38.0, KB-1 1.67.0): bloque «estado.velocidad_critica»
/// de «avo-training-analysis». Envolvente de la velocidad media máxima por duración (VD1 de cada sesión) en 42 días y
/// ajuste distancia–tiempo d = CS·t + D′ con las duraciones de 30–240 s: CS = velocidad que el caballo sostiene, D′ =
/// metros que puede recorrer por encima de ella. Es APARENTE (los trabajos no son pruebas máximas) y está sin calibrar:
/// nunca cambia el estado ni el plan. Ficha: equine-intelligence/docs/algoritmos/13_TRABAJO_PISTA.md (VD1–VD2). Sin dato = nil.
struct CriticalSpeedPoint: Identifiable, Equatable {
    var durationS: Double
    var speed: Double?
    var date: String
    var session: String
    var inFit: Bool
    var id: Double { durationS }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        durationS = J.num(o, "duracion_s") ?? 0
        speed = KbText.finite(J.num(o, "v_media_max_m_s"))
        date = J.str(o, "fecha")
        session = J.str(o, "sesion")
        inFit = J.bool(o, "en_ajuste")
    }
}

/// VD3 (motor 2.0.0-dev81, TRAINING 1.39.0, KB-1 1.68.0): D′ aparente usada por una sesión de la ventana.
struct CriticalSpeedUse: Identifiable, Equatable {
    var session: String
    var date: String
    var dUsedM: Double?
    var dUsedPct: Double?
    var effortPct: Double?
    /// SUAVE | MODERADO | FUERTE | CERCA_DEL_MAXIMO
    var cls: String
    /// VD4 (motor 2.0.0-dev82): D′ usada máx del balance dentro de la sesión (nil si el análisis no lo trae) y su clase
    /// (SUAVE | MODERADO | FUERTE | CERCA_DEL_MAXIMO | SUPERADO; vacía sin balance).
    var balanceUsedPct: Double?
    var balanceCls: String
    var id: String { session + date }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        session = J.str(o, "sesion")
        date = J.str(o, "fecha")
        dUsedM = KbText.finite(J.num(o, "d_prima_usada_m"))
        dUsedPct = KbText.finite(J.num(o, "d_prima_usada_pct"))
        effortPct = KbText.finite(J.num(o, "esfuerzo_relativo_pct"))
        cls = J.str(o, "clase")
        balanceUsedPct = KbText.finite(J.num(o, "balance_d_prima_usada_pct"))
        balanceCls = J.str(o, "balance_clase")
    }
}

/// VD3: tiempo y velocidad media del modelo para una distancia (solo DENTRO_DEL_AJUSTE trae cifras).
struct CriticalSpeedDistance: Identifiable, Equatable {
    var distanceM: Double
    var timeS: Double?
    var speed: Double?
    /// DENTRO_DEL_AJUSTE | FUERA_DEL_AJUSTE | MENOR_QUE_D_PRIMA | VELOCIDAD_NO_FISICA | SIN_MODELO
    var state: String
    var id: Double { distanceM }

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        distanceM = J.num(o, "distancia_m") ?? 0
        timeS = KbText.finite(J.num(o, "tiempo_s"))
        speed = KbText.finite(J.num(o, "v_media_m_s"))
        state = J.str(o, "estado")
    }

    var inModel: Bool { state == "DENTRO_DEL_AJUSTE" && timeS != nil && speed != nil }

    /// «1000 m · 50,0 s · 20,00 m/s»
    var rowText: String {
        guard inModel, let t = timeS else { return AvoFormat.f(distanceM, 0) + " m · " + KbText.noData }
        return AvoFormat.f(distanceM, 0) + " m · " + AvoFormat.f(t, 1) + " s · " + KbText.ms(speed, 2)
    }
}

struct TrainingCriticalSpeed: Equatable {
    var present: Bool
    var active: Bool
    var available: Bool
    /// SIN_DATOS | POCOS_PUNTOS | AJUSTE_NO_VALIDO | VALIDO
    var state: String
    /// SIN_REFERENCIA | DENTRO_DEL_UMBRAL | MAYOR | MENOR
    var trend: String
    var cs: Double?
    var dPrimeM: Double?
    var dPrimeS: Double?
    var r2: Double?
    var changeCsPct: Double?
    var previousCs: Double?
    var sessions: Int
    var fitPoints: Int
    var windowDays: Int
    var envelope: [CriticalSpeedPoint]
    var marks: [String]
    var notes: [String]
    var text: String
    // VD3 (dev81): uso de la D′ y distancias modeladas (vacío con un motor anterior).
    var usePresent: Bool
    var useAvailable: Bool
    var lastClass: String
    var strongRecent: Int?
    var strongDays: Int
    var uses: [CriticalSpeedUse]
    var distances: [CriticalSpeedDistance]
    var useText: String

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        present = o != nil
        active = J.bool(o, "activa")
        available = J.bool(o, "disponible")
        let s = J.str(o, "estado")
        state = s.isEmpty ? "SIN_DATOS" : s
        let t = J.str(o, "tendencia")
        trend = t.isEmpty ? "SIN_REFERENCIA" : t
        cs = KbText.finite(J.num(o, "cs_m_s"))
        dPrimeM = KbText.finite(J.num(o, "d_prima_m"))
        dPrimeS = KbText.finite(J.num(o, "d_prima_s"))
        r2 = KbText.finite(J.num(o, "r2"))
        changeCsPct = KbText.finite(J.num(o, "cambio_cs_pct"))
        let w = J.obj(o, "ventana"), p = J.obj(o, "ventana_anterior")
        previousCs = KbText.finite(J.num(p, "cs_m_s"))
        sessions = J.int(J.num(w, "sesiones") ?? 0)
        fitPoints = J.int(J.num(w, "puntos_ajuste") ?? 0)
        windowDays = J.int(J.num(J.obj(o, "parametros"), "dias_ventana") ?? 42)
        envelope = J.objs(w, "envolvente").map { CriticalSpeedPoint($0) }
        marks = J.objs(o, "marcas").map { J.str($0, "texto") }.filter { !$0.isEmpty }
        notes = J.arr(o, "notas").compactMap { $0 as? String }
        text = J.str(o, "texto")
        let u = J.obj(o, "uso_d_prima")
        usePresent = u != nil
        useAvailable = J.bool(u, "disponible")
        lastClass = J.str(u, "ultima_clase")
        strongRecent = J.num(u, "sesiones_fuertes_recientes").map { J.int($0) }
        strongDays = J.int(J.num(J.obj(u, "parametros"), "dias_fuertes") ?? 7)
        uses = J.objs(u, "sesiones").map { CriticalSpeedUse($0) }
        distances = J.objs(u, "distancias_modeladas").map { CriticalSpeedDistance($0) }
        useText = J.str(u, "texto")
    }

    /// Clase del último trabajo en palabras del entrenador.
    static func classText(_ c: String) -> String {
        switch c {
        case "SUAVE": return "Suave"
        case "MODERADO": return "Moderado"
        case "FUERTE": return "Fuerte"
        case "CERCA_DEL_MAXIMO": return "Cerca de su máximo"
        case "SUPERADO": return "Por encima de su modelo"
        default: return KbText.noData
        }
    }

    var lastClassText: String { useAvailable ? TrainingCriticalSpeed.classText(lastClass) : KbText.noData }

    /// «91 % de la reserva D′» (última sesión con curva).
    var lastUseCaption: String {
        guard useAvailable, let p = uses.last?.dUsedPct else { return "frente a lo mejor de sus últimas semanas" }
        return AvoFormat.f(p, 0) + " % de la reserva D′"
    }

    /// VD4: ¿el último trabajo trae el balance de D′ dentro de la sesión?
    var hasLastBalance: Bool { useAvailable && !(uses.last?.balanceCls ?? "").isEmpty }
    /// VD4: «Fuerte» (balance de la última sesión, con la recuperación entre rápidos).
    var lastBalanceText: String { hasLastBalance ? TrainingCriticalSpeed.classText(uses.last?.balanceCls ?? "") : KbText.noData }
    /// VD4: «gastó hasta el 85 % de la reserva, contando lo que recuperó entre rápidos».
    var lastBalanceCaption: String {
        guard hasLastBalance, let u = uses.last else { return "necesita la velocidad crítica al analizar" }
        if u.balanceCls == "SUPERADO" { return "fue más allá de lo que dice su modelo: rehacer la velocidad crítica" }
        guard let p = u.balanceUsedPct else { return "contando lo que recuperó entre rápidos" }
        return "hasta el " + AvoFormat.f(p, 0) + " % de la reserva, contando lo que recuperó entre rápidos"
    }

    /// «1» o «sin datos».
    var strongText: String { useAvailable ? (strongRecent.map { String($0) } ?? KbText.noData) : KbText.noData }

    /// Distancias con cifra del modelo (sin extrapolar).
    var modeledDistances: [CriticalSpeedDistance] { distances.filter { $0.inModel } }

    var valid: Bool { state == "VALIDO" }

    /// «14,00 m/s» o «sin datos» (solo con ajuste válido).
    var csText: String { valid ? KbText.ms(cs, 2) : KbText.noData }

    /// «300 m (21 s por encima)» o «sin datos».
    var dPrimeText: String {
        guard valid, let d = dPrimeM else { return KbText.noData }
        return AvoFormat.f(d, 0) + " m" + (dPrimeS.map { " (" + AvoFormat.f($0, 0) + " s por encima)" } ?? "")
    }

    var stateText: String {
        switch state {
        case "VALIDO": return "Ajustada"
        case "POCOS_PUNTOS": return "Faltan esfuerzos de distintas duraciones"
        case "AJUSTE_NO_VALIDO": return "Ajuste no válido"
        default: return KbText.noData
        }
    }

    /// «+5,3 % frente a 13,30 m/s» o el motivo.
    var trendText: String {
        switch trend {
        case "MAYOR", "MENOR", "DENTRO_DEL_UMBRAL":
            guard let c = changeCsPct else { return KbText.noData }
            return (c < 0 ? "−" : "+") + AvoFormat.f(abs(c), 1) + " %" + (previousCs.map { " frente a " + AvoFormat.f($0, 2) + " m/s" } ?? "")
        default: return "Sin ventana anterior"
        }
    }

    var trendCaption: String {
        switch trend {
        case "MAYOR": return "mayor que en los \(windowDays) días anteriores"
        case "MENOR": return "menor que en los \(windowDays) días anteriores"
        case "DENTRO_DEL_UMBRAL": return "parecida a los \(windowDays) días anteriores"
        default: return "hacen falta otros \(windowDays) días con datos"
        }
    }
}
