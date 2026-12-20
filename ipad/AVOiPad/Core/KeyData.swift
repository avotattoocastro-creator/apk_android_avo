import Foundation

// «Datos clave» y «Calendario» — paridad iPad ↔ PC (docs/PARIDAD_IPAD_PC.md).
// Las reglas son IDÉNTICAS a windows/AVO.Windows.Core/Analysis/KeyData.cs: todas las cifras salen del resultado del
// motor AVO Performance Equine (el mismo para iPad y Windows), nunca de un cálculo propio de la app. Lo que el motor no da
// (pulso, recuperaciones) se muestra como «—» con el motivo; nunca se inventa.

/// One tile of «Datos clave».
extension KeyData {
    /// 1.0: el grupo de pulso se pliega cuando ninguno de sus recuadros tiene dato (sesión sin ECG utilizable).
    static func pulseCollapsed(_ tiles: [KeyTile]) -> Bool {
        !tiles.isEmpty && tiles.allSatisfy { !$0.available }
    }
}

struct KeyTile: Identifiable, Equatable {
    let id: String
    let label: String
    let value: String
    let unit: String
    let caption: String
    let available: Bool
    /// 0 = velocidad y tiempos, 1 = pulso, 2 = tranco.
    let group: Int
    /// Engine-time window of the figure (best tramos), to open it in «Gráficas»; nil when it has none.
    var t0: Double? = nil
    var t1: Double? = nil
}

/// One 200 m split of an effort (engine `trabajo_pista.trabajos.lista[].parciales`).
struct KeySplit: Identifiable, Equatable {
    let id: Int
    let label: String
    let timeText: String
    let speedText: String
    /// Speed relative to the fastest split of the effort (0…1), for the bar.
    let share: Double
    let fastest: Bool
    /// Engine-time window of the split.
    let t0: Double
    let t1: Double
}

/// One effort with its splits.
struct KeyEffort: Identifiable, Equatable {
    let id: Int
    let title: String
    let kind: String
    let summary: String
    let t0: Double
    let t1: Double
    let splits: [KeySplit]
}

/// Time spent in one gait (engine metric `tiempo_<AIRE>`).
struct KeyGait: Identifiable, Equatable {
    let id: String
    let name: String
    let seconds: Double
    let share: Double
}

struct KeyData: Equatable {
    var tiles: [KeyTile] = []
    var gaits: [KeyGait] = []
    var efforts: [KeyEffort] = []
    /// Fraction (0…1) of the session in RTK FIX, from the engine `rtk` block; nil without data.
    var fixShare: Double? = nil
    /// Dominant position quality: «RTK FIX», «RTK FLOAT», «DGNSS», «GNSS» or «Sin datos».
    var qualityLabel: String = "Sin datos"
    /// Seconds per solution (FIX, FLOAT, DGNSS, GNSS) for the quality bar.
    var qualitySeconds: [(label: String, seconds: Double)] = []
    var hasEngine: Bool = false
    /// Best 200 m time of the training (s), for the Cuadra/Jinetes totals (same rule as the «Mejor 200 m» tile).
    var best200S: Double? = nil
    /// Engine «trabajo rápido» threshold (m/s, trabajo_pista.perfil.v_rapido): «Distancia de trabajo» is the distance
    /// covered at or above it, so tapping that figure selects the time above this speed.
    var fastSpeedMs: Double? = nil
    /// 2.0 result: «Distancia de trabajo» and its t0–t1 are the engine's full work limits (select them as they are).
    var workIsFull: Bool = false
    /// ZT1 (motor 2.0.0-dev62): línea «Zancada por tramos de 200 m» del bloque `zancada_tramos` (nil sin tramos usados).
    var strideSegments: String? = nil
    /// RI1 (motor 2.0.0-dev65): línea «Cortes de GNSS» del bloque `relleno_imu` (nil sin cortes o sin bloque).
    var gapFill: String? = nil
    /// PA1 (motor 2.0.0-dev66): línea «Aceleración» del bloque `perfil_aceleracion` (nil sin perfil válido o sin bloque).
    var accelProfile: String? = nil
    /// ZF1 (motor 2.0.0-dev68): línea «Carga ósea con la zancada de la cincha» de
    /// `trabajo_pista.base_cientifica.fatiga_osea.zancada_medida` (nil si no es válida o sin bloque). En sombra.
    var boneCadence: String? = nil

    static let ecgCaption: String = "Llega con el ECG de la cincha"
    static let girthCaption: String = "Necesita la cincha montada"
    static let noFastCaption: String = "Sin trabajo rápido detectado"
    static let noRefCaption: String = "Sin galope a esa velocidad"

    static func == (a: KeyData, b: KeyData) -> Bool {
        a.tiles == b.tiles && a.gaits == b.gaits && a.efforts == b.efforts && a.fixShare == b.fixShare && a.qualityLabel == b.qualityLabel && a.hasEngine == b.hasEngine
            && a.strideSegments == b.strideSegments && a.gapFill == b.gapFill && a.accelProfile == b.accelProfile
            && a.boneCadence == b.boneCadence
    }

