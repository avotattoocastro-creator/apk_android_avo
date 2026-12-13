import XCTest
@testable import AVO_Horse

/// AVO PPK 1.0.0 (docs/PPK.md): gzip de los ficheros del IGN, nombres y rutas del IGN, y lectura de las respuestas
/// del motor. El cálculo PPK se prueba en el motor (equine-intelligence/tests/test_ppk.cpp).
final class PpkTests: XCTestCase {
    /// gzip.compress(b"AVO PPK prueba\n" * 20, mtime=0) de Python.
    private let gz: [UInt8] = [0x1F, 0x8B, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0xFF, 0x73, 0x0C, 0xF3, 0x57, 0x08, 0x08,
                               0xF0, 0x56, 0x28, 0x28, 0x2A, 0x4D, 0x4D, 0x4A, 0xE4, 0x72, 0x1C, 0xE5, 0xE2, 0xE6, 0x02, 0x00,
                               0x31, 0xD1, 0xE7, 0xD7, 0x2C, 0x01, 0x00, 0x00]

    func testGzip() throws {
        let out: Data = try Gzip.decompress(Data(gz))
        XCTAssertEqual(String(decoding: out, as: UTF8.self), String(repeating: "AVO PPK prueba\n", count: 20))
        // dos miembros seguidos (como hace gzip con ficheros concatenados)
        let two: Data = try Gzip.decompress(Data(gz + gz))
        XCTAssertEqual(two.count, 600)
        XCTAssertThrowsError(try Gzip.decompress(Data("no es gzip".utf8)))
    }

    /// 27/11/2026: «gzip cortado» con la base real del IGN. El pie gzip decide si el miembro está completo.
    func testGzipTrailerAndTruncation() throws {
        XCTAssertEqual(Gzip.crc32(Data("123456789".utf8)), 0xCBF4_3926)
        let plain: Data = Data(String(repeating: "AVO PPK prueba\n", count: 20).utf8)
        XCTAssertTrue(Gzip.trailerMatches(gz, end: gz.count, data: plain))
        XCTAssertFalse(Gzip.trailerMatches(gz, end: gz.count, data: plain.dropLast()))
        XCTAssertThrowsError(try Gzip.decompress(Data(gz.dropLast(12))))   // descarga cortada: error, nunca datos a medias
    }

    func testIgnNamesAndFolders() {
        // 29/05/2026 09:00 UTC = día 149 (captura del servidor del IGN del 23/11/2026)
        var c = DateComponents()
        c.year = 2026; c.month = 5; c.day = 29; c.hour = 9
        var cal = Calendar(identifier: .gregorian)
        cal.timeZone = TimeZone(identifier: "UTC")!
        let h: Date = cal.date(from: c)!
        XCTAssertEqual(IgnBase.stamp(h), "20261490900")
        XCTAssertEqual(IgnBase.hourFolder(h), "http://datos-geodesia.ign.es/ERGNSS/horario_1s/20260529/09/")
        XCTAssertEqual(PpkConfig.cloudFileName("S-2026_11"), "AVO_S-2026_11.ppk.json")
    }

    func testNeedAndSummaryFromEngine() {
        let need = PpkNeed.parse("{\"formato\":\"avo-ppk-necesita\",\"tiene_rawx\":true,\"rawx\":120,\"inicio_utc\":\"2005-04-01T23:59:47.000Z\",\"fin_utc\":\"2005-04-02T00:59:17.000Z\",\"lat\":35.1,\"lon\":139.5}")
        XCTAssertEqual(need?.hasRaw, true)
        XCTAssertEqual(need?.hours.count, 2)   // 23:00 y 00:00 UTC
        let s = PpkSummary.parse("{\"formato\":\"avo-ppk\",\"base\":{\"nombre\":\"0759\",\"linea_base_km\":3.33},\"resultado\":{\"epocas\":120,\"fix\":118,\"float\":2,\"pct_fix\":98.3},\"avisos\":[\"a\"]}")
        XCTAssertEqual(s?.fix, 118)
        XCTAssertEqual(s?.base, "0759")
        XCTAssertEqual(s?.warnings, ["a"])
        XCTAssertNil(PpkSummary.parse("{\"formato\":\"otro\"}"))
    }

