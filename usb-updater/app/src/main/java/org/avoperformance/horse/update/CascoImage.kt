package org.avoperformance.horse.update

/**
 * Full flash image of the AVO CASCO BACK V5 (own PCB, ESP32-S3-WROOM-1U-N16R8): bootloader at 0x0, partition
 * table at 0x8000, otadata and the application at ota_0. It is the `*_merged_0x0.bin` of the helmet build.
 * A new board has an empty flash, so the app-slot-only path of the chest cannot program it.
 *
 * Only accepted with BOTH helmet marks ("AVO-CASCO" + version and "AVOCASCO-IMG-V1:BACK-V5"). A merged image of
 * the chest or the back is still rejected by [FirmwareImage]. NVS and the other data partitions are never written.
 */
internal object CascoImage {
    const val MARKER = "AVO-CASCO"
    const val BOARD_MARKER = "AVOCASCO-IMG-V1:BACK-V5"
    const val FLASH_BYTES = 16L shl 20
    private const val TABLE = 0x8000
    private const val SECTOR = 0x1000

    data class Region(val name: String, val offset: Int, val length: Int)

    data class Info(
        val version: String,
        val app: AppImage.Info,
        val partitions: List<PartitionTable.Entry>,
        /** In write order: the bootloader goes last, so an interrupted first install never leaves a half bootable chip. */
        val regions: List<Region>,
        val appOffsets: List<Long>,
        val image: ByteArray,
    ) {
        val label get() = "$MARKER $version"
        val writeBytes get() = regions.sumOf { it.length.toLong() }
    }

    fun hasBoardMarker(b: ByteArray): Boolean = AppImage.contains(b, BOARD_MARKER)

    fun looksLikeCascoFull(b: ByteArray): Boolean =
        b.size > 0x10000 && (b[0].toInt() and 255) == AppImage.MAGIC && u16le(b, 12) == AppImage.CHIP_ID_ESP32S3 &&
            u16le(b, TABLE) == 0x50AA && hasBoardMarker(b)

    private fun blank(b: ByteArray, from: Int, to: Int) = (from until to).all { b[it].toInt() == -1 }

    fun parse(b: ByteArray): Info {
        if (!looksLikeCascoFull(b)) fail(Failure.INCOMPATIBLE, "no es una imagen completa del casco (ESP32-S3, marca $BOARD_MARKER)")
        val bootLength = AppImage.imageLength(b, 0)
        if (bootLength > TABLE) fail(Failure.INCOMPATIBLE, "el bootloader invade la tabla de particiones")
        AppImage.parse(b.copyOfRange(0, bootLength))   // checksum + SHA-256 of the bootloader
        val table = try {
            PartitionTable.parse(b.copyOfRange(TABLE, TABLE + 0xC00), FLASH_BYTES).entries
        } catch (e: IllegalArgumentException) { fail(Failure.PARTITION, "tabla de particiones de la imagen: ${e.message}") }
        val apps = table.filter { it.isOtaApp }.sortedBy { it.subtype }
        val app0 = apps.firstOrNull { it.subtype == 0x10 } ?: fail(Failure.PARTITION, "la imagen no tiene ota_0")
        val otadata = table.firstOrNull { it.type == 1 && it.subtype == 0 } ?: fail(Failure.PARTITION, "la imagen no tiene otadata")
        val at = app0.offset.toInt()
        if (at >= b.size) fail(Failure.INCOMPATIBLE, "la imagen no contiene la aplicación")
        val appLength = AppImage.imageLength(b, at)
        val appBytes = b.copyOfRange(at, at + appLength)
        val app = AppImage.parse(appBytes)
        if (app.size > app0.size) fail(Failure.INCOMPATIBLE, "la aplicación no cabe en ota_0")
        if (!blank(b, at + appLength, b.size)) fail(Failure.INCOMPATIBLE, "hay datos inesperados después de la aplicación")
        val version = AppImage.findAvoVersion(appBytes, marker = MARKER)
        if (version == null || !hasBoardMarker(appBytes)) fail(Failure.INCOMPATIBLE, "la aplicación no lleva la marca $MARKER: no es el firmware del casco")
        val regions = listOf(
            Region("aplicación (${app0.name})", at, appLength),
            Region("otadata", otadata.offset.toInt(), otadata.size.toInt()),   // selects ota_0, where the app goes
            Region("tabla de particiones", TABLE, SECTOR),
            Region("bootloader", 0, bootLength),
        )
        for (r in regions) {
            if (r.offset % SECTOR != 0) fail(Failure.PARTITION, "${r.name} no está alineada a 4 KB")
            if (r.offset + r.length > b.size) fail(Failure.INCOMPATIBLE, "la imagen no contiene ${r.name} completa")
        }
        return Info(version, app, table, regions, apps.map { it.offset }, b)
    }
}
