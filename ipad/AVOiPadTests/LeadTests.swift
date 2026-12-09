import XCTest
@testable import AVO_Horse

/// Mano de galope en curva en la historia (ML1; motor 2.0.0-dev54): «estado.mano_galope» de «avo-training-analysis».
/// La fixture la escribió el motor con 5 sesiones de LUNA (PSI) en ARENA con el signo de la mano fijado: antihorarias con
/// 20 %, 25 % y 30 % de mano de fuera en curva (mediana 25 %), una horaria (90 %, no comparable) y la última antihoraria
/// con 40 % (+15 pp ≥ 10 → MAS_MANO_DE_FUERA). El estado sigue NORMAL.
final class LeadTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: LeadTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("lead_training_history_psi"))
        let m: TrainingLead = r.manoGalope
        XCTAssertTrue(m.present && m.active && m.available)
        XCTAssertEqual(m.level, "INFO")
        XCTAssertFalse(m.validated)
        XCTAssertEqual(m.state, "MAS_MANO_DE_FUERA")
        XCTAssertEqual(m.sessionDate, "2026-11-18")
        XCTAssertEqual(m.direction, "ANTIHORARIO")
        XCTAssertEqual(m.directionText, "Antihoraria (a izquierdas)")
        XCTAssertEqual(m.comparables, 3)
        XCTAssertEqual(m.outsidePct ?? 0, 40, accuracy: 1e-9)
        XCTAssertEqual(m.baselinePct ?? 0, 25, accuracy: 1e-9)
        XCTAssertEqual(m.changePp ?? 0, 15, accuracy: 1e-9)
        XCTAssertEqual(m.straightCounterPct ?? 0, 25, accuracy: 1e-9)
        XCTAssertEqual(m.stateValue, "Más mano de fuera")
        XCTAssertEqual(m.outsideCaption, "40 % en curva · habitual 25 % (+15 pp)")
        XCTAssertEqual(m.sidesCaption, "curvas a izquierda 40 % · a derecha 40 %")
        XCTAssertNil(m.signText)
        XCTAssertTrue(m.text.contains("no es un riesgo de lesión"))
        XCTAssertEqual(r.nivel, "NORMAL")   // informativo: no cambia el estado
    }

    func testAutocalibratedAndEmpty() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"regla":"ML1","activo":true,"experimental":true,"validado":false,"nivel":"INFO","estado":"NO_APTA",
             "ultima":{"sesion":"S4","fecha":"2026-11-18","sentido_pista":"HORARIO","sentido_fuente":"DEDUCIDO","calibracion":"CURVAS",
                       "zancadas_curva":40,"mano_de_fuera_curva_pct":20,"mano_de_fuera_curva_izquierda_pct":null,
                       "mano_de_fuera_curva_derecha_pct":20,"asimetria_curvas_pp":null,"apta_tendencia":false},
             "comparables":0,"linea_base_mano_de_fuera_curva_pct":null,"cambio_pp":null,"signo_sugerido":-1,
             "sesiones_autocalibradas":5,"consistencia_signo":0.8,"texto":"Fija el signo de la mano."}
            """#)
        let m = TrainingLead(o)
        XCTAssertTrue(m.available)
        XCTAssertEqual(m.stateValue, "Mano sin fijar")
        XCTAssertEqual(m.directionText, "Horaria (a derechas) · deducido")
        XCTAssertEqual(m.outsideCaption, "20 % en curva")
        XCTAssertEqual(m.sidesCaption, "a derecha 20 %")
        XCTAssertEqual(m.signText, "−1")
        // bloque ausente (motor anterior) o sin sesión
        let none = TrainingLead(nil)
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.state, "SIN_DATOS")
        XCTAssertEqual(none.outsideCaption, KbText.noData)
        XCTAssertFalse(TrainingLead(["activo": true, "estado": "SIN_DATOS", "ultima": NSNull()]).available)
    }
}