    // ------------------------------------------------------------------ parsing (same rules as KeyData.cs)
    static func from(json: String) -> KeyData {
        guard let data = json.data(using: .utf8),
              let root = (try? JSONSerialization.jsonObject(with: data)) as? [String: Any],
              root["formato"] as? String == "avo-equine-analysis" else { return KeyData() }
        var k = KeyData()
        k.hasEngine = true

        var metrics: [String: Double] = [:]
        for m in (root["metricas"] as? [Any] ?? []) {
            guard let m = m as? [String: Any], let name = m["nombre"] as? String, let v = num(m, "valor") else { continue }
            metrics[name] = v
        }
        let tp = root["trabajo_pista"] as? [String: Any]
        let trabajos = tp?["trabajos"] as? [String: Any]
        k.fastSpeedMs = num(tp?["perfil"] as? [String: Any], "v_rapido").flatMap { $0 > 0 ? $0 : nil }
        let efforts: [[String: Any]] = (trabajos?["lista"] as? [Any] ?? []).compactMap { $0 as? [String: Any] }

        /// Best time over `meters` among all efforts: (time, engine t0, effort number).
        func best(_ meters: Double) -> (time: Double, t0: Double?, effort: Int?)? {
            var b: (time: Double, t0: Double?, effort: Int?)? = nil
            for e in efforts {
                for x in (e["mejores"] as? [Any] ?? []) {
                    guard let x = x as? [String: Any], let d = num(x, "distancia_m"), abs(d - meters) < 1,
                          let t = num(x, "tiempo_s"), t > 0 else { continue }
                    if b == nil || t < b!.time { b = (t, num(x, "t0"), num(e, "id").map { Int($0) }) }
                }
            }
            if b == nil && meters == 200, let t = num(trabajos, "mejor_200m_s"), t > 0 { b = (t, nil, nil) }
            return b
        }
        func bestTile(_ id: String, _ meters: Double) -> KeyTile {
            let label: String = "Mejor \(Int(meters)) m"
            guard let b = best(meters) else {
                return KeyTile(id: id, label: label, value: "—", unit: "s", caption: noFastCaption, available: false, group: 0)
            }
            var t = KeyTile(id: id, label: label, value: DotNetFormat.custom(b.time, "0.00", spanish: true), unit: "s",
                            caption: b.effort.map { "Trabajo \($0) · ver en gráficas" } ?? "Mejor tramo de \(Int(meters)) m",
                            available: true, group: 0)
            if let a = b.t0 { t.t0 = a; t.t1 = a + b.time }
            return t
        }
        /// Stride at the breed reference speed k: median over the efforts of `referencia[k]` (same rule as the
        /// engine training summary, training.cpp).
        func reference(_ k: Int, _ key: String) -> Double? {
            var v: [Double] = []
            for e in efforts {
                guard let r = (e["referencia"] as? [Any]), r.count > k, let x = r[k] as? [String: Any],
                      let y = num(x, key), y > 0 else { continue }
                v.append(y)
            }
            return median(v)
        }
        func maxOf(_ key: String) -> Double? {
            var m: Double? = nil
            for e in efforts { if let v = num(e, key), v > 0, m == nil || v > m! { m = v } }
            return m
        }

        var t: [KeyTile] = []
        let vmax: Double? = metrics["velocidad_maxima"]
        t.append(tile("vmax", "Velocidad máxima", vmax.map { $0 * 3.6 }, "0.0", "km/h", "Motor AVO", "Sin datos GNSS", 0))
        k.best200S = best(200)?.time
        t.append(bestTile("best200", 200))
        t.append(bestTile("best600", 600))
        // «distancia de trabajo»: the hard work inside the whole training (engine distancia_rapida_m), in place of
        // «Mejor 1000 m» (trainer 14/11/2026)
        // 2.0: «Distancia de trabajo» = whole work (run-up + fast efforts + pull-up, engine distancia_trabajo_m) and
        // tapping it selects exactly t0_trabajo–t1_trabajo (trainer 14/11/2026: «no detecta bien el trabajo»).
        // 1.x results keep the old figure (distance at fast speed) and the efforts window.
        let wd2: Double? = num(trabajos, "distancia_trabajo_m").flatMap { $0 > 0 ? $0 : nil }
        let wd: Double? = wd2 ?? num(trabajos, "distancia_rapida_m").flatMap { $0 > 0 ? $0 : nil }
        var work: KeyTile = tile("workdist", "Distancia de trabajo", wd.map { $0 / 1000 },
                                 "0.00", "km", "Trabajo rápido del entrenamiento", noFastCaption, 0)
        let w0: Double? = num(trabajos, "t0_trabajo") ?? efforts.compactMap { num($0, "t0") }.min()
        let w1: Double? = num(trabajos, "t1_trabajo") ?? efforts.compactMap { num($0, "t1") }.max()
        k.workIsFull = wd2 != nil
        if work.available, let a = w0, let b = w1, b > a {
            work = KeyTile(id: work.id, label: work.label, value: work.value, unit: work.unit,
                           caption: "Trabajo completo · ver en gráficas", available: true, group: work.group)
            work.t0 = a
            work.t1 = b
        }
        t.append(work)
        t.append(tile("distance", "Distancia", metrics["distancia"].map { $0 / 1000 }, "0.00", "km", "Toda la sesión", "Sin datos", 0))
        let dur: Double? = metrics["duracion"]
        t.append(KeyTile(id: "duration", label: "Duración", value: dur.map { TimeText.clock($0) } ?? "—", unit: "",
                         caption: dur == nil ? "Sin datos" : "Toda la sesión", available: dur != nil, group: 0))
        // pulso: bloque `cardio` del motor (ECG de la cincha 0.5.x, motor ≥ 2.0.0-dev29; TRIMP desde dev34)
        t.append(contentsOf: pulseTiles(root["cardio"] as? [String: Any]))
        t.append(tile("lmax", "Tranco máximo", maxOf("l_max_m"), "0.00", "m", "En galope", girthCaption, 2))
        t.append(tile("fmax", "Frecuencia máxima", maxOf("f_max_hz"), "0.00", "tr/s", "En galope", girthCaption, 2))
        let refs: [Any] = ((tp?["perfil"] as? [String: Any])?["v_referencia"] as? [Any]) ?? []
        let hasStride: Bool = maxOf("l_max_m") != nil || maxOf("f_max_hz") != nil
        for r in 0..<2 {
            let v: Double? = refs.count > r ? (refs[r] as? NSNumber)?.doubleValue : nil
            let at: String = v.map { "a " + DotNetFormat.custom($0 * 3.6, "0", spanish: true) + " km/h" } ?? "a v. ref. \(r + 1)"
            let miss: String = hasStride ? noRefCaption : girthCaption
            t.append(tile("lref\(r + 1)", "Tranco " + at, reference(r, "l_m"), "0.00", "m", "Mediana de los trabajos", miss, 2))
            // 5 stride boxes (trainer 14/11/2026): no «frecuencia» at the second reference speed
            if r == 0 { t.append(tile("fref1", "Frecuencia " + at, reference(r, "f_hz"), "0.00", "tr/s", "Mediana de los trabajos", miss, 2)) }
        }
        k.tiles = t
        k.strideSegments = strideSegmentsLine(root["zancada_tramos"] as? [String: Any])
        k.gapFill = gapFillLine(root["relleno_imu"] as? [String: Any])
        k.accelProfile = accelProfileLine(root["perfil_aceleracion"] as? [String: Any])
        let kbSession: [String: Any]? = tp?["base_cientifica"] as? [String: Any]
        let boneBlock: [String: Any]? = kbSession?["fatiga_osea"] as? [String: Any]
        k.boneCadence = boneCadenceLine(boneBlock?["zancada_medida"] as? [String: Any])

        // efforts with their 200 m splits
        for e in efforts {
            guard let id = num(e, "id"), let e0 = num(e, "t0") else { continue }
            var acc: Double = e0
            var raw: [(label: String, time: Double, v: Double, t0: Double)] = []
            for p in (e["parciales"] as? [Any] ?? []) {
                guard let p = p as? [String: Any], let a = num(p, "desde_m"), let b = num(p, "hasta_m"),
                      let ts = num(p, "tiempo_s"), ts > 0 else { continue }
                let v: Double = num(p, "v") ?? (b - a) / ts
                raw.append(("\(Int(a.rounded()))–\(Int(b.rounded())) m", ts, v, acc))
                acc += ts
            }
            if raw.isEmpty { continue }
            let vTop: Double = raw.map { $0.v }.max() ?? 0
            let splits: [KeySplit] = raw.indices.map { (i: Int) -> KeySplit in
                let r = raw[i]
                return KeySplit(id: i, label: r.label, timeText: DotNetFormat.custom(r.time, "0.00", spanish: true),
                         speedText: DotNetFormat.custom(r.v * 3.6, "0.0", spanish: true),
                         share: vTop > 0 ? r.v / vTop : 0, fastest: r.v == vTop, t0: r.t0, t1: r.t0 + r.time)
            }
            let fast: Bool = (e["tipo"] as? String) == "TRABAJO_RAPIDO"
            var parts: [String] = []
            if let d = num(e, "distancia_m") { parts.append(DotNetFormat.custom(d, "0", spanish: true) + " m") }
            if let d = num(e, "duracion_s") { parts.append(TimeText.clock(d)) }
            if let v = num(e, "v_max") { parts.append("máx. " + DotNetFormat.custom(v * 3.6, "0.0", spanish: true) + " km/h") }
            k.efforts.append(KeyEffort(id: Int(id), title: "Trabajo \(Int(id))", kind: fast ? "Trabajo rápido" : "Galope de trabajo",
                                       summary: parts.joined(separator: " · "), t0: e0, t1: num(e, "t1") ?? acc, splits: splits))
        }

        // gaits: engine metrics tiempo_<AIRE> (AIRE in capitals), e.g. tiempo_PASO
        var g: [KeyGait] = []
        for name in metrics.keys.sorted(by: gaitOrder) where name.hasPrefix("tiempo_") {
            let code: String = String(name.dropFirst("tiempo_".count))
            guard !code.isEmpty, code == code.uppercased(), code.range(of: "^[A-Z_]+$", options: .regularExpression) != nil,
                  let s = metrics[name], s > 0 else { continue }
            g.append(KeyGait(id: code, name: gaitName(code), seconds: s, share: 0))
        }
        let total: Double = g.reduce(0) { $0 + $1.seconds }
        k.gaits = g.map { KeyGait(id: $0.id, name: $0.name, seconds: $0.seconds, share: total > 0 ? $0.seconds / total : 0) }

        // position quality: engine `rtk` block
        if let r = root["rtk"] as? [String: Any], let tot = num(r, "total_s"), tot > 0 {
            let parts: [(String, Double)] = [("RTK FIX", num(r, "fix_s") ?? 0), ("RTK FLOAT", num(r, "float_s") ?? 0),
                                             ("DGNSS", num(r, "dgnss_s") ?? 0), ("GNSS", num(r, "gnss_s") ?? 0)]
            k.qualitySeconds = parts.map { (label: $0.0, seconds: $0.1) }
            k.fixShare = (num(r, "fix_s") ?? 0) / tot
            if let top = parts.max(by: { $0.1 < $1.1 }), top.1 > 0 { k.qualityLabel = top.0 }
        }
        return k
    }

