import XCTest
@testable import AVO_Horse

/// Línea base de la playa por franja (motor 2.0.0-dev39, PL2–PL6): «estado.playa» de «avo-training-analysis». La fixture
/// la escribió el motor (avo_training_cli) con 9 sesiones de PSI: 4 en seca profunda (13 m/s → 5,90 m; 15 → 6,60) y
/// 5 en orilla firme (14 → 6,60; 16 → 7,30); la última con humedad 11 %, nota DURO y el 60 % del trabajo en su franja.
final class BeachBaselineTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: BeachBaselineTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("beach_training_history_psi"))
        let p: TrainingBeachBaseline = r.playa
        XCTAssertTrue(p.present && p.available)
        XCTAssertEqual(p.level, "INFO")
        XCTAssertFalse(p.validated)
        XCTAssertEqual(p.beachSessions, 9)
        XCTAssertEqual(p.refBand, "ORILLA_FIRME")
        XCTAssertEqual(p.slopeOrigin, "PROPIA")
        XCTAssertEqual(p.slopeStride ?? 0, 0.35, accuracy: 1e-9)
        XCTAssertEqual(p.commonSpeed ?? 0, 14.5, accuracy: 1e-9)
        XCTAssertEqual(p.bands.count, 2)
        XCTAssertEqual(p.bands[0].band, "ORILLA_FIRME")
        XCTAssertEqual(p.bands[1].strideEffect ?? 0, -0.35, accuracy: 1e-9)
        XCTAssertEqual(p.bands[0].impactsKm.median ?? 0, 1.5, accuracy: 1e-9)
        XCTAssertNil(p.bands[0].v200.median)
        XCTAssertEqual(p.lastSoilClass, "SECA")
        XCTAssertEqual(p.lastImpactsRelative ?? 0, 2, accuracy: 1e-9)
        XCTAssertEqual(p.fastFirm7d, 3)
        XCTAssertEqual(p.marks.count, 4)
        XCTAssertTrue(p.marks.contains { $0.rule == "PL6_RAPIDO_ORILLA_COMPACTA" && $0.sessionId == "O4" })
        XCTAssertEqual(TrainingBeachBaseline.bandTitle("SECA_PROFUNDA"), "Seca profunda")
        XCTAssertEqual(TrainingBeachBaseline.soilTitle("SECA"), "Seca (≤ 13 %)")
        XCTAssertTrue(p.slopeText.hasSuffix("(propia)"))
    }

    func testNullsAndMissingBlock() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"disponible":false,"nivel":"INFO","validado":false,"motivo":"sin sesiones de playa con franja (anotada o automática) en la ventana",
            "sesiones_playa":0,"franja_referencia":null,"pl3":{"pendiente_zancada_m_por_m_s":0.359,"origen_pendiente":"PFAU_2024",
            "pares":0,"velocidad_comun_m_s":null},"franjas":[],"ultima_sesion":null,"rapidos_orilla_firme_7d":0,"marcas":[],"notas":[]}
            """#)
        let p = TrainingBeachBaseline(o)
        XCTAssertTrue(p.present)
        XCTAssertFalse(p.available)
        XCTAssertNil(p.commonSpeed)
        XCTAssertTrue(p.refBand.isEmpty && p.lastBand.isEmpty)
        XCTAssertNil(p.lastImpactsKm)
        XCTAssertEqual(TrainingBeachBaseline.soilTitle(p.lastSoilClass), KbText.noData)
        XCTAssertTrue(p.slopeText.hasSuffix("(Pfau 2024)"))
        // historia sin el bloque (motor anterior): no presente
        let none = TrainingBeachBaseline(nil)
        XCTAssertFalse(none.present || none.available)
        XCTAssertTrue(none.bands.isEmpty)
    }

    /// PL3B y PL4B (motor 2.0.0-dev71): valores de la prueba del motor «playa_pl4b.pl3b_pl4b_baseline_by_hand».
    func testPl3bPl4bBlock() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"disponible":true,"nivel":"INFO","validado":false,"sesiones_playa":10,"franja_referencia":"ORILLA_FIRME",
            "pl3":{"pendiente_zancada_m_por_m_s":0.38,"origen_pendiente":"PROPIA_ZANCADAS","pares":20,"velocidad_comun_m_s":14.5,
            "zancadas":{"regla":"PL3B","activa":true,"zancadas":400,"sesiones":10,"usada":true}},
            "pl4b":{"regla":"PL4B","activa":true,"nivel":"INFO","validado":false,"sesiones":10,"zancadas":400,
            "origen_pendiente":"PROPIA_ZANCADAS","pendiente_g_por_m_s":0.05,"velocidad_comun_m_s":13.5,"franja_referencia":"ORILLA_FIRME"},
            "franjas":[{"franja":"ORILLA_FIRME","sesiones":5,"linea_base_utilizable":true,"pico_vertical_g":{"mediana":1.975,"mad":0.05,"n":5},"efecto_pico_vertical_g":0},
            {"franja":"HUMEDA_PROFUNDA","sesiones":5,"linea_base_utilizable":true,"pico_vertical_g":{"mediana":1.725,"mad":0.05,"n":5},"efecto_pico_vertical_g":-0.25}],
            "ultima_sesion":{"id":"H4","franja":"HUMEDA_PROFUNDA","pico_vertical":{"estado":"COMPARADA","g":2.125,"v_media_m_s":13,"cambio_pct":25,"z":11.47}},
            "rapidos_orilla_firme_7d":0,"marcas":[],"notas":[]}
            """#)
        let p = TrainingBeachBaseline(o)
        XCTAssertTrue(p.slopeText.hasSuffix("(propia, por zancada)"))
        XCTAssertEqual(p.peakSlopeOrigin, "PROPIA_ZANCADAS")
        XCTAssertEqual(p.peakSlope ?? 0, 0.05, accuracy: 1e-12)
        XCTAssertEqual(p.peakCommonSpeed ?? 0, 13.5, accuracy: 1e-12)
        XCTAssertEqual(p.bands[1].peakG.median ?? 0, 1.725, accuracy: 1e-12)
        XCTAssertEqual(p.bands[1].peakEffect ?? 0, -0.25, accuracy: 1e-12)
        XCTAssertTrue(p.bands[1].peakText.contains("−"))
        XCTAssertEqual(p.lastPeakStatus, "COMPARADA")
        XCTAssertEqual(p.lastPeakG ?? 0, 2.125, accuracy: 1e-12)
        XCTAssertTrue(p.lastPeakCaption.hasPrefix("+25"))
        // motor anterior: sin bloque pl4b ni pico
        let old = TrainingBeachBaseline(["disponible": true, "franjas": [["franja": "ORILLA_FIRME"]]])
        XCTAssertTrue(old.lastPeakStatus.isEmpty && old.peakSlope == nil)
        XCTAssertEqual(old.bands[0].peakG.n, 0)
        XCTAssertEqual(old.bands[0].peakText, KbText.noData)
    }
}
