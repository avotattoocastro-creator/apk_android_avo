import XCTest
@testable import AVO_Horse

/// Simetría de la cincha al trote en la historia (SY1; motor 2.0.0-dev76): «estado.simetria_tendencia» de
/// «avo-training-analysis». El bloque lo escribió el motor con 7 sesiones de LUNA en ARENA: ln(A1/A2) 0,50 (primera,
/// excluida), 0,10, 0,12, 0,08, 0,11, 0,30 y 0,28 (z 6,5 y 5,67 frente a la línea base de 0,105 y 0,11 con suelo 0,03).
final class SymmetryTrendTests: XCTestCase {
    private let engineBlock = #"{"regla":"SY1","activo":true,"disponible":true,"estado":"CAMBIO_PERSISTENTE","nivel":"INFO","cambia_estado":false,"validado":false,"aire":"TROTE","ultima":{"id":"S6","dia":20628,"superficie":"ARENA","ventanas":10,"similitud_mitades":0.93},"amplitud":{"valor":0.28,"linea_base":0.11,"dispersion":0.03,"suelo_usado":true,"z":5.67,"cambio":true,"sesiones_mismo_sentido":2},"temporal":{"valor":0.01,"linea_base":0.01,"dispersion":0.01,"suelo_usado":true,"z":0,"cambio":false,"sesiones_mismo_sentido":0},"comparables":["S1","S2","S3","S4","S5"],"evaluadas_persistencia":3,"primera_excluida":"S0","coincide_valoracion":true,"serie":[{"id":"S0","dia":20600,"superficie":"ARENA","ventanas":10,"log_cociente_amplitud":0.5,"asimetria_temporal":0.05,"z_amplitud":null,"z_temporal":null},{"id":"S1","dia":20605,"superficie":"ARENA","ventanas":10,"log_cociente_amplitud":0.1,"asimetria_temporal":0.01,"z_amplitud":null,"z_temporal":null},{"id":"S2","dia":20610,"superficie":"ARENA","ventanas":10,"log_cociente_amplitud":0.12,"asimetria_temporal":0,"z_amplitud":null,"z_temporal":null},{"id":"S3","dia":20615,"superficie":"ARENA","ventanas":10,"log_cociente_amplitud":0.08,"asimetria_temporal":0.02,"z_amplitud":null,"z_temporal":null},{"id":"S4","dia":20620,"superficie":"ARENA","ventanas":10,"log_cociente_amplitud":0.11,"asimetria_temporal":0.01,"z_amplitud":0.33,"z_temporal":0},{"id":"S5","dia":20625,"superficie":"ARENA","ventanas":10,"log_cociente_amplitud":0.3,"asimetria_temporal":0.012,"z_amplitud":6.5,"z_temporal":0.2},{"id":"S6","dia":20628,"superficie":"ARENA","ventanas":10,"log_cociente_amplitud":0.28,"asimetria_temporal":0.01,"z_amplitud":5.67,"z_temporal":0}],"parametros":{"dias_ventana":60,"dias_ultima":14,"min_ventanas":5,"min_comparables":3,"max_comparables":8,"k":2,"suelo_amplitud":0.03,"suelo_temporal":0.01,"persistencia_de":3,"persistencia_min":2,"misma_superficie":true,"excluir_primera":true,"max_serie":20,"etiquetas":{"dias_ventana":"I (E-r Pfau 2025)","dias_ultima":"I","min_ventanas":"I","min_comparables":"I","max_comparables":"I","k":"I (E-r Sepulveda Caviedes 2018)","suelo_amplitud":"I","suelo_temporal":"I","persistencia":"I","misma_superficie":"E-r (Hardeman 2019)","excluir_primera":"E-r (Hardeman 2019)","mad_1_4826":"E (método)"},"calibrado":false},"evidencia":"SY1: simetría de la señal vertical de la cincha al trote (ln(A1/A2) y asimetría temporal, ficha 09) frente a la línea base propia. Sin error típico publicado para un sensor en el tronco [NV]: k = 2 y los suelos son de diseño [I], del orden del percentil 90–95 de las diferencias entre días en PSI en entrenamiento (Sepulveda Caviedes 2018 [E-r], cabeza y pelvis); misma superficie y sin la primera sesión (Hardeman 2019 [E-r]); ventana reciente (Pfau 2025 [E-r]); la asimetría estable es frecuente en caballos sin problemas aparentes (Rhodin 2017 [E-r]), por eso solo cuenta el cambio propio; la cruz no dice qué extremidad cambia (Rhodin 2018 [E]). Indicador de la señal, no del caballo; sin calibrar","texto":"La simetría de la señal de la cincha al trote se sale de lo habitual del caballo en amplitud (z 5,7) en la última sesión, y en el mismo sentido en 2 de las 3 últimas. Puede venir de la colocación de la cincha, del suelo o del propio caballo: conviene verlo trotar en recta antes del próximo trabajo exigente. La señal no indica qué extremidad ni qué lado. Coincide con una valoración o incidencia anotada en esa sesión. Indicador de la señal, sin calibrar."}"#

    func testEngineBlock() throws {
        let o = try XCTUnwrap(AvoJSON.object(Data(engineBlock.utf8)))
        let s = TrainingSymmetryTrend(o)
        XCTAssertTrue(s.present && s.active && s.available)
        XCTAssertEqual(s.level, "INFO")
        XCTAssertFalse(s.validated)
        XCTAssertEqual(s.state, "CAMBIO_PERSISTENTE")
        XCTAssertTrue(s.isChange && s.coincidesNote)
        XCTAssertEqual(s.surface, "ARENA")
        XCTAssertEqual(s.comparables, 5)
        XCTAssertEqual(s.zAmplitude ?? 0, 5.67, accuracy: 1e-9)
        XCTAssertEqual(s.zTiming ?? 1, 0, accuracy: 1e-9)
        XCTAssertEqual(s.series.count, 7)
        XCTAssertNil(s.series[0].zAmplitude)
        XCTAssertEqual(s.series[5].zAmplitude ?? 0, 6.5, accuracy: 1e-9)
        XCTAssertEqual(s.stateText, "Distinta a lo habitual, repetido")
        XCTAssertEqual(TrainingSymmetryTrend.zText(s.zAmplitude), "z 5,7")
        XCTAssertEqual(s.caption, "5 sesiones en ARENA")
        XCTAssertTrue(s.text.contains("no indica qué extremidad"))
    }

    func testMissingBlock() {
        let none = TrainingSymmetryTrend(nil)   // motor anterior
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.state, "SIN_DATOS")
        XCTAssertEqual(none.stateText, KbText.noData)
        XCTAssertEqual(TrainingSymmetryTrend.zText(nil), KbText.noData)
        let few = TrainingSymmetryTrend(["regla": "SY1", "activo": true, "disponible": true, "estado": "POCOS_DATOS",
                                         "amplitud": ["z": NSNull()] as [String: Any], "comparables": [] as [Any]])
        XCTAssertTrue(few.available)
        XCTAssertEqual(few.stateText, "Pocas sesiones")
        XCTAssertEqual(few.caption, "Sin sesiones comparables")
        XCTAssertNil(few.zAmplitude)
    }

    func testHistoryParsesBlock() throws {
        let r = try TrainingAnalysisResult.parse(#"{"formato":"avo-training-analysis","estado":{"simetria_tendencia":"# + engineBlock + "}}")
        XCTAssertEqual(r.simetriaTendencia.state, "CAMBIO_PERSISTENTE")
    }
}
