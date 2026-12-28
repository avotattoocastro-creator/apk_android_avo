import XCTest
@testable import AVO_Horse

/// «Buscar dispositivos» (Reloj Wi-Fi): bandas de señal iguales a las de Android BleScanner (> −70 dBm buena, > −85
/// regular, si no débil; 0 = ya conectado a iOS, sin RSSI de anuncio).
final class WatchScanTests: XCTestCase {
    func testSignalLevels() {
        XCTAssertEqual(WatchWifiModel.signalLevel(-55), 2)
        XCTAssertEqual(WatchWifiModel.signalLevel(-70), 1)
        XCTAssertEqual(WatchWifiModel.signalLevel(-84), 1)
        XCTAssertEqual(WatchWifiModel.signalLevel(-85), 0)
        XCTAssertEqual(WatchWifiModel.signalLevel(-127), 0)
        XCTAssertEqual(WatchWifiModel.signalLevel(0), 2)
    }

    func testFoundAddressIsIdentifier() {
        let id = UUID()
        let f = BleWatchFound(identifier: id, name: "AVO_1A2B", rssi: -60)
        XCTAssertEqual(f.addressText, id.uuidString)
        XCTAssertTrue(AvoGatt.isWatchName(f.name))
    }
}

/// Cincha enlazada (en directo): TELEMETRY v2 girthPresent (78) y girthLost u32 LE (79) y casco por firmware 5.x.
final class GirthLinkTests: XCTestCase {
    func testGirthFromTelemetry() throws {
        var p = [UInt8](repeating: 0, count: 83)
        p[78] = 1
        p[79] = 0x10; p[80] = 0x27; p[81] = 0; p[82] = 0   // 10 000
        let g = try XCTUnwrap(WatchWifiModel.girthFromTelemetry(p))
        XCTAssertTrue(g.present)
        XCTAssertEqual(g.lost, 10_000)
        p[78] = 0; p[82] = 1
        let g2 = try XCTUnwrap(WatchWifiModel.girthFromTelemetry(p))
        XCTAssertFalse(g2.present)
        XCTAssertEqual(g2.lost, 16_787_216)
        XCTAssertNil(WatchWifiModel.girthFromTelemetry([UInt8](repeating: 0, count: 82)))
    }

    func testCascoFirmware() {
        XCTAssertTrue(WatchWifiModel.isCascoFirmware("5.0.0"))
        XCTAssertTrue(WatchWifiModel.isCascoFirmware("5.0.2"))
        XCTAssertFalse(WatchWifiModel.isCascoFirmware("3.7.11"))
        XCTAssertFalse(WatchWifiModel.isCascoFirmware(""))
    }
}
