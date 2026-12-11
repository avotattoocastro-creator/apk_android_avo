import XCTest
@testable import AVO_Horse

/// Coeficientes propios en la historia (TC5 y PC4; motor 2.0.0-dev57): «estado.coeficientes_propios» de
/// «avo-training-analysis». La fixture la escribió el motor con 6 sesiones de LUNA (PSI) en ARENA a 5, 25, 7, 23, 9 y
/// 21 °C: V200 ≈ 11·e^(−0,008·(T − 15)) con ruido (−0,885 % por °C), FC del canter a 8 m/s ≈ 150 + 0,8·(T − 15)
/// (+0,75 lpm por °C) y jinetes ANA (54–56 kg) y BEA (58–60 kg) con v600 ≈ 16 − 0,05·(kg − 54) (−0,0475 m/s por kg).
final class OwnCoefficientsTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: OwnCoefficientsTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("coef_training_history_psi"))
        let c: TrainingOwnCoefficients = r.coeficientesPropios
        XCTAssertTrue(c.present && c.active && c.available)
        XCTAssertEqual(c.level, "INFO")
        XCTAssertFalse(c.validated)
        XCTAssertFalse(c.applied)
        XCTAssertEqual(c.state, "ESTIMADO")
        XCTAssertEqual(c.fits.count, 4)
        let v = try XCTUnwrap(c.fit("V200"))
        XCTAssertTrue(v.estimated)
        XCTAssertEqual(v.rule, "TC5")
        XCTAssertEqual(v.n, 6)
        XCTAssertEqual(v.slopePct ?? 0, -0.885, accuracy: 0.001)
        XCTAssertEqual(v.clear, true)
        XCTAssertEqual(v.coherent, true)
        XCTAssertEqual(v.lastAtRef ?? 0, 11.026, accuracy: 0.001)
        XCTAssertEqual(v.caption, "Efecto claro · 6 sesiones")
        let f = try XCTUnwrap(c.fit("FC_CANTER"))
        XCTAssertEqual(f.valueText, "+0,75 lpm por °C")
        XCTAssertEqual(f.title, "Pulso a canter con el calor")
        let w = try XCTUnwrap(c.fit("V_ULTIMOS_600"))
        XCTAssertEqual(w.rule, "PC4")
        XCTAssertEqual(w.slope ?? 0, -0.0475, accuracy: 1e-4)
        let s = try XCTUnwrap(c.fit("ZANCADA_V_REF_1"))
        XCTAssertEqual(s.valueText, "0,0 cm por kg")
        XCTAssertNil(s.coherent)
        XCTAssertEqual(s.caption, "Aún no se distingue de cero · 6 sesiones")
        XCTAssertEqual(c.riders.count, 2)
        XCTAssertEqual(c.riders[0].text, "ANA frente a BEA: +0,19 m/s en los últimos 600 m (3 y 3 sesiones; claro)")
        XCTAssertEqual(c.riders[1].text, "ANA frente a BEA: 0,0 cm de zancada (3 y 3 sesiones; no distinguible)")
        XCTAssertEqual(r.nivel, "NORMAL")   // informativo: no cambia el estado
    }

    func testMissingBlockAndShortHistory() {
        let none = TrainingOwnCoefficients(nil)   // motor anterior
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.state, "SIN_DATOS")
        XCTAssertTrue(none.fits.isEmpty)
        let range = OwnCoefficientFit(["regla": "TC5", "metrica": "V200", "covariable": "TEMPERATURA", "estado": "RANGO_INSUFICIENTE",
                                       "n": 8, "rango": [10, 15], "pendiente": NSNull(), "efecto_claro": NSNull()])
        XCTAssertFalse(range.estimated)
        XCTAssertNil(range.clear)
        XCTAssertEqual(range.valueText, KbText.noData)
        XCTAssertEqual(range.caption, "Falta rango: 10–15 °C")
        let few = OwnCoefficientFit(["metrica": "V_ULTIMOS_600", "covariable": "PESO_JINETE", "estado": "SIN_DATOS", "n": 4])
        XCTAssertEqual(few.caption, "Pocas sesiones (4)")
    }
}
