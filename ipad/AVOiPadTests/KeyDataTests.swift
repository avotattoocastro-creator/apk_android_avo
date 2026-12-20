import XCTest
@testable import AVO_Horse

/// Paridad iPad ↔ PC: el MISMO JSON y los MISMOS valores esperados que windows/AVO.Windows.SelfTest (KeyData).
final class KeyDataTests: XCTestCase {
    static let json: String = """
    {"formato":"avo-equine-analysis","metricas":[{"nombre":"distancia","valor":7840.4},{"nombre":"duracion","valor":2652},
    {"nombre":"velocidad_maxima","valor":18.0555},{"nombre":"tiempo_PASO","valor":2000},{"nombre":"tiempo_TROTE","valor":330},
    {"nombre":"tiempo_GALOPE","valor":322},{"nombre":"tiempo_en_curva","valor":50}],
    "rtk":{"total_s":2652,"fix_s":0,"float_s":0,"dgnss_s":2400,"gnss_s":252},
    "trabajo_pista":{"perfil":{"v_referencia":[14,16]},"trabajos":{"v_max":18.0555,"mejor_200m_s":11.36,"distancia_rapida_m":1600,"lista":[
    {"id":1,"tipo":"TRABAJO_RAPIDO","t0":10,"t1":110,"distancia_m":1600,"duracion_s":100,"v_max":18.0555,
    "parciales":[{"desde_m":0,"hasta_m":200,"tiempo_s":12.5,"v":16},{"desde_m":200,"hasta_m":400,"tiempo_s":11.36,"v":17.6056},{"desde_m":400,"hasta_m":600,"tiempo_s":12.0,"v":16.6667}],
    "mejores":[{"distancia_m":200,"tiempo_s":11.36,"t0":40},{"distancia_m":600,"tiempo_s":35.31,"t0":30},{"distancia_m":1000,"tiempo_s":60.42,"t0":20}],"l_max_m":7.3,"f_max_hz":2.36,
    "referencia":[{"v":14,"f_hz":2.2,"l_m":6.4},{"v":16,"f_hz":null,"l_m":null}]},
    {"id":2,"tipo":"GALOPE_TRABAJO","t0":300,"t1":380,"mejores":[{"distancia_m":200,"tiempo_s":12.1},{"distancia_m":600,"tiempo_s":37.0}],"l_max_m":6.9,
    "referencia":[{"v":14,"f_hz":2.0,"l_m":6.8},{"v":16,"f_hz":null,"l_m":null}]}]}}}
    """

    func testKeyDataFromEngineJson() {
        let k: KeyData = KeyData.from(json: Self.json)
        XCTAssertTrue(k.hasEngine)
        func v(_ id: String) -> String { k.tiles.first { $0.id == id }?.value ?? "?" }
        XCTAssertEqual(v("vmax"), "65,0")
        XCTAssertEqual(v("best200"), "11,36")
        XCTAssertEqual(k.best200S ?? 0, 11.36, accuracy: 0.006)   // Cuadra/Jinetes «Mejor 200 m»
        XCTAssertEqual(v("best600"), "35,31")
        XCTAssertEqual(v("workdist"), "1,60")
        let wd: KeyTile? = k.tiles.first { $0.id == "workdist" }
        XCTAssertTrue((wd?.t1 ?? 0) > (wd?.t0 ?? 0))   // opens the charts on the work, like Windows
        // 2.0 result: whole work (run-up + efforts + pull-up) and its exact window, same as Windows
        let k2: KeyData = KeyData.from(json: Self.json.replacingOccurrences(of: "\"distancia_rapida_m\":1600",
            with: "\"distancia_rapida_m\":1600,\"distancia_trabajo_m\":2050,\"t0_trabajo\":90,\"t1_trabajo\":400"))
        let w2: KeyTile? = k2.tiles.first { $0.id == "workdist" }
        XCTAssertEqual(w2?.value, "2,05")
        XCTAssertTrue(k2.workIsFull && w2?.t0 == 90 && w2?.t1 == 400)
        XCTAssertEqual(v("distance"), "7,84")
        XCTAssertEqual(v("duration"), "44:12")
        XCTAssertEqual(v("hrmax"), "—")
        XCTAssertEqual(v("lmax"), "7,30")
        XCTAssertEqual(v("fmax"), "2,36")
        XCTAssertEqual(k.gaits.map { $0.id }, ["PASO", "TROTE", "GALOPE"])
        XCTAssertEqual(k.qualityLabel, "DGNSS")
        XCTAssertEqual(k.fixShare ?? -1, 0, accuracy: 1e-9)
    }

