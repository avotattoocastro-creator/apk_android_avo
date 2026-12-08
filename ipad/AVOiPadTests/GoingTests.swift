import XCTest
@testable import AVO_Horse

/// Going y estado del terreno en la historia (motor 2.0.0-dev53): «estado.going» de «avo-training-analysis».
/// La fixture la escribió el motor con 9 trabajos de LUNA (PSI) en ARENA a 14 m/s: zancada BUENO 6,40/6,42/6,38/6,41 y
/// BLANDO 6,30/6,32/6,28/6,31 (pendiente propia −0,05 m por nivel), últimos 600 m 15,68–15,85 (mediana 15,76) y un
/// último trabajo en FIRME con going OFICIAL: 6,45 m (a igual terreno −0,055 m: sin bajada) y 16,05 m/s (+0,29 m/s:
/// mejora en firme). El estado sigue NORMAL.
final class GoingTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: GoingTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("going_training_history_psi"))
        let g: TrainingGoing = r.going
        XCTAssertTrue(g.present && g.active && g.available)
        XCTAssertEqual(g.level, "INFO")
        XCTAssertFalse(g.validated)
        XCTAssertEqual(g.going, "FIRME")
        XCTAssertEqual(g.goingText, "Firme (oficial)")
        XCTAssertTrue(g.go3Warn)
        XCTAssertTrue(g.go3Text.contains("51 %"))
        XCTAssertEqual(g.go2Model, "PROPIO")
        XCTAssertEqual(g.go2State, "SIN_CAIDA")
        XCTAssertEqual(g.slope ?? 0, -0.05, accuracy: 1e-9)
        XCTAssertEqual(g.baseline ?? 0, 6.35, accuracy: 1e-9)
        XCTAssertEqual(g.goingEffect ?? 0, 0.15, accuracy: 1e-9)
        XCTAssertEqual(g.diffAdj ?? 0, -0.055, accuracy: 1e-9)
        XCTAssertEqual(g.go2Value, "Sin bajada")
        XCTAssertEqual(g.go2Caption, "+0,10 m frente a su habitual · a igual terreno −0,06 m")
        XCTAssertEqual(g.go4State, "MEJORA_EN_FIRME")
        XCTAssertEqual(g.v600Baseline ?? 0, 15.76, accuracy: 1e-9)
        XCTAssertEqual(g.gain ?? 0, 0.29, accuracy: 1e-9)
        XCTAssertEqual(g.fast30d, 9)
        XCTAssertEqual(g.firm30d, 1)
        XCTAssertEqual(g.go4Value, "Mejora en firme")
        XCTAssertEqual(g.go4Caption, "+0,29 m/s en los últimos 600 m · 1 de 9 rápidos en firme (30 d)")
        XCTAssertTrue(g.go4Text.contains("no es una predicción de lesiones"))
        XCTAssertEqual(r.nivel, "NORMAL")   // informativo: no cambia el estado
    }

    func testExplainedByGoingAndEmpty() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"reglas":["GO2","GO3","GO4"],"activa":true,"nivel":"INFO","validado":false,"cambia_estado":false,
             "sesion":"S8","fecha":"2026-11-25","superficie":"ARENA","going":"PESADO","estrato":"PESADO","penetracion":null,
             "go2":{"estado":"EXPLICADA_POR_GOING","covariable":"GOING","modelo":"PROPIO","pendiente_m":-0.05,"r2":0.92,"n":8,
                    "niveles":2,"zancada_m":6.22,"linea_base_m":6.35,"diferencia_m":-0.13,"efecto_going_m":-0.1,
                    "diferencia_ajustada_m":-0.035,"texto":"la explica el suelo más blando y no indica fatiga"},
             "go3":{"fuente":"JINETE","aviso":false,"nivel":null,"texto":null},
             "go4":{"estado":"SIN_DATOS","nivel":null,"v_ultimos_600m":null,"mejora_m_s":null,
                    "carga_firme":{"dias":30,"rapidos":0,"en_firme":0,"metros_rapidos_firme":null,"fraccion_firme":null}}}
            """#)
        let g = TrainingGoing(o)
        XCTAssertTrue(g.available)
        XCTAssertEqual(g.goingText, "Pesado (jinete)")
        XCTAssertEqual(g.go2Value, "Es el terreno")
        XCTAssertEqual(g.go2Caption, "−0,13 m frente a su habitual · a igual terreno −0,04 m")
        XCTAssertFalse(g.go3Warn)
        XCTAssertEqual(g.go4Value, KbText.noData)
        XCTAssertNil(g.gain)
        XCTAssertEqual(g.go4Caption, KbText.noData)
        // bloque ausente (motor anterior) o sin sesión
        let none = TrainingGoing(nil)
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.go2State, "SIN_DATOS")
        XCTAssertFalse(TrainingGoing(["activa": true, "fecha": NSNull()]).available)
        XCTAssertEqual(TrainingGoing.goingName("X"), "Sin anotar")
    }
}