    // ------------------------------------------------------------------ helpers
    /// ZT1: «Zancada media por tramos de 200 m · galope 7,50 m a 54,0 km/h (4 tramos) · trote 2,41 m a 12,6 km/h (2 tramos)
    /// · sin calibrar». Solo aires con tramos usados; nil si el bloque falta, no está presente o no hay ninguno.
    static func strideSegmentsLine(_ z: [String: Any]?) -> String? {
        guard let z = z, (z["presente"] as? Bool) == true else { return nil }
        let minD: Double = num(z["parametros"] as? [String: Any], "distancia_min_m") ?? 200
        var parts: [String] = []
        for a in (z["por_aire"] as? [Any] ?? []) {
            guard let a = a as? [String: Any], let l = num(a, "longitud_zancada_m"), let n = num(a, "tramos_usados"), n > 0 else { continue }
            let name: String = (a["aire"] as? String) == "TROTE" ? "trote" : "galope"
            var p: String = name + " " + DotNetFormat.custom(l, "0.00", spanish: true) + " m"
            if let v = num(a, "velocidad_m_s") { p += " a " + DotNetFormat.custom(v * 3.6, "0.0", spanish: true) + " km/h" }
            p += " (\(Int(n)) " + (Int(n) == 1 ? "tramo" : "tramos") + ")"
            parts.append(p)
        }
        if parts.isEmpty { return nil }
        return "Zancada media por tramos de " + DotNetFormat.custom(minD, "0", spanish: true) + " m · " + parts.joined(separator: " · ") + " · sin calibrar"
    }

