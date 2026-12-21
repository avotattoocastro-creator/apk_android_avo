import XCTest
@testable import AVO_Horse

/// OB2–OB3 (motor 2.0.0-dev69): «estado.modelo_oseo_b». La fixture la escribió el motor (avo_training_cli) con 12 semanas
/// sintéticas de un PSI: canter 4 días y 900 m a 16 m/s dos días por semana; la lista de sesiones está recortada a 2.
final class BoneModelTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: BoneModelTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("bone_training_history_psi"))
        let b: TrainingBoneModel = r.modeloOseoB
        XCTAssertTrue(b.present && b.available)
        XCTAssertFalse(b.validated)
        XCTAssertFalse(b.startForgotten)
        XCTAssertEqual(b.state, "ACUMULA")
        XCTAssertEqual(b.stateTitle, "Acumula")
        XCTAssertEqual(b.windowDays, 28)
        XCTAssertEqual(b.sessionDays, 24)
        XCTAssertEqual(b.index ?? 0, 0.8378, accuracy: 1e-9)
        XCTAssertEqual(b.balanceText, "0,23 acumulado · 0,13 reparado en 28 días")
        XCTAssertEqual(b.rangeText, "0,84–1,14 según el punto de partida")
        XCTAssertEqual(b.weeks.count, 12)
        XCTAssertEqual(b.scenarios.count, 5)
        XCTAssertEqual(b.scenarios[0].title, "Seguir igual 28 días")
        XCTAssertEqual(b.scenarios[0].valueText, "+10 %")
        XCTAssertEqual(b.scenarios[3].title, "Descanso 28 días")
        XCTAssertEqual(b.scenarios[3].valueText, "−24 %")
        XCTAssertEqual(Set(b.scenarios.map { $0.id }).count, 5)
    }

    func testMissingAndNulls() {
        let none = TrainingBoneModel(nil)   // motor anterior
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.state, "SIN_DATOS")
        XCTAssertEqual(none.rangeText, KbText.noData)
        let start = TrainingBoneModel(["disponible": true, "estado": "INICIANDO", "indice": 0.5,
                                       "ventana": ["dias": 28, "formado": NSNull(), "reparado": NSNull()] as [String: Any]])
        XCTAssertEqual(start.balanceText, "Hacen falta 28 días")
        XCTAssertTrue(start.scenarios.isEmpty && start.weeks.isEmpty)
        XCTAssertEqual(BoneScenario(["escenario": "DESCANSO", "dias": 14, "cambio_pct": NSNull()]).valueText, KbText.noData)
    }
}