    func testBestWindowsReferenceStrideAndSplits() {
        let k: KeyData = KeyData.from(json: Self.json)
        func t(_ id: String) -> KeyTile? { k.tiles.first { $0.id == id } }
        XCTAssertEqual(t("best600")?.t0 ?? -1, 30, accuracy: 1e-9)
        XCTAssertEqual(t("best600")?.t1 ?? -1, 65.31, accuracy: 1e-9)
        XCTAssertEqual(t("best600")?.caption, "Trabajo 1 · ver en gráficas")
        XCTAssertEqual(k.tiles.filter { $0.group == 0 }.count, 6)
        XCTAssertEqual(k.tiles.filter { $0.group == 1 }.map { $0.id }, ["hrmax", "rec2", "hrend", "trimp"])
        XCTAssertTrue(k.tiles.filter { $0.group == 1 }.allSatisfy { !$0.available && $0.caption == KeyData.ecgCaption })
        XCTAssertEqual(k.tiles.filter { $0.group == 2 }.map { $0.id }, ["lmax", "fmax", "lref1", "fref1", "lref2"])
        XCTAssertEqual(t("lref1")?.label, "Tranco a 50 km/h")
        XCTAssertEqual(t("lref1")?.value, "6,60")
        XCTAssertEqual(t("fref1")?.value, "2,10")
        XCTAssertEqual(t("lref2")?.label, "Tranco a 58 km/h")
        XCTAssertEqual(t("lref2")?.value, "—")
        XCTAssertEqual(t("lref2")?.caption, "Sin galope a esa velocidad")
        XCTAssertEqual(k.efforts.count, 1)
        let e: KeyEffort = k.efforts[0]
        XCTAssertEqual(e.kind, "Trabajo rápido")
        XCTAssertEqual(e.summary, "1600 m · 01:40 · máx. 65,0 km/h")
        XCTAssertEqual(e.splits.map { $0.label }, ["0–200 m", "200–400 m", "400–600 m"])
        XCTAssertEqual(e.splits.map { $0.timeText }, ["12,50", "11,36", "12,00"])
        XCTAssertEqual(e.splits.map { $0.speedText }, ["57,6", "63,4", "60,0"])
        XCTAssertEqual(e.splits.map { $0.fastest }, [false, true, false])
        XCTAssertEqual(e.splits[1].t0, 22.5, accuracy: 1e-9)
        XCTAssertEqual(e.splits[1].t1, 33.86, accuracy: 1e-9)
    }

    func testSessionNavigator() {
        let d = Date(timeIntervalSince1970: 1_762_590_000)
        let e: [CalendarEntry] = [
            CalendarEntry(id: "a", start: d, horse: "Zakina", durationS: 0, distanceKm: 0, fixShare: nil),
            CalendarEntry(id: "b", start: d.addingTimeInterval(3600), horse: "Maalwina", durationS: 0, distanceKm: 0, fixShare: nil),
            CalendarEntry(id: "c", start: d.addingTimeInterval(-86400), horse: "Árabe Test", durationS: 0, distanceKm: 0, fixShare: nil),
        ]
        let g: [NavGroup] = SessionNavigator.groups(e)
        XCTAssertEqual(g.map { $0.title }, ["SÁB 8 NOV 2025", "VIE 7 NOV 2025"])
        XCTAssertEqual(g[0].entries.map { $0.id }, ["b", "a"])
        XCTAssertEqual(SessionNavigator.itemText(g[0].entries[0]), "10:20 · Maalwina")
        XCTAssertEqual(SessionNavigator.groups(e, query: "arabe").flatMap { $0.entries }.map { $0.id }, ["c"])
    }

