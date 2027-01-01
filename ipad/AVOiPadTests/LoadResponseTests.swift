import XCTest
@testable import AVO_Horse

/// Respuesta propia a la carga (FF1; motor 2.0.0-dev78): «estado.respuesta_carga» de «avo-training-analysis». El bloque
/// lo escribió el motor con 12 semanas sintéticas que cumplen el modelo (p0 9 m/s, k1 0,0004, k2 0,0012, τ 42 y 7 d;
/// carga por bloques de 60, 120 y 30 con un día fuerte por semana y una V200 cada 7 días).
final class LoadResponseTests: XCTestCase {
    private let engineBlock = #"{"regla":"FF1","activo":true,"disponible":true,"estado":"AJUSTADO","fuente_carga":"TRIMP","v200_puntos":12,"dias_cubiertos":77,"sesiones_trimp_rellenadas":0,"p0_m_s":8.9999,"k1":0.0004001,"k2":0.0012001,"ee_k1":0.0000002,"ee_k2":0.0000011,"r2":1,"rmse_m_s":0.0002,"r_forma_fatiga":0.6559,"forma_hoy":2469.605,"fatiga_hoy":343.276,"efecto_neto_m_s":0.576,"v200_prevista_m_s":9.5758,"v200_ultima_m_s":9.446,"pico_sin_carga":{"dias":9,"v200_m_s":9.6851,"ganancia_m_s":0.1092},"proyeccion":[{"dias":1,"v200_m_s":9.5758},{"dias":2,"v200_m_s":9.6074},{"dias":3,"v200_m_s":9.6323},{"dias":4,"v200_m_s":9.6513},{"dias":5,"v200_m_s":9.6654},{"dias":6,"v200_m_s":9.6753},{"dias":7,"v200_m_s":9.6815},{"dias":8,"v200_m_s":9.6846},{"dias":9,"v200_m_s":9.6851},{"dias":10,"v200_m_s":9.6834},{"dias":11,"v200_m_s":9.6798},{"dias":12,"v200_m_s":9.6746},{"dias":13,"v200_m_s":9.6681},{"dias":14,"v200_m_s":9.6605},{"dias":15,"v200_m_s":9.652},{"dias":16,"v200_m_s":9.6428},{"dias":17,"v200_m_s":9.6329},{"dias":18,"v200_m_s":9.6226},{"dias":19,"v200_m_s":9.612},{"dias":20,"v200_m_s":9.601},{"dias":21,"v200_m_s":9.5899}],"serie":[{"fecha":"2026-02-19","id":"S3","v200_m_s":8.853,"forma":249.78,"fatiga":205.538,"ajustada_m_s":8.8531},{"fecha":"2026-02-26","id":"S10","v200_m_s":8.722,"forma":788.943,"fatiga":494.246,"ajustada_m_s":8.7223},{"fecha":"2026-03-05","id":"S17","v200_m_s":8.89,"forma":1143.909,"fatiga":473.082,"ajustada_m_s":8.8897},{"fecha":"2026-03-12","id":"S24","v200_m_s":9.017,"forma":1296.112,"fatiga":418.029,"ajustada_m_s":9.0167},{"fecha":"2026-03-19","id":"S31","v200_m_s":8.983,"forma":1674.644,"fatiga":572.417,"ajustada_m_s":8.9828},{"fecha":"2026-03-26","id":"S38","v200_m_s":9.155,"forma":1893.639,"fatiga":501.84,"ajustada_m_s":9.1551},{"fecha":"2026-04-02","id":"S45","v200_m_s":9.258,"forma":1930.744,"fatiga":428.608,"ajustada_m_s":9.2579},{"fecha":"2026-04-09","id":"S52","v200_m_s":9.193,"forma":2211.849,"fatiga":576.309,"ajustada_m_s":9.1931},{"fecha":"2026-04-16","id":"S59","v200_m_s":9.335,"forma":2348.373,"fatiga":503.272,"ajustada_m_s":9.3353},{"fecha":"2026-04-23","id":"S66","v200_m_s":9.411,"forma":2315.668,"fatiga":429.135,"ajustada_m_s":9.4112},{"fecha":"2026-04-30","id":"S73","v200_m_s":9.323,"forma":2537.68,"fatiga":576.503,"ajustada_m_s":9.3232},{"fecha":"2026-05-07","id":"S80","v200_m_s":9.446,"forma":2624.183,"fatiga":503.343,"ajustada_m_s":9.4456}],"texto":"respuesta a la carga (FF1, sin calibrar): V200 prevista mañana 9,58 m/s (última medida 9,45); sin carga, la más alta sería dentro de 9 días (9,69 m/s, +0,11 m/s). Modelo humano, no validado en caballos","notas":[],"parametros":{"tau_forma_d":42,"tau_fatiga_d":7,"dias_ajuste":365,"dias_carga":365,"min_v200":8,"min_dias":28,"r_max":0.95,"horizonte_dias":21,"min_fraccion_trimp":0.8,"fuente":"AUTO","etiquetas":{"modelo":"I-especie","tau":"I-especie","minimos":"I","caballos":"NV"}},"evidencia":"FF1: modelo impulso–respuesta de Banister (forma − fatiga; Clarke & Skiba 2013, Scarf 2019 [I-especie]); τ1 42 d y τ2 7 d humanas por defecto [I-especie]; constantes en caballos sin publicar [NV]; mínimos y cortes [I], sin calibrar","nota":"informativo y sin calibrar; no cambia el estado ni el plan, y no es una predicción de carrera"}"#

