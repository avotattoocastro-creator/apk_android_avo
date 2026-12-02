import XCTest
@testable import AVO_Horse

/// App universal (02/12/2026): en ancho compacto (iPhone) no hay columna lateral fija; en el iPad, como siempre.
final class UniversalIPhoneTests: XCTestCase {
    func testColumnsOnIPadUnchanged() {
        XCTAssertEqual(RootView.defaultColumns(.sessions, compact: false), .doubleColumn)
        XCTAssertEqual(RootView.defaultColumns(.home, compact: false), .detailOnly)
        XCTAssertEqual(RootView.defaultColumns(.camera, compact: false), .detailOnly)
    }

    func testIPhoneHidesSidebarEverywhere() {
        for p in [Page.sessions, .calendar, .stable, .home, .camera, .summary] {
            XCTAssertEqual(RootView.defaultColumns(p, compact: true), .detailOnly, "\(p)")
        }
    }

    func testIPhoneOrientationsDeclared() {
        let o = Bundle.main.infoDictionary?["UISupportedInterfaceOrientations"] as? [String] ?? []
        XCTAssertTrue(o.contains("UIInterfaceOrientationPortrait"))
        XCTAssertFalse(AvoDevice.name.isEmpty)
    }
}