    func testCalendarGridStartsOnMonday() {
        // noviembre de 2026 empieza en domingo: la rejilla empieza el lunes 26 de octubre
        let days: [CalendarDay] = TrainingCalendar.monthGrid(year: 2026, month: 11, entries: [], today: Date(timeIntervalSince1970: 0))
        XCTAssertEqual(days.count, 42)
        XCTAssertEqual(days.first?.day, 26)
        XCTAssertEqual(days.first?.inMonth, false)
        XCTAssertEqual(days[6].day, 1)
        XCTAssertEqual(days[6].inMonth, true)
    }

    func testCalendarSummary() {
        let d = Date(timeIntervalSince1970: 1_762_590_000)
        let e: [CalendarEntry] = [
            CalendarEntry(id: "a", start: d, horse: "Zakina", durationS: 2640, distanceKm: 7.84, fixShare: 0),
            CalendarEntry(id: "b", start: d, horse: "Maalwina", durationS: 3480, distanceKm: 8.60, fixShare: 0.8),
            CalendarEntry(id: "c", start: d, horse: "Maalwina", durationS: 1800, distanceKm: 6.04, fixShare: nil),
        ]
        let s: CalendarSummary = TrainingCalendar.summary(e)
        XCTAssertEqual(s.count, 3)
        XCTAssertEqual(s.durationText, "2 h 12 min")
        XCTAssertEqual(s.distanceText, "22,48 km")
        XCTAssertEqual(s.rtkText, "1 de 2")
    }

    func testDashboardSummary() {
        let d = Date(timeIntervalSince1970: 1_762_590_000)          // sábado 8 nov 2025 09:20 (Madrid)
        let e: [CalendarEntry] = [
            CalendarEntry(id: "a", start: d, horse: "Zakina", durationS: 2640, distanceKm: 7.84, fixShare: 0),
            CalendarEntry(id: "b", start: d.addingTimeInterval(3600), horse: "Sin caballo", durationS: 3480, distanceKm: 8.60, fixShare: 0.8),
            CalendarEntry(id: "c", start: d.addingTimeInterval(-86400), horse: "Maalwina", durationS: 1800, distanceKm: 6.04, fixShare: nil),
            CalendarEntry(id: "e", start: d.addingTimeInterval(-8 * 86400), horse: "Zakina", durationS: 600, distanceKm: 1.0, fixShare: 0.9),
        ]
        let s: DashboardSummary = DashboardSummary.from(e, today: d.addingTimeInterval(7200), latest: 3)
        XCTAssertEqual(s.trainings, 4)
        XCTAssertEqual(s.thisWeek, 3)
        XCTAssertEqual(s.pending, 2)
        XCTAssertEqual(s.latest.map { $0.id }, ["b", "a", "c"])
        let c: DashCard = s.latest[0]
        XCTAssertEqual(c.dayText, "SÁB 8 NOV")
        XCTAssertEqual(c.timeText, "10:20")
        XCTAssertEqual(c.distanceText, "8,60 km")
        XCTAssertEqual(c.durationText, "58 min")
        XCTAssertEqual(c.quality, "RTK FIX")
        XCTAssertEqual(s.latest.map { $0.quality }, ["RTK FIX", "Sin FIX", "Sin analizar"])
    }

    func testCalendarWeek() {
        let d = Date(timeIntervalSince1970: 1_762_590_000)          // sábado 8 nov 2025 09:20 (Madrid)
        let monday: Date = TrainingCalendar.weekStart(d)
        XCTAssertEqual(TrainingCalendar.weekTitle(monday), "3 – 9 nov 2025")
        let e: [CalendarEntry] = [
            CalendarEntry(id: "a", start: d, horse: "Zakina", durationS: 0, distanceKm: 0, fixShare: nil),
            CalendarEntry(id: "b", start: d.addingTimeInterval(-3600), horse: "Maalwina", durationS: 0, distanceKm: 0, fixShare: nil),
            CalendarEntry(id: "c", start: d.addingTimeInterval(7 * 86400), horse: "Otra semana", durationS: 0, distanceKm: 0, fixShare: nil),
        ]
        let w: [CalendarDay] = TrainingCalendar.weekGrid(start: monday, entries: e, today: d)
        XCTAssertEqual(w.map { $0.day }, [3, 4, 5, 6, 7, 8, 9])
        XCTAssertEqual(w[5].entries.map { $0.id }, ["b", "a"])
        XCTAssertTrue(w[5].isToday)
        XCTAssertEqual(w.flatMap { $0.entries }.count, 2)
        let late: Date = TrainingCalendar.weekStart(Date(timeIntervalSince1970: 1_761_900_000))   // 31 oct 2025
        XCTAssertEqual(TrainingCalendar.weekTitle(late), "27 oct – 2 nov 2025")
    }

