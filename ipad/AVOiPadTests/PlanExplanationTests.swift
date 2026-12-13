import XCTest
@testable import AVO_Horse

/// Capa 3 del planificador (motor 2.0.0-dev59, TRAINING 1.22.0): «semana_siguiente.explicacion» y «por_que» por día.
/// La fixture la escribió el motor (avo_training_cli) con 41 sesiones diarias de BRISA (PSI nacida en 2021) del 02/11 al
/// 12/12/2026: 700 m rápidos cada 4 días y 1000 m de canter diarios; V200 10,0 / 10,2 / 9,9 m/s y 10,6 el 10/12;
/// referencia 12/12/2026 y los 7 días siguientes («semana_calendario»: false).
/// Galope de 30 d (20/11–19/12): 6 × 700 = 4200 hechos + 2 × 700 propuestos = 5600 ≥ 5400 (90 % de 6 km) → CERCA.
/// Canter: 23 × 1000 + 4 × 1000 = 27000 → DENTRO. V200 +6 % sobre la mediana 10,0 (ruido 3 %) → SUBE, no autoriza.
final class PlanExplanationTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: PlanExplanationTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("explain_training_history_psi"))
        let w: WeekPlan = r.semanaSiguiente
        XCTAssertTrue(w.present && w.available)
        XCTAssertEqual(w.days.map { $0.type }, ["SUAVE", "LENTO", "RAPIDO", "SUAVE", "LENTO", "RAPIDO", "LIBRE"])
        let e: WeekPlanExplanation = w.explanation
        XCTAssertTrue(e.present && e.available)
        XCTAssertFalse(e.validated)
        XCTAssertEqual(e.confidence, "MEDIA")
        XCTAssertEqual(e.dataConfidence, "ALTA")
        XCTAssertEqual(e.limitedBy, ["SIN_CALIBRAR"])
        XCTAssertEqual(e.confidenceText, "Media")
        XCTAssertEqual(e.confidenceCaption, "6 de 8 semanas con datos · sin calibrar")
        XCTAssertEqual(e.coverage ?? 0, 1, accuracy: 1e-9)
        XCTAssertEqual(e.projections.count, 2)
        let g: WeekPlanProjection = try XCTUnwrap(e.projections.first { $0.metric == "GALOPE" })
        XCTAssertEqual(g.rule, "A2_GALOPE_30D")
        XCTAssertEqual(g.from, "2026-11-20")
        XCTAssertEqual(g.to, "2026-12-19")
        XCTAssertEqual(g.doneM ?? 0, 4200, accuracy: 1e-9)
        XCTAssertEqual(g.plannedM ?? 0, 1400, accuracy: 1e-9)
        XCTAssertEqual(g.projectedM ?? 0, 5600, accuracy: 1e-9)
        XCTAssertEqual(g.state, "CERCA")
        XCTAssertTrue(g.flagged)
        XCTAssertEqual(g.valueText, "5,6 de 6 km")
        XCTAssertEqual(g.stateText, "Cerca del límite")
        let c: WeekPlanProjection = try XCTUnwrap(e.projections.first { $0.metric == "CANTER" })
        XCTAssertEqual(c.projectedM ?? 0, 27000, accuracy: 1e-9)
        XCTAssertEqual(c.state, "DENTRO")
        XCTAssertFalse(c.flagged)
        XCTAssertEqual(e.v200State, "SUBE")
        XCTAssertEqual(e.v200ChangePct ?? 0, 6, accuracy: 1e-9)
        XCTAssertFalse(e.authorizesLoad)
        XCTAssertTrue(w.notes.map { $0.rule }.contains("PLANIFICADOR_EX1"))
        XCTAssertTrue(w.notes.map { $0.rule }.contains("PLANIFICADOR_EX3"))
        let fast: WeekPlanDay = w.days[2]
        XCTAssertEqual(fast.daysSinceHard, 3)
        XCTAssertTrue(fast.why.hasPrefix("rápido 1 de 2 de la pauta"))
        XCTAssertTrue(fast.evidence.hasPrefix("P1: E"))
        XCTAssertEqual(w.days[6].why, "día libre 1 de 1 de la semana (P2)")
    }

    func testMissingExplanation() throws {
        let e = WeekPlanExplanation(nil)
        XCTAssertFalse(e.present || e.available)
        XCTAssertTrue(e.projections.isEmpty)
        XCTAssertEqual(e.confidenceText, "sin datos")
        let p = WeekPlanProjection(["regla": "A2_GALOPE_30D", "metrica": "GALOPE", "estado": "SIN_DATOS", "proyectado_m": NSNull()])
        XCTAssertNil(p.projectedM)
        XCTAssertEqual(p.valueText, "sin datos")
        XCTAssertEqual(p.stateText, "Sin datos para proyectar")
        let d = WeekPlanDay(date: "2026-12-14", type: "LENTO", reason: "", fastMaxM: nil, rules: [])
        XCTAssertTrue(d.why.isEmpty && d.evidence.isEmpty)
        XCTAssertNil(d.daysSinceHard)
    }
}
