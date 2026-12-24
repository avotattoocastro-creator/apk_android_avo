package org.avoperformance.horse.core.telemetry

/**
 * Autonomía restante del casco BACK V5 (24/12/2026), calculada solo en la app (sin cambio de protocolo).
 *
 * - **Medida:** pendiente del % (MAX17048) mientras descarga, por mínimos cuadrados sobre los últimos 30 min, cuando hay
 *   ≥ 10 min de datos y una bajada de ≥ 2 %.
 * - **Estimada:** si aún no hay datos, % × 2000 mAh / 230 mA (consumo de sesión calculado en la revisión de la PCB,
 *   210–250 mA; NO medido).
 * Con el cable o el DOCK puesto (VBUS) no hay autonomía: se reinicia la serie.
 */
class BatteryRuntimeEstimator(
    private val capacityMah: Double = 2000.0,
    private val nominalMa: Double = 230.0,
    private val windowMs: Long = 30 * 60_000L,
    private val minSpanMs: Long = 10 * 60_000L,
    private val minDropPct: Int = 2,
) {
    enum class Source { MEDIDA, ESTIMADA }
    data class Result(val minutes: Int, val source: Source)

    private val samples = ArrayDeque<Pair<Long, Int>>()

    fun update(nowMs: Long, pct: Int?, charging: Boolean) {
        if (charging || pct == null || pct < 0) { samples.clear(); return }
        if (samples.isNotEmpty() && pct > samples.last().second + 1) samples.clear()   // subió: cargó o recalibró
        if (samples.isEmpty() || nowMs - samples.last().first >= 10_000L) samples.addLast(nowMs to pct)
        while (samples.isNotEmpty() && nowMs - samples.first().first > windowMs) samples.removeFirst()
    }

    /** Minutos que quedan hasta el 0 %, o null si no se puede calcular. */
    fun remaining(pct: Int?, charging: Boolean): Result? {
        if (charging || pct == null || pct < 0) return null
        val measured = slopePctPerMin()
        if (measured != null && measured < 0) {
            return Result((pct / -measured).toInt().coerceIn(0, 24 * 60), Source.MEDIDA)
        }
        val minutes = pct / 100.0 * capacityMah / nominalMa * 60.0
        return Result(minutes.toInt().coerceIn(0, 24 * 60), Source.ESTIMADA)
    }

    private fun slopePctPerMin(): Double? {
        if (samples.size < 3) return null
        val span = samples.last().first - samples.first().first
        val drop = samples.first().second - samples.last().second
        if (span < minSpanMs || drop < minDropPct) return null
        val t0 = samples.first().first
        val xs = samples.map { (it.first - t0) / 60_000.0 }
        val ys = samples.map { it.second.toDouble() }
        val mx = xs.average(); val my = ys.average()
        var num = 0.0; var den = 0.0
        for (i in xs.indices) { num += (xs[i] - mx) * (ys[i] - my); den += (xs[i] - mx) * (xs[i] - mx) }
        return if (den > 0) num / den else null
    }

    companion object {
        /** «4 h 10 min», «35 min». */
        fun format(minutes: Int): String = if (minutes >= 60) "${minutes / 60} h ${minutes % 60} min" else "$minutes min"
        /** El casco BACK V5 manda firmware 5.x o superior (el pecho del chaleco va por la 3.x). */
        fun isCasco(firmware: String?): Boolean = firmware?.substringBefore('.')?.trim()?.toIntOrNull()?.let { it >= 5 } == true
    }
}
