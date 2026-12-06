import XCTest
@testable import AVO_Horse

/// Persistencia en la historia (motor 2.0.0-dev51): «estado.persistencia» de «avo-training-analysis».
/// La fixture la escribió el motor con 13 trabajos de LUNA (PSI) en ARENA: zancada de referencia 6,37–6,43 m en 10
/// (mediana 6,405, umbral 6,305) y después 6,40 / 6,22 / 6,22; últimos 600 m 15,80 y luego 15,50 / 15,50. Racha 2 de 3
/// → PARCIAL, A7 y A8 salen INFO y el estado sigue NORMAL. Valoración CANSADO (15/03) e IRRITABLE (24/03): 2 en 14 d →
/// señal de comportamiento, pero sola (1 de 3 señales) no coincide.
final class PersistenceTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: PersistenceTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("persistence_training_history_psi"))
        let p: TrainingPersistence = r.persistencia
        XCTAssertTrue(p.present && p.active && p.available)
        XCTAssertEqual(p.level, "INFO")
        XCTAssertFalse(p.validated)
        XCTAssertEqual(p.metrics.map { $0.rule }, ["A7", "A8"])
        let a7 = p.metrics[0]
        XCTAssertEqual(a7.metric, "zancada_v1_m")
        XCTAssertEqual(a7.baseline ?? 0, 6.405, accuracy: 1e-9)
        XCTAssertEqual(a7.threshold ?? 0, 6.305, accuracy: 1e-9)
        XCTAssertEqual(a7.window, 3)
        XCTAssertEqual(a7.below, 2)
        XCTAssertEqual(a7.streak, 2)
        XCTAssertEqual(a7.missing, 1)
        XCTAssertFalse(a7.persistent)
        XCTAssertEqual(a7.state, "PARCIAL")
        XCTAssertEqual(a7.streakText, "2 de 3 seguidas: falta 1")
        XCTAssertEqual(a7.valueText, "6,22 m · habitual 6,41 m")
        XCTAssertEqual(p.metrics[1].name, "Últimos 600 m")
        XCTAssertEqual(p.metrics[1].valueText, "15,50 m/s · habitual 15,80 m/s")
        XCTAssertEqual(p.signals, 1)
        XCTAssertEqual(p.behaviour, true)
        XCTAssertEqual(p.behaviourSessions, 2)
        XCTAssertEqual(p.marks.count, 2)
        XCTAssertFalse(p.coincide)
        XCTAssertEqual(p.signalsText, "1 de 3 señales")
        XCTAssertEqual(p.signalsCaption, "comportamiento")
        XCTAssertEqual(r.nivel, "NORMAL")   // sin persistencia no sube el estado
    }

    func testPersistentAndSignalsAndDisabled() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"reglas":["NV1","SO1"],"activa":true,"nivel":"INFO","validado":false,"cambia_estado":false,"limita_a7_a8":true,
            "sesion":"P13","fecha":"2026-03-27","metricas":[{"regla":"A7","metrica":"zancada_v1_m","valor":6.22,"linea_base":6.405,
            "linea_base_n":10,"umbral":6.305,"caida":0.185,"ventana":3,"bajo_umbral":3,"racha":3,"faltan":0,"persistente":true,
            "estado":"PERSISTENTE","comparables":14},{"regla":"A8","metrica":"v_ultimos_600m","valor":15.8,"linea_base":null,
            "linea_base_n":3,"umbral":null,"caida":null,"ventana":3,"bajo_umbral":null,"racha":null,"faltan":null,"persistente":false,
            "estado":"SIN_LINEA_BASE","comparables":6}],"so1":{"senales":2,"a9":true,"peso":true,"comportamiento":null,
            "sesiones_comportamiento":0,"anotaciones":[],"coinciden":true,"nivel":"AVISO","texto":"2 señales coinciden: pérdida de forma (A9) y bajada de peso persistente (PE2)"},
            "notas":[]}
            """#)
        let p = TrainingPersistence(o)
        XCTAssertTrue(p.available)
        XCTAssertTrue(p.metrics[0].persistent)
        XCTAssertEqual(p.metrics[0].streakText, "Se repite en las 3 últimas")
        XCTAssertNil(p.metrics[1].streak)
        XCTAssertNil(p.metrics[1].baseline)
        XCTAssertEqual(p.metrics[1].streakText, "Pocas sesiones comparables")
        XCTAssertEqual(p.metrics[1].valueText, "15,80 m/s")
        XCTAssertNil(p.behaviour)
        XCTAssertTrue(p.coincide)
        XCTAssertEqual(p.signalsText, "2 de 3 señales")
        XCTAssertEqual(p.signalsCaption, "forma · peso")
        XCTAssertTrue(p.so1Text.hasPrefix("2 señales coinciden"))
        let off = TrainingPersistence(try EngineJSON.root(#"{"reglas":["NV1","SO1"],"activa":false,"nivel":"INFO","metricas":[],"so1":{"senales":0}}"#))
        XCTAssertTrue(off.present)
        XCTAssertFalse(off.available)
        let none = TrainingPersistence(nil)
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.signalsCaption, "ninguna coincide")
    }
}