    /// RI1: «Cortes de GNSS: 2 (3,4 s) · 1 rellenado con la cincha: +7 m (1,6 %) · sin calibrar». Solo informativo: la
    /// distancia de la sesión no cambia. nil si el bloque falta, no está presente o no hay cortes.
    static func gapFillLine(_ r: [String: Any]?) -> String? {
        guard let r = r, (r["presente"] as? Bool) == true, let n = num(r, "huecos"), n > 0 else { return nil }
        let secs: String = DotNetFormat.custom(num(r, "tiempo_huecos_s") ?? 0, "0.0", spanish: true)
        var line: String = "Cortes de GNSS: \(Int(n)) (" + secs + " s)"
        let filled: Int = Int(num(r, "rellenados") ?? 0)
        if filled > 0, let d = num(r, "distancia_rellenada_m") {
            line += " · \(filled) " + (filled == 1 ? "rellenado" : "rellenados") + " con la cincha: +" + DotNetFormat.custom(d, "0", spanish: true) + " m"
            if let p = num(r, "anadido_pct") { line += " (" + DotNetFormat.custom(p, "0.0", spanish: true) + " %)" }
            line += " · sin calibrar"
        } else {
            line += " · ninguno rellenable con la cincha"
        }
        return line
    }

    /// PA1: «Aceleración (envolvente de la sesión): potencia 21,3 W/kg a 27,0 km/h · A0 5,85 m/s² · S0 57,6 km/h
    /// (extrapolada) · sin calibrar». Solo informativo y solo con perfil válido; nil en otro caso.
    static func accelProfileLine(_ r: [String: Any]?) -> String? {
        guard let r = r, (r["presente"] as? Bool) == true, (r["valido"] as? Bool) == true else { return nil }
        let lin: [String: Any]? = r["lineal"] as? [String: Any]
        let pw: [String: Any]? = r["potencia"] as? [String: Any]
        var parts: [String] = []
        if let p = num(pw, "p_envolvente_w_kg") {
            var s: String = "potencia " + DotNetFormat.custom(p, "0.0", spanish: true) + " W/kg"
            if let v = num(pw, "v_p_envolvente_m_s") { s += " a " + DotNetFormat.custom(v * 3.6, "0.0", spanish: true) + " km/h" }
            parts.append(s)
        }
        if let a0 = num(lin, "a0_m_s2") { parts.append("A0 " + DotNetFormat.custom(a0, "0.00", spanish: true) + " m/s²") }
        if let s0 = num(lin, "s0_m_s") { parts.append("S0 " + DotNetFormat.custom(s0 * 3.6, "0.0", spanish: true) + " km/h (extrapolada)") }
        if parts.isEmpty { return nil }
        return "Aceleración (envolvente de la sesión): " + parts.joined(separator: " · ") + " · sin calibrar"
    }

