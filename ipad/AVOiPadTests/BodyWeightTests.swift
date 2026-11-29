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
}
