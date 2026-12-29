import XCTest
@testable import AVO_Horse

/// Mismos vectores que core/src/test/.../casco/CascoConfigTest.kt y la autoprueba de Windows (firmware casco 5.1.0).
final class CascoConfigTests: XCTestCase {
    let defaultsHex = "013464000a0000010600d007b80b0000ff0000ff0000003cff003cff00ff0000ff00ff460000ff0000ff00ff0000ffffff000000"
    let customHex = "01342803070104060200dc0594111e00ff0000ff0000003cff003cff12345600ff00ff460000ff0000ff00ff0000ffffff000000"

    func testDefaultsMatchFirmware() {
        XCTAssertEqual(CascoConfig.hex(CascoConfig().encode()), defaultsHex)
        XCTAssertEqual(CascoConfig.decode(CascoConfig.unhex(defaultsHex)!), CascoConfig())
    }

    func testCustomRoundTrip() {
        var c = CascoConfig()
        c.brightness = 40; c.pattern = .respiracion; c.speedDs = 7; c.ring = .apagadoGrabando
        c.tap1 = .bateria; c.tap2 = .conectarMovil; c.tap3 = .grabar
        c.onHoldMs = 1500; c.offHoldMs = 4500; c.autoOffMin = 30
        c.colors[4] = 0x123456
        XCTAssertEqual(CascoConfig.hex(c.encode()), customHex)
        XCTAssertEqual(CascoConfig.decode(c.encode()), c)
    }

    func testAlwaysKeepsAWayToPair() {
        var c = CascoConfig()
        c.tap1 = .brillo; c.tap2 = .marca; c.tap3 = .nada
        XCTAssertEqual(c.sanitized().tap3, .conectarMovil)
    }

    func testClampsAndRejects() {
        var c = CascoConfig()
        c.brightness = 0; c.speedDs = 99; c.onHoldMs = 100; c.offHoldMs = 60000; c.autoOffMin = 999
        let s = c.sanitized()
        XCTAssertEqual([s.brightness, s.speedDs, s.onHoldMs, s.offHoldMs, s.autoOffMin], [5, 50, 500, 8000, 240])
        XCTAssertNil(CascoConfig.decode([UInt8](repeating: 0, count: 10)))
        XCTAssertEqual(Array(CascoConfig.writeRequest(CascoConfig()).prefix(3)), [2, 1, 52])
    }
}