    /// ZF1: ciclos de carga del hueso con las zancadas medidas por la cincha frente al modelo (en sombra, sin calibrar).
    static func boneCadenceLine(_ z: [String: Any]?) -> String? {
        guard let z = z, (z["valido"] as? Bool) == true, let r = num(z, "razon_ciclos") else { return nil }
        let dev: Double = (r - 1) * 100
        let sign: String = dev < 0 ? "−" : "+"
        let devText: String = DotNetFormat.custom(abs(dev), "0.0", spanish: true)
        var s: String = "Carga ósea con la zancada de la cincha: " + sign + devText + " % de ciclos frente al modelo"
        var info: [String] = []
        if let n = num(z, "zancadas_medidas") { info.append("\(Int(n.rounded())) zancadas") }
        if let c = num(z, "cobertura") { info.append(DotNetFormat.custom(c * 100, "0", spanish: true) + " % del tiempo rápido") }
        if !info.isEmpty { s += " (" + info.joined(separator: ", ") + ")" }
        if let m = num(z, "pct_zancada_medida"), let o = num(z, "pct_modelo") {
            let mt: String = DotNetFormat.custom(m, "0.00", spanish: true)
            let ot: String = DotNetFormat.custom(o, "0.00", spanish: true)
            s += " · índice " + mt + " % frente a " + ot + " % oficial"
        }
        return s + " · en sombra, sin calibrar"
    }

    static func num(_ d: [String: Any]?, _ k: String) -> Double? {
        guard let n = d?[k] as? NSNumber, String(cString: n.objCType) != "c" else { return nil }
        let v: Double = n.doubleValue
        return v.isFinite ? v : nil
    }

    /// Median (mean of the two central values when the count is even); nil when empty.
    static func median(_ v: [Double]) -> Double? {
        if v.isEmpty { return nil }
        let s: [Double] = v.sorted()
        let n: Int = s.count
        return n % 2 == 1 ? s[n / 2] : (s[n / 2 - 1] + s[n / 2]) / 2
    }

    /// Pulse tiles from the engine `cardio` block (AVO Cardio, ficha 15). Without ECG (or NO_UTILIZABLE) they stay «—»
    /// with the reason; nothing is estimated in the app.
    static func pulseTiles(_ c: [String: Any]?) -> [KeyTile] {
        let present: Bool = (c?["presente"] as? Bool) ?? (c?["calidad"] != nil)
        let quality: String = (c?["calidad"] as? String) ?? ""
        let usable: Bool = present && quality != "NO_UTILIZABLE"
        let miss: String = !present ? ecgCaption : "ECG de la cincha no utilizable"
        let qText: String = quality.isEmpty ? "ECG de la cincha" : "ECG \(quality.lowercased())"
        func t(_ id: String, _ label: String, _ v: Double?, _ fmt: String, _ unit: String, _ caption: String) -> KeyTile {
            tile(id, label, usable ? v : nil, fmt, unit, caption, miss, 1)
        }
        let hrMax: Double? = num(c, "fc_max_epoca_lpm") ?? num(c, "fc_pico_lpm")
        let recs: [[String: Any]] = (c?["recuperacion"] as? [Any] ?? []).compactMap { $0 as? [String: Any] }
        let rec2: [String: Any]? = recs.first { num($0, "min") == 2 }
        let drop2: Double? = num(rec2, "caida_lpm")
        let rec2Caption: String = drop2.map { "Baja \(DotNetFormat.custom($0, "0", spanish: true)) lpm en 2 min" } ?? qText
        // «al terminar»: FC de la época de 5 s en la que acaba el esfuerzo (fin_esfuerzo_s)
        var hrEnd: Double? = nil
        if let tEnd = num(c, "fin_esfuerzo_s") {
            for e in (c?["epocas"] as? [Any] ?? []) {
                guard let a = e as? [Any], a.count >= 2, let t0 = (a[0] as? NSNumber)?.doubleValue else { continue }
                if t0 <= tEnd, tEnd < t0 + 5 { hrEnd = (a[1] as? NSNumber)?.doubleValue; break }
            }
        }
        let load = c?["carga_interna"] as? [String: Any]
        let trimp: Double? = num(load, "trimp")
        let cover: Double? = num(load, "cobertura_pct")
        let trimpCaption: String = "Carga interna (TRIMP, sin validar)" + (cover.map { " · \(DotNetFormat.custom($0, "0", spanish: true)) % con FC" } ?? "")
        return [
            t("hrmax", "Pulso máximo", hrMax, "0", "lpm", qText),
            t("rec2", "Recuperación a 2 min", num(rec2, "fc_lpm"), "0", "lpm", rec2Caption),
            t("hrend", "Pulso al terminar", hrEnd, "0", "lpm", "Al acabar el esfuerzo"),
            t("trimp", "Carga interna", trimp, "0", "UA", trimpCaption),
        ]
    }