    // MARK: PPK aplicado 1.0.0 (mismo algoritmo que equine-intelligence/src/ppk/ppk_apply.cpp)

    /// Sesión a 8 Hz en DGNSS con un sesgo constante; PPK FIX a 1 Hz en la posición verdadera, con un hueco de 5 s.
    private func ppkSession() -> (TrainingSession, String) {
        let s = TrainingSession()
        let itow0: Int64 = 345_600_000
        for k in 0...(8 * 20) {
            let t: Double = Double(k) * 0.125
            let itow: Int64 = itow0 + Int64(k * 125)
            s.track.append(TrackPoint(latitude: 43.4 + 4e-5 * t + 9e-6, longitude: -3.4 + 3e-5 * t - 7e-6, speedMs: 5,
                                      accuracyM: 0.6, carrierSolution: 0, gpsWeekMs: itow, altitudeM: 60 + 1.5,
                                      fixType: 3, numSv: 30, diffSoln: true, mslAltitudeM: 10 + 1.5))
            s.gnssEpochs.append(GnssEpoch(gpsWeekMs: itow, solution: .dgnss, numSv: 30, hAccM: 0.6, chestUs: UInt64(k)))
        }
        s.gnssOtherCount = s.track.count
        var ep: [String] = []
        for sec in 0...20 where !(8...12).contains(sec) {
            let lat: Double = 43.4 + 4e-5 * Double(sec), lon: Double = -3.4 + 3e-5 * Double(sec)
            let q: Int = (14...15).contains(sec) ? 2 : 1
            ep.append("{\"semana\":2400,\"tow_s\":\(Double(itow0) / 1000 + Double(sec)),\"lat\":\(lat),\"lon\":\(lon),\"h\":60,\"q\":\(q),\"sdn\":0.01,\"sde\":0.01}")
        }
        let json: String = "{\"formato\":\"avo-ppk\",\"base\":{\"nombre\":\"LARE\",\"linea_base_km\":3.2},\"resultado\":{\"epocas\":16,\"fix\":14,\"float\":2,\"pct_fix\":87.5},\"avisos\":[],\"epocas\":[" + ep.joined(separator: ",") + "]}"
        return (s, json)
    }

    func testPpkApplyInterpolatesCorrection() throws {
        let (s, json) = ppkSession()
        let r: PpkApplied = try XCTUnwrap(PpkApply.apply(json, to: s))
        XCTAssertEqual(r.base, "LARE")
        XCTAssertEqual(r.anchors, 16)
        XCTAssertEqual(r.realTime[.dgnss], s.gnssEpochs.count)
        // t = 3,375 s (entre dos FIX): posición verdadera, FIX y hAcc del PPK
        let m: TrackPoint = s.track[27]
        XCTAssertEqual(m.latitude, 43.4 + 4e-5 * 3.375, accuracy: 1e-9)
        XCTAssertEqual(m.longitude, -3.4 + 3e-5 * 3.375, accuracy: 1e-9)
        XCTAssertEqual(m.altitudeM, 60, accuracy: 1e-6)
        XCTAssertEqual(m.carrierSolution, 2)
        XCTAssertEqual(m.accuracyM, (0.0002).squareRoot(), accuracy: 1e-9)
        XCTAssertEqual(s.gnssEpochs[27].solution, .rtkFix)
        // hueco sin PPK (t = 10 s): sigue en DGNSS con su sesgo
        XCTAssertEqual(s.track[80].carrierSolution, 0)
        XCTAssertEqual(s.track[80].latitude, 43.4 + 4e-5 * 10 + 9e-6, accuracy: 1e-9)
        XCTAssertEqual(s.gnssEpochs[80].solution, .dgnss)
        // entre dos FLOAT (t = 14,5 s): FLOAT
        XCTAssertEqual(s.track[116].carrierSolution, 1)
        XCTAssertEqual(s.rtkFixCount + s.rtkFloatCount + s.gnssOtherCount, s.track.count)
        XCTAssertEqual(r.corrected, r.correctedFix + r.correctedFloat)
    }

