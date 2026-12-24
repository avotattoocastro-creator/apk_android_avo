import Foundation

/// Autonomía restante del casco BACK V5 (24/12/2026), igual que Android `core/telemetry/BatteryRuntime.kt`.
/// Medida: pendiente del % mientras descarga (mínimos cuadrados, últimos 30 min, con ≥ 10 min y ≥ 2 % de bajada).
/// Estimada: % × 2000 mAh / 230 mA (consumo calculado en la revisión de la PCB, no medido). Con USB o DOCK: nil.
final class BatteryRuntimeEstimator {
    enum Source { case medida, estimada }
    struct Result: Equatable { let minutes: Int; let source: Source }

    private let capacityMah: Double, nominalMa: Double, windowMs: Int64, minSpanMs: Int64, minDropPct: Int
    private var samples: [(t: Int64, pct: Int)] = []

    init(capacityMah: Double = 2000, nominalMa: Double = 230, windowMs: Int64 = 30 * 60_000,
         minSpanMs: Int64 = 10 * 60_000, minDropPct: Int = 2) {
        self.capacityMah = capacityMah; self.nominalMa = nominalMa; self.windowMs = windowMs
        self.minSpanMs = minSpanMs; self.minDropPct = minDropPct
    }

    func update(nowMs: Int64, pct: Int?, charging: Bool) {
        guard !charging, let pct, pct >= 0 else { samples.removeAll(); return }
        if let last = samples.last, pct > last.pct + 1 { samples.removeAll() }   // subió: cargó o recalibró
        if samples.isEmpty || nowMs - samples[samples.count - 1].t >= 10_000 { samples.append((nowMs, pct)) }
        while let first = samples.first, nowMs - first.t > windowMs { samples.removeFirst() }
    }

    func remaining(pct: Int?, charging: Bool) -> Result? {
        guard !charging, let pct, pct >= 0 else { return nil }
        if let s = slopePctPerMin(), s < 0 { return Result(minutes: min(24 * 60, max(0, Int(Double(pct) / -s))), source: .medida) }
        let m = Double(pct) / 100 * capacityMah / nominalMa * 60
        return Result(minutes: min(24 * 60, max(0, Int(m))), source: .estimada)
    }

    private func slopePctPerMin() -> Double? {
        guard samples.count >= 3, let f = samples.first, let l = samples.last,
              l.t - f.t >= minSpanMs, f.pct - l.pct >= minDropPct else { return nil }
        let xs = samples.map { Double($0.t - f.t) / 60_000 }, ys = samples.map { Double($0.pct) }
        let mx = xs.reduce(0, +) / Double(xs.count), my = ys.reduce(0, +) / Double(ys.count)
        var num = 0.0, den = 0.0
        for i in xs.indices { num += (xs[i] - mx) * (ys[i] - my); den += (xs[i] - mx) * (xs[i] - mx) }
        return den > 0 ? num / den : nil
    }

    /// «4 h 10 min», «35 min».
    static func format(_ minutes: Int) -> String { minutes >= 60 ? "\(minutes / 60) h \(minutes % 60) min" : "\(minutes) min" }
    /// El casco BACK V5 manda firmware 5.x o superior (el pecho del chaleco va por la 3.x).
    static func isCasco(_ firmware: String?) -> Bool {
        guard let f = firmware, let major = Int(f.split(separator: ".").first?.trimmingCharacters(in: .whitespaces) ?? "") else { return false }
        return major >= 5
    }
}