    private static func tile(_ id: String, _ label: String, _ v: Double?, _ fmt: String, _ unit: String,
                             _ caption: String, _ missing: String, _ group: Int) -> KeyTile {
        if let v = v, v.isFinite {
            return KeyTile(id: id, label: label, value: DotNetFormat.custom(v, fmt, spanish: true), unit: unit,
                           caption: caption, available: true, group: group)
        }
        return KeyTile(id: id, label: label, value: "—", unit: unit, caption: missing, available: false, group: group)
    }

    /// The «Velocidad máxima» tile with the app's filtered maximum (the one of the training bar, «Gráficas» and Cuadra),
    /// so the same figure is shown everywhere. Same rule as KeyData.cs WithMaxSpeed.
    func withMaxSpeed(kmh: Double) -> KeyData {
        guard kmh.isFinite, kmh > 0 else { return self }
        var out: KeyData = self
        out.tiles = tiles.map { (t: KeyTile) -> KeyTile in
            guard t.id == "vmax" else { return t }
            return KeyTile(id: t.id, label: t.label, value: DotNetFormat.custom(kmh, "0.0", spanish: true), unit: t.unit,
                           caption: "Velocidad filtrada", available: true, group: t.group)
        }
        return out
    }

    static func gaitName(_ code: String) -> String {
        switch code {
        case "PARADO": return "Parado"
        case "PASO": return "Paso"
        case "TROTE": return "Trote"
        case "GALOPE": return "Galope"
        default: return code.prefix(1) + code.dropFirst().lowercased().replacingOccurrences(of: "_", with: " ")
        }
    }

    private static func gaitOrder(_ a: String, _ b: String) -> Bool {
        let order: [String] = ["tiempo_PARADO", "tiempo_PASO", "tiempo_TROTE", "tiempo_GALOPE"]
        let ia: Int = order.firstIndex(of: a) ?? 99, ib: Int = order.firstIndex(of: b) ?? 99
        return ia != ib ? ia < ib : a < b
    }

    // ------------------------------------------------------------------ cache (the analysis JSON can be large)
    private static var cache: [String: (length: Int, data: KeyData)] = [:]
    private static let cacheLock = NSLock()

    /// KeyData of a training, parsed once per engine result.
    static func cached(id: String, json: String) -> KeyData {
        cacheLock.lock()
        if let c = cache[id], c.length == json.utf8.count { cacheLock.unlock(); return c.data }
        cacheLock.unlock()
        let k: KeyData = from(json: json)
        cacheLock.lock()
        cache[id] = (json.utf8.count, k)
        cacheLock.unlock()
        return k
    }
}

// MARK: - Calendar (same rules as TrainingCalendar.cs)

struct CalendarEntry: Identifiable, Equatable {
    let id: String
    let start: Date
    let horse: String
    let durationS: Double
    let distanceKm: Double
    /// Fraction of the session in RTK FIX (engine); nil while the engine has not run.
    let fixShare: Double?
}

struct CalendarDay: Identifiable {
    let id: String
    let day: Int
    let inMonth: Bool
    let isToday: Bool
    let entries: [CalendarEntry]
}

struct CalendarSummary: Equatable {
    var count: Int = 0
    var durationS: Double = 0
    var distanceKm: Double = 0
    /// Sessions with at least 50 % of the time in RTK FIX.
    var rtkCount: Int = 0
    /// Sessions whose engine has run (the RTK count only covers these).
    var analysedCount: Int = 0

    var durationText: String {
        let m: Int = Int((durationS / 60).rounded())
        return m >= 60 ? "\(m / 60) h \(m % 60) min" : "\(m) min"
    }
    var meanText: String {
        count == 0 ? "—" : "\(Int((durationS / Double(count) / 60).rounded())) min"
    }
    var distanceText: String { DotNetFormat.custom(distanceKm, "0.00", spanish: true) + " km" }
    var rtkText: String { analysedCount == 0 ? "—" : "\(rtkCount) de \(analysedCount)" }
}

