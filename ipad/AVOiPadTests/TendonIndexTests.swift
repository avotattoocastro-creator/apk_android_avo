import XCTest
@testable import AVO_Horse

/// Índice tendinoso en la historia (motor 2.0.0-dev50): «estado.indice_tendinoso» de «avo-training-analysis».
/// La fixture la escribió el motor con los 6 trabajos de la fixture del prior (14–29/11/2026) pasados a SIRA (árabe,
/// edad_anos 3), going FIRME en 4 de 6 rápidos y ecografías AI 72 → 80 mm² (25/09 → 24/11, +11,1 %), sin antecedente:
/// EDAD, SUELO_FIRME (4/6 = 0,667) y ECOGRAFIA_CSA presentes → 3 de 7 → ALTA; orden TA1 (tendón primero). El estado
/// sigue NORMAL.
final class TendonIndexTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: TendonIndexTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("tendon_training_history_arabe"))
        let t: TrainingTendonIndex = r.indiceTendinoso
        XCTAssertTrue(t.present && t.active && t.available)
        XCTAssertEqual(t.level, "INFO")
        XCTAssertFalse(t.validated)
        XCTAssertEqual(t.breed, "ARABE")
        XCTAssertEqual(t.ageYears, 3)
        XCTAssertEqual(t.factors.count, 7)
        XCTAssertEqual(t.factors.map { $0.id }, ["EDAD", "REENTRADA", "ANTECEDENTE_TFDS", "SUELO_FIRME", "VERANO", "ECOGRAFIA_CSA", "FATIGA_SESION"])
        XCTAssertEqual(t.factors.filter { $0.state == "PRESENTE" }.map { $0.id }, ["EDAD", "SUELO_FIRME", "ECOGRAFIA_CSA"])
        XCTAssertEqual(t.factors[3].value ?? 0, 0.667, accuracy: 1e-9)
        XCTAssertEqual(t.factors[5].value ?? 0, 11.111, accuracy: 1e-9)
        XCTAssertEqual(t.factors[5].name, "Ecografía del tendón")
        XCTAssertEqual(t.factors[2].stateText, "No")
        XCTAssertEqual(t.presentCount, 3)
        XCTAssertEqual(t.evaluable, 7)
        XCTAssertEqual(t.unknown, 0)
        XCTAssertEqual(t.band, "ALTA")
        XCTAssertEqual(t.bandText, "Alta · 3 de 7 factores")
        XCTAssertNil(t.missingText)
        XCTAssertEqual(t.orderRule, "TA1")
        XCTAssertTrue(t.tendonFirst)
        XCTAssertEqual(t.orderText, "En árabes se revisa primero el tendón y después el hueso")
        XCTAssertEqual(r.nivel, "NORMAL")   // nunca sube el estado
    }

    func testMissingDataAndDisabled() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"reglas":["TENDON_INDICE_HEURISTICO","TA1","TA2"],"activo":true,"nivel":"INFO","validado":false,"raza":"PSI","raza_origen":"SESIONES",
            "edad_anos":4,"componentes":[{"componente":"EDAD","estado":"PRESENTE","valor":4,"etiqueta":"E-r/I","fuente":"PERKINS_2005","texto":"4 años"},
            {"componente":"VERANO","estado":"AUSENTE","valor":12,"etiqueta":"E-r/I","fuente":"REARDON_2012","texto":"mes 12"},
            {"componente":"REENTRADA","estado":"AUSENTE","valor":null,"etiqueta":"E","fuente":"CHOI_PARKIN_2025_TEXTO","texto":"-"},
            {"componente":"ECOGRAFIA_CSA","estado":"SIN_DATO","valor":null,"etiqueta":"E-r/I-raza","fuente":"BEAUMONT_2025","texto":"sin ecografías"}],
            "presentes":1,"evaluables":3,"sin_dato":4,"banda":"MODERADA","banda_maxima_posible":"ALTA",
            "orden_presentacion":{"regla":"TA2","origen":"RAZA","orden":["HUESO","TENDON"]},"notas":[]}
            """#)
        let t = TrainingTendonIndex(o)
        XCTAssertTrue(t.available)
        XCTAssertEqual(t.bandText, "Moderada · 1 de 3 factores")
        XCTAssertEqual(t.missingText, "Podría llegar a Alta: faltan 4 datos")
        XCTAssertFalse(t.tendonFirst)
        XCTAssertEqual(t.orderText, "En PSI se revisa primero el hueso y después el tendón")
        XCTAssertNil(t.factors[3].value)
        XCTAssertEqual(t.factors[3].stateText, "Sin dato")
        let off = TrainingTendonIndex(try EngineJSON.root(#"{"reglas":["TENDON_INDICE_HEURISTICO"],"activo":false,"nivel":"INFO","validado":false}"#))
        XCTAssertTrue(off.present)
        XCTAssertFalse(off.available)
        let none = TrainingTendonIndex(nil)
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.bandText, KbText.noData)
        XCTAssertEqual(TrainingTendonIndex.bandWord("SIN_DATOS_SUFICIENTES"), "Pocos datos")
    }
}
