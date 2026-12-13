import Foundation

/// Copia de la solución en tiempo real del receptor, guardada la primera vez que se aplica un PPK.
struct PpkRealTimeCopy {
    let track: [TrackPoint]
    let epochs: [GnssEpoch]
    let rtkFix: Int
    let rtkFloat: Int
    let other: Int
}

/// Resumen del PPK aplicado a una sesión (página GPS y barra del entrenamiento).
struct PpkApplied: Equatable {
    var base: String
    var baselineKm: Double
    var ppkEpochs: Int
    var ppkFix: Int
    var ppkFloat: Int
    var anchors: Int
    var corrected: Int
    var correctedFix: Int
    var correctedFloat: Int
    /// Épocas recibidas por tipo de solución del receptor en tiempo real (antes de aplicar el PPK).
    var realTime: [GnssSolution: Int]
    var realTimeTotal: Int

    var pctPpkFix: Double { ppkEpochs > 0 ? 100.0 * Double(ppkFix) / Double(ppkEpochs) : 0 }
    var pctPpkFloat: Double { ppkEpochs > 0 ? 100.0 * Double(ppkFloat) / Double(ppkEpochs) : 0 }
    func pctRealTime(_ k: GnssSolution) -> Double {
        realTimeTotal > 0 ? 100.0 * Double(realTime[k] ?? 0) / Double(realTimeTotal) : 0
    }
}

/// PPK aplicado 1.1.0 (motor 2.0.0-dev61, mismo algoritmo que `equine-intelligence/src/ppk/ppk_apply.cpp`):
/// en cada época PPK FIX/FLOAT (1 Hz) que coincide con una época NAV-PVT del receptor se calcula la corrección
/// PPK − receptor. A cada época de 8 Hz de un tramo de anclas seguidas (≤ 2,05 s) se le suma la media ponderada de las
/// correcciones del tramo a ± 5 s (núcleo de coseno, peso 1/σ²: las FIX mandan), con empalme gradual de 3 s en los
/// bordes del tramo. 1.0.0 aplicaba la corrección de cada segundo tal cual y, con PPK FLOAT ruidoso, la distancia de la
/// sesión del 13/12 pasó de 7,67 a 8,41 km.
/// La trayectoria fina sigue siendo la del receptor y la posición absoluta pasa a ser la del PPK; nunca se extrapola.
/// La velocidad sigue siendo la Doppler del receptor.
enum PpkApply {
    static let maxGapMs: Double = 2050
    static let matchTolMs: Double = 60
    /// 1.1.0: ventana (±) del suavizado de la corrección (núcleo de coseno, peso 1/σ² con σ ≥ 5 cm).
    static let smoothMs: Double = 5000
    /// 1.1.0: empalme gradual con la solución en tiempo real en los bordes de cada tramo con PPK.
    static let taperMs: Double = 3000
    /// 1.1.0: corrección horizontal mayor = PPK incoherente con el receptor, ancla descartada.
    static let maxCorrectionM: Double = 50
    private static let weekMs: Double = 604_800_000

    struct Epoch {
        var towMs: Double
        var lat: Double
        var lon: Double
        var h: Double
        var q: Int
        var sigmaH: Double
    }

    private struct Anchor {
        var t: Double
        var dLat: Double
        var dLon: Double
        var dH: Double
        var q: Int
        var sigmaH: Double
    }

    /// Épocas del resultado avo-ppk (nil si no es un avo-ppk o no trae épocas válidas).
    static func epochs(_ json: String) -> (epochs: [Epoch], base: String, baselineKm: Double)? {
        guard let o = AvoJSON.object(Data(json.utf8)), AvoJSON.string(o, "formato") == "avo-ppk",
              let arr = AvoJSON.array(o, "epocas") as? [[String: Any]], !arr.isEmpty else { return nil }
        var out: [Epoch] = []
        out.reserveCapacity(arr.count)
        for e in arr {
            guard let tow = AvoJSON.number(e, "tow_s"), tow >= 0,
                  let lat = AvoJSON.number(e, "lat"), let lon = AvoJSON.number(e, "lon"), let h = AvoJSON.number(e, "h"),
                  lat.isFinite, lon.isFinite, h.isFinite, abs(lat) <= 90, abs(lon) <= 180 else { continue }
            let sdn: Double = AvoJSON.number(e, "sdn") ?? 0
            let sde: Double = AvoJSON.number(e, "sde") ?? 0
            out.append(Epoch(towMs: tow * 1000, lat: lat, lon: lon, h: h, q: Int(AvoJSON.number(e, "q") ?? 0),
                             sigmaH: (sdn * sdn + sde * sde).squareRoot()))
        }
        if out.isEmpty { return nil }
        let b: [String: Any] = AvoJSON.dict(o, "base") ?? [:]
        return (out, AvoJSON.string(b, "nombre") ?? "", AvoJSON.number(b, "linea_base_km") ?? 0)
    }