    /// ZT1 (motor 2.0.0-dev62): línea de la zancada por tramos desde el bloque `zancada_tramos`.
    func testStrideSegmentsLine() {
        let z: [String: Any] = ["presente": true, "parametros": ["distancia_min_m": 200] as [String: Any],
                                "por_aire": [["aire": "TROTE", "tramos": 3, "tramos_usados": 2, "longitud_zancada_m": 2.4138, "velocidad_m_s": 3.5] as [String: Any],
                                             ["aire": "GALOPE", "tramos": 4, "tramos_usados": 4, "longitud_zancada_m": 7.5, "velocidad_m_s": 15] as [String: Any],
                                             ["aire": "GALOPE", "tramos": 1, "tramos_usados": 0, "longitud_zancada_m": NSNull()] as [String: Any]]]
        XCTAssertEqual(KeyData.strideSegmentsLine(z),
                       "Zancada media por tramos de 200 m · trote 2,41 m a 12,6 km/h (2 tramos) · galope 7,50 m a 54,0 km/h (4 tramos) · sin calibrar")
        XCTAssertNil(KeyData.strideSegmentsLine(nil))
        XCTAssertNil(KeyData.strideSegmentsLine(["presente": false, "motivo": "sin datos"]))
        XCTAssertNil(KeyData.from(json: Self.json).strideSegments)   // motor anterior: sin bloque
        let withBlock: String = Self.json.replacingOccurrences(of: "\"formato\":\"avo-equine-analysis\",",
            with: "\"formato\":\"avo-equine-analysis\",\"zancada_tramos\":{\"presente\":true,\"parametros\":{\"distancia_min_m\":200},\"por_aire\":[{\"aire\":\"GALOPE\",\"tramos_usados\":1,\"longitud_zancada_m\":7.084,\"velocidad_m_s\":16.0}]},")
        XCTAssertEqual(KeyData.from(json: withBlock).strideSegments, "Zancada media por tramos de 200 m · galope 7,08 m a 57,6 km/h (1 tramo) · sin calibrar")
    }

    func testGapFillLine() {   // RI1 (motor 2.0.0-dev65)
        let r: [String: Any] = ["presente": true, "huecos": 2, "rellenados": 1, "tiempo_huecos_s": 3.4, "distancia_rellenada_m": 7.005, "anadido_pct": 1.62]
        XCTAssertEqual(KeyData.gapFillLine(r), "Cortes de GNSS: 2 (3,4 s) · 1 rellenado con la cincha: +7 m (1,6 %) · sin calibrar")
        let none: [String: Any] = ["presente": true, "huecos": 1, "rellenados": 0, "tiempo_huecos_s": 5, "distancia_rellenada_m": 0]
        XCTAssertEqual(KeyData.gapFillLine(none), "Cortes de GNSS: 1 (5,0 s) · ninguno rellenable con la cincha")
        XCTAssertNil(KeyData.gapFillLine(["presente": true, "huecos": 0, "rellenados": 0]))
        XCTAssertNil(KeyData.gapFillLine(["presente": false, "motivo": "desactivado"]))
        XCTAssertNil(KeyData.gapFillLine(nil))
        XCTAssertNil(KeyData.from(json: Self.json).gapFill)   // motor anterior: sin bloque
        let withBlock: String = Self.json.replacingOccurrences(of: "\"formato\":\"avo-equine-analysis\",",
            with: "\"formato\":\"avo-equine-analysis\",\"relleno_imu\":{\"presente\":true,\"huecos\":3,\"rellenados\":2,\"tiempo_huecos_s\":4.25,\"distancia_rellenada_m\":51.4,\"anadido_pct\":0.84},")
        XCTAssertEqual(KeyData.from(json: withBlock).gapFill, "Cortes de GNSS: 3 (4,3 s) · 2 rellenados con la cincha: +51 m (0,8 %) · sin calibrar")
    }

