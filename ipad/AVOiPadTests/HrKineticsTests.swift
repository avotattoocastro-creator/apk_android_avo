import XCTest
@testable import AVO_Horse

/// Cinética de la FC en la historia (motor 2.0.0-dev40, CF2/RC1/FW1/WU3): «estado.cinetica_fc» de
/// «avo-training-analysis». La fixture la escribió el motor (avo_training_cli) con 5 sesiones de PSI en arena con
/// vuelta a la calma al paso: τ 80, 90, 100, 90 y 117 s; THR100 150, 160, 140, 150 y 180 s; FC del trote fijo a 4 m/s
/// 100, 102, 98, 100 y 109 lpm.
final class HrKineticsTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: HrKineticsTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("hrkin_training_history_psi"))
        let k: TrainingHrKinetics = r.cineticaFc
        XCTAssertTrue(k.present && k.available)
        XCTAssertEqual(k.level, "INFO")
        XCTAssertFalse(k.validated)
        XCTAssertEqual(k.ecgSessions, 5)
        XCTAssertEqual(k.lastId, "K4")
        XCTAssertEqual(k.cooldown, "PASO")
        XCTAssertEqual(k.metrics.count, 3)
        XCTAssertEqual(k.metrics[0].metric, "TAU_RECUPERACION")
        XCTAssertEqual(k.metrics[0].value ?? 0, 117, accuracy: 1e-9)
        XCTAssertEqual(k.metrics[0].median ?? 0, 90, accuracy: 1e-9)
        XCTAssertEqual(k.metrics[0].change ?? 0, 30, accuracy: 1e-9)
        XCTAssertTrue(k.metrics[0].marked)
        XCTAssertFalse(k.metrics[1].marked)
        XCTAssertEqual(k.metrics[2].changeUnit, "lpm")
        XCTAssertEqual(k.marks.count, 2)
        XCTAssertTrue(k.marks.contains { $0.rule == "FW1" && $0.sessionId == "K4" })
        XCTAssertEqual(TrainingHrKinetics.cooldownTitle("PASO"), "Al paso")
        XCTAssertTrue(k.metrics[0].changeText.hasPrefix("+30 %"))
        XCTAssertEqual(r.nivel, "NORMAL")
    }

    func testNullsAndMissingBlock() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"disponible":true,"nivel":"INFO","validado":false,"motivo":null,"sesiones_ecg":1,
            "ultima":{"id":"A","fecha":"2026-11-01","vuelta_calma":null,"calentamiento_m":null,"calentamiento_s":null,
            "metricas":[{"metrica":"TAU_RECUPERACION","regla":"CF2","unidad":"s","valor":null,"mediana":null,"mad":null,"n":0,
            "cambio":null,"cambio_unidad":"%","comparables":"x","marcada":false},
            {"metrica":"THR100","regla":"RC1","unidad":"s","valor":140,"mediana":null,"mad":null,"n":1,
            "cambio":null,"cambio_unidad":"%","comparables":"x","marcada":false}]},"marcas":[],"notas":["sin τ"]}
            """#)
        let k = TrainingHrKinetics(o)
        XCTAssertTrue(k.present && k.available)
        XCTAssertNil(k.warmupM)
        XCTAssertNil(k.metrics[0].value)
        XCTAssertEqual(k.metrics[0].valueText, KbText.noData)
        XCTAssertEqual(k.metrics[0].changeText, "Sin dato en la última sesión")
        XCTAssertEqual(k.metrics[1].changeText, "Pocas sesiones comparables (1)")
        XCTAssertEqual(TrainingHrKinetics.cooldownTitle(k.cooldown), KbText.noData)
        XCTAssertFalse(k.intensity.present)   // motor anterior a 2.0.0-dev67
        let none = TrainingHrKinetics(nil)
        XCTAssertFalse(none.present || none.available)
        XCTAssertTrue(none.metrics.isEmpty)
    }

    /// WU3B (motor 2.0.0-dev67): valores de la prueba del motor `wu3b.warmup_intensity_json_options_roundtrip`
    /// (base 3,0 · 3,2 · 3,4 · 3,2 m/s, última 4,1 m/s → +28,1 %).
    func testWarmupIntensity() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"reglas":["CF2","RC1","FW1","WU3","WU3B"],"disponible":true,"nivel":"INFO","validado":false,"motivo":null,"sesiones_ecg":5,
            "ultima":{"id":"W4","fecha":"2026-10-05","vuelta_calma":"PASO","calentamiento_m":2100,"calentamiento_s":null,
            "calentamiento_intensidad":{"regla":"WU3B","validado":false,"velocidad_media_m_s":4.1,"fc_media_lpm":110,
            "mediana_comparables_m_s":3.2,"n":4,"cambio_pct":28.1,"estado":"MAS_INTENSA"},
            "metricas":[{"metrica":"TAU_RECUPERACION","regla":"CF2","unidad":"s","valor":90,"mediana":90,"mad":0,"n":4,
            "cambio":0,"cambio_unidad":"%","comparables":"x","comparables_intensidad_distinta":3,"excluidas_intensidad":0,"marcada":false}]},
            "marcas":[{"fecha":"2026-10-05","id":"W4","regla":"WU3B","nivel":"INFO","texto":"calentamiento más intenso; no validado","evidencia":"Mukai 2010"}],
            "notas":[]}
            """#)
        let k = TrainingHrKinetics(o)
        XCTAssertTrue(k.intensity.present)
        XCTAssertEqual(k.intensity.state, "MAS_INTENSA")
        XCTAssertEqual(k.intensity.speed ?? 0, 4.1, accuracy: 1e-9)
        XCTAssertEqual(k.intensity.median ?? 0, 3.2, accuracy: 1e-9)
        XCTAssertEqual(k.intensity.n, 4)
        XCTAssertEqual(k.intensity.title, "Más intensa que la habitual")
        XCTAssertTrue(k.intensity.caption.contains("+28 %"))
        XCTAssertTrue(k.marks.contains { $0.rule == "WU3B" })
        let nodata = WarmupIntensity(try EngineJSON.root(#"{"velocidad_media_m_s":null,"mediana_comparables_m_s":null,"n":0,"cambio_pct":null,"estado":"SIN_DATO"}"#))
        XCTAssertTrue(nodata.present)
        XCTAssertNil(nodata.speed)
        XCTAssertEqual(nodata.title, KbText.noData)
        XCTAssertEqual(nodata.caption, "Sin velocidad del calentamiento")
        let nobase = WarmupIntensity(try EngineJSON.root(#"{"velocidad_media_m_s":3.3,"n":2,"cambio_pct":null,"estado":"SIN_BASE"}"#))
        XCTAssertEqual(nobase.title, "Pocas sesiones comparables")
        XCTAssertEqual(nobase.caption, AvoFormat.f(3.3, 2) + " m/s")
    }

    /// RB1-CF (motor 2.0.0-dev74): valores de la prueba del motor `rb1_cf.own_typical_error_and_noise_class`
    /// (τ 90 · 100 · 110 s → TE 10,56 %, CMD95 29,3 %; última 125 s, +25 %; FW1 100 · 102 · 98 lpm → CMD95 5,5 lpm).
    func testTypicalErrorNoise() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"reglas":["CF2","RC1","FW1","WU3","WU3B","RB1_CF"],"disponible":true,"nivel":"INFO","validado":false,"motivo":null,"sesiones_ecg":4,
            "ultima":{"id":"T8","fecha":"2026-10-08","vuelta_calma":"PASO","calentamiento_m":2000,"calentamiento_s":null,
            "metricas":[{"metrica":"TAU_RECUPERACION","regla":"CF2","unidad":"s","valor":125,"mediana":100,"mad":10,"n":3,
            "cambio":25,"cambio_unidad":"%","comparables":"x","comparables_intensidad_distinta":0,"excluidas_intensidad":0,"marcada":true,
            "error_tipico":{"regla":"RB1_CF","validado":false,"origen":"PROPIO","bloques":1,"sesiones_en_bloques":3,"te_pct":10.56,
            "te":10,"cambio_minimo_detectable":29.3,"ruido":"DENTRO_DEL_RUIDO","marca_suprimida":false,"etiqueta":"I (propio, sin calibrar)"}},
            {"metrica":"THR100","regla":"RC1","unidad":"s","valor":190,"mediana":150,"mad":10,"n":3,
            "cambio":26.7,"cambio_unidad":"%","comparables":"x","marcada":true,
            "error_tipico":{"origen":"REFERENCIA_HUMANA","bloques":0,"cambio_minimo_detectable":37.4,"ruido":"DENTRO_DEL_RUIDO","marca_suprimida":false}},
            {"metrica":"FC_TRAMO_FIJO","regla":"FW1","unidad":"lpm","valor":105,"mediana":100,"mad":2,"n":3,
            "cambio":5,"cambio_unidad":"lpm","comparables":"x","marcada":false,
            "error_tipico":{"origen":"PROPIO","bloques":1,"te":2,"cambio_minimo_detectable":5.5,"ruido":"DENTRO_DEL_RUIDO","marca_suprimida":false}}]},
            "marcas":[],"marcas_suprimidas_ruido":2,"notas":[]}
            """#)
        let k = TrainingHrKinetics(o)
        XCTAssertEqual(k.marksSuppressed, 2)
        let tau = k.metrics[0]
        XCTAssertEqual(tau.teOrigin, "PROPIO")
        XCTAssertEqual(tau.teBlocks, 1)
        XCTAssertEqual(tau.mdc ?? 0, 29.3, accuracy: 1e-9)
        XCTAssertEqual(tau.noise, "DENTRO_DEL_RUIDO")
        XCTAssertEqual(tau.noiseText, "Dentro de su variación habitual (±29 %)")
        XCTAssertTrue(tau.caption.hasPrefix("+25 %") && tau.caption.hasSuffix("(±29 %)"))
        XCTAssertTrue(k.metrics[1].noiseText.contains("referencia sin validar en caballos"))
        XCTAssertEqual(k.metrics[2].noiseText, "Dentro de su variación habitual (±" + AvoFormat.f(5.5, 1) + " lpm)")
        // motor anterior (sin «error_tipico»): sin texto de ruido y el pie es el cambio de siempre
        let old = try TrainingAnalysisResult.parse(try fixture("hrkin_training_history_psi")).cineticaFc
        XCTAssertTrue(old.metrics[0].teOrigin.isEmpty && old.metrics[0].noiseText.isEmpty)
        XCTAssertEqual(old.metrics[0].caption, old.metrics[0].changeText)
        XCTAssertEqual(old.marksSuppressed, 0)
    }
}
