package org.avoperformance.horse.update

import java.security.MessageDigest
import java.util.concurrent.atomic.AtomicBoolean

/**
 * Programs the AVO CASCO BACK V5 (ESP32-S3, own PCB) from its full image, also when the chip is brand new and its
 * flash is empty. Chest, back and helmet share the ESP32-S3, so before writing anything it checks that the
 * connected board can be a helmet:
 *  - native USB (the Heltec back is behind a USB-UART bridge);
 *  - 16 MB of physical flash (the Waveshare chest has 32 MB, the Heltec 8 MB);
 *  - no AVO-CHEST / AVO-BACK firmware in the application slots.
 * NVS is never written. The first-stage bootloader is in mask ROM: an interrupted write can always be repeated.
 */
internal class CascoInstaller(
    private val port: DevicePort,
    private val listener: Installer.Listener,
    private val cancel: AtomicBoolean = AtomicBoolean(false),
    private val clock: Clock = Clock.System
) {
    data class Board(val mac: String, val flashMb: Long, val empty: Boolean, val firmware: String?) {
        fun report() = listOf(
            "Casco: ESP32-S3 · MAC $mac · flash $flashMb MB",
            when {
                empty -> "Chip vacío: es la primera grabación."
                firmware != null -> "Firmware actual: $firmware"
                else -> "Firmware actual: no reconocido o instalación a medias."
            })
    }

    data class Outcome(val confirmed: Boolean, val message: String, val usbText: String, val board: Board)

    private fun step(s: Installer.Step, p: Int? = null, d: String = "") = listener.onStep(s, p, d)
    private fun log(l: String) = listener.onLog(l)
    private fun md5(b: ByteArray, from: Int, len: Int): String {
        val m = MessageDigest.getInstance("MD5"); m.update(b, from, len); return hex(m.digest())
    }

    private fun connect(auto: Boolean): Installer.Session = try {
        Installer(port, listener, cancel, clock).connect(auto)
    } catch (e: UpdateException) {
        if (e.failure != Failure.NO_BOOTLOADER && e.failure != Failure.DISCONNECTED) throw e
        throw UpdateException(e.failure, "el casco no entró en modo descarga. $BOOT_HELP", e)
    }

    /** Identifies the board. Read-only; throws if it is not (or may not be) a helmet. */
    private fun identify(s: Installer.Session, slots: List<Long>): Board {
        if (s.link.kind.isUart) fail(Failure.INCOMPATIBLE, "el módulo conectado usa un puente USB-UART (espalda Heltec): no es el casco")
        val sec = s.rom.securityInfo()
        if (sec.chipId != AppImage.CHIP_ID_ESP32S3.toLong())
            fail(Failure.INCOMPATIBLE, "el chip conectado no es un ESP32-S3 (chip id ${sec.chipId}): no es el casco")
        if (sec.secureDownload) fail(Failure.UNSAFE, "modo de descarga segura activo")
        val crypt = ((s.rom.readReg(EspRom.EFUSE_SPI_BOOT_CRYPT_CNT_REG) ushr 18) and 7L).toInt()
        val secureBoot = s.rom.readReg(EspRom.EFUSE_SECURE_BOOT_EN_REG) and (1L shl 20) != 0L
        if (sec.secureBoot || secureBoot) fail(Failure.UNSAFE, "Secure Boot activo: no se intenta eludir")
        if (sec.flashEncryption || Integer.bitCount(crypt) % 2 == 1)
            fail(Failure.UNSAFE, "Flash Encryption activo: escribir en claro dejaría el casco sin arrancar")
        val flash = DeviceProbe.prepare(s.rom)   // also disables the watchdogs over native USB
        if (flash.physical != CascoImage.FLASH_BYTES)
            fail(Failure.INCOMPATIBLE, "la flash es de ${flash.physical?.let { "${it shr 20} MB" } ?: "tamaño desconocido"} y el casco lleva 16 MB" +
                if (flash.physical == 32L shl 20) ". Parece el reloj de pecho: no se escribe nada" else ": no se escribe nada")
        val names = slots.mapNotNull { AppImage.describeHead(s.rom.readFlashVerified(it, DeviceProbe.SLOT_HEAD_BYTES)) }
        names.firstOrNull { it.startsWith("AVO-CHEST") || it.startsWith("AVO-BACK") }?.let {
            fail(Failure.INCOMPATIBLE, "el equipo conectado tiene $it: no es el casco. No se escribe nada")
        }
        val head = s.rom.readFlashVerified(0, 32)
        val table = s.rom.readFlashVerified(DeviceProbe.PARTITION_TABLE_OFFSET, 32)
        return Board(s.rom.macAddress(), flash.physical shr 20, (head + table).all { it.toInt() == -1 } && names.isEmpty(),
            names.firstOrNull { it.startsWith(CascoImage.MARKER) })
    }

    /** Leaves download mode. If BOOT was bridged at power-up only a watchdog reset samples the pins again. */
    private fun reboot(s: Installer.Session) {
        s.rom.clearForceDownloadBoot()
        if (s.rom.bootPinWasLow()) {
            log("Se entró con el puente BOOT: reinicio por vigilante.")
            s.rom.watchdogReset(); clock.sleep(500)
        } else LineControl(s.link, clock).hardReset()
    }

    fun probe(c: CascoImage.Info, autoBootloader: Boolean): Board {
        step(Installer.Step.PREPARING)
        val s = connect(autoBootloader)
        try {
            step(Installer.Step.READING)
            val b = identify(s, c.appOffsets)
            // An empty chip would start its reset loop again: keep it in download mode for the installation.
            if (!b.empty) reboot(s)
            return b
        } finally { s.close() }
    }

    fun install(c: CascoImage.Info, autoBootloader: Boolean): Outcome {
        step(Installer.Step.PREPARING)
        val s = connect(autoBootloader)
        try {
            step(Installer.Step.READING)
            val board = identify(s, c.appOffsets)
            board.report().forEach(::log)
            val total = c.writeBytes
            var done = 0L
            for (r in c.regions) {
                log("Zona: ${r.name} 0x%X, %d bytes".format(r.offset, r.length))
                step(Installer.Step.ERASING, (done * 100 / total).toInt(), r.name)
                s.rom.flashBegin(r.offset.toLong(), r.length)
                val blocks = (r.length + FlashCommands.BLOCK - 1) / FlashCommands.BLOCK
                for (i in 0 until blocks) {
                    val block = ByteArray(FlashCommands.BLOCK) { 0xFF.toByte() }
                    val from = r.offset + i * FlashCommands.BLOCK
                    c.image.copyInto(block, 0, from, minOf(from + FlashCommands.BLOCK, r.offset + r.length))
                    try { s.rom.flashData(i, block) } catch (e: UpdateException) {
                        if (e.failure == Failure.CANCELLED) throw e
                        throw UpdateException(Failure.WRITE_INTERRUPTED, "${r.name}, bloque ${i + 1}/$blocks: ${e.message}. El casco no se estropea: repite la instalación. $BOOT_HELP", e)
                    }
                    done += minOf(FlashCommands.BLOCK, r.length - i * FlashCommands.BLOCK)
                    step(Installer.Step.WRITING, (done * 100 / total).toInt(), r.name)
                }
                step(Installer.Step.VERIFYING, null, "MD5 de ${r.name}")
                val inFlash = s.rom.flashMd5(r.offset.toLong(), r.length.toLong())
                val inFile = md5(c.image, r.offset, r.length)
                if (inFlash != inFile) fail(Failure.VERIFY_FAILED, "${r.name}: MD5 en flash $inFlash ≠ archivo $inFile. Repite la instalación.")
                log("${r.name} verificada (MD5 $inFlash).")
            }
            step(Installer.Step.REBOOTING)
            reboot(s)
            s.close()
            return confirm(c, board)
        } finally { s.close() }
    }

    /** The helmet prints "[AVO] AVO-CASCO <version> ready" over USB when setup() ends. */
    private fun confirm(c: CascoImage.Info, board: Board): Outcome {
        step(Installer.Step.CONFIRMING, null, "Esperando el arranque del casco")
        val expected = "${c.label} ready"
        val text = StringBuilder()
        val start = clock.nowMs()
        var link: RomLink? = runCatching { port.open(15_000) }.getOrNull()
        try {
            val buf = ByteArray(1024)
            while (link != null && clock.nowMs() - start < 20_000 && !cancel.get()) {
                if (!link.isOpen) { link.close(); link = runCatching { port.open(5_000) }.getOrNull(); continue }
                val n = link.read(buf, 200)
                for (i in 0 until maxOf(n, 0)) { val ch = buf[i].toInt() and 255; if (ch == 10 || ch == 13 || ch in 32..126) text.append(ch.toChar()) }
                if (text.contains(expected)) break
            }
        } finally { link?.close() }
        val ok = text.contains(expected)
        val msg = if (ok) "Casco programado. Arrancó con ${c.label} (MAC ${board.mac})."
            else "Firmware grabado y verificado (MAC ${board.mac}), pero no se vio el arranque. Quita el puente BOOT, desconecta el USB y vuelve a conectarlo: el anillo debe encenderse."
        if (ok) step(Installer.Step.DONE, 100, msg)
        return Outcome(ok, msg, text.toString(), board)
    }

    companion object {
        const val BOOT_HELP = "Desconecta el USB, une TP2 (BOOT) con GND, conecta el USB, espera 2 segundos, quita el puente y vuelve a intentarlo."
    }
}
