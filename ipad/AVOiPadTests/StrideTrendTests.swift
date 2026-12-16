import XCTest
@testable import AVO_Horse

/// Zancada por tramos en la historia (ZT2; motor 2.0.0-dev64): «estado.zancada_tendencia» de «avo-training-analysis».
/// La fixture la escribió el motor con 6 sesiones de LUNA (PSI) en ARENA, galope por tramos a 15 m/s: 6,50, 6,52 (6,879 m
/// a 16 m/s ajustados con 0,359 m por m/s) y 6,48 m de base y 6,30, 6,31 y 6,29 m las tres últimas (−20 cm, −3,1 %).
final class StrideTrendTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: StrideTrendTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("stride_trend_training_history_psi"))
        let z: TrainingStrideTrend = r.zancadaTendencia
        XCTAssertTrue(z.present && z.active && z.available)
        XCTAssertEqual(z.level, "INFO")
        XCTAssertFalse(z.validated)
        XCTAssertEqual(z.state, "MAS_CORTA_SOSTENIDA")
        XCTAssertEqual(z.mainGait, "GALOPE")
        XCTAssertEqual(z.gaits.count, 2)
        let m: StrideTrendGait = try XCTUnwrap(z.main)
        XCTAssertEqual(m.lastDate, "2026-11-22")
        XCTAssertEqual(m.comparables, 5)
        XCTAssertEqual(m.segments, 4)
        XCTAssertEqual(m.length ?? 0, 6.29, accuracy: 1e-9)
        XCTAssertEqual(m.sustainedCm ?? 0, -20, accuracy: 0.051)
        XCTAssertEqual(m.slopeOrigin, "PUBLICADA")
        XCTAssertEqual(m.series.count, 6)
        XCTAssertEqual(m.series[1].adjusted, 6.52, accuracy: 1e-3)
        XCTAssertEqual(m.valueText, "6,29 m")
        XCTAssertEqual(m.caption, "Más corta · −20 cm a 15,0 m/s")
        XCTAssertFalse(z.gaits[0].hasData)
        XCTAssertEqual(z.gaits[0].valueText, KbText.noData)
        XCTAssertEqual(z.gaits[0].caption, "Sin tramos de 200 m")
        XCTAssertEqual(r.nivel, "NORMAL")   // informativo: no cambia el estado
    }

    func testMissingBlock() {
        let none = TrainingStrideTrend(nil)   // motor anterior
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.state, "SIN_DATOS")
        XCTAssertNil(none.main)
        let few = StrideTrendGait(["aire": "TROTE", "estado": "SIN_LINEA_BASE",
                                   "ultima": ["fecha": "2026-11-18", "longitud_zancada_m": 2.71, "velocidad_m_s": 4.0, "tramos": 3] as [String: Any],
                                   "comparables": 1, "cambio_cm": NSNull(), "sostenido": NSNull()])
        XCTAssertEqual(few.caption, "Pocas sesiones · a 4,0 m/s")
        XCTAssertEqual(few.title, "Al trote")
        XCTAssertTrue(few.series.isEmpty)
    }
}
