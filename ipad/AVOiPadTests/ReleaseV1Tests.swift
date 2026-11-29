import XCTest
@testable import AVO_Horse

/// Versión 1.0 oficial (29/11/2026): manifiesto de privacidad, cumplimiento del calendario, pautas en lenguaje del
/// entrenador, «Cuadra hoy», pulso plegado y modo entrenador. Todo es añadido: lo anterior sigue igual.
final class ReleaseV1Tests: XCTestCase {
    // ---------------------------------------------------------------- App Store
    func testPrivacyManifestBundled() throws {
        let u: URL? = Bundle.main.url(forResource: "PrivacyInfo", withExtension: "xcprivacy")
        XCTAssertNotNil(u, "PrivacyInfo.xcprivacy debe ir en la raíz del paquete de la app")
        guard let url = u else { return }
        let d: Data = try Data(contentsOf: url)
        let p = try PropertyListSerialization.propertyList(from: d, format: nil) as? [String: Any]
        XCTAssertEqual(p?["NSPrivacyTracking"] as? Bool, false)
        let types: [[String: Any]] = (p?["NSPrivacyAccessedAPITypes"] as? [[String: Any]]) ?? []
        let cats: Set<String> = Set(types.compactMap { $0["NSPrivacyAccessedAPIType"] as? String })
        XCTAssertTrue(cats.contains("NSPrivacyAccessedAPICategoryUserDefaults"))
        XCTAssertTrue(cats.contains("NSPrivacyAccessedAPICategoryFileTimestamp"))
    }

    func testVersionText() {
        XCTAssertFalse(AvoReleaseInfo.version.isEmpty)
    }

    // ---------------------------------------------------------------- calendario
    func testComplianceRules() {
        typealias C = PlanCompliance
        XCTAssertEqual(C.evaluate(recommendedType: "RAPIDO", doneType: nil, isPast: false), .pending)
        XCTAssertEqual(C.evaluate(recommendedType: "RAPIDO", doneType: nil, isPast: true), .missed)
        XCTAssertEqual(C.evaluate(recommendedType: "LIBRE", doneType: nil, isPast: true), .asPlanned)
        XCTAssertEqual(C.evaluate(recommendedType: "RAPIDO", doneType: "RAPIDO", fastDoneM: 600, fastMaxM: 800, isPast: true), .asPlanned)
        XCTAssertEqual(C.evaluate(recommendedType: "RAPIDO", doneType: "RAPIDO", fastDoneM: 1200, fastMaxM: 800, isPast: true), .different)
        XCTAssertEqual(C.evaluate(recommendedType: "RAPIDO", doneType: "LENTO", isPast: true), .different)
        XCTAssertEqual(C.evaluate(recommendedType: "LENTO", doneType: "RAPIDO", isPast: true), .different)
        XCTAssertEqual(C.evaluate(recommendedType: "SUAVE", doneType: "LENTO", isPast: true), .asPlanned)
        XCTAssertEqual(C.evaluate(recommendedType: "LIBRE", doneType: "LENTO", isPast: true), .different)
        XCTAssertEqual(C.evaluate(recommendedType: nil, doneType: "LENTO", isPast: true), .unplanned)
    }

    // ---------------------------------------------------------------- pautas
    func testFriendlyRuleNames() {
        XCTAssertEqual(RuleText.friendly("RECUPERACION_RT1"), "72 h entre trabajos rápidos")
        XCTAssertEqual(RuleText.friendly("A3_RAMPA"), KbRule.title("A3_RAMPA"))
        XCTAssertEqual(RuleText.friendly("DESCONOCIDA_X9"), "X9")
        XCTAssertEqual(RuleText.list(["PLANIFICADOR_P4"], trainerMode: false), "P4")
        XCTAssertEqual(RuleText.list(["PLANIFICADOR_P4"], trainerMode: true), "Vuelta lenta tras un parón")
        XCTAssertEqual(RuleText.labelled(["RECUPERACION_RT2", "DESCONOCIDA_X9"]), "Día suave tras el esfuerzo (RT2) · X9")
    }

    // ---------------------------------------------------------------- cuadra hoy
    private func plan(limited: Bool = false, phase: String = "NORMAL", notes: [String] = []) -> WeekPlan {
        var w = WeekPlan(nil)
        w.present = true
        w.available = true
        w.limited = limited
        w.phase = phase
        w.fastTarget = 2
        w.fastDone = 1
        w.days = [
            WeekPlanDay(date: "2026-11-30", type: "LENTO", reason: "", fastMaxM: nil, rules: []),
            WeekPlanDay(date: "2026-12-01", type: "RAPIDO", reason: "", fastMaxM: 800, rules: []),
        ]
        w.notes = notes.map { WeekPlanNote(rule: $0, text: "", evidence: "") }
        return w
    }

    func testStableTodayStatus() {
        let ok = StableTodayStatus.from(plan(), today: "2026-11-30")
        XCTAssertEqual(ok.level, .ok)
        XCTAssertEqual(ok.today, "Lento")
        XCTAssertEqual(ok.fast, "1/2")
        XCTAssertFalse(ok.nextFast.isEmpty)
        XCTAssertNotEqual(ok.nextFast, "—")
        XCTAssertEqual(StableTodayStatus.from(plan(limited: true), today: "2026-11-30").level, .limit)
        XCTAssertEqual(StableTodayStatus.from(plan(phase: "REINCORPORACION_LENTA"), today: "2026-11-30").level, .watch)
        XCTAssertEqual(StableTodayStatus.from(plan(notes: ["PLANIFICADOR_P5"]), today: "2026-11-30").level, .watch)
        XCTAssertEqual(StableTodayStatus.from(nil, today: "2026-11-30").level, .unknown)
    }

    // ---------------------------------------------------------------- datos clave y modo entrenador
    func testPulseCollapse() {
        let off = KeyTile(id: "hrmax", label: "FC", value: "—", unit: "", caption: "Llega con el ECG de la cincha", available: false, group: 1)
        let on = KeyTile(id: "hrmax", label: "FC", value: "210", unit: "lpm", caption: "", available: true, group: 1)
        XCTAssertTrue(KeyData.pulseCollapsed([off, off]))
        XCTAssertFalse(KeyData.pulseCollapsed([off, on]))
        XCTAssertFalse(KeyData.pulseCollapsed([]))
    }

    func testTrainerModeHidesOnlyTechnicalTabs() {
        let all: [RootNavEntry] = RootView.visibleTrainingTabs(trainerMode: false)
        let trainer: [RootNavEntry] = RootView.visibleTrainingTabs(trainerMode: true)
        XCTAssertEqual(all.count, RootView.trainingTabs.count)
        XCTAssertEqual(trainer.count, all.count - 2)
        XCTAssertFalse(trainer.contains { $0.page == .gps || $0.page == .engine })
        XCTAssertTrue(trainer.contains { $0.page == .summary })
    }
}