    func testPpkApplyTwiceAndRemoveRestoresRealTime() throws {
        let (s, json) = ppkSession()
        let before: [TrackPoint] = s.track
        _ = PpkApply.apply(json, to: s)
        let once: [Double] = s.track.map { $0.latitude }
        _ = PpkApply.apply(json, to: s)               // no acumula correcciones
        XCTAssertEqual(s.track.map { $0.latitude }, once)
        XCTAssertNil(PpkApply.apply(nil, to: s))       // sin PPK: vuelve a lo que grabó el receptor
        XCTAssertNil(s.ppk)
        XCTAssertEqual(s.track.map { $0.latitude }, before.map { $0.latitude })
        XCTAssertEqual(s.track.map { $0.carrierSolution }, before.map { $0.carrierSolution })
        XCTAssertNil(PpkApply.apply("{\"formato\":\"avo-ppk\",\"epocas\":[]}", to: s))
    }

    /// 1.1.0: PPK FLOAT ruidoso (± 0,3 m de un segundo a otro) no alarga la distancia y los bordes empalman sin saltos.
    func testPpkApplyNoisyFloatKeepsDistance() throws {
        let s = TrainingSession()
        let itow0: Int64 = 345_600_000
        let lat0: Double = 43.41, lon0: Double = -3.42, v: Double = 15
        let mLat: Double = 1 / 111_320.0, mLon: Double = 1 / (111_320.0 * cos(lat0 * Double.pi / 180))
        let secs: Int = 120
        for k in 0...(8 * secs) {
            let t: Double = Double(k) * 0.125
            let itow: Int64 = itow0 + Int64(k * 125)
            s.track.append(TrackPoint(latitude: lat0 + v * t * mLat, longitude: lon0 + mLon, speedMs: v, accuracyM: 0.6,
                                      carrierSolution: 0, gpsWeekMs: itow, altitudeM: 60, fixType: 3, numSv: 30, diffSoln: true))
            s.gnssEpochs.append(GnssEpoch(gpsWeekMs: itow, solution: .dgnss, numSv: 30, hAccM: 0.6, chestUs: UInt64(k)))
        }
        var seed: UInt64 = 12345
        func noise() -> Double {   // uniforme ± 0,5 m (determinista)
            seed = seed &* 6364136223846793005 &+ 1442695040888963407
            return Double(seed >> 11) / Double(1 << 53) - 0.5
        }
        var ep: [String] = []
        for sec in 0...secs where !(40...59).contains(sec) {
            let fix: Bool = sec % 10 == 0
            let lat: Double = lat0 + (v * Double(sec) + (fix ? 0 : noise())) * mLat
            let lon: Double = lon0 + (fix ? 0 : noise()) * mLon
            let sd: Double = fix ? 0.01 : 0.25
            ep.append("{\"tow_s\":\(Double(itow0) / 1000 + Double(sec)),\"lat\":\(lat),\"lon\":\(lon),\"h\":60,\"q\":\(fix ? 1 : 2),\"sdn\":\(sd),\"sde\":\(sd)}")
        }
        let json: String = "{\"formato\":\"avo-ppk\",\"base\":{\"nombre\":\"CANT\",\"linea_base_km\":28.8},\"epocas\":[" + ep.joined(separator: ",") + "]}"
        _ = try XCTUnwrap(PpkApply.apply(json, to: s))
        var d: Double = 0, worst: Double = 0
        for i in 1..<s.track.count {
            let a: TrackPoint = s.track[i - 1], b: TrackPoint = s.track[i]
            let dn: Double = (b.latitude - a.latitude) / mLat, de: Double = (b.longitude - a.longitude) / mLon
            d += (dn * dn + de * de).squareRoot()
            let jn: Double = dn - v * 0.125
            worst = max(worst, (jn * jn + de * de).squareRoot())
        }
        XCTAssertEqual(d, v * Double(secs), accuracy: v * Double(secs) * 0.005)   // < 0,5 %
        XCTAssertLessThan(worst, 0.15)
        XCTAssertEqual(s.track[8 * 50].carrierSolution, 0)                       // hueco sin PPK: tiempo real
        XCTAssertEqual((s.track[8 * 50].longitude - lon0) / mLon, 1, accuracy: 1e-6)
        XCTAssertEqual(s.track[8 * 20].carrierSolution, 2)
    }
}