    /// a − b en ms dentro de la semana GPS (cruce de semana incluido).
    static func weekDiff(_ a: Double, _ b: Double) -> Double {
        var d: Double = (a - b).truncatingRemainder(dividingBy: weekMs)
        if d > weekMs / 2 { d -= weekMs }
        if d < -weekMs / 2 { d += weekMs }
        return d
    }

    /// Aplica el PPK a la sesión (in situ). Siempre parte de la solución en tiempo real guardada: aplicarlo dos veces
    /// no acumula correcciones. `json` nil o no válido = vuelve a la solución en tiempo real.
    @discardableResult
    static func apply(_ json: String?, to s: TrainingSession) -> PpkApplied? {
        // restaurar lo del receptor
        if let rt = s.realTime {
            s.track = rt.track
            s.gnssEpochs = rt.epochs
            s.rtkFixCount = rt.rtkFix
            s.rtkFloatCount = rt.rtkFloat
            s.gnssOtherCount = rt.other
        }
        s.ppk = nil
        guard let j = json, let parsed = epochs(j), !s.track.isEmpty else { return nil }
        if s.realTime == nil {
            s.realTime = PpkRealTimeCopy(track: s.track, epochs: s.gnssEpochs, rtkFix: s.rtkFixCount,
                                         rtkFloat: s.rtkFloatCount, other: s.gnssOtherCount)
        }
        var realTime: [GnssSolution: Int] = [:]
        for e in s.gnssEpochs { realTime[e.solution, default: 0] += 1 }
        let t0: Double = Double(s.track[0].gpsWeekMs)
        // puntos del receptor ordenados por tiempo
        var idx: [(t: Double, i: Int)] = s.track.indices.map { (k: Int) -> (t: Double, i: Int) in
            (t: weekDiff(Double(s.track[k].gpsWeekMs), t0), i: k)
        }
        idx.sort { $0.t < $1.t }
        let times: [Double] = idx.map { $0.t }
        func lowerBound(_ x: Double, _ a: [Double]) -> Int {
            var lo: Int = 0, hi: Int = a.count
            while lo < hi { let m: Int = (lo + hi) / 2; if a[m] < x { lo = m + 1 } else { hi = m } }
            return lo
        }
        var anchors: [Anchor] = []
        var ppkFix: Int = 0, ppkFloat: Int = 0
        for p in parsed.epochs {
            if p.q == 1 { ppkFix += 1 } else if p.q == 2 { ppkFloat += 1 }
            guard p.q == 1 || p.q == 2 else { continue }
            let tp: Double = weekDiff(p.towMs, t0)
            var k: Int = lowerBound(tp - matchTolMs, times)
            var best: Int = -1
            var bd: Double = matchTolMs + 1
            while k < times.count && times[k] <= tp + matchTolMs {
                let d: Double = abs(times[k] - tp)
                if d < bd { bd = d; best = idx[k].i }
                k += 1
            }
            if best < 0 { continue }
            let g: TrackPoint = s.track[best]
            let dn: Double = (p.lat - g.latitude) * 111_320
            let de: Double = (p.lon - g.longitude) * 111_320 * cos(g.latitude * Double.pi / 180)
            if (dn * dn + de * de).squareRoot() > maxCorrectionM { continue }
            anchors.append(Anchor(t: tp, dLat: p.lat - g.latitude, dLon: p.lon - g.longitude, dH: p.h - g.altitudeM,
                                  q: p.q, sigmaH: p.sigmaH))
        }
        anchors.sort { $0.t < $1.t }
        let aTimes: [Double] = anchors.map { $0.t }
        // tramos de anclas seguidas; corrección suavizada y empalme en los bordes (1.1.0)
        var corrected: Int = 0, corFix: Int = 0, corFloat: Int = 0
        var newSolution: [Int64: (GnssSolution, Double)] = [:]
        if !anchors.isEmpty {
            var runOf: [Int] = Array(repeating: 0, count: anchors.count)
            var runs: [(a: Int, b: Int)] = []
            for k in anchors.indices {
                if k == 0 || anchors[k].t - anchors[k - 1].t > maxGapMs { runs.append((a: k, b: k)) } else { runs[runs.count - 1].b = k }
                runOf[k] = runs.count - 1
            }
            let tFirst: Double = times.first ?? 0
            let tLast: Double = times.last ?? 0
            for (t, i) in idx {
                let hi: Int = lowerBound(t, aTimes)
                var a: Anchor? = nil, b: Anchor? = nil
                var run: Int = -1
                if hi < anchors.count && abs(anchors[hi].t - t) <= matchTolMs { a = anchors[hi]; b = anchors[hi]; run = runOf[hi] }
                else if hi > 0 && abs(anchors[hi - 1].t - t) <= matchTolMs { a = anchors[hi - 1]; b = anchors[hi - 1]; run = runOf[hi - 1] }
                else if hi > 0 && hi < anchors.count && runOf[hi] == runOf[hi - 1] { a = anchors[hi - 1]; b = anchors[hi]; run = runOf[hi] }
                guard let aa = a, let bb = b, run >= 0 else { continue }
                let r0: Int = runs[run].a, r1: Int = runs[run].b
                var sw: Double = 0, sLat: Double = 0, sLon: Double = 0, sH: Double = 0
                var k: Int = max(r0, lowerBound(t - smoothMs, aTimes))
                while k <= r1 && anchors[k].t <= t + smoothMs {
                    let u: Double = abs(anchors[k].t - t) / smoothMs
                    if u < 1 {
                        let kern: Double = 0.5 * (1 + cos(Double.pi * u))
                        let sg: Double = max(0.05, anchors[k].sigmaH)
                        let w: Double = kern / (sg * sg)
                        sw += w; sLat += w * anchors[k].dLat; sLon += w * anchors[k].dLon; sH += w * anchors[k].dH
                    }
                    k += 1
                }
                if !(sw > 0) { continue }
                var f: Double = 1
                if anchors[r0].t - matchTolMs > tFirst { f = min(f, max(0, (t - anchors[r0].t) / taperMs)) }
                if anchors[r1].t + matchTolMs < tLast { f = min(f, max(0, (anchors[r1].t - t) / taperMs)) }
                if f <= 0 { continue }
                var pt: TrackPoint = s.track[i]
                let dh: Double = f * sH / sw
                pt.latitude += f * sLat / sw
                pt.longitude += f * sLon / sw
                pt.altitudeM += dh
                if pt.mslAltitudeM.isFinite { pt.mslAltitudeM += dh }
                let fix: Bool = aa.q == 1 && bb.q == 1 && f >= 1
                pt.carrierSolution = fix ? 2 : 1
                pt.diffSoln = true
                pt.accuracyM = max(0.005, max(aa.sigmaH, bb.sigmaH))
                s.track[i] = pt
                corrected += 1
                if fix { corFix += 1 } else { corFloat += 1 }
                newSolution[pt.gpsWeekMs] = (fix ? .rtkFix : .rtkFloat, pt.accuracyM)
            }
        }
        if corrected > 0 {
            for k in s.gnssEpochs.indices {
                if let v = newSolution[s.gnssEpochs[k].gpsWeekMs], s.gnssEpochs[k].solution != .none {
                    s.gnssEpochs[k].solution = v.0
                    s.gnssEpochs[k].hAccM = v.1
                }
            }
            var fix: Int = 0, flt: Int = 0, other: Int = 0
            for p in s.track {
                if p.carrierSolution == 2 { fix += 1 } else if p.carrierSolution == 1 { flt += 1 } else { other += 1 }
            }
            s.rtkFixCount = fix
            s.rtkFloatCount = flt
            s.gnssOtherCount = other
        }
        let r = PpkApplied(base: parsed.base, baselineKm: parsed.baselineKm, ppkEpochs: parsed.epochs.count, ppkFix: ppkFix,
                           ppkFloat: ppkFloat, anchors: anchors.count, corrected: corrected, correctedFix: corFix,
                           correctedFloat: corFloat, realTime: realTime, realTimeTotal: s.gnssEpochs.count)
        s.ppk = r
        return r
    }
}
