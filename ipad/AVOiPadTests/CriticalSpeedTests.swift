import XCTest
@testable import AVO_Horse

/// Velocidad crítica aparente (VD2; motor 2.0.0-dev80): «estado.velocidad_critica» de «avo-training-analysis». El bloque lo
/// escribió el motor con cinco sesiones sintéticas cuya curva de velocidad media máxima es v(t) = CS + D′/t: dos con CS 13,3
/// y D′ 60 m (ventana anterior), y en los últimos 42 días una con las duraciones cortas y otra con las largas de CS 14 y
/// D′ 60 m, más una más lenta que no entra en la envolvente → CS 14 m/s, D′ 60 m, +5,26 % → MAYOR y una marca INFO.
final class CriticalSpeedTests: XCTestCase {
    private let engineBlock = #"{"regla":"VD2","algoritmo":"AVO_CRITICAL_SPEED_V1","activa":true,"disponible":true,"nivel":"INFO","validado":false,"cambia_estado":false,"estado":"VALIDO","tendencia":"MAYOR","ultima_sesion":"V4","ultima_fecha":"2026-08-05","cs_m_s":14,"d_prima_m":60,"d_prima_s":4.3,"r2":1,"cambio_cs_pct":5.26,"cambio_d_prima_pct":0,"ventana":{"estado":"VALIDO","desde":"2026-06-25","hasta":"2026-08-05","sesiones":3,"puntos_ajuste":7,"cs_m_s":14,"d_prima_m":60,"d_prima_s":4.3,"r2":1,"de_residuos_m":0,"envolvente":[{"duracion_s":10,"v_media_max_m_s":20,"fecha":"2026-07-16","sesion":"V2","en_ajuste":false,"residuo_m":null},{"duracion_s":20,"v_media_max_m_s":17,"fecha":"2026-07-16","sesion":"V2","en_ajuste":false,"residuo_m":null},{"duracion_s":30,"v_media_max_m_s":16,"fecha":"2026-07-16","sesion":"V2","en_ajuste":true,"residuo_m":0},{"duracion_s":45,"v_media_max_m_s":15.333,"fecha":"2026-07-16","sesion":"V2","en_ajuste":true,"residuo_m":0},{"duracion_s":60,"v_media_max_m_s":15,"fecha":"2026-07-16","sesion":"V2","en_ajuste":true,"residuo_m":0},{"duracion_s":90,"v_media_max_m_s":14.667,"fecha":"2026-08-05","sesion":"V4","en_ajuste":true,"residuo_m":0},{"duracion_s":120,"v_media_max_m_s":14.5,"fecha":"2026-08-05","sesion":"V4","en_ajuste":true,"residuo_m":0},{"duracion_s":180,"v_media_max_m_s":14.333,"fecha":"2026-08-05","sesion":"V4","en_ajuste":true,"residuo_m":0},{"duracion_s":240,"v_media_max_m_s":14.25,"fecha":"2026-08-05","sesion":"V4","en_ajuste":true,"residuo_m":0},{"duracion_s":300,"v_media_max_m_s":14.2,"fecha":"2026-08-05","sesion":"V4","en_ajuste":false,"residuo_m":null}]},"ventana_anterior":{"estado":"VALIDO","desde":"2026-05-14","hasta":"2026-06-24","sesiones":2,"puntos_ajuste":7,"cs_m_s":13.3,"d_prima_m":60,"d_prima_s":4.5,"r2":1,"de_residuos_m":0,"envolvente":[{"duracion_s":10,"v_media_max_m_s":19.3,"fecha":"2026-05-27","sesion":"V0","en_ajuste":false,"residuo_m":null},{"duracion_s":20,"v_media_max_m_s":16.3,"fecha":"2026-05-27","sesion":"V0","en_ajuste":false,"residuo_m":null},{"duracion_s":30,"v_media_max_m_s":15.3,"fecha":"2026-05-27","sesion":"V0","en_ajuste":true,"residuo_m":0},{"duracion_s":45,"v_media_max_m_s":14.633,"fecha":"2026-05-27","sesion":"V0","en_ajuste":true,"residuo_m":0},{"duracion_s":60,"v_media_max_m_s":14.3,"fecha":"2026-05-27","sesion":"V0","en_ajuste":true,"residuo_m":0},{"duracion_s":90,"v_media_max_m_s":13.967,"fecha":"2026-05-27","sesion":"V0","en_ajuste":true,"residuo_m":0},{"duracion_s":120,"v_media_max_m_s":13.8,"fecha":"2026-05-27","sesion":"V0","en_ajuste":true,"residuo_m":0},{"duracion_s":180,"v_media_max_m_s":13.633,"fecha":"2026-05-27","sesion":"V0","en_ajuste":true,"residuo_m":0},{"duracion_s":240,"v_media_max_m_s":13.55,"fecha":"2026-05-27","sesion":"V0","en_ajuste":true,"residuo_m":0},{"duracion_s":300,"v_media_max_m_s":13.5,"fecha":"2026-05-27","sesion":"V0","en_ajuste":false,"residuo_m":null}]},"contexto":{"fuente":"Burnley 2023 (récords de carreras de PSI con jinete, ≈ 1–4 km)","cs_m_s":14.4,"d_prima_m":297,"etiqueta":"E","uso":"solo contexto, nunca umbral"},"parametros":{"dias_ventana":42,"ajuste_min_s":30,"ajuste_max_s":240,"min_puntos":3,"r2_min":0.98,"v_min_m_s":8,"cambio_pct":5,"dias_marcas":14,"etiquetas":{"modelo":"E-r","dias_ventana":"I","ajuste_min_s":"I-raza","ajuste_max_s":"I-raza","min_puntos":"E-r","r2_min":"I","v_min_m_s":"I","cambio_pct":"I","dias_marcas":"I","cs_en_psi_o_arabes":"NV"}},"marcas":[{"fecha":"2026-08-05","regla":"VD2","nivel":"INFO","texto":"velocidad crítica aparente mayor del 5,3 % frente a los 42 d anteriores (13,3 → 14 m/s); comprobar que en las dos ventanas hubo esfuerzos parecidos; sin calibrar, no cambia el estado","evidencia":"VD2: modelo de dos parámetros d = CS·t + D′; en caballos la relación tiempo–intensidad es hiperbólica (Lauderdale 1999, 8 trotones en cinta, pruebas de 30–240 s [E-r, I-raza]); récords de carreras de PSI con jinete: CS ≈ 14,4 m/s y D′ ≈ 297 m (Burnley 2023 [E], solo contexto); ≥ 3 duraciones (Burnley 2023; Lipková 2025 [E-r]); con datos de entrenamiento la CS sale por debajo (Smyth 2020 [E-r, personas]); D′ poco repetible (Galbraith 2014, Karsten 2014 [E-r, personas]). Ventana, rango, R² y cortes [I], sin calibrar"}],"notas":["los trabajos no son pruebas máximas: es una CS aparente (por debajo de la real) y D′ es poco repetible"],"texto":"Velocidad crítica aparente (VD2, sin calibrar): 14 m/s y D′ 60 m (R² 1, 7 duraciones de 3 sesiones en 42 d), frente a 13,3 m/s en los 42 d anteriores (+5,3 %). Depende de lo que se pidió al caballo: no es una prueba máxima.","evidencia":"VD2: modelo de dos parámetros d = CS·t + D′; en caballos la relación tiempo–intensidad es hiperbólica (Lauderdale 1999, 8 trotones en cinta, pruebas de 30–240 s [E-r, I-raza]); récords de carreras de PSI con jinete: CS ≈ 14,4 m/s y D′ ≈ 297 m (Burnley 2023 [E], solo contexto); ≥ 3 duraciones (Burnley 2023; Lipková 2025 [E-r]); con datos de entrenamiento la CS sale por debajo (Smyth 2020 [E-r, personas]); D′ poco repetible (Galbraith 2014, Karsten 2014 [E-r, personas]). Ventana, rango, R² y cortes [I], sin calibrar","nota":"velocidad crítica APARENTE, sin calibrar: con trabajos de entrenamiento (no pruebas máximas) sale por debajo de la real; depende de lo que pida el jinete; no sube el estado del caballo ni es una predicción de lesiones"}"#

