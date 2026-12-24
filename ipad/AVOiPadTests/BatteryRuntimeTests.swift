import XCTest
@testable import AVOiPad

final class BatteryRuntimeTests: XCTestCase {
    func testNominalWithoutHistory() {
        let r = BatteryRuntimeEstimator().remaining(pct: 48, charging: false)
        XCTAssertEqual(r, .init(minutes: 250, source: .estimada))
    }

    func testMeasuredSlope() {
        let e = BatteryRuntimeEstimator()
        for i in 0...120 { e.update(nowMs: Int64(i) * 10_000, pct: 60 - (i * 10 / 240), charging: false) }
        let r = e.remaining(pct: 55, charging: false)
        XCTAssertEqual(r?.source, .medida)
        XCTAssertTrue((190...250).contains(r?.minutes ?? 0), "\(String(describing: r))")
    }

    func testChargingResets() {
        let e = BatteryRuntimeEstimator()
        for i in 0...120 { e.update(nowMs: Int64(i) * 10_000, pct: 60 - (i * 10 / 240), charging: false) }
        e.update(nowMs: 1_300_000, pct: 55, charging: true)
        XCTAssertNil(e.remaining(pct: 55, charging: true))
        XCTAssertEqual(e.remaining(pct: 55, charging: false)?.source, .estimada)
    }

    func testCascoAndFormat() {
        XCTAssertTrue(BatteryRuntimeEstimator.isCasco("5.0.5"))
        XCTAssertFalse(BatteryRuntimeEstimator.isCasco("3.7.11"))
        XCTAssertFalse(BatteryRuntimeEstimator.isCasco(nil))
        XCTAssertEqual(BatteryRuntimeEstimator.format(250), "4 h 10 min")
        XCTAssertEqual(BatteryRuntimeEstimator.format(35), "35 min")
    }
}
