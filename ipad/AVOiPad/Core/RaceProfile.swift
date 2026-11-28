import Foundation

/// «Análisis de carreras» of a horse (trainer's sketch 28/11/2026): grade 1–10 of each race and the profile by conditions
/// (state of the track, pace, position in the first half, distance, draw, field size, rest and preparation). The engine
/// does all the work (AVO Race Profile 1.0.0, motor 2.0.0-dev42, `avo_eq_race_profile`); this file only builds its input
/// from the races of the iPad (tracking PDF) and the horse's trainings, and reads its answer. Nothing is invented: what
/// the data does not have comes back as SIN_DATO. Orientative and NOT VERIFIED with real horses.

/// One training of the horse, as the engine needs it for the preparation before each race.
struct RaceProfileTraining: Equatable {
    var date: Date
    var distanceKm: Double?
    var maxSpeedKmh: Double?
    var best200S: Double?
}

enum RaceProfileInput {
    /// JSON for `avo_eq_race_profile` (format in avo_eq_c.h). Dates of the races in Europe/Madrid.
    static func json(horse: String, races: [Race], trainings: [RaceProfileTraining], calendar: Calendar) -> String {
        let df = DateFormatter()
        df.calendar = calendar
        df.timeZone = calendar.timeZone
        df.locale = Locale(identifier: "en_US_POSIX")
        df.dateFormat = "yyyy-MM-dd"
        let iso = ISO8601DateFormatter()
        iso.formatOptions = [.withInternetDateTime]
        var list: [[String: Any]] = []
        for r in races {
            // JSONSerialization raises an Objective-C exception on NaN / infinity: only finite numbers go in
            var o: [String: Any] = [
                "id": r.id, "nombre": r.title, "hipodromo": r.hippodrome, "categoria": r.category,
                "participantes": r.fieldSize, "terreno": r.going ?? "",
            ]
            if r.distanceM.isFinite && r.distanceM > 0 { o["distancia_m"] = r.distanceM }
            if let d = r.date { o["fecha"] = df.string(from: d) }
            let ours: Int? = r.ourIndex
            o["corredores"] = r.runners.enumerated().map { (i: Int, x: RaceRunner) -> [String: Any] in
                var c: [String: Any] = ["nombre": x.name, "jockey": x.jockey, "nuestro": i == ours]
                if let v = x.finish { c["puesto"] = v }
                if let v = x.draw { c["cuerda"] = v }
                if let v = x.officialTimeS, v.isFinite { c["tiempo_s"] = v }
                if let v = x.last600S, v.isFinite { c["ultimos_600_s"] = v }
                if let v = x.distanceVsWinnerM, v.isFinite { c["metros_vs_ganador"] = v }
                c["sectores"] = x.sectors.map { (s: RaceSector) -> [String: Any] in
                    var a: [String: Any] = [:]
                    if s.fromM.isFinite { a["desde_m"] = s.fromM }
                    if s.toM.isFinite { a["hasta_m"] = s.toM }
                    if s.cumulativeS.isFinite && s.cumulativeS > 0 { a["acumulado_s"] = s.cumulativeS }
                    if s.sectorS.isFinite && s.sectorS > 0 { a["sector_s"] = s.sectorS }
                    if let p = s.position { a["posicion"] = p }
                    return a
                }
                return c
            }
            list.append(o)
        }
        let tr: [[String: Any]] = trainings.map { (t: RaceProfileTraining) -> [String: Any] in
            var o: [String: Any] = ["fecha_utc": iso.string(from: t.date)]
            if let v = t.distanceKm, v.isFinite { o["distancia_km"] = v }
            if let v = t.maxSpeedKmh, v.isFinite, v > 0 { o["vmax_kmh"] = v }
            if let v = t.best200S, v.isFinite, v > 0 { o["mejor_200_s"] = v }
            return o
        }
        let root: [String: Any] = ["caballo": horse, "carreras": list, "entrenamientos": tr]
        return String(decoding: AvoJSON.data(root), as: UTF8.self)
    }
}

