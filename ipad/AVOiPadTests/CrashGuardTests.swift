import XCTest
@testable import AVO_Horse

/// Protección contra cierres en bucle al arrancar (29/11/2026).
final class CrashGuardTests: XCTestCase {
    func testLeftoverTaskBecomesSuspectUntilEngineChanges() throws {
        let root: String = NSTemporaryDirectory() + "crashguard-" + UUID().uuidString
        try FileManager.default.createDirectory(atPath: root, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(atPath: root) }
        // 1.ª ejecución: empieza a analizar y «se cierra» (no llama a end)
        CrashGuard.setup(root: root, engineVersion: "2.0.0-dev43")
        XCTAssertTrue(CrashGuard.newSuspects.isEmpty)
        CrashGuard.begin("motor:S1")
        CrashGuard.begin("importar:a.avr")
        CrashGuard.end("importar:a.avr")
        // 2.ª ejecución: lo que quedó a medias pasa a sospechoso y no se repite solo
        CrashGuard.setup(root: root, engineVersion: "2.0.0-dev43")
        XCTAssertEqual(CrashGuard.newSuspects, ["motor:S1"])
        XCTAssertTrue(CrashGuard.isSuspect("motor:S1"))
        XCTAssertFalse(CrashGuard.isSuspect("importar:a.avr"))
        XCTAssertEqual(CrashGuard.describe("motor:S1"), "el análisis del motor de la sesión S1")
        // 3.ª ejecución con la misma versión: sigue omitido, sin volver a avisar
        CrashGuard.setup(root: root, engineVersion: "2.0.0-dev43")
        XCTAssertTrue(CrashGuard.newSuspects.isEmpty)
        XCTAssertTrue(CrashGuard.isSuspect("motor:S1"))
        // a mano («Volver a analizar») deja de estar omitido
        CrashGuard.clear("motor:S1")
        XCTAssertFalse(CrashGuard.isSuspect("motor:S1"))
        // otra versión del motor olvida las sospechosas
        CrashGuard.begin("historia:H1")
        CrashGuard.setup(root: root, engineVersion: "2.0.0-dev43")
        XCTAssertTrue(CrashGuard.isSuspect("historia:H1"))
        CrashGuard.setup(root: root, engineVersion: "2.0.0-dev44")
        XCTAssertFalse(CrashGuard.isSuspect("historia:H1"))
    }
}
