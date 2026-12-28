import XCTest
@testable import AVO_Horse

/// Capa 3 del planificador (motor 2.0.0-dev59, TRAINING 1.22.0): «semana_siguiente.explicacion» y «por_que» por día.
/// La fixture la escribió el motor (avo_training_cli) con 41 sesiones diarias de BRISA (PSI nacida en 2021) del 02/11 al
/// 12/12/2026: 700 m rápidos cada 4 días y 1000 m de canter diarios; V200 10,0 / 10,2 / 9,9 m/s y 10,6 el 10/12;
/// referencia 12/12/2026 y los 7 días siguientes («semana_calendario»: false).
/// Galope de 30 d (20/11–19/12): 6 × 700 = 4200 hechos + 2 × 700 propuestos = 5600 ≥ 5400 (90 % de 6 km) → CERCA.
/// Canter: 23 × 1000 + 4 × 1000 = 27000 → DENTRO. V200 +6 % sobre la mediana 10,0 (ruido 3 %) → SUBE, no autoriza.
final class PlanExplanationTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: PlanExplanationTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("explain_training_history_psi"))
        let w: WeekPlan = r.semanaSiguiente
        XCTAssertTrue(w.present && w.available)
        XCTAssertEqual(w.days.map { $0.type }, ["SUAVE", "LENTO", "RAPIDO", "SUAVE", "LENTO", "RAPIDO", "LIBRE"])
        let e: WeekPlanExplanation = w.explanation
        XCTAssertTrue(e.present && e.available)
        XCTAssertFalse(e.validated)
        XCTAssertEqual(e.confidence, "MEDIA")
        XCTAssertEqual(e.dataConfidence, "ALTA")
        XCTAssertEqual(e.limitedBy, ["SIN_CALIBRAR"])
        XCTAssertEqual(e.confidenceText, "Media")
        XCTAssertEqual(e.confidenceCaption, "6 de 8 semanas con datos · sin calibrar")
        XCTAssertEqual(e.coverage ?? 0, 1, accuracy: 1e-9)
        XCTAssertEqual(e.projections.count, 2)
        let g: WeekPlanProjection = try XCTUnwrap(e.projections.first { $0.metric == "GALOPE" })
        XCTAssertEqual(g.rule, "A2_GALOPE_30D")
        XCTAssertEqual(g.from, "2026-11-20")
        XCTAssertEqual(g.to, "2026-12-19")
        XCTAssertEqual(g.doneM ?? 0, 4200, accuracy: 1e-9)
        XCTAssertEqual(g.plannedM ?? 0, 1400, accuracy: 1e-9)
        XCTAssertEqual(g.projectedM ?? 0, 5600, accuracy: 1e-9)
        XCTAssertEqual(g.state, "CERCA")
        XCTAssertTrue(g.flagged)
        XCTAssertEqual(g.valueText, "5,6 de 6 km")
        XCTAssertEqual(g.stateText, "Cerca del límite")
        let c: WeekPlanProjection = try XCTUnwrap(e.projections.first { $0.metric == "CANTER" })
        XCTAssertEqual(c.projectedM ?? 0, 27000, accuracy: 1e-9)
        XCTAssertEqual(c.state, "DENTRO")
        XCTAssertFalse(c.flagged)
        XCTAssertEqual(e.v200State, "SUBE")
        XCTAssertEqual(e.v200ChangePct ?? 0, 6, accuracy: 1e-9)
        XCTAssertFalse(e.authorizesLoad)
        XCTAssertTrue(w.notes.map { $0.rule }.contains("PLANIFICADOR_EX1"))
        XCTAssertTrue(w.notes.map { $0.rule }.contains("PLANIFICADOR_EX3"))
        let fast: WeekPlanDay = w.days[2]
        XCTAssertEqual(fast.daysSinceHard, 3)
        XCTAssertTrue(fast.why.hasPrefix("rápido 1 de 2 de la pauta"))
        XCTAssertTrue(fast.evidence.hasPrefix("P1: E"))
        XCTAssertEqual(w.days[6].why, "día libre 1 de 1 de la semana (P2)")
    }

    /// EX4–EX6 (motor 2.0.0-dev72, TRAINING 1.30.0): «proyeccion_60d». Valores de la prueba del motor
    /// plan_projection.ramp_p5_ratio_return: A3 6400 / 3500 = 1,83 > 1,4 → SUPERA, caben 1,4 × 3500 − 4800 = 100 m;
    /// P5 165 m/día frente al P75 de 60; A6C 16/23 + 1 = 1,70 → DENTRO; A5/A6 sin rápido propuesto → SIN_DATOS.
    func testLongProjection() throws {
        let js: String = """
        {"disponible":true,"confianza":"MEDIA","proyeccion_30d":[],"carreras_con_distancia":1,"proyeccion_60d":[
         {"regla":"A3_RAMPA","desde":"2026-04-24","hasta":"2026-05-23","valor":1.828571,"umbral":1.4,"cerca":1.26,"unidad":"COCIENTE","margen_m":100,"estado":"SUPERA","motivo":null,"texto":"galope"},
         {"regla":"PLANIFICADOR_P5","valor":165,"umbral":60,"cerca":54,"unidad":"M_DIA","margen_m":0,"estado":"SUPERA"},
         {"regla":"A6C_COCIENTE_GALOPE","valor":1.695652,"umbral":1.6,"cerca":1.65,"unidad":"COCIENTE","margen_m":null,"estado":"DENTRO"},
         {"regla":"A5A6_VUELTA","valor":null,"umbral":90,"cerca":60,"unidad":"DIAS","estado":"SIN_DATOS","motivo":"sin rápidos ni carreras propuestos en la semana"}]}
        """
        let o = try XCTUnwrap(try JSONSerialization.jsonObject(with: Data(js.utf8)) as? [String: Any])
        let e = WeekPlanExplanation(o)
        XCTAssertEqual(e.longProjections.count, 4)
        XCTAssertEqual(e.racesWithDistance, 1)
        let a3: WeekPlanLongProjection = e.longProjections[0]
        XCTAssertEqual(a3.rule, "A3_RAMPA")
        XCTAssertEqual(a3.value ?? 0, 1.828571, accuracy: 1e-9)
        XCTAssertEqual(a3.valueText, "1,83 (límite 1,4)")
        XCTAssertEqual(a3.caption, "La regla se activaría · caben 100 m más")
        XCTAssertTrue(a3.flagged)
        XCTAssertEqual(e.longProjections[1].valueText, "165 m/día (P75 60)")
        let r: WeekPlanLongProjection = e.longProjections[2]
        XCTAssertEqual(r.valueText, "1,70 (aviso ≤ 1,6)")
        XCTAssertEqual(r.caption, "Dentro de la pauta")
        XCTAssertFalse(r.flagged)
        let v: WeekPlanLongProjection = e.longProjections[3]
        XCTAssertNil(v.value)
        XCTAssertEqual(v.valueText, "sin datos")
        XCTAssertEqual(v.stateText, "Sin datos para proyectar")
        XCTAssertEqual(RuleText.friendly("PLANIFICADOR_EX4"), "El plan subiría el rápido de golpe")
        // fixture de un motor anterior (sin «proyeccion_60d»): lista vacía
        let old: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("explain_training_history_psi"))
        XCTAssertTrue(old.semanaSiguiente.explanation.longProjections.isEmpty)
        XCTAssertEqual(old.semanaSiguiente.explanation.racesWithDistance, 0)
    }

    /// EX8 (motor 2.0.0-dev73, TRAINING 1.31.0): «proyeccion_semanas». Valores de la prueba del motor
    /// plan_horizon.repeated_week: A2 salta en la semana 4, A3 en la 3 y P5 en la 2; A1, A6B y A6C no saltan.
    func testHorizon() throws {
        let js: String = """
        {"disponible":true,"confianza":"MEDIA","proyeccion_30d":[],"proyeccion_semanas":{"disponible":true,"motivo":null,
         "semanas_horizonte":4,"estado":"SUPERA","texto":"repitiendo 4 semanas la semana tipo","semanas":[],"primera_semana":[
         {"regla":"A1_CANTER_30D","cerca":null,"supera":null,"supera_hasta":null},
         {"regla":"A2_GALOPE_30D","cerca":3,"supera":4,"supera_hasta":"2026-06-13"},
         {"regla":"A3_RAMPA","cerca":1,"supera":3,"supera_hasta":"2026-06-06"},
         {"regla":"PLANIFICADOR_P5","cerca":1,"supera":2,"supera_hasta":"2026-05-30"},
         {"regla":"A6B_POCO_GALOPE_60D","cerca":2,"supera":null,"supera_hasta":null},
         {"regla":"A6C_COCIENTE_GALOPE","cerca":null,"supera":null,"supera_hasta":null}]}}
        """
        let o = try XCTUnwrap(try JSONSerialization.jsonObject(with: Data(js.utf8)) as? [String: Any])
        let h: WeekPlanHorizon = WeekPlanExplanation(o).horizon
        XCTAssertTrue(h.present && h.available)
        XCTAssertEqual(h.weeks, 4)
        XCTAssertEqual(h.rules.count, 6)
        XCTAssertNil(h.rules[0].overWeek)
        XCTAssertEqual(h.rules[2].overWeek, 3)
        XCTAssertEqual(h.firstOver?.rule, "PLANIFICADOR_P5")
        XCTAssertEqual(h.valueText, "Semana 2: rápido en 60 d")
        XCTAssertEqual(h.caption, "Repitiendo esta semana · sin calibrar · cerca: poco galope en 60 d (semana 2)")
        XCTAssertTrue(h.flagged)
        XCTAssertEqual(RuleText.friendly("PLANIFICADOR_EX8"), "Si se repite esta semana, una regla saltaría")
        // sin saltos en el horizonte
        let calmJs: String = #"{"disponible":true,"semanas_horizonte":6,"estado":"DENTRO","primera_semana":[]}"#
        let calm = WeekPlanHorizon(try JSONSerialization.jsonObject(with: Data(calmJs.utf8)) as? [String: Any])
        XCTAssertEqual(calm.valueText, "Nada salta en 6 semanas")
        XCTAssertFalse(calm.flagged)
        // no disponible y motor anterior
        let offJs: String = #"{"disponible":false,"motivo":"sin sesiones con bloque de carga GNSS"}"#
        let off = WeekPlanHorizon(try JSONSerialization.jsonObject(with: Data(offJs.utf8)) as? [String: Any])
        XCTAssertEqual(off.valueText, "sin datos")
        XCTAssertEqual(off.caption, "Sin sesiones con bloque de carga GNSS.")
        let old: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("explain_training_history_psi"))
        XCTAssertFalse(old.semanaSiguiente.explanation.horizon.present)
    }

    /// EX9 (motor 2.0.0-dev75, TRAINING 1.33.0): «desviacion_linea_base». Valores de la prueba del motor
    /// plan_ex9.below_threshold_in_fast_day_text: zancada −0,15 m (BAJO_UMBRAL) y últimos 600 m +0,10 m/s (DENTRO).
    func testBaselineDeviation() throws {
        let js: String = """
        {"disponible":true,"confianza":"MEDIA","proyeccion_30d":[],"desviacion_linea_base":{"regla":"EX9","estado":"DISPONIBLE",
         "motivo":null,"sesion":"X20540","fecha":"2026-03-28","metricas":[
         {"regla":"A7","metrica":"zancada_v1_m","unidad":"m","ultima":6.35,"linea_base":6.5,"n_linea_base":5,"cambio":-0.15,"umbral":0.1,"bajo_umbral_3_ultimas":1,"estado":"BAJO_UMBRAL"},
         {"regla":"A8","metrica":"v_ultimos_600m","unidad":"m/s","ultima":16.1,"linea_base":16,"n_linea_base":5,"cambio":0.1,"umbral":0.2,"bajo_umbral_3_ultimas":0,"estado":"DENTRO"}],
         "texto":"Última sesión","dias_max":14,"validado":false}}
        """
        let o = try XCTUnwrap(try JSONSerialization.jsonObject(with: Data(js.utf8)) as? [String: Any])
        let b: WeekPlanBaseline = WeekPlanExplanation(o).baseline
        XCTAssertTrue(b.present && b.available && b.flagged)
        XCTAssertEqual(b.metrics.count, 2)
        XCTAssertEqual(b.metrics[0].changeText, "−0,15 m")
        XCTAssertEqual(b.metrics[1].changeText, "+0,10 m/s")
        XCTAssertEqual(b.valueText, "Zancada (1.ª velocidad) −0,15 m · Últimos 600 m +0,10 m/s")
        XCTAssertEqual(b.caption, "Revisar al caballo antes del rápido · Última sesión frente a lo habitual del caballo · sin calibrar")
        XCTAssertEqual(RuleText.friendly("PLANIFICADOR_EX9"), "Revisar al caballo antes del rápido")
        let noBase = WeekPlanBaselineMetric(["metrica": "zancada_v2_m", "unidad": "m", "cambio": NSNull(), "estado": "SIN_LINEA_BASE"])
        XCTAssertEqual(noBase.changeText, "sin línea base")
        XCTAssertFalse(noBase.flagged)
        let offJs: String = #"{"regla":"EX9","estado":"SIN_DATOS","motivo":"sin sesiones con datos de pista","metricas":[]}"#
        let off = WeekPlanBaseline(try JSONSerialization.jsonObject(with: Data(offJs.utf8)) as? [String: Any])
        XCTAssertFalse(off.available)
        XCTAssertEqual(off.valueText, "sin datos")
        XCTAssertEqual(off.caption, "Sin sesiones con datos de pista.")
        let old: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("explain_training_history_psi"))
        XCTAssertFalse(old.semanaSiguiente.explanation.baseline.present)
    }

    /// EX10 (motor 2.0.0-dev77, TRAINING 1.35.0): «semana_siguiente.cumplimiento» tal como lo escribe el motor en la prueba
    /// plan_ex10.more_fast_days_than_plan: 0 de 5 semanas SIGUE, 66,7 %, 3 rápidos hechos por semana frente a 2.
    func testPlanAdherence() throws {
        let js: String = """
        {"disponible":true,"dias":[],"pautas":[],"cumplimiento":{"regla":"EX10","estado":"DIFIERE","texto":"0 de 5 semanas",
         "semanas_pedidas":8,"semanas_evaluadas":5,"semanas_sigue":0,"semanas_para_calibrar":3,"cumplimiento_medio_pct":66.6667,
         "rapidos_propuestos":10,"rapidos_hechos":15,"rapidos_coinciden":10,"rapidos_extra":5,"rapidos_omitidos":0,
         "rapidos_sobre_tope":0,"separaciones_cortas":10,"rapidos_semana_hechos_mediana":3,"rapidos_semana_objetivo_mediana":2,
         "practica":"MAS_RAPIDOS","semanas":[{"desde":"2026-03-23","hasta":"2026-03-29","estado":"DIFIERE",
         "motivo":"1 rápido(s) fuera de lo propuesto; 2 con menos de 3 días desde el anterior","fase":"NORMAL","rapidos_objetivo":2,
         "rapidos_propuestos":2,"rapidos_hechos":3,"rapidos_coinciden":2,"mismo_dia":1,"cobertura_carga":1,"rapido_max_m":null,
         "cumplimiento_pct":66.6667,"propuesta":["RAPIDO","SUAVE","LENTO","RAPIDO","SUAVE","LENTO","LIBRE"],
         "hecho":["RAPIDO","LENTO","RAPIDO","LENTO","RAPIDO","LENTO","LIBRE"]},
         {"desde":"2026-02-16","hasta":"2026-02-22","estado":"SIN_PLAN","motivo":"sin historia antes de la semana","fase":null,
         "rapidos_objetivo":0,"rapidos_propuestos":0,"rapidos_hechos":2,"rapidos_coinciden":0,"cumplimiento_pct":null,"propuesta":[],
         "hecho":["LENTO","RAPIDO","LENTO","LENTO","RAPIDO","LENTO","LIBRE"]}],"validado":false}}
        """
        let o = try XCTUnwrap(try JSONSerialization.jsonObject(with: Data(js.utf8)) as? [String: Any])
        let a: WeekPlanAdherence = WeekPlan(o).adherence
        XCTAssertTrue(a.present && a.visible && a.flagged)
        XCTAssertEqual(a.weeks.count, 2)
        XCTAssertEqual(a.weeks[0].planned.count, 7)
        XCTAssertEqual(a.weeks[0].done[2], "RAPIDO")
        XCTAssertTrue(a.weeks[0].evaluated)
        XCTAssertFalse(a.weeks[1].evaluated)
        XCTAssertNil(a.weeks[1].adherencePct)
        XCTAssertEqual(a.valueText, "0 de 5 semanas · 67 % de rápidos en su día")
        XCTAssertEqual(a.caption, "La cuadra hace 3 rápidos por semana; la pauta propone 2 · faltan 3 para calibrar · sin calibrar")
        XCTAssertEqual(RuleText.friendly("PLANIFICADOR_EX10"), "La práctica de la cuadra difiere de la propuesta")
        let none = WeekPlanAdherence(["regla": "EX10", "estado": "SIN_DATOS", "semanas_evaluadas": 0, "cumplimiento_medio_pct": NSNull(), "semanas": []])
        XCTAssertTrue(none.visible)
        XCTAssertFalse(none.flagged)
        XCTAssertEqual(none.valueText, "sin datos")
        XCTAssertEqual(none.caption, "Sin semanas cerradas con datos de carga GNSS")
        XCTAssertFalse(WeekPlanAdherence(["estado": "DESACTIVADO"]).visible)
        let old: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("explain_training_history_psi"))
        XCTAssertFalse(old.semanaSiguiente.adherence.present)
    }

    func testMissingExplanation() throws {
        let e = WeekPlanExplanation(nil)
        XCTAssertFalse(e.present || e.available)
        XCTAssertTrue(e.projections.isEmpty)
        XCTAssertEqual(e.confidenceText, "sin datos")
        let p = WeekPlanProjection(["regla": "A2_GALOPE_30D", "metrica": "GALOPE", "estado": "SIN_DATOS", "proyectado_m": NSNull()])
        XCTAssertNil(p.projectedM)
        XCTAssertEqual(p.valueText, "sin datos")
        XCTAssertEqual(p.stateText, "Sin datos para proyectar")
        let d = WeekPlanDay(date: "2026-12-14", type: "LENTO", reason: "", fastMaxM: nil, rules: [])
        XCTAssertTrue(d.why.isEmpty && d.evidence.isEmpty)
        XCTAssertNil(d.daysSinceHard)
    }
}
