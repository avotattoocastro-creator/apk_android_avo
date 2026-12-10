import XCTest
@testable import AVO_Horse

/// Coste cardíaco en la historia (CC1; motor 2.0.0-dev56): «estado.coste_cardiaco» de «avo-training-analysis».
/// La fixture la escribió el motor con 6 sesiones de LUNA (PSI) en ARENA. Canter a 8 m/s: 150, 152 (155 lpm a 8,5 m/s
/// ajustados) y 148 lpm de base (312,5 latidos/km) y 136, 137 y 135 las tres últimas (−14 lpm, −9,3 % → MEJORA_SOSTENIDA).
final class CardiacCostTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: CardiacCostTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("cost_training_history_psi"))
        let c: TrainingCardiacCost = r.costeCardiaco
        XCTAssertTrue(c.present && c.active && c.available)
        XCTAssertEqual(c.level, "INFO")
        XCTAssertFalse(c.validated)
        XCTAssertEqual(c.state, "MEJORA_SOSTENIDA")
        XCTAssertEqual(c.mainBand, "CANTER")
        XCTAssertEqual(c.bands.count, 3)
        let m: CardiacCostBand = try XCTUnwrap(c.main)
        XCTAssertEqual(m.lastDate, "2026-11-22")
        XCTAssertEqual(m.comparables, 5)
        XCTAssertEqual(m.beatsPerKm ?? 0, 281.3, accuracy: 0.11)
        XCTAssertEqual(m.sustainedBpm ?? 0, -14, accuracy: 1e-9)
        XCTAssertEqual(m.series.count, 6)
        XCTAssertFalse(m.ownError)
        XCTAssertEqual(m.valueText, "281 latidos/km")
        XCTAssertEqual(m.caption, "Le cuesta menos · −14 lpm a 8,0 m/s")
        XCTAssertEqual(c.bands[0].stateText, "Como siempre")
        XCTAssertFalse(c.bands[2].hasData)
        XCTAssertEqual(c.bands[2].valueText, KbText.noData)
        XCTAssertEqual(c.bands[2].caption, "Sin tramo estable")
        XCTAssertEqual(r.nivel, "NORMAL")   // informativo: no cambia el estado
    }

    func testMissingBlock() {
        let none = TrainingCardiacCost(nil)   // motor anterior
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.state, "SIN_DATOS")
        XCTAssertNil(none.main)
        let few = CardiacCostBand(["banda": "TROTE", "estado": "SIN_LINEA_BASE",
                                   "ultima": ["fecha": "2026-11-18", "latidos_por_km": 458.3, "velocidad_media_m_s": 4.0] as [String: Any],
                                   "comparables": 1, "cambio_lpm": NSNull(), "sostenido": NSNull()])
        XCTAssertEqual(few.caption, "Pocas sesiones · a 4,0 m/s")
        XCTAssertTrue(few.series.isEmpty)
    }
}
