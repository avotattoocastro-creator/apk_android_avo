package org.avoperformance.horse.core.casco

/**
 * Configuración del casco V5 (firmware casco 5.1.0+). Contrato CASCO_CFG v1: el mismo blob de 52 B en
 * BLE 0x65 y en USB «AVO1 CCFG». Mismas reglas que firmware/back/V5_0_0_CASCO/src/casco_cfg.cpp.
 *
 *  0 versión(1) · 1 longitud(52) · 2 brillo 5..100 · 3 patrón · 4 velocidad en décimas de s 2..50 · 5 anillo
 *  6/7/8 acciones de 1/2/3 toques · 9 reservado · 10 u16 ms encender · 12 u16 ms apagar · 14 u16 min apagado auto
 *  16 11 × RGB · 49..51 reservados. Enteros little-endian.
 */
data class CascoConfig(
    val brightness: Int = 100,
    val pattern: Pattern = Pattern.ALTERNO,
    val speedDs: Int = 10,
    val ring: RingMode = RingMode.SIEMPRE,
    val tap1: TapAction = TapAction.NADA,
    val tap2: TapAction = TapAction.BRILLO,
    val tap3: TapAction = TapAction.CONECTAR_MOVIL,
    val onHoldMs: Int = 2000,
    val offHoldMs: Int = 3000,
    val autoOffMin: Int = 0,
    /** 11 colores 0xRRGGBB en el orden de [LedColor]. */
    val colors: List<Int> = LedColor.entries.map { it.default },
) {
    enum class Pattern(val code: Int, val texto: String) {
        ALTERNO(0, "Alterno"), FIJO(1, "Fijo"), GIRO(2, "Giro"), RESPIRACION(3, "Respiración");
        companion object { fun of(c: Int) = entries.firstOrNull { it.code == c } ?: ALTERNO }
    }

    enum class RingMode(val code: Int, val texto: String) {
        SIEMPRE(0, "Siempre encendido"), APAGADO_GRABANDO(1, "Apagado mientras graba"), APAGADO(2, "Apagado (solo avisos)");
        companion object { fun of(c: Int) = entries.firstOrNull { it.code == c } ?: SIEMPRE }
    }

    enum class TapAction(val code: Int, val texto: String) {
        NADA(0, "Nada"), BRILLO(1, "Cambiar brillo (25/50/75/100 %)"), GRABAR(2, "Empezar / parar grabación"),
        MARCA(3, "Poner una marca"), BATERIA(4, "Ver batería"), ANILLO(5, "Encender / apagar el anillo"),
        CONECTAR_MOVIL(6, "Conectar móvil");
        companion object { fun of(c: Int) = entries.firstOrNull { it.code == c } ?: NADA }
    }

    enum class LedColor(val texto: String, val default: Int) {
        GPS_SIN_DATOS("GPS sin datos", 0xFF0000), GPS_SIN_FIX("GPS sin posición", 0xFF0000),
        GPS_3D("GPS 3D", 0x003CFF), GPS_FLOAT("GPS RTK float", 0x003CFF), GPS_FIX("GPS RTK fix", 0x00FF00),
        ACOMPANANTE("Color acompañante (alterno)", 0x00FF00), CARGANDO("Cargando", 0xFF4600),
        CARGADA("Carga completa", 0x00FF00), ENCENDIDO("Encendido", 0x00FF00), APAGADO("Apagado", 0xFF0000),
        BASE_PULSACION("Base al mantener pulsado", 0xFFFFFF),
    }

    /** Valores corregidos igual que el casco (el casco vuelve a corregirlos al guardar). */
    fun sanitized(): CascoConfig {
        var t3 = tap3
        if (tap1 != TapAction.CONECTAR_MOVIL && tap2 != TapAction.CONECTAR_MOVIL && tap3 != TapAction.CONECTAR_MOVIL) t3 = TapAction.CONECTAR_MOVIL
        return copy(
            brightness = brightness.coerceIn(5, 100), speedDs = speedDs.coerceIn(2, 50), tap3 = t3,
            onHoldMs = onHoldMs.coerceIn(500, 5000), offHoldMs = offHoldMs.coerceIn(1000, 8000),
            autoOffMin = autoOffMin.coerceIn(0, 240),
            colors = List(LedColor.entries.size) { (colors.getOrNull(it) ?: LedColor.entries[it].default) and 0xFFFFFF },
        )
    }

    fun encode(): ByteArray {
        val c = sanitized()
        val b = ByteArray(BLOB_LEN)
        b[0] = VERSION.toByte(); b[1] = BLOB_LEN.toByte()
        b[2] = c.brightness.toByte(); b[3] = c.pattern.code.toByte(); b[4] = c.speedDs.toByte(); b[5] = c.ring.code.toByte()
        b[6] = c.tap1.code.toByte(); b[7] = c.tap2.code.toByte(); b[8] = c.tap3.code.toByte()
        put16(b, 10, c.onHoldMs); put16(b, 12, c.offHoldMs); put16(b, 14, c.autoOffMin)
        c.colors.forEachIndexed { i, rgb ->
            b[16 + i * 3] = (rgb shr 16).toByte(); b[17 + i * 3] = (rgb shr 8).toByte(); b[18 + i * 3] = rgb.toByte()
        }
        return b
    }

    companion object {
        const val VERSION = 1
        const val BLOB_LEN = 52
        const val ACTION_READ = 1
        const val ACTION_WRITE = 2
        const val ACTION_DEFAULTS = 3

        private fun put16(b: ByteArray, o: Int, v: Int) { b[o] = v.toByte(); b[o + 1] = (v shr 8).toByte() }
        private fun u8(b: ByteArray, o: Int) = b[o].toInt() and 0xFF
        private fun u16(b: ByteArray, o: Int) = u8(b, o) or (u8(b, o + 1) shl 8)

        /** null si no es un blob CASCO_CFG; una versión mayor se lee con los campos conocidos. */
        fun decode(b: ByteArray): CascoConfig? {
            if (b.size < 49 || u8(b, 0) < 1 || u8(b, 1) < 49 || u8(b, 1) > b.size) return null
            return CascoConfig(
                brightness = u8(b, 2), pattern = Pattern.of(u8(b, 3)), speedDs = u8(b, 4), ring = RingMode.of(u8(b, 5)),
                tap1 = TapAction.of(u8(b, 6)), tap2 = TapAction.of(u8(b, 7)), tap3 = TapAction.of(u8(b, 8)),
                onHoldMs = u16(b, 10), offHoldMs = u16(b, 12), autoOffMin = u16(b, 14),
                colors = List(LedColor.entries.size) { (u8(b, 16 + it * 3) shl 16) or (u8(b, 17 + it * 3) shl 8) or u8(b, 18 + it * 3) },
            ).sanitized()
        }

        fun readRequest() = byteArrayOf(ACTION_READ.toByte())
        fun defaultsRequest() = byteArrayOf(ACTION_DEFAULTS.toByte())
        fun writeRequest(c: CascoConfig) = byteArrayOf(ACTION_WRITE.toByte()) + c.encode()

        fun hex(b: ByteArray) = b.joinToString("") { "%02x".format(it.toInt() and 0xFF) }
        fun unhex(s: String): ByteArray? {
            if (s.length % 2 != 0) return null
            return runCatching { ByteArray(s.length / 2) { s.substring(it * 2, it * 2 + 2).toInt(16).toByte() } }.getOrNull()
        }
    }
}