enum TrainingCalendar {
    static let monthNames: [String] = ["enero", "febrero", "marzo", "abril", "mayo", "junio", "julio", "agosto",
                                       "septiembre", "octubre", "noviembre", "diciembre"]
    static let weekdays: [String] = ["LUN", "MAR", "MIÉ", "JUE", "VIE", "SÁB", "DOM"]

    static var calendar: Calendar {
        var c = Calendar(identifier: .gregorian)
        c.timeZone = AvoTime.madrid
        c.firstWeekday = 2
        return c
    }

    /// (year, month) of a date in Europe/Madrid.
    static func yearMonth(_ d: Date) -> (year: Int, month: Int) {
        let c = calendar.dateComponents([.year, .month], from: d)
        return (c.year ?? 2026, c.month ?? 1)
    }

    static func entries(in year: Int, _ month: Int?, _ all: [CalendarEntry]) -> [CalendarEntry] {
        all.filter { (e: CalendarEntry) -> Bool in
            let ym = yearMonth(e.start)
            return ym.year == year && (month == nil || ym.month == month!)
        }
    }

    /// 42 cells (6 weeks, Monday first) of a month in Europe/Madrid.
    static func monthGrid(year: Int, month: Int, entries: [CalendarEntry], today: Date) -> [CalendarDay] {
        let cal = calendar
        guard let first = cal.date(from: DateComponents(year: year, month: month, day: 1)) else { return [] }
        let weekday: Int = cal.component(.weekday, from: first)          // 1 = Sunday … 7 = Saturday
        let lead: Int = (weekday + 5) % 7                                  // days before the 1st, Monday first
        guard let gridStart = cal.date(byAdding: .day, value: -lead, to: first) else { return [] }
        let todayKey = cal.dateComponents([.year, .month, .day], from: today)
        var byDay: [String: [CalendarEntry]] = [:]
        for e in entries {
            let c = cal.dateComponents([.year, .month, .day], from: e.start)
            byDay["\(c.year ?? 0)-\(c.month ?? 0)-\(c.day ?? 0)", default: []].append(e)
        }
        var out: [CalendarDay] = []
        for i in 0..<42 {
            guard let d = cal.date(byAdding: .day, value: i, to: gridStart) else { continue }
            let c = cal.dateComponents([.year, .month, .day], from: d)
            let key: String = "\(c.year ?? 0)-\(c.month ?? 0)-\(c.day ?? 0)"
            out.append(CalendarDay(id: key, day: c.day ?? 0, inMonth: c.month == month,
                                   isToday: c.year == todayKey.year && c.month == todayKey.month && c.day == todayKey.day,
                                   entries: (byDay[key] ?? []).sorted { $0.start < $1.start }))
        }
        return out
    }

    /// Monday 00:00 (Europe/Madrid) of the week of `d`.
    static func weekStart(_ d: Date) -> Date {
        calendar.dateInterval(of: .weekOfYear, for: d)?.start ?? d
    }

    /// The 7 days (Monday first) of the week starting at `start` (a Monday from weekStart).
    static func weekGrid(start: Date, entries: [CalendarEntry], today: Date) -> [CalendarDay] {
        let cal = calendar
        let todayKey = cal.dateComponents([.year, .month, .day], from: today)
        var out: [CalendarDay] = []
        for i in 0..<7 {
            guard let d = cal.date(byAdding: .day, value: i, to: start) else { continue }
            let c = cal.dateComponents([.year, .month, .day], from: d)
            let list: [CalendarEntry] = entries.filter {
                let e = cal.dateComponents([.year, .month, .day], from: $0.start)
                return e.year == c.year && e.month == c.month && e.day == c.day
            }.sorted { $0.start < $1.start }
            out.append(CalendarDay(id: "\(c.year ?? 0)-\(c.month ?? 0)-\(c.day ?? 0)", day: c.day ?? 0, inMonth: true,
                                   isToday: c.year == todayKey.year && c.month == todayKey.month && c.day == todayKey.day, entries: list))
        }
        return out
    }

    /// «3 – 9 nov 2025», «27 oct – 2 nov 2025» or «29 dic 2025 – 4 ene 2026».
    static func weekTitle(_ start: Date) -> String {
        let cal = calendar
        let end: Date = cal.date(byAdding: .day, value: 6, to: start) ?? start
        let a = cal.dateComponents([.year, .month, .day], from: start), b = cal.dateComponents([.year, .month, .day], from: end)
        func mon(_ m: Int?) -> String { SessionNavigator.monthShort[max(0, min(11, (m ?? 1) - 1))].lowercased() }
        if a.year != b.year { return "\(a.day ?? 0) \(mon(a.month)) \(a.year ?? 0) – \(b.day ?? 0) \(mon(b.month)) \(b.year ?? 0)" }
        if a.month != b.month { return "\(a.day ?? 0) \(mon(a.month)) – \(b.day ?? 0) \(mon(b.month)) \(b.year ?? 0)" }
        return "\(a.day ?? 0) – \(b.day ?? 0) \(mon(b.month)) \(b.year ?? 0)"
    }

