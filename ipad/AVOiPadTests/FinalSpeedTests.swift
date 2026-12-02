import XCTest
@testable import AVO_Horse

/// Velocidad final relativa en la historia (motor 2.0.0-dev45, VF1–VF3): «estado.velocidad_final» de
/// «avo-training-analysis». La fixture la escribió el motor con 6 trabajos de 1200 m de LUNA en arena a 15 m/s de media
/// (14–29/11/2026): último 200 m a 15,0 · 15,3 · 15,6 · 15,15 · 15,45 m/s (FS 100–104 %) y el último a 14,25 m/s (FS 95 %):
/// par 102 %, DE 1,58 → −4,43 DE, clase POR_DEBAJO, dos marcas VF2 y una VF3; el estado sigue NORMAL.
final class FinalSpeedTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: FinalSpeedTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("fs_training_history_psi"))
        let f: TrainingFinalSpeed = r.velocidadFinal
        XCTAssertTrue(f.present && f.available)
        XCTAssertEqual(f.level, "INFO")
        XCTAssertFalse(f.validated)
        XCTAssertFalse(f.changesState)
        XCTAssertEqual(f.lastDate, "2026-11-29")
        XCTAssertEqual(f.surface, "ARENA")
        XCTAssertEqual(f.comparables, 5)
        XCTAssertEqual(f.pars.count, 3)
        let a = try XCTUnwrap(f.par("FS_200_PCT"))
        XCTAssertEqual(a.value ?? 0, 95, accuracy: 1e-9)
        XCTAssertEqual(a.par ?? 0, 102, accuracy: 1e-9)
        XCTAssertEqual(a.diffSd ?? 0, -4.43, accuracy: 1e-9)
        XCTAssertEqual(a.cls, "POR_DEBAJO")
        XCTAssertEqual(a.valueText, "95,0 %")
        XCTAssertEqual(a.parText, "Par 102,0 % ± 1,6 · 5 trabajos")
        XCTAssertEqual(a.clsText, "Aflojó más que de costumbre")
        let v = try XCTUnwrap(f.par("V_ULTIMOS_200M"))
        XCTAssertEqual(v.par ?? 0, 15.3, accuracy: 1e-9)
        XCTAssertEqual(v.valueText, "14,25 m/s")
        XCTAssertEqual(v.clsText, "Más lento que su par")
        XCTAssertEqual(f.marks.filter { $0.rule == "VF2" }.count, 2)
        XCTAssertEqual(f.marks.filter { $0.rule == "VF3" }.count, 1)
        XCTAssertEqual(f.series.count, 6)
        XCTAssertEqual(f.effortText, "1200 m a 15,00 m/s")
        XCTAssertEqual(r.nivel, "NORMAL")   // nunca sube el estado
    }

    func testNullsAndMissingBlock() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"disponible":true,"nivel":"INFO","validado":false,"cambia_estado":false,"motivo":null,
            "ultima":{"fecha":"2026-11-20","sesion":"A","superficie":null,"franja":null,"tipo":"TRABAJO","distancia_trabajo_m":800,
            "v_media":null,"v_ultimos_200m":15,"v_ultimos_400m":null,"v_ultimos_600m":null,"fs_200_pct":null,"fs_600_pct":null,
            "comparables":1,"excluidas":{"peso":0,"going":0,"jinete":0},
            "par":[{"metrica":"FS_200_PCT","regla":"VF2","unidad":"%","valor":99.5,"par":null,"de":null,"de_usada":null,"n":1,
            "diferencia":null,"diferencia_de":null,"clase":"SIN_PAR"}]},
            "serie":[],"marcas":[],"notas":["faltan 3 trabajos comparables"]}
            """#)
        let f = TrainingFinalSpeed(o)
        XCTAssertTrue(f.present && f.available)
        XCTAssertNil(f.vMean)
        XCTAssertEqual(f.effortText, "800 m")
        let p = try XCTUnwrap(f.par("FS_200_PCT"))
        XCTAssertNil(p.par)
        XCTAssertEqual(p.parText, "Sin par propio (1 comparables)")
        XCTAssertEqual(p.clsText, "Sin par propio")
        XCTAssertEqual(f.notes.count, 1)
        XCTAssertEqual(f.geometry200, "")
        XCTAssertNil(f.geometryText)
        XCTAssertEqual(f.geometryExcluded, 0)
        let none = TrainingFinalSpeed(nil)
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.effortText, KbText.noData)
    }

    /// GN1 (motor 2.0.0-dev47): geometría del último 200 m y comparables excluidos por geometría.
    func testGeometryOfLast200() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"disponible":true,"nivel":"INFO","validado":false,"cambia_estado":false,"motivo":null,
            "ultima":{"fecha":"2026-12-01","sesion":"S5","superficie":"ARENA","franja":null,"tipo":"TRABAJO","distancia_trabajo_m":1200,
            "v_media":15,"comparables":5,"excluidas":{"peso":0,"going":0,"jinete":0},
            "geometria_ultimos_200m":"RECTA","excluidas_por_geometria":1,
            "par":[{"metrica":"V_ULTIMOS_200M","regla":"VF3","unidad":"m/s","valor":14.25,"par":15.375,"de":0.19,"de_usada":0.19,"n":4,
            "diferencia":-1.125,"diferencia_de":-5.9,"clase":"POR_DEBAJO"}]},
            "serie":[],"marcas":[],"notas":[]}
            """#)
        let f = TrainingFinalSpeed(o)
        XCTAssertEqual(f.geometry200, "RECTA")
        XCTAssertEqual(f.geometryExcluded, 1)
        XCTAssertEqual(f.geometryText, "Último 200 m en recta")
        XCTAssertEqual(f.par("V_ULTIMOS_200M")?.n, 4)
    }
}
