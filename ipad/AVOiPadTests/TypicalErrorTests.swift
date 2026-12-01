import XCTest
@testable import AVO_Horse

/// Error típico propio en la historia (motor 2.0.0-dev46, RB1/TE2/MV1): «estado.error_tipico» de «avo-training-analysis».
/// La fixture la escribió el motor con los 6 trabajos de LUNA en arena (14–29/11/2026, cada 3 días, jinete ANA, 14–17 °C)
/// con V200 9,00 · 9,18 · 9,09 · 9,12 · 9,05 · 9,10 m/s (CRUCE_200_10S): un bloque de 6, TE propio 0,68 % → se usa el
/// mínimo del 1 % (0,091 m/s), cambio mínimo detectable 0,25 m/s; el estado sigue NORMAL.
final class TypicalErrorTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: TypicalErrorTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("te_training_history_psi"))
        let t: TrainingTypicalError = r.errorTipico
        XCTAssertTrue(t.present && t.available)
        XCTAssertEqual(t.level, "INFO")
        XCTAssertFalse(t.validated)
        XCTAssertFalse(t.changesState)
        XCTAssertEqual(t.metrics.count, 5)
        let v = try XCTUnwrap(t.metric("V200"))
        XCTAssertEqual(v.origin, "PROPIO")
        XCTAssertEqual(v.method, "CRUCE_200_10S")
        XCTAssertEqual(v.blocks, 1)
        XCTAssertEqual(v.sessionsInBlocks, 6)
        XCTAssertEqual(v.tePct ?? 0, 1, accuracy: 1e-9)
        XCTAssertEqual(v.mdc ?? 0, 0.25, accuracy: 1e-9)
        XCTAssertEqual(v.teText, "± 0,09 m/s (1,0 %)")
        XCTAssertEqual(v.mdcText, "Cambio real a partir de 0,25 m/s")
        XCTAssertEqual(v.originText, "Propio · 1 bloque, 6 sesiones")
        XCTAssertNil(v.fixedText)
        let z = try XCTUnwrap(t.metric("ZANCADA_V_REF_1"))
        XCTAssertEqual(z.fixedRule, "A7")
        XCTAssertEqual(z.fixedClass, "POR_ENCIMA_DEL_RUIDO")
        XCTAssertEqual(z.fixedText, "Aviso de zancada (10 cm) por encima de su variación habitual")
        let p = try XCTUnwrap(t.metric("RECUPERACION_FC_1MIN"))
        XCTAssertEqual(p.unit, "lpm")
        XCTAssertEqual(r.nivel, "NORMAL")   // nunca sube el estado
    }

    func testNullsAndMissingBlock() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"disponible":true,"nivel":"INFO","validado":false,"cambia_estado":false,"motivo":null,
            "metricas":[{"metrica":"V200","unidad":"m/s","grupo":"FC","metodo":"CRUCE_200_10S","ultima":{"fecha":"2026-11-20","sesion":"A","valor":9.1},
            "comparables":2,"bloques":0,"sesiones_en_bloques":0,"gl":0,"sin_temperatura":2,"te_propio_pct":null,"te_propio":null,
            "origen":"POR_DEFECTO_TE2_NO_ESTANDAR","te_pct":4.5,"te":0.41,"cambio_minimo_detectable_pct":12.5,"cambio_minimo_detectable":1.13,
            "cambio_minimo_detectable_propio":null,"umbral_fijo":null,"etiqueta":"E-r/I","detalle_bloques":[]},
            {"metrica":"RECUPERACION_FC_1MIN","unidad":"lpm","grupo":"FC","origen":"SIN_TE","te_pct":null,"te":null,
            "cambio_minimo_detectable":null,"umbral_fijo":null}],
            "notas":["V200: sin TE propio"]}
            """#)
        let t = TrainingTypicalError(o)
        XCTAssertTrue(t.present && t.available)
        let v = try XCTUnwrap(t.metric("V200"))
        XCTAssertEqual(v.originText, "Por defecto (sesión no estandarizada)")
        XCTAssertEqual(v.teText, "± 0,41 m/s (4,5 %)")
        let r = try XCTUnwrap(t.metric("RECUPERACION_FC_1MIN"))
        XCTAssertNil(r.te)
        XCTAssertEqual(r.teText, KbText.noData)
        XCTAssertEqual(r.mdcText, "Sin error típico de referencia")
        XCTAssertEqual(r.originText, "Faltan sesiones repetidas")
        XCTAssertEqual(t.notes.count, 1)
        let none = TrainingTypicalError(nil)
        XCTAssertFalse(none.present || none.available)
        XCTAssertTrue(none.metrics.isEmpty)
    }
}