// MARK: - engine answer («avo-race-profile»)

struct RaceProfilePathPoint: Equatable { var toFinishM: Double; var position: Int }

struct RaceProfileRace: Identifiable, Equatable {
    var id: String
    var date: String
    var name: String
    var hippodrome: String
    var distanceM: Double?
    var field: Int
    var place: Int?
    var grade: Double?
    var gradeText: String
    var partPlace: Double?, partMargin: Double?, partFinish: Double?
    var gapS: Double?
    var last600S: Double?
    var fieldLast600S: Double?
    var finishVsField: Double?
    var pace: String
    var paceRatio: Double?
    var style: String
    var posAt600: Int?
    var gained600: Int?
    var going: String
    var goingGroup: String
    var distanceGroup: String
    var draw: Int?
    var drawGroup: String
    var fieldGroup: String
    var restDays: Double?
    var restGroup: String
    var prepGroup: String
    var daysFastWork: Double?
    var km14: Double?
    var fast30: Int
    var best200S: Double?
    var path: [RaceProfilePathPoint]

    init(_ o: [String: Any]?) {
        typealias J = EngineJSON
        id = J.str(o, "id"); date = J.str(o, "fecha"); name = J.str(o, "nombre"); hippodrome = J.str(o, "hipodromo")
        distanceM = J.num(o, "distancia_m")
        field = J.int(J.num(o, "participantes") ?? 0)
        place = J.num(o, "puesto").map { J.int($0) }
        grade = J.num(o, "nota"); gradeText = J.str(o, "nota_texto")
        let p = J.obj(o, "partes")
        partPlace = J.num(p, "puesto"); partMargin = J.num(p, "margen"); partFinish = J.num(p, "final")
        gapS = J.num(o, "segundos_al_ganador"); last600S = J.num(o, "ultimos_600_s")
        fieldLast600S = J.num(o, "mediana_campo_600_s"); finishVsField = J.num(o, "final_vs_campo")
        pace = J.str(o, "ritmo"); paceRatio = J.num(o, "ritmo_cociente"); style = J.str(o, "colocacion")
        posAt600 = J.num(o, "posicion_a_600").map { J.int($0) }
        gained600 = J.num(o, "remontada_600").map { J.int($0) }
        going = J.str(o, "terreno"); goingGroup = J.str(o, "terreno_grupo"); distanceGroup = J.str(o, "distancia_grupo")
        draw = J.num(o, "cuerda").map { J.int($0) }
        drawGroup = J.str(o, "cuerda_grupo"); fieldGroup = J.str(o, "campo_grupo")
        restDays = J.num(o, "descanso_dias"); restGroup = J.str(o, "descanso_grupo")
        let pr = J.obj(o, "preparacion")
        prepGroup = J.str(pr, "grupo"); daysFastWork = J.num(pr, "dias_ultimo_rapido"); km14 = J.num(pr, "km_14d")
        fast30 = J.int(J.num(pr, "rapidos_30d") ?? 0); best200S = J.num(pr, "mejor_200_30d_s")
        path = J.objs(o, "trayectoria").compactMap { (x: [String: Any]?) -> RaceProfilePathPoint? in
            guard let m = J.num(x, "a_meta_m"), let pos = J.num(x, "posicion") else { return nil }
            return RaceProfilePathPoint(toFinishM: m, position: J.int(pos))
        }
    }
}

struct RaceProfileGroup: Identifiable, Equatable {
    var key: String
    var label: String
    var races: Int
    var mean: Double?
    var best: Double?
    var ids: [String]
    var id: String { key }
}

struct RaceProfileFactor: Identifiable, Equatable {
    var key: String
    var title: String
    var preference: String?
    var preferenceText: String?
    var confidence: String
    var missing: Int
    var reading: String
    var groups: [RaceProfileGroup]
    var id: String { key }
}

