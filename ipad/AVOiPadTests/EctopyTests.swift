import XCTest
@testable import AVO_Horse

/// Latidos adelantados en la historia (EC1; motor 2.0.0-dev58): «estado.ectopia» de «avo-training-analysis».
/// La fixture la escribió el motor con 5 sesiones de LUNA (PSI) con galope: recuperación con 1, 1, 1, 8 y 8 candidatos en
/// 1000 latidos. La 4.ª sale por encima (Poisson) y la 5.ª frente a (1, 1, 1, 8): λ = 11,5/4000 = 2,875 por 1000,
/// P(X ≥ 8) = 0,0094 < 0,01 → 2 de las 3 últimas por encima → REPETIDO.
final class EctopyTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: EctopyTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("ect_training_history_psi"))
        let e: TrainingEctopy = r.ectopia
        XCTAssertTrue(e.present && e.active && e.available)
        XCTAssertEqual(e.level, "INFO")
        XCTAssertFalse(e.validated)
        XCTAssertFalse(e.changesState)
        XCTAssertEqual(e.state, "REPETIDO")
        XCTAssertEqual(e.groups.count, 2)
        let rec: EctopyGroup = try XCTUnwrap(e.recovery)
        XCTAssertEqual(rec.reliability, "MEDIA_ALTA")
        XCTAssertEqual(rec.lastDate, "2026-12-11")
        XCTAssertEqual(rec.candidates, 8)
        XCTAssertEqual(rec.beats, 1000)
        XCTAssertEqual(rec.per1000 ?? 0, 8, accuracy: 1e-9)
        XCTAssertEqual(rec.baselinePer1000 ?? 0, 2.88, accuracy: 0.006)
        XCTAssertEqual(rec.baselineSessions, 4)
        XCTAssertEqual(rec.recentAbove, 2)
        XCTAssertEqual(rec.recentComplex, 1)
        XCTAssertEqual(rec.series.count, 5)
        XCTAssertTrue(rec.flagged)
        XCTAssertEqual(rec.valueText, "8,0 por 1000 latidos")
        XCTAssertEqual(rec.caption, "Más de lo habitual, repetido · suele 2,9")
        let g: EctopyGroup = try XCTUnwrap(e.gallop)
        XCTAssertEqual(g.reliability, "BAJA")
        XCTAssertEqual(g.state, "HABITUAL")
        XCTAssertTrue(g.caption.hasSuffix("lectura poco fiable"))
        XCTAssertEqual(e.notes.count, 1)
        XCTAssertTrue(e.text.contains("No es un diagnóstico"))
        XCTAssertEqual(r.nivel, "NORMAL")   // informativo: no cambia el estado
    }

    func testMissingBlock() {
        let none = TrainingEctopy(nil)   // motor anterior
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.state, "SIN_DATOS")
        XCTAssertNil(none.recovery)
        let empty = EctopyGroup(["grupo": "RECUPERACION", "estado": "SIN_DATOS", "ultima": NSNull(), "linea_base": NSNull()])
        XCTAssertFalse(empty.hasData)
        XCTAssertEqual(empty.valueText, KbText.noData)
        XCTAssertEqual(empty.caption, "Sin recuperación grabada")
    }
}