    func testAccelProfileLine() {   // PA1 (motor 2.0.0-dev66)
        let r: [String: Any] = ["presente": true, "valido": true, "lineal": ["a0_m_s2": 5.85, "s0_m_s": 16.0],
                                "potencia": ["p_envolvente_w_kg": 21.32, "v_p_envolvente_m_s": 7.5]]
        XCTAssertEqual(KeyData.accelProfileLine(r), "Aceleración (envolvente de la sesión): potencia 21,3 W/kg a 27,0 km/h · A0 5,85 m/s² · S0 57,6 km/h (extrapolada) · sin calibrar")
        let noPower: [String: Any] = ["presente": true, "valido": true, "lineal": ["a0_m_s2": 4.2, "s0_m_s": 10.0], "potencia": ["p_envolvente_w_kg": NSNull()]]
        XCTAssertEqual(KeyData.accelProfileLine(noPower), "Aceleración (envolvente de la sesión): A0 4,20 m/s² · S0 36,0 km/h (extrapolada) · sin calibrar")
        XCTAssertNil(KeyData.accelProfileLine(["presente": true, "valido": false, "motivo": "solo 2 bandas"]))
        XCTAssertNil(KeyData.accelProfileLine(["presente": false, "motivo": "desactivado"]))
        XCTAssertNil(KeyData.accelProfileLine(nil))
        XCTAssertNil(KeyData.from(json: Self.json).accelProfile)   // motor anterior: sin bloque
        let withBlock: String = Self.json.replacingOccurrences(of: "\"formato\":\"avo-equine-analysis\",",
            with: "\"formato\":\"avo-equine-analysis\",\"perfil_aceleracion\":{\"presente\":true,\"valido\":true,\"lineal\":{\"a0_m_s2\":6.0,\"s0_m_s\":15.0},\"potencia\":{\"p_envolvente_w_kg\":22.475,\"v_p_envolvente_m_s\":7.25}},")
        XCTAssertEqual(KeyData.from(json: withBlock).accelProfile, "Aceleración (envolvente de la sesión): potencia 22,5 W/kg a 26,1 km/h · A0 6,00 m/s² · S0 54,0 km/h (extrapolada) · sin calibrar")
    }

    func testBoneCadenceLine() {   // ZF1 (motor 2.0.0-dev68)
        let z: [String: Any] = ["regla": "ZF1", "valido": true, "razon_ciclos": 1.065388, "zancadas_medidas": 100, "cobertura": 0.694444,
                                "pct_modelo": 0.912, "pct_zancada_medida": 0.9534]
        XCTAssertEqual(KeyData.boneCadenceLine(z), "Carga ósea con la zancada de la cincha: +6,5 % de ciclos frente al modelo (100 zancadas, 69 % del tiempo rápido) · índice 0,95 % frente a 0,91 % oficial · en sombra, sin calibrar")
        let low: [String: Any] = ["valido": true, "razon_ciclos": 0.97, "pct_modelo": NSNull(), "pct_zancada_medida": NSNull()]
        XCTAssertEqual(KeyData.boneCadenceLine(low), "Carga ósea con la zancada de la cincha: −3,0 % de ciclos frente al modelo · en sombra, sin calibrar")
        XCTAssertNil(KeyData.boneCadenceLine(["valido": false, "estado": "POCAS_ZANCADAS", "razon_ciclos": 1.1]))
        XCTAssertNil(KeyData.boneCadenceLine(["valido": true, "razon_ciclos": NSNull()]))
        XCTAssertNil(KeyData.boneCadenceLine(nil))
        XCTAssertNil(KeyData.from(json: Self.json).boneCadence)   // motor anterior: sin bloque
    }
}