struct RaceProfileResult: Equatable {
    var version: String = ""
    var engine: String = ""
    var validation: String = ""
    var races: Int = 0
    var graded: Int = 0
    var meanGrade: Double? = nil
    var last3: Double? = nil
    var before: Double? = nil
    var trend: String = "SIN_DATO"
    var bestRaceId: String? = nil
    var conclusions: [String] = []
    var perRace: [RaceProfileRace] = []
    var factors: [RaceProfileFactor] = []
    var warnings: [String] = []

    static func parse(_ json: String) throws -> RaceProfileResult {
        typealias J = EngineJSON
        guard let o = AvoJSON.object(Data(json.utf8)), J.str(o, "formato") == "avo-race-profile" else {
            throw AvoError.invalidData("respuesta del motor no válida (avo-race-profile)")
        }
        var r = RaceProfileResult()
        r.version = J.str(o, "version"); r.engine = J.str(o, "motor"); r.validation = J.str(o, "validacion")
        let s = J.obj(o, "resumen")
        r.races = J.int(J.num(s, "carreras") ?? 0); r.graded = J.int(J.num(s, "con_nota") ?? 0)
        r.meanGrade = J.num(s, "nota_media"); r.last3 = J.num(s, "nota_ultimas_3"); r.before = J.num(s, "nota_anteriores")
        r.trend = J.str(s, "tendencia")
        r.bestRaceId = (s?["mejor_carrera"] as? String)
        r.conclusions = J.arr(s, "conclusiones").compactMap { $0 as? String }
        r.perRace = J.objs(o, "carreras").map { RaceProfileRace($0) }
        r.factors = J.objs(o, "factores").map { (f: [String: Any]?) -> RaceProfileFactor in
            RaceProfileFactor(key: J.str(f, "clave"), title: J.str(f, "titulo"), preference: f?["preferencia"] as? String,
                              preferenceText: f?["preferencia_texto"] as? String, confidence: J.str(f, "confianza"),
                              missing: J.int(J.num(f, "sin_dato") ?? 0), reading: J.str(f, "lectura"),
                              groups: J.objs(f, "grupos").map { (g: [String: Any]?) -> RaceProfileGroup in
                                  RaceProfileGroup(key: J.str(g, "clave"), label: J.str(g, "etiqueta"),
                                                   races: J.int(J.num(g, "carreras") ?? 0), mean: J.num(g, "nota_media"),
                                                   best: J.num(g, "nota_mejor"),
                                                   ids: J.arr(g, "ids").compactMap { $0 as? String })
                              })
        }
        r.warnings = J.arr(o, "avisos").compactMap { $0 as? String }
        return r
    }

    func race(_ id: String) -> RaceProfileRace? { perRace.first { $0.id == id } }
}

/// Spanish texts of the engine codes.
enum RaceProfileText {
    static func pace(_ c: String) -> String {
        switch c {
        case "RAPIDO": return "Rápida"
        case "NORMAL": return "Normal"
        case "LENTO": return "Lenta (final rápido)"
        default: return "—"
        }
    }
    static func style(_ c: String) -> String {
        switch c {
        case "EN_PUNTA": return "En punta"
        case "CERCA": return "Cerca de cabeza"
        case "MEDIO": return "En medio"
        case "ATRAS": return "Esperando atrás"
        default: return "—"
        }
    }
    static func prep(_ c: String) -> String {
        switch c {
        case "RAPIDO_7D": return "Rápido ≤ 7 d"
        case "RAPIDO_8_14D": return "Rápido 8–14 d"
        case "SIN_RAPIDO_14D": return "Sin rápido en 14 d"
        default: return "Sin entrenos"
        }
    }
    static func trend(_ c: String) -> String {
        switch c {
        case "MEJORA": return "Mejorando"
        case "EMPEORA": return "Bajando"
        case "ESTABLE": return "Estable"
        default: return "Sin tendencia"
        }
    }
    static func grade(_ g: Double?) -> String {
        guard let v = g, v.isFinite else { return "—" }
        return AvoFormat.f(v, 1)
    }
}
