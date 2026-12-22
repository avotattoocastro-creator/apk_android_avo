package org.avoperformance.horse.update

import org.junit.Assert.*
import org.junit.Test
import java.io.File

/** SIMULATION of the helmet BACK V5 full install. It does not replace the test on the real board. */
class CascoInstallTest {
    private val log = mutableListOf<String>()
    private val listener = object : Installer.Listener {
        override fun onStep(step: Installer.Step, percent: Int?, detail: String) {}
        override fun onLog(line: String) { log += line }
    }

    private fun merged(app: ByteArray = TestImages.build("5.0.0", approxSize = 300_000, arduinoStyle = false, project = "x", cascoMarker = true),
                       padTo: Int = 0): ByteArray {
        val b = ByteArray(maxOf(0x10000 + app.size, padTo)) { 0xFF.toByte() }
        TestImages.build("boot", "bootloader", 0x5000).copyInto(b, 0)
        TestImages.partitionTable(TestImages.historical, true).copyInto(b, 0x8000)
        le32(1).copyInto(b, 0xE000); le32(OtaData.seqCrc(1)).copyInto(b, 0xE000 + 28)
        app.copyInto(b, 0x10000)
        return b
    }

    private fun empty() = FakeEsp32S3().apply { jedec = Triple(0xC8, 0x40, 0x18) }   // N16R8: 16 MB
    private fun casco() = CascoImage.parse(merged())
    private fun installer(f: FakeEsp32S3) = CascoInstaller(f.port, listener, clock = f.clock)
    private fun failure(block: () -> Unit) = assertThrows(UpdateException::class.java) { block() }
    private fun assertUntouched(f: FakeEsp32S3) { assertTrue(f.erasedRegions.isEmpty()); assertTrue(f.writeRanges.isEmpty()) }

    @Test fun emptyChipIsProgrammedAndBoots() {
        val f = empty(); val c = casco()
        val out = installer(f).install(c, true)
        assertTrue(out.message, out.confirmed)
        assertTrue(out.board.empty)
        assertEquals("AC:A7:06:CD:24:A1", out.board.mac)
        assertEquals(0, f.bootedSlot)
        for (r in c.regions) assertArrayEquals(r.name, c.image.copyOfRange(r.offset, r.offset + r.length), f.region(r.offset.toLong(), r.length))
        assertTrue("NVS intacta", f.erasedRegions.none { it.first < 0xE000 && it.last >= 0x9000 })
        assertEquals("el bootloader se escribe el último", 0L, f.erasedRegions.last().first)
    }

    @Test fun bootBridgeNeedsAndGetsWatchdogReset() {
        val f = empty().apply { bootStrapLow = true }
        val out = installer(f).install(casco(), true)
        assertEquals(1, f.watchdogResets)
        assertTrue(out.message, out.confirmed)
    }

    @Test fun probeKeepsEmptyChipInDownloadModeAndWritesNothing() {
        val f = empty().apply { bootStrapLow = true }
        assertTrue(installer(f).probe(casco(), true).empty)
        assertEquals(FakeEsp32S3.Mode.ROM, f.mode)
        assertUntouched(f)
        assertTrue(installer(f).install(casco(), true).confirmed)
    }

    @Test fun reinstallKeepsNvs() {
        val f = empty(); installer(f).install(casco(), true)
        for (i in 0x9000 until 0xE000) f.flash[i] = 0x5A
        val out = installer(f).install(casco(), true)
        assertEquals("AVO-CASCO 5.0.0", out.board.firmware)
        assertTrue(out.confirmed)
        assertTrue(f.region(0x9000, 0x5000).all { it.toInt() == 0x5A })
    }

    @Test fun chestIsRejectedByFlashSize() {
        val f = TestImages.watch("3.7.11")
        assertTrue(failure { installer(f).install(casco(), true) }.message!!.contains("reloj de pecho"))
        assertUntouched(f)
    }