    func testEngineBlock() throws {
        let o = try XCTUnwrap(AvoJSON.object(Data(engineBlock.utf8)))
        let r = TrainingCriticalSpeed(o)
        XCTAssertTrue(r.present && r.active && r.available && r.valid)
        XCTAssertEqual(r.state, "VALIDO")
        XCTAssertEqual(r.trend, "MAYOR")
        XCTAssertEqual(r.cs ?? 0, 14, accuracy: 1e-9)
        XCTAssertEqual(r.dPrimeM ?? 0, 60, accuracy: 1e-9)
        XCTAssertEqual(r.previousCs ?? 0, 13.3, accuracy: 1e-9)
        XCTAssertEqual(r.changeCsPct ?? 0, 5.26, accuracy: 1e-9)
        XCTAssertEqual(r.sessions, 3)
        XCTAssertEqual(r.fitPoints, 7)
        XCTAssertEqual(r.windowDays, 42)
        XCTAssertEqual(r.envelope.count, 10)
        XCTAssertEqual(r.envelope.filter { $0.inFit }.count, 7)
        XCTAssertEqual(r.envelope.first?.speed ?? 0, 20, accuracy: 1e-9)
        XCTAssertEqual(r.envelope.first?.session, "V2")
        XCTAssertFalse(r.envelope.contains { $0.session == "V3" })
        XCTAssertEqual(r.marks.count, 1)
        XCTAssertEqual(r.csText, "14,00 m/s")
        XCTAssertEqual(r.dPrimeText, "60 m (4 s por encima)")
        XCTAssertEqual(r.trendText, "+5,3 % frente a 13,30 m/s")
        XCTAssertEqual(r.trendCaption, "mayor que en los 42 días anteriores")
        XCTAssertEqual(r.stateText, "Ajustada")
        XCTAssertTrue(r.text.contains("sin calibrar"))
    }

    func testMissingAndFewPoints() {
        let none = TrainingCriticalSpeed(nil)   // motor anterior a dev80
        XCTAssertFalse(none.present || none.available || none.valid)
        XCTAssertEqual(none.state, "SIN_DATOS")
        XCTAssertEqual(none.trend, "SIN_REFERENCIA")
        XCTAssertEqual(none.csText, KbText.noData)
        XCTAssertEqual(none.dPrimeText, KbText.noData)
        XCTAssertEqual(none.trendText, "Sin ventana anterior")
        let few = TrainingCriticalSpeed(["regla": "VD2", "activa": true, "disponible": true, "estado": "POCOS_PUNTOS",
                                         "tendencia": "SIN_REFERENCIA", "cs_m_s": NSNull(), "d_prima_m": NSNull(),
                                         "ventana": ["estado": "POCOS_PUNTOS", "sesiones": 1, "puntos_ajuste": 2, "envolvente": []]])
        XCTAssertTrue(few.available)
        XCTAssertFalse(few.valid)
        XCTAssertEqual(few.fitPoints, 2)
        XCTAssertEqual(few.csText, KbText.noData)
        XCTAssertEqual(few.stateText, "Faltan esfuerzos de distintas duraciones")
    }
}