    func testEngineBlock() throws {
        let o = try XCTUnwrap(AvoJSON.object(Data(engineBlock.utf8)))
        let r = TrainingLoadResponse(o)
        XCTAssertTrue(r.present && r.active && r.available && r.fitted)
        XCTAssertEqual(r.state, "AJUSTADO")
        XCTAssertEqual(r.loadSource, "TRIMP")
        XCTAssertEqual(r.sourceText, "TRIMP (ECG)")
        XCTAssertEqual(r.points, 12)
        XCTAssertEqual(r.r2 ?? 0, 1, accuracy: 1e-6)
        XCTAssertEqual(r.v200Next ?? 0, 9.5758, accuracy: 1e-9)
        XCTAssertEqual(r.v200Last ?? 0, 9.446, accuracy: 1e-9)
        XCTAssertEqual(r.peakDays, 9)
        XCTAssertEqual(r.v200Peak ?? 0, 9.6851, accuracy: 1e-9)
        XCTAssertEqual(r.series.count, 12)
        XCTAssertEqual(r.projection.count, 21)
        XCTAssertEqual(r.projection[0].v200 ?? 0, 9.5758, accuracy: 1e-9)
        XCTAssertEqual(r.stateText, "Ajustado al caballo")
        XCTAssertEqual(TrainingLoadResponse.speedText(r.v200Next), "9,58 m/s")
        XCTAssertEqual(r.peakText, "en 9 días (+0,11 m/s)")
        XCTAssertTrue(r.text.contains("sin calibrar"))
    }

    func testMissingAndFewData() {
        let none = TrainingLoadResponse(nil)   // motor anterior
        XCTAssertFalse(none.present || none.available || none.fitted)
        XCTAssertEqual(none.state, "SIN_DATOS")
        XCTAssertEqual(none.stateText, KbText.noData)
        XCTAssertEqual(none.peakText, KbText.noData)
        XCTAssertEqual(TrainingLoadResponse.speedText(nil), KbText.noData)
        let few = TrainingLoadResponse(["regla": "FF1", "activo": true, "disponible": false, "estado": "POCOS_DATOS",
                                        "v200_puntos": 3, "v200_prevista_m_s": NSNull(),
                                        "pico_sin_carga": ["dias": NSNull()] as [String: Any]])
        XCTAssertTrue(few.available)
        XCTAssertFalse(few.fitted)
        XCTAssertEqual(few.points, 3)
        XCTAssertNil(few.peakDays)
        XCTAssertEqual(few.stateText, "Pocas V200")
        XCTAssertEqual(few.peakText, KbText.noData)
        let off = TrainingLoadResponse(["regla": "FF1", "activo": false, "estado": "DESACTIVADO"])
        XCTAssertFalse(off.available)
        // motor anterior a dev79: sin validación cruzada ni τ propias
        XCTAssertFalse(few.cvPresent)
        XCTAssertEqual(few.validationText, KbText.noData)
        XCTAssertEqual(few.ownTauText, KbText.noData)
    }

    /// FF2 (motor 2.0.0-dev79): bloques «validacion_cruzada» y «tau_propias» con los nombres del motor (datos con τ 28/4).
    func testCrossValidationAndOwnTau() throws {
        let json = #"{"regla":"FF1","activo":true,"disponible":true,"estado":"AJUSTADO","v200_puntos":30,"tau_usadas":{"forma_d":42,"fatiga_d":7,"origen":"POR_DEFECTO"},"validacion_cruzada":{"metodo":"DEJAR_UNA_FUERA","rmse_loo_m_s":0.031,"rmse_loo_media_m_s":0.047,"mejora_frente_media_pct":34.04,"pico_validado":true,"mejora_minima_pct":5,"etiqueta":"I"},"tau_propias":{"regla":"FF2","activo":true,"estado":"PROPIAS","aplicadas":false,"en_borde":false,"parejas_probadas":211,"parejas_validas":150,"parejas_zona":1,"tau_forma_d":28,"tau_fatiga_d":4,"intervalo_forma_d":[28,28],"intervalo_fatiga_d":[4,4],"mejora_pct":99.9,"texto":"τ propias (FF2, sin calibrar): forma 28 d (28–28) y fatiga 4 d (4–4); no se aplican (en sombra)"}}"#
        let r = TrainingLoadResponse(try XCTUnwrap(AvoJSON.object(Data(json.utf8))))
        XCTAssertTrue(r.cvPresent && r.peakValidated)
        XCTAssertEqual(r.cvImprovementPct ?? 0, 34.04, accuracy: 1e-9)
        XCTAssertEqual(r.validationText, "Validado")
        XCTAssertEqual(r.validationCaption, "mejora 34 % frente a su media")
        XCTAssertEqual(r.ownState, "PROPIAS")
        XCTAssertEqual(r.ownTauText, "28 / 4 días")
        XCTAssertFalse(r.ownApplied)
        XCTAssertTrue(r.ownText.contains("en sombra"))
        let bad = TrainingLoadResponse(["regla": "FF1", "activo": true, "disponible": true, "estado": "AJUSTADO",
                                        "validacion_cruzada": ["pico_validado": false, "mejora_frente_media_pct": -12.0] as [String: Any],
                                        "tau_propias": ["estado": "EN_BORDE"] as [String: Any]])
        XCTAssertEqual(bad.validationText, "Sin validar")
        XCTAssertEqual(bad.validationCaption, "empeora 12 % frente a su media")
        XCTAssertEqual(bad.ownTauText, "Fuera de rango")
    }
}
