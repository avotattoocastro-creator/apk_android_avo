import XCTest
@testable import AVO_Horse

/// «Análisis de carreras» (Core/RaceProfile.swift + motor AVO Race Profile 1.0.0): input built from the races of the iPad,
/// grade 1–10 of each race and the reading of the engine answer. Synthetic races built in code.
final class RaceProfileTests: XCTestCase {
    /// 1600 m race, 8 sectors of 200 m, 6 runners. `oursFinish` = our place; the other runners fill the rest.
    private func race(_ id: String, day: Int, oursFinish: Int, going: RaceGoing?) -> Race {
        var runners: [RaceRunner] = []
        var other: Int = 1
        for i in 0..<6 {
            let ours: Bool = i == 0
            var place: Int = ours ? oursFinish : other
            if !ours { if place == oursFinish { other += 1; place = other }; other += 1 }
            var cum: Double = 0
            var sectors: [RaceSector] = []
            for k in 0..<8 {
                let t: Double = 12.0 + Double(place - 1) * 0.04
                cum += t
                sectors.append(RaceSector(label: "S\(k)", fromM: Double(k) * 200, toM: Double(k + 1) * 200, cumulativeS: cum,
                                          sectorS: t, meanSpeedKmh: nil, strides: nil, position: place))
            }
            runners.append(RaceRunner(number: i + 1, draw: i + 1, name: ours ? "POWER GOLD" : "RIVAL \(i)", jockey: "J", finish: place,
                                      officialTimeS: cum, maxSpeedKmh: nil, maxSpeedSector: "", fastest200S: nil, fastestSector: "",
                                      last600S: 3 * (12.0 + Double(place - 1) * 0.04), distanceVsWinnerM: nil, meanSpeedKmh: nil,
                                      redk: nil, sectors: sectors))
        }
        let date: Date = Date(timeIntervalSince1970: 1_790_000_000 + Double(day) * 86_400)
        return Race(id: id, hippodrome: "PAU", raceName: "PRIX \(id)", category: "C4", distanceM: 1600, date: date, winnerRedk: nil,
                    sourceFile: "", runners: runners, horseRecordCode: "PG", horseName: "POWER GOLD", ourRunnerName: "POWER GOLD",
                    importedAt: date, notes: "", isDemo: false, going: going?.rawValue)
    }

    func testInputHasRunnersSectorsAndTrainings() throws {
        let r: Race = race("a", day: 0, oursFinish: 2, going: .soft)
        let tr = [RaceProfileTraining(date: r.date!.addingTimeInterval(-4 * 86_400), distanceKm: 6, maxSpeedKmh: 55, best200S: 11.9)]
        let json: String = RaceProfileInput.json(horse: "POWER GOLD", races: [r], trainings: tr, calendar: RacesModel.madridCalendar)
        let o = try XCTUnwrap(AvoJSON.object(Data(json.utf8)))
        let races = try XCTUnwrap(o["carreras"] as? [[String: Any]])
        XCTAssertEqual(races.count, 1)
        XCTAssertEqual(races[0]["terreno"] as? String, "SOUPLE")
        let runners = try XCTUnwrap(races[0]["corredores"] as? [[String: Any]])
        XCTAssertEqual(runners.count, 6)
        XCTAssertEqual(runners.filter { ($0["nuestro"] as? Bool) == true }.count, 1)
        XCTAssertEqual((runners[0]["sectores"] as? [Any])?.count, 8)
        XCTAssertEqual((o["entrenamientos"] as? [Any])?.count, 1)
    }

    func testEngineGradesAndProfile() throws {
        guard EquineEngine.available else { throw XCTSkip("Motor no disponible") }
        let races: [Race] = [race("w", day: 0, oursFinish: 1, going: .soft), race("l", day: 30, oursFinish: 6, going: .good)]
        let json: String = RaceProfileInput.json(horse: "POWER GOLD", races: races, trainings: [], calendar: RacesModel.madridCalendar)
        let r: RaceProfileResult = try RaceProfileResult.parse(try EquineEngine.raceProfile(inputJson: json))
        XCTAssertEqual(r.perRace.count, 2)
        let win = try XCTUnwrap(r.race("w")?.grade)
        let last = try XCTUnwrap(r.race("l")?.grade)
        XCTAssertGreaterThan(win, last)
        XCTAssertTrue((1.0...10.0).contains(win) && (1.0...10.0).contains(last))
        XCTAssertEqual(r.race("w")?.style, "EN_PUNTA")
        XCTAssertEqual(r.race("l")?.restDays ?? 0, 30, accuracy: 0.01)
        XCTAssertTrue(r.factors.contains { $0.key == "terreno" })
        XCTAssertFalse(r.conclusions.isEmpty)
    }

    func testProfilePdf() throws {
        guard EquineEngine.available else { throw XCTSkip("Motor no disponible") }
        let races: [Race] = (0..<6).map { race("r\($0)", day: $0 * 25, oursFinish: 1 + ($0 % 6), going: $0 % 2 == 0 ? .soft : .good) }
        let json: String = RaceProfileInput.json(horse: "POWER GOLD", races: races, trainings: [], calendar: RacesModel.madridCalendar)
        let r: RaceProfileResult = try RaceProfileResult.parse(try EquineEngine.raceProfile(inputJson: json))
        let data: Data = ReportBuilder.raceProfilePdf(RaceProfilePdfData(horseName: "POWER GOLD", result: r))
        XCTAssertGreaterThan(data.count, 2_000)
        XCTAssertEqual(String(decoding: data.prefix(4), as: UTF8.self), "%PDF")
    }
}
