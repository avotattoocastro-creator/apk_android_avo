import XCTest
@testable import AVO_Horse

/// Prior poblacional en la historia (motor 2.0.0-dev49, ES1/ES3): «estado.prior_poblacional» de «avo-training-analysis».
/// La fixture la escribió el motor con los 6 trabajos de LUNA (PSI, edad_anos 2) en arena del 14 al 29/11/2026, V200
/// 9,00 · 9,18 · 9,09 · 9,12 · 9,05 · 9,10 m/s (CRUCE_200_10S) y FC pico 214–221 lpm: media 9,09 m/s, TE propio 1 %,
/// prior PSI_2 de Kobayashi 2000 10,95 ± 0,995 m/s (τ = 1,407 con el factor de jóvenes) → percentil 9,3 (BAJA), línea
/// base contraída 9,091 m/s; pulso máximo 221 lpm, percentil 55 → DENTRO. El estado sigue NORMAL.
final class PopulationPriorTests: XCTestCase {
    private func fixture(_ name: String) throws -> String {
        for b in [Bundle(for: PopulationPriorTests.self), Bundle.main] {
            if let u = b.url(forResource: name, withExtension: "json"), let d = try? Data(contentsOf: u) { return String(decoding: d, as: UTF8.self) }
        }
        throw XCTSkip("\(name).json no está en el paquete de pruebas")
    }

    func testEngineFixture() throws {
        let r: TrainingAnalysisResult = try TrainingAnalysisResult.parse(try fixture("prior_training_history_psi"))
        let p: TrainingPopulationPrior = r.priorPoblacional
        XCTAssertTrue(p.present && p.available)
        XCTAssertEqual(p.level, "INFO")
        XCTAssertFalse(p.validated || p.changesState || p.usesSex)
        XCTAssertEqual(p.breed, "PSI")
        XCTAssertEqual(p.ageYears, 2)
        XCTAssertEqual(p.stratum, "PSI_2")
        XCTAssertTrue(p.young)
        XCTAssertEqual(p.stratumText, "PSI de 2 años")
        XCTAssertEqual(p.v200N, 6)
        XCTAssertEqual(p.v200Mean ?? 0, 9.09, accuracy: 1e-9)
        XCTAssertEqual(p.priorMean ?? 0, 10.95, accuracy: 1e-9)
        XCTAssertEqual(p.priorSource, "KOBAYASHI_2000_V200")
        XCTAssertFalse(p.sameMethod)
        XCTAssertEqual(p.position, "BAJA")
        XCTAssertEqual(p.percentile ?? 0, 9.3, accuracy: 1e-9)
        XCTAssertEqual(p.positionText, "Percentil 9 · por debajo de su grupo")
        XCTAssertEqual(p.v200Text, "9,09 m/s (6 sesiones)")
        XCTAssertEqual(p.referenceText, "Referencia 10,95 ± 1,41 m/s · otra prueba, orientativo")
        XCTAssertEqual(p.shrunkText, "Línea base estabilizada 9,09 m/s (dato propio 100 %)")
        XCTAssertEqual(p.hrPeak ?? 0, 221, accuracy: 1e-9)
        XCTAssertEqual(p.hrPosition, "DENTRO")
        XCTAssertEqual(p.hrText, "221 lpm · percentil 55 de la referencia 220 ± 8")
        XCTAssertEqual(p.hrPositionText, "Dentro de lo habitual")
        XCTAssertEqual(p.notes.count, 3)
        XCTAssertEqual(r.nivel, "NORMAL")   // nunca sube el estado
    }

    func testNullsAndMissingBlock() throws {
        let o: [String: Any] = try EngineJSON.root(#"""
            {"algoritmo":"AVO_POPULATION_PRIOR_V1","activo":true,"nivel":"INFO","validado":false,"cambia_estado":false,"usa_sexo":false,
            "raza":"ARABE","edad_anos":4,"estrato":"ARABE_4","joven":false,
            "v200":{"disponible":true,"motivo":"sin prior de V200 para ARABE_4: configurar prior_poblacional.estratos","n":1,"media_propia":8.4,
            "prior":null,"linea_base_contraida":null,"peso_propio":null,"z":null,"percentil":null,"posicion":null},
            "fcmax":{"disponible":true,"poblacion":{"media":220,"de":8,"no_propia":true},"pico_propio":251,"percentil":99.9,"posicion":"POR_ENCIMA_DE_LO_PLAUSIBLE"},
            "notas":[]}
            """#)
        let p = TrainingPopulationPrior(o)
        XCTAssertTrue(p.available)
        XCTAssertEqual(p.stratumText, "Árabe de 4 años")
        XCTAssertNil(p.priorMean)
        XCTAssertNil(p.positionText)
        XCTAssertNil(p.referenceText)
        XCTAssertNil(p.shrunkText)
        XCTAssertEqual(p.v200Text, "8,40 m/s (1 sesión)")
        XCTAssertEqual(p.hrPositionText, "Demasiado alto: revisar la lectura del pulso")
        let none = TrainingPopulationPrior(nil)
        XCTAssertFalse(none.present || none.available)
        XCTAssertEqual(none.stratumText, "Sin raza o edad")
        XCTAssertEqual(none.v200Text, KbText.noData)
        XCTAssertEqual(none.hrText, KbText.noData)
        XCTAssertEqual(none.hrPositionText, "Sin pulso registrado")
    }
}
