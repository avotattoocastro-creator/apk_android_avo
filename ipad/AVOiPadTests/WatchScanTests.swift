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