    @Test fun chestOrBackFirmwareIsRejectedEvenWith16MB() {
        for (img in listOf(TestImages.build("3.7.11", arduinoStyle = true), TestImages.build("3.16.0", backMarker = true))) {
            val f = empty().apply { writeBootloader(); writePartitionTable(TestImages.historical); writeImage(0x610000, img) }
            assertEquals(Failure.INCOMPATIBLE, failure { installer(f).install(casco(), true) }.failure)
            assertUntouched(f)
        }
    }

    @Test fun otherChipsAndEncryptionAreRejected() {
        for (f in listOf(empty().apply { chipId = 13 }, empty().apply { efuseCryptCnt = 1 }, empty().apply { efuseSecureBoot = true })) {
            failure { installer(f).install(casco(), true) }; assertUntouched(f)
        }
    }

    @Test fun interruptedInstallCanBeRepeated() {
        val f = empty().apply { disconnectAfterDataBlocks = 50 }
        assertEquals(Failure.WRITE_INTERRUPTED, failure { installer(f).install(casco(), true) }.failure)
        f.disconnectAfterDataBlocks = -1; f.mode = FakeEsp32S3.Mode.ROM
        assertTrue(installer(f).install(casco(), true).confirmed)
    }

    @Test fun wrongMd5StopsTheInstall() {
        val f = empty()
        // the first MD5s belong to the identification reads: corrupt one after the first data block
        val port = object : DevicePort { override fun open(timeoutMs: Long): RomLink { val l = f.port.open(timeoutMs)
            return object : RomLink by l { override fun write(data: ByteArray, timeoutMs: Int): Int { if (f.dataBlocks == 200) f.flash[0x14000] = (casco().image[0x14000].toInt() xor 0xFF).toByte(); return l.write(data, timeoutMs) } } } }
        assertEquals(Failure.VERIFY_FAILED, failure { CascoInstaller(port, listener, clock = f.clock).install(casco(), true) }.failure)
    }

    @Test fun fileSelection() {
        fun inspect(b: ByteArray) = FirmwareImage.inspect(b.inputStream())
        assertEquals("5.0.0", inspect(merged()).casco?.version)
        assertNotNull("imagen de 16 MB rellena con FF", inspect(merged(padTo = 0x1000000)).casco)
        val app = TestImages.build("5.0.0", cascoMarker = true, project = "x")
        assertFalse("aplicación suelta del casco", inspect(app).validHeader)
        val chest = inspect(merged(TestImages.build("3.7.11", arduinoStyle = true)))
        assertFalse("imagen completa del pecho", chest.validHeader); assertNull(chest.casco)
        val bad = merged().also { it[0x20000] = (it[0x20000].toInt() xor 1).toByte() }
        assertFalse("imagen dañada", inspect(bad).validHeader)
        val tail = merged(padTo = 0x100000).also { it[0xFFFFF] = 0 }
        assertFalse("datos sobrantes", inspect(tail).validHeader)
    }

    @Test fun chestFirmwareIsNotInstalledOnAHelmet() {
        val f = empty(); installer(f).install(casco(), true)
        f.erasedRegions.clear(); f.writeRanges.clear()
        val chest = TestImages.build("3.7.11", arduinoStyle = true)
        assertEquals(Failure.INCOMPATIBLE, failure { Installer(f.port, listener, clock = f.clock).install(chest) }.failure)
        assertUntouched(f)
    }

    /** Runs only when AVO_CASCO_BIN points to the real merged image. */
    @Test fun realImage() {
        val path = System.getenv("AVO_CASCO_BIN") ?: return
        val r = FirmwareImage.inspect(File(path).inputStream())
        assertTrue(r.reason, r.validHeader)
        val f = empty().apply { bootStrapLow = true }
        val out = installer(f).install(r.casco!!, true)
        assertTrue(out.message, out.confirmed)
    }
}
