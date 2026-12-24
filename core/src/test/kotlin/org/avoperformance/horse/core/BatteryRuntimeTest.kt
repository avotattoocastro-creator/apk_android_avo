package org.avoperformance.horse.core

import org.avoperformance.horse.core.telemetry.BatteryRuntimeEstimator
import org.avoperformance.horse.core.telemetry.BatteryRuntimeEstimator.Source
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class BatteryRuntimeTest {
    @Test fun nominalWithoutHistory() {
        val e = BatteryRuntimeEstimator()
        val r = e.remaining(48, charging = false)!!
        assertEquals(Source.ESTIMADA, r.source)
        assertEquals(250, r.minutes)   // 0,48 × 2000 / 230 × 60 = 250,4
    }

    @Test fun measuredSlope() {
        val e = BatteryRuntimeEstimator()
        // 1 % cada 4 min durante 20 min: de 60 a 55 %
        for (i in 0..120) e.update(i * 10_000L, 60 - (i * 10 / 240), charging = false)
        val r = e.remaining(55, charging = false)!!
        assertEquals(Source.MEDIDA, r.source)
        assertTrue("≈ 220 min: ${r.minutes}", r.minutes in 190..250)
    }

    @Test fun chargingHasNoRuntimeAndResets() {
        val e = BatteryRuntimeEstimator()
        for (i in 0..120) e.update(i * 10_000L, 60 - (i * 10 / 240), charging = false)
        e.update(1_300_000L, 55, charging = true)
        assertNull(e.remaining(55, charging = true))
        assertEquals(Source.ESTIMADA, e.remaining(55, charging = false)!!.source)
    }

    @Test fun cascoDetectionAndFormat() {
        assertTrue(BatteryRuntimeEstimator.isCasco("5.0.5"))
        assertFalse(BatteryRuntimeEstimator.isCasco("3.7.11"))
        assertFalse(BatteryRuntimeEstimator.isCasco(null))
        assertEquals("4 h 10 min", BatteryRuntimeEstimator.format(250))
        assertEquals("35 min", BatteryRuntimeEstimator.format(35))
    }
}
