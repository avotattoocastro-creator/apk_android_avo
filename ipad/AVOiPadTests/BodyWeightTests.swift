import XCTest
@testable import AVO_Horse

/// Peso corporal en la historia (motor 2.0.0-dev43, PE1–PE3 y SO1): «estado.peso» de «avo-training-analysis». La fixture
/// la escribió el motor con 8 sesiones de LUNA (16–23/11/2026) con pesajes matinales en ayunas de la ficha de campo:
/// 500, 502, 498, 500, 501 y luego 490, 489 y 488 kg → −2,0, −2,2 y −2,4 % frente a la mediana de 500 kg: grado AVISO.
final class BodyWeightTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: BodyWeightTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("weight_training_history_psi"))
        let w: TrainingBodyWeight = r.peso
        XCTAssertTrue(w.present && w.available)
        XCTAssertEqual(w.level, "INFO")
        XCTAssertFalse(w.validated)
        XCTAssertFalse(w.changesState)
        XCTAssertEqual(w.grade, "AVISO")
        XCTAssertEqual(w.direction, "BAJA")
        XCTAssertEqual(w.mornings, 3)
        XCTAssertEqual(w.since, "2026-11-21")
        XCTAssertEqual(w.lastKg ?? 0, 488, accuracy: 1e-9)
        XCTAssertEqual(w.lastDevPct ?? 0, -2.4, accuracy: 1e-9)
        XCTAssertEqual(w.refKg ?? 0, 498, accuracy: 1e-9)
        XCTAssertEqual(w.valid, 8)
        XCTAssertEqual(w.series.count, 8)
        XCTAssertEqual(w.series[5].devPct ?? 0, -2.0, accuracy: 1e-9)
        XCTAssertEqual(w.series[5].origin, "FICHA")
        XCTAssertTrue(w.marks.contains { $0.rule == "PE2" && $0.level == "AVISO" })
        XCTAssertEqual(w.gradeText, "Bajada")
        XCTAssertEqual(w.deviationText, "-2,4 %")
        XCTAssertEqual(w.persistenceText, "3 mañanas seguidas")
        XCTAssertEqual(r.nivel, "NORMAL")   // nunca sube el estado
    }

    func testNullsTransportAndMissingBlock() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"disponible":true,"nivel":"INFO","validado":false,"cambia_estado":false,"motivo":null,"referencia_kg":null,
            "ultimo":null,"grado":"SIN_DATOS","persistencia":{"direccion":null,"mananas":0,"desde":null},"coincide_a9":false,
            "pesajes_validos":0,"pesajes_excluidos":2,
            "serie":[{"fecha":"2026-11-20","hora_utc":null,"kg":480,"origen":"FICHA","sesion":"A","estado":"NO_MATINAL",
            "referencia_kg":null,"referencia_n":0,"desvio_pct":null}],
            "transportes":[{"fecha":"2026-11-19","horas":4,"perdida_esperada_pct":2,"perdida_esperada_kg":9.6,
            "primer_pesaje":null,"primer_pesaje_desvio_pct":null}],"marcas":[],"notas":["2 pesos sin momento"]}
            """#)
        let w = TrainingBodyWeight(o)
        XCTAssertTrue(w.present && w.available)
        XCTAssertNil(w.lastKg)
        XCTAssertNil(w.refKg)
        XCTAssertEqual(w.lastText, KbText.noData)
        XCTAssertEqual(w.deviationText, KbText.noData)
        XCTAssertEqual(w.gradeText, KbText.noData)
        XCTAssertEqual(w.persistenceText, "Sin persistencia")
        XCTAssertEqual(WeightPoint.statusTitle(w.series[0].status), "No matinal")
        XCTAssertEqual(w.transports[0].text, "4,0 h · esperada 2,0 % (10 kg)")
        let none = TrainingBodyWeight(nil)
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.grade, "SIN_DATOS")
    }

    /// La ficha de campo lleva el momento del pesaje y las horas de transporte al motor.
    func testFieldSheetWeighMomentAndTransport() throws {
        var f = TrainingFieldSheet()
        XCTAssertTrue(f.isEmpty)
        f.peso_caballo_kg = 480
        f.peso_caballo_momento = "MATINAL_AYUNAS"
        f.transporte_horas = 3.5
        XCTAssertFalse(f.isEmpty)
        var o: [String: Any] = [:]
        f.merge(into: &o)
        let pesos = try XCTUnwrap(o["pesos"] as? [String: Any])
        XCTAssertEqual(pesos["caballo_momento"] as? String, "MATINAL_AYUNAS")
        XCTAssertEqual((o["transporte"] as? [String: Any])?["horas"] as? Double, 3.5)
        XCTAssertEqual(TrainingFieldSheet.label("MATINAL_AYUNAS"), "Mañana, en ayunas")
        let data = try JSONEncoder().encode(f)
        XCTAssertEqual(try JSONDecoder().decode(TrainingFieldSheet.self, from: data), f)
    }

    /// SO3 (motor 2.0.0-dev52): bloque «crecimiento» escrito por el motor para un potro de 2 años que crece 0,5 kg/d
    /// (recta de 38 pesajes, 3,5 kg/semana) y pesa 412 / 412,5 / 413 kg los 3 últimos días: −2,13 % frente a 422 kg
    /// esperados → AVISO, BAJA; frente a la mediana de PE2 solo −1,43 %.
    func testGrowthTrendSO3() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"disponible":true,"nivel":"INFO","validado":false,"cambia_estado":false,"motivo":null,"referencia_kg":419,
            "ultimo":{"fecha":"2026-04-01","kg":413,"desvio_pct":-1.43},"grado":"NORMAL",
            "persistencia":{"direccion":null,"mananas":0,"desde":null},"coincide_a9":false,
            "crecimiento":{"regla":"SO3","aplica":true,"evaluado":true,"validado":false,"edad_anos":2,"edad_origen":"EDAD_ANOS",
            "motivo":null,"ajuste":{"desde":"2026-01-29","hasta":"2026-03-25","pesajes":38,"ultimo_pesaje":"2026-03-25"},
            "pendiente_kg_semana":3.5,"pendiente_ajuste_kg_semana":3.5,"pendiente_recortada":false,"dispersion_kg":0,
            "dias_extrapolados":7,"esperado_kg":422,"desvio_pct":-2.13,"grado":"AVISO",
            "persistencia":{"direccion":"BAJA","mananas":3,"desde":"2026-03-30"},"evidencia":"SO3"},
            "pesajes_validos":45,"pesajes_excluidos":0,
            "serie":[{"fecha":"2026-04-01","hora_utc":null,"kg":413,"origen":"PESAJE","sesion":null,"estado":"VALIDO",
            "referencia_kg":419,"referencia_n":7,"desvio_pct":-1.43,"tendencia_kg":422,"desvio_tendencia_pct":-2.13}],
            "transportes":[],"marcas":[],"notas":[]}
            """#)
        let w = TrainingBodyWeight(o)
        XCTAssertEqual(w.grade, "NORMAL")
        let g = w.growth
        XCTAssertTrue(g.present && g.applies && g.evaluated)
        XCTAssertEqual(g.ageYears, 2)
        XCTAssertEqual(g.fitPoints, 38)
        XCTAssertEqual(g.grade, "AVISO")
        XCTAssertEqual(g.direction, "BAJA")
        XCTAssertEqual(g.mornings, 3)
        XCTAssertEqual(g.expectedKg ?? 0, 422, accuracy: 1e-9)
        XCTAssertEqual(g.deviationText, "-2,1 % (esperado 422 kg)")
        XCTAssertEqual(g.slopeText, "+3,5 kg/semana")
        XCTAssertEqual(g.gradeText, "Por debajo de su tendencia")
        XCTAssertEqual(w.series[0].trendKg ?? 0, 422, accuracy: 1e-9)
        XCTAssertEqual(w.series[0].trendDevPct ?? 0, -2.13, accuracy: 1e-9)
        // motor antiguo o caballo adulto: sin bloque o sin aplicar
        let old = WeightGrowth(nil)
        XCTAssertFalse(old.present || old.applies || old.evaluated)
        XCTAssertNil(old.ageYears)
        XCTAssertEqual(old.deviationText, KbText.noData)
        XCTAssertEqual(old.gradeText, KbText.noData)
        let adult = WeightGrowth(try EngineJSON.root(#"{"aplica":false,"evaluado":false,"edad_anos":4,"motivo":"edad 4 años (> 2): basta la mediana de PE2","ajuste":null,"esperado_kg":null,"grado":"SIN_DATOS"}"#))
        XCTAssertFalse(adult.applies)
        XCTAssertEqual(adult.ageYears, 4)
        XCTAssertNil(adult.slopeKgWeek)
    }

    /// PE4 (motor 2.0.0-dev63): error típico propio del peso. Valores del caso a mano del motor
    /// (tests/test_body_weight.cpp, pe4_typical_error_hand_values y pe4_noisy_routine_is_info_only).
    func testTypicalErrorPE4() throws {
        let ok = WeightTypicalError(try EngineJSON.root(#"""
            {"regla":"PE4","activo":true,"evaluado":true,"validado":false,"nivel":"INFO","cambia_estado":false,"motivo":null,
            "pares":7,"desde":"2026-02-16","hasta":"2026-02-23","media_kg":500.1,"diferencia_media_kg":0.14,"de_diferencias_kg":2.27,
            "te_kg":1.6,"te_pct":0.321,"cambio_minimo_detectable_pct":0.89,"aviso_pct":2,"aviso_dentro_del_ruido":false}
            """#))
        XCTAssertTrue(ok.present && ok.evaluated)
        XCTAssertEqual(ok.pairs, 7)
        XCTAssertEqual(ok.teKg ?? 0, 1.6, accuracy: 1e-9)
        XCTAssertEqual(ok.warnInNoise, false)
        XCTAssertEqual(ok.valueText, "±0,3 % (1,6 kg)")
        XCTAssertEqual(ok.captionText, "Cambio real desde 0,9 % · 7 pares")
        let noisy = WeightTypicalError(try EngineJSON.root(#"""
            {"regla":"PE4","evaluado":true,"pares":7,"te_kg":13.57,"te_pct":2.708,"cambio_minimo_detectable_pct":7.51,
            "aviso_pct":2,"aviso_dentro_del_ruido":true}
            """#))
        XCTAssertEqual(noisy.warnInNoise, true)
        XCTAssertEqual(noisy.captionText, "Cambio real desde 7,5 % · 7 pares · el aviso del 2 % queda dentro de la variación")
        let few = WeightTypicalError(try EngineJSON.root(#"""
            {"regla":"PE4","evaluado":false,"motivo":"pocos pares de pesajes válidos separados ≤ 2 d en los últimos 60 d (2 de 6)",
            "pares":2,"te_kg":null,"te_pct":null,"cambio_minimo_detectable_pct":null,"aviso_pct":2,"aviso_dentro_del_ruido":null}
            """#))
        XCTAssertFalse(few.evaluated)
        XCTAssertNil(few.warnInNoise)
        XCTAssertNil(few.teKg)
        XCTAssertEqual(few.valueText, KbText.noData)
        XCTAssertTrue(few.captionText.hasPrefix("Pocos pares"))
        // motor antiguo: sin bloque
        let old = WeightTypicalError(nil)
        XCTAssertFalse(old.present || old.evaluated)
        XCTAssertNil(old.warnInNoise)
    }
}
