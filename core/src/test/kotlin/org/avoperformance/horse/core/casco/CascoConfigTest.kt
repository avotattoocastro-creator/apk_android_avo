package org.avoperformance.horse.core.casco

import org.avoperformance.horse.core.casco.CascoConfig.TapAction
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

/** Vectores compartidos con el firmware casco 5.1.0, el iPad y Windows (los mismos bytes en los tres). */
class CascoConfigTest {
    private val defaultsHex = "013464000a0000010600d007b80b0000ff0000ff0000003cff003cff00ff0000ff00ff460000ff0000ff00ff0000ffffff000000"
    private val customHex = "01342803070104060200dc0594111e00ff0000ff0000003cff003cff12345600ff00ff460000ff0000ff00ff0000ffffff000000"

    @Test fun defaultsMatchFirmware() {
        assertEquals(defaultsHex, CascoConfig.hex(CascoConfig().encode()))
        assertEquals(CascoConfig(), CascoConfig.decode(CascoConfig.unhex(defaultsHex)!!))
    }

    @Test fun customRoundTrip() {
        val colors = CascoConfig.LedColor.entries.map { it.default }.toMutableList().also { it[4] = 0x123456 }
        val c = CascoConfig(40, CascoConfig.Pattern.RESPIRACION, 7, CascoConfig.RingMode.APAGADO_GRABANDO,
            TapAction.BATERIA, TapAction.CONECTAR_MOVIL, TapAction.GRABAR, 1500, 4500, 30, colors)
        assertEquals(customHex, CascoConfig.hex(c.encode()))
        assertEquals(c, CascoConfig.decode(c.encode()))
    }

    @Test fun alwaysKeepsAWayToPair() {
        val c = CascoConfig(tap1 = TapAction.BRILLO, tap2 = TapAction.MARCA, tap3 = TapAction.NADA).sanitized()
        assertEquals(TapAction.CONECTAR_MOVIL, c.tap3)
    }

    @Test fun clampsAndRejects() {
        val c = CascoConfig(brightness = 0, speedDs = 99, onHoldMs = 100, offHoldMs = 60000, autoOffMin = 999).sanitized()
        assertEquals(listOf(5, 50, 500, 8000, 240), listOf(c.brightness, c.speedDs, c.onHoldMs, c.offHoldMs, c.autoOffMin))
        assertNull(CascoConfig.decode(ByteArray(10)))
        assertEquals(listOf<Byte>(2, 1, 52), CascoConfig.writeRequest(CascoConfig()).take(3))
    }
}