    static func summary(_ entries: [CalendarEntry]) -> CalendarSummary {
        var s = CalendarSummary()
        for e in entries {
            s.count += 1
            s.durationS += max(0, e.durationS)
            s.distanceKm += max(0, e.distanceKm)
            if let f = e.fixShare {
                s.analysedCount += 1
                if f >= 0.5 { s.rtkCount += 1 }
            }
        }
        return s
    }
}

// MARK: - Session navigator (same rules as SessionNavigator in KeyData.cs)

struct NavGroup: Identifiable {
    let id: String
    let title: String
    let entries: [CalendarEntry]
}

enum SessionNavigator {
    static let monthShort: [String] = ["ENE", "FEB", "MAR", "ABR", "MAY", "JUN", "JUL", "AGO", "SEP", "OCT", "NOV", "DIC"]

    /// Sessions grouped by day (Europe/Madrid), newest first; `query` filters by horse (case and accents ignored).
    static func groups(_ all: [CalendarEntry], query: String = "") -> [NavGroup] {
        let cal = TrainingCalendar.calendar
        let q: String = query.trimmingCharacters(in: .whitespaces).folding(options: [.caseInsensitive, .diacriticInsensitive], locale: nil)
        let list: [CalendarEntry] = all
            .filter { q.isEmpty || $0.horse.folding(options: [.caseInsensitive, .diacriticInsensitive], locale: nil).contains(q) }
            .sorted { $0.start > $1.start }
        var out: [NavGroup] = []
        for e in list {
            let c = cal.dateComponents([.year, .month, .day, .weekday], from: e.start)
            let key: String = "\(c.year ?? 0)-\(c.month ?? 0)-\(c.day ?? 0)"
            if out.last?.id == key {
                let g: NavGroup = out.removeLast()
                out.append(NavGroup(id: key, title: g.title, entries: g.entries + [e]))
            } else {
                let wd: String = TrainingCalendar.weekdays[((c.weekday ?? 2) + 5) % 7]
                let title: String = "\(wd) \(c.day ?? 0) \(monthShort[max(0, min(11, (c.month ?? 1) - 1))]) \(c.year ?? 0)"
                out.append(NavGroup(id: key, title: title, entries: [e]))
            }
        }
        return out
    }

    /// «HH:mm · caballo» in Europe/Madrid.
    static func itemText(_ e: CalendarEntry) -> String {
        let c = TrainingCalendar.calendar.dateComponents([.hour, .minute], from: e.start)
        return String(format: "%02d:%02d", c.hour ?? 0, c.minute ?? 0) + " · " + e.horse
    }
}

// MARK: - Dashboard (same rules as DashboardSummary in KeyData.cs)

/// One of the latest trainings shown at the bottom of the Dashboard.
struct DashCard: Identifiable, Equatable {
    let id: String
    let dayText: String
    let timeText: String
    let horse: String
    let distanceText: String
    let durationText: String
    /// «RTK FIX» (≥ 50 % of the time in FIX), «Sin FIX» or «Sin analizar».
    let quality: String
}

struct DashboardSummary: Equatable {
    var trainings: Int = 0
    /// Trainings from Monday to Sunday of the current week (Europe/Madrid).
    var thisWeek: Int = 0
    /// Trainings without a horse or not analysed by the engine yet.
    var pending: Int = 0
    var latest: [DashCard] = []

    static let noHorse: String = "Sin caballo"

    static func from(_ entries: [CalendarEntry], today: Date, latest n: Int = 5) -> DashboardSummary {
        let cal = TrainingCalendar.calendar
        var d = DashboardSummary()
        d.trainings = entries.count
        let week = cal.dateInterval(of: .weekOfYear, for: today)
        d.thisWeek = entries.filter { week?.contains($0.start) ?? false }.count
        d.pending = entries.filter { $0.fixShare == nil || $0.horse == noHorse }.count
        d.latest = entries.sorted { $0.start > $1.start }.prefix(n).map { (e: CalendarEntry) -> DashCard in
            let c = cal.dateComponents([.month, .day, .weekday, .hour, .minute], from: e.start)
            let wd: String = TrainingCalendar.weekdays[((c.weekday ?? 2) + 5) % 7]
            let m: Int = Int((max(0, e.durationS) / 60).rounded())
            let q: String = e.fixShare.map { $0 >= 0.5 ? "RTK FIX" : "Sin FIX" } ?? "Sin analizar"
            return DashCard(id: e.id,
                            dayText: "\(wd) \(c.day ?? 0) \(SessionNavigator.monthShort[max(0, min(11, (c.month ?? 1) - 1))])",
                            timeText: String(format: "%02d:%02d", c.hour ?? 0, c.minute ?? 0),
                            horse: e.horse,
                            distanceText: DotNetFormat.custom(max(0, e.distanceKm), "0.00", spanish: true) + " km",
                            durationText: m >= 60 ? "\(m / 60) h \(m % 60) min" : "\(m) min",
                            quality: q)
        }
        return d
    }
}
