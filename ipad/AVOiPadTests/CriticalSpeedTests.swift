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

    /// VD3 (motor 2.0.0-dev81): bloque escrito por el motor con tres sesiones sintéticas: S1 (10/12) con la curva
    /// v = 14,2 + 290/t (envolvente → CS 14,2 m/s, D′ 290 m), S2 (22/12) suave (16,6 % de D′) y S3 (29/12) con 18,6 m/s en
    /// 60 s → (18,6 − 14,2)·60 = 264 m = 91 % → CERCA_DEL_MAXIMO y marca INFO VD3. 1000 m → (1000 − 290)/14,2 = 50 s.
    private let vd3Block = #"{"regla":"VD2","algoritmo":"AVO_CRITICAL_SPEED_V1","activa":true,"disponible":true,"nivel":"INFO","validado":false,"cambia_estado":false,"estado":"VALIDO","tendencia":"SIN_REFERENCIA","ultima_sesion":"S3","ultima_fecha":"2026-12-29","cs_m_s":14.2,"d_prima_m":290,"d_prima_s":20.4,"r2":1,"cambio_cs_pct":null,"cambio_d_prima_pct":null,"ventana":{"estado":"VALIDO","desde":"2026-11-18","hasta":"2026-12-29","sesiones":3,"puntos_ajuste":7,"cs_m_s":14.2,"d_prima_m":290,"d_prima_s":20.4,"r2":1,"de_residuos_m":0.03,"envolvente":[{"duracion_s":10,"v_media_max_m_s":43.2,"fecha":"2026-12-10","sesion":"S1","en_ajuste":false,"residuo_m":null},{"duracion_s":20,"v_media_max_m_s":28.7,"fecha":"2026-12-10","sesion":"S1","en_ajuste":false,"residuo_m":null},{"duracion_s":30,"v_media_max_m_s":23.867,"fecha":"2026-12-10","sesion":"S1","en_ajuste":true,"residuo_m":0},{"duracion_s":45,"v_media_max_m_s":20.644,"fecha":"2026-12-10","sesion":"S1","en_ajuste":true,"residuo_m":0},{"duracion_s":60,"v_media_max_m_s":19.033,"fecha":"2026-12-10","sesion":"S1","en_ajuste":true,"residuo_m":0},{"duracion_s":90,"v_media_max_m_s":17.422,"fecha":"2026-12-10","sesion":"S1","en_ajuste":true,"residuo_m":0},{"duracion_s":120,"v_media_max_m_s":16.617,"fecha":"2026-12-10","sesion":"S1","en_ajuste":true,"residuo_m":0.1},{"duracion_s":180,"v_media_max_m_s":15.811,"fecha":"2026-12-10","sesion":"S1","en_ajuste":true,"residuo_m":0},{"duracion_s":240,"v_media_max_m_s":15.408,"fecha":"2026-12-10","sesion":"S1","en_ajuste":true,"residuo_m":0},{"duracion_s":300,"v_media_max_m_s":15.167,"fecha":"2026-12-10","sesion":"S1","en_ajuste":false,"residuo_m":null}]},"ventana_anterior":{"estado":"SIN_DATOS","desde":"2026-10-07","hasta":"2026-11-17","sesiones":0,"puntos_ajuste":0,"cs_m_s":null,"d_prima_m":null,"d_prima_s":null,"r2":null,"de_residuos_m":null,"envolvente":[]},"contexto":{"fuente":"Burnley 2023 (récords de carreras de PSI con jinete, ≈ 1–4 km)","cs_m_s":14.4,"d_prima_m":297,"etiqueta":"E","uso":"solo contexto, nunca umbral"},"parametros":{"dias_ventana":42,"ajuste_min_s":30,"ajuste_max_s":240,"min_puntos":3,"r2_min":0.98,"v_min_m_s":8,"cambio_pct":5,"dias_marcas":14,"etiquetas":{"modelo":"E-r","dias_ventana":"I","ajuste_min_s":"I-raza","ajuste_max_s":"I-raza","min_puntos":"E-r","r2_min":"I","v_min_m_s":"I","cambio_pct":"I","dias_marcas":"I","cs_en_psi_o_arabes":"NV"}},"uso_d_prima":{"regla":"VD3","algoritmo":"AVO_D_PRIME_USE_V1","activa":true,"disponible":true,"nivel":"INFO","validado":false,"cambia_estado":false,"ultima_clase":"CERCA_DEL_MAXIMO","sesiones_fuertes_recientes":1,"sesiones":[{"sesion":"S1","fecha":"2026-12-10","d_prima_usada_m":290.2,"d_prima_usada_pct":100.1,"duracion_mejor_tramo_s":300,"v_mejor_tramo_m_s":15.167,"esfuerzo_relativo_pct":100,"clase":"CERCA_DEL_MAXIMO"},{"sesion":"S2","fecha":"2026-12-22","d_prima_usada_m":48,"d_prima_usada_pct":16.6,"duracion_mejor_tramo_s":60,"v_mejor_tramo_m_s":15,"esfuerzo_relativo_pct":86.7,"clase":"SUAVE"},{"sesion":"S3","fecha":"2026-12-29","d_prima_usada_m":264,"d_prima_usada_pct":91,"duracion_mejor_tramo_s":60,"v_mejor_tramo_m_s":18.6,"esfuerzo_relativo_pct":97.7,"clase":"CERCA_DEL_MAXIMO"}],"distancias_modeladas":[{"distancia_m":400,"tiempo_s":null,"v_media_m_s":null,"estado":"FUERA_DEL_AJUSTE"},{"distancia_m":600,"tiempo_s":null,"v_media_m_s":null,"estado":"FUERA_DEL_AJUSTE"},{"distancia_m":800,"tiempo_s":null,"v_media_m_s":null,"estado":"VELOCIDAD_NO_FISICA"},{"distancia_m":1000,"tiempo_s":50,"v_media_m_s":20,"estado":"DENTRO_DEL_AJUSTE"},{"distancia_m":1200,"tiempo_s":64.08,"v_media_m_s":18.725,"estado":"DENTRO_DEL_AJUSTE"},{"distancia_m":1600,"tiempo_s":92.25,"v_media_m_s":17.343,"estado":"DENTRO_DEL_AJUSTE"},{"distancia_m":2000,"tiempo_s":120.42,"v_media_m_s":16.608,"estado":"DENTRO_DEL_AJUSTE"}],"parametros":{"corte_moderado_pct":25,"corte_fuerte_pct":60,"corte_maximo_pct":90,"dias_fuertes":7,"v_max_modelada_m_s":21,"distancias_m":[400,600,800,1000,1200,1600,2000],"etiquetas":{"d_prima_usada":"E-r","tiempo_modelado":"E-r","corte_moderado_pct":"I","corte_fuerte_pct":"I","corte_maximo_pct":"I","dias_fuertes":"I","distancias_m":"I","sin_extrapolar":"I","v_max_modelada_m_s":"E"}},"texto":"Uso de la D′ aparente (VD3, sin calibrar): la última sesión con curva (2026-12-29) gastó ≈ 264 m sobre la CS (91 % de D′, CERCA_DEL_MAXIMO; mejor tramo de 60 s a 18,6 m/s). Sesiones fuertes en los últimos 7 d: 1. Es relativo a lo mejor del propio caballo en 42 d, no una prueba.","evidencia":"VD3: solo el esfuerzo por encima de la velocidad/potencia crítica gasta la capacidad finita D′/W′ y por debajo se recupera (Jones & Vanhatalo 2017, Sports Med 47 S1:65–78 [E-r, personas]; balance de W′, tesis de Skiba, resumen [E-r]); t = (d − D′)/CS es el álgebra del modelo lineal; cortes de clase, 7 d y distancias [I], sin calibrar en caballos","nota":"relativo a lo mejor del propio caballo en la ventana (CS y D′ aparentes); los tiempos modelados no son una predicción de carrera; sin calibrar, no cambia el estado ni el planificador"},"marcas":[{"fecha":"2026-12-29","regla":"VD3","nivel":"INFO","texto":"trabajo cercano al máximo aparente del caballo (91 % de la D′ de 290 m sobre CS 14,2 m/s); tenerlo en cuenta en la recuperación de los días siguientes; sin calibrar, no cambia el estado","evidencia":"VD3: solo el esfuerzo por encima de la velocidad/potencia crítica gasta la capacidad finita D′/W′ y por debajo se recupera (Jones & Vanhatalo 2017, Sports Med 47 S1:65–78 [E-r, personas]; balance de W′, tesis de Skiba, resumen [E-r]); t = (d − D′)/CS es el álgebra del modelo lineal; cortes de clase, 7 d y distancias [I], sin calibrar en caballos"}],"notas":["todos los puntos del ajuste salen de una sola sesión: la CS describe esa sesión, no la ventana","los trabajos no son pruebas máximas: es una CS aparente (por debajo de la real) y D′ es poco repetible"],"texto":"Velocidad crítica aparente (VD2, sin calibrar): 14,2 m/s y D′ 290 m (R² 1, 7 duraciones de 3 sesiones en 42 d); sin ventana anterior válida para comparar. Depende de lo que se pidió al caballo: no es una prueba máxima.","evidencia":"VD2: modelo de dos parámetros d = CS·t + D′; en caballos la relación tiempo–intensidad es hiperbólica (Lauderdale 1999, 8 trotones en cinta, pruebas de 30–240 s [E-r, I-raza]); récords de carreras de PSI con jinete: CS ≈ 14,4 m/s y D′ ≈ 297 m (Burnley 2023 [E], solo contexto); ≥ 3 duraciones (Burnley 2023; Lipková 2025 [E-r]); con datos de entrenamiento la CS sale por debajo (Smyth 2020 [E-r, personas]); D′ poco repetible (Galbraith 2014, Karsten 2014 [E-r, personas]). Ventana, rango, R² y cortes [I], sin calibrar","nota":"velocidad crítica APARENTE, sin calibrar: con trabajos de entrenamiento (no pruebas máximas) sale por debajo de la real; depende de lo que pida el jinete; no sube el estado del caballo ni es una predicción de lesiones"}"#

    func testVd3DPrimeUseAndDistances() throws {
        let o = try XCTUnwrap(AvoJSON.object(Data(vd3Block.utf8)))
        let r = TrainingCriticalSpeed(o)
        XCTAssertTrue(r.valid && r.usePresent && r.useAvailable)
        XCTAssertEqual(r.cs ?? 0, 14.2, accuracy: 1e-9)
        XCTAssertEqual(r.lastClass, "CERCA_DEL_MAXIMO")
        XCTAssertEqual(r.lastClassText, "Cerca de su máximo")
        XCTAssertEqual(r.lastUseCaption, "91 % de la reserva D′")
        XCTAssertEqual(r.strongRecent, 1)
        XCTAssertEqual(r.strongText, "1")
        XCTAssertEqual(r.strongDays, 7)
        XCTAssertEqual(r.uses.count, 3)
        XCTAssertEqual(r.uses[1].cls, "SUAVE")
        XCTAssertEqual(r.uses[2].dUsedM ?? 0, 264, accuracy: 1e-6)
        XCTAssertEqual(r.distances.count, 7)
        XCTAssertEqual(r.distances[2].state, "VELOCIDAD_NO_FISICA")
        XCTAssertNil(r.distances[0].timeS)
        XCTAssertEqual(r.modeledDistances.count, 4)
        XCTAssertEqual(r.modeledDistances[0].distanceM, 1000, accuracy: 1e-9)
        XCTAssertEqual(r.modeledDistances[0].rowText, "1000 m · 50,0 s · 20,00 m/s")
        XCTAssertEqual(r.marks.count, 1)
        XCTAssertTrue(r.useText.contains("sin calibrar"))
    }

    func testVd3MissingWithOlderEngine() {
        let old = TrainingCriticalSpeed(["regla": "VD2", "activa": true, "disponible": true, "estado": "VALIDO", "cs_m_s": 14])
        XCTAssertFalse(old.usePresent || old.useAvailable)
        XCTAssertEqual(old.lastClassText, KbText.noData)
        XCTAssertEqual(old.strongText, KbText.noData)
        XCTAssertTrue(old.modeledDistances.isEmpty)
        let noFit = TrainingCriticalSpeed(["regla": "VD2", "estado": "POCOS_PUNTOS",
                                           "uso_d_prima": ["regla": "VD3", "disponible": false, "ultima_clase": NSNull(),
                                                           "sesiones_fuertes_recientes": NSNull(), "sesiones": [], "distancias_modeladas": []]])
        XCTAssertTrue(noFit.usePresent)
        XCTAssertFalse(noFit.useAvailable)
        XCTAssertNil(noFit.strongRecent)
        XCTAssertEqual(noFit.lastClassText, KbText.noData)
        XCTAssertEqual(TrainingCriticalSpeed.classText("FUERTE"), "Fuerte")
    }

    func testVd4SessionBalance() throws {
        var block = vd3Block
        block = block.replacingOccurrences(of: #""esfuerzo_relativo_pct":97.7,"clase":"CERCA_DEL_MAXIMO"}"#,
                                           with: #""esfuerzo_relativo_pct":97.7,"clase":"CERCA_DEL_MAXIMO","balance_d_prima_usada_pct":85.2,"balance_clase":"FUERTE","balance_cs_m_s":14.2,"balance_d_prima_m":290}"#)
        let r = TrainingCriticalSpeed(try XCTUnwrap(AvoJSON.object(Data(block.utf8))))
        XCTAssertTrue(r.hasLastBalance)
        XCTAssertEqual(r.uses[2].balanceUsedPct ?? 0, 85.2, accuracy: 1e-9)
        XCTAssertEqual(r.uses[2].balanceCls, "FUERTE")
        XCTAssertEqual(r.uses[1].balanceCls, "")
        XCTAssertNil(r.uses[1].balanceUsedPct)
        XCTAssertEqual(r.lastBalanceText, "Fuerte")
        XCTAssertEqual(r.lastBalanceCaption, "hasta el 85 % de la reserva, contando lo que recuperó entre rápidos")
        let sup = TrainingCriticalSpeed(try XCTUnwrap(AvoJSON.object(Data(block.replacingOccurrences(of: #""balance_clase":"FUERTE""#, with: #""balance_clase":"SUPERADO""#).utf8))))
        XCTAssertEqual(sup.lastBalanceText, "Por encima de su modelo")
        XCTAssertTrue(sup.lastBalanceCaption.contains("rehacer"))
        // sin balance (motor anterior o sin CS al analizar)
        let none = TrainingCriticalSpeed(try XCTUnwrap(AvoJSON.object(Data(vd3Block.utf8))))
        XCTAssertFalse(none.hasLastBalance)
        XCTAssertEqual(none.lastBalanceText, KbText.noData)
    }
}
