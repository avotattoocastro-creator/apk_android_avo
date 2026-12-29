package org.avoperformance.horse.ui.screens

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Slider
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.launch
import org.avoperformance.horse.AppContainer
import org.avoperformance.horse.core.ble.BleStatus
import org.avoperformance.horse.core.casco.CascoConfig
import org.avoperformance.horse.core.casco.CascoConfig.LedColor
import org.avoperformance.horse.core.casco.CascoConfig.TapAction
import org.avoperformance.horse.ui.components.AvoCard
import org.avoperformance.horse.ui.components.ConfirmDialog
import org.avoperformance.horse.ui.components.KV
import org.avoperformance.horse.ui.components.Note
import org.avoperformance.horse.ui.components.ScreenHeader
import org.avoperformance.horse.ui.components.Segmented
import org.avoperformance.horse.ui.theme.AvoColors

/** Colores rápidos del selector (además de los deslizadores R/G/B). */
private val PALETA = listOf(0xFF0000, 0xFF4600, 0xFFA000, 0xFFFF00, 0x80FF00, 0x00FF00, 0x00FFA0, 0x00FFFF,
    0x003CFF, 0x0000FF, 0x8000FF, 0xFF00FF, 0xFF0060, 0xFFFFFF)

private fun rgbColor(v: Int) = Color(0xFF000000.toInt() or (v and 0xFFFFFF))

/**
 * Configuración del casco V5 (firmware 5.1.0+): brillo, colores, patrón, toques, tiempos y apagado automático.
 * Lee al entrar (CASCO_CFG acción 1); el brillo se aplica al soltar la barra; el resto con «Guardar en el casco».
 */
@Composable
fun CascoConfigScreen(c: AppContainer) {
    val scope = rememberCoroutineScope()
    var cfg by remember { mutableStateOf<CascoConfig?>(null) }
    var msg by remember { mutableStateOf<String?>(null) }
    var busy by remember { mutableStateOf(false) }
    var dirty by remember { mutableStateOf(false) }
    var editColor by remember { mutableIntStateOf(-1) }
    var askDefaults by remember { mutableStateOf(false) }

    suspend fun send(req: ByteArray, ok: String?) {
        val cl = c.watch.client ?: run { msg = "Conecta primero el casco por Bluetooth"; return }
        busy = true
        val m = runCatching { cl.cascoConfig(req) }.getOrElse { busy = false; msg = it.message; return }
        busy = false
        when (m.statusEnum) {
            BleStatus.OK -> CascoConfig.decode(m.payload)?.let { cfg = it; dirty = false; msg = ok } ?: run { msg = "Respuesta del casco ilegible" }
            BleStatus.UNKNOWN_TYPE -> msg = "El equipo conectado no es un casco con firmware 5.1.0 o posterior"
            else -> msg = "El casco respondió: ${m.statusEnum.texto}"
        }
    }

    LaunchedEffect(Unit) { send(CascoConfig.readRequest(), null) }

    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState())) {
        ScreenHeader("Configuración del casco", "LEDs, toques y apagado · se guarda en el propio casco")
        msg?.let { Note(it, if (it.startsWith("Guardado") || it.startsWith("Valores")) AvoColors.Text else AvoColors.Red) }
        val k = cfg
        if (k == null) {
            AvoCard { Note(if (busy) "Leyendo la configuración del casco…" else "Sin configuración leída") }
            OutlinedButton({ scope.launch { send(CascoConfig.readRequest(), null) } }, Modifier.padding(12.dp)) { Text("Volver a leer") }
            return@Column
        }
        fun edit(n: CascoConfig) { cfg = n.sanitized(); dirty = true }

        AvoCard("Vista previa") { RingPreview(k) }

        AvoCard("Brillo de los LED") {
            var b by remember(k.brightness) { mutableStateOf(k.brightness.toFloat()) }
            KV("Brillo", "${b.toInt()} %")
            Slider(b, { b = it }, valueRange = 5f..100f,
                onValueChangeFinished = { cfg = k.copy(brightness = b.toInt()); scope.launch { send(CascoConfig.writeRequest(cfg!!), "Guardado: brillo ${b.toInt()} %") } })
            Note("100 % es el máximo seguro del casco (limitado por consumo y calor). Se aplica al soltar la barra.")
        }

        AvoCard("Colores") {
            LedColor.entries.forEachIndexed { i, lc ->
                Row(Modifier.fillMaxWidth().clickable { editColor = if (editColor == i) -1 else i }.padding(vertical = 6.dp),
                    verticalAlignment = Alignment.CenterVertically) {
                    Box(Modifier.size(26.dp).clip(CircleShape).background(rgbColor(k.colors[i])).border(1.dp, AvoColors.TextDim, CircleShape))
                    Spacer(Modifier.width(12.dp))
                    Text(lc.texto, color = AvoColors.Text, fontSize = 15.sp, modifier = Modifier.weight(1f))
                    Text("#%06X".format(k.colors[i]), color = AvoColors.TextDim, fontSize = 12.sp)
                }
                if (editColor == i) ColorEditor(k.colors[i]) { v -> edit(k.copy(colors = k.colors.toMutableList().also { it[i] = v })) }
            }
        }

        AvoCard("Animación del estado") {
            Segmented(CascoConfig.Pattern.entries.map { it.texto }, k.pattern.ordinal, { edit(k.copy(pattern = CascoConfig.Pattern.entries[it])) })
            KV("Velocidad", "%.1f s por paso".format(k.speedDs / 10f))
            Slider(k.speedDs.toFloat(), { edit(k.copy(speedDs = it.toInt())) }, valueRange = 2f..50f)
            KV("Anillo", null)
            Segmented(CascoConfig.RingMode.entries.map { it.texto }, k.ring.ordinal, { edit(k.copy(ring = CascoConfig.RingMode.entries[it])) })
        }

        AvoCard("Toques en el táctil") {
            TapPicker("1 toque", k.tap1) { edit(k.copy(tap1 = it)) }
            TapPicker("2 toques", k.tap2) { edit(k.copy(tap2 = it)) }
            TapPicker("3 toques", k.tap3) { edit(k.copy(tap3 = it)) }
            Note("Siempre queda «Conectar móvil» en algún toque: si lo quitas de todos, el casco lo pone en 3 toques. " +
                "Con un móvil esperando confirmación, 1 toque siempre lo confirma.")
        }

        AvoCard("Encendido y apagado") {
            KV("Mantener para encender", "%.1f s".format(k.onHoldMs / 1000f))
            Slider(k.onHoldMs.toFloat(), { edit(k.copy(onHoldMs = (it / 100).toInt() * 100)) }, valueRange = 500f..5000f)
            KV("Mantener para apagar", "%.1f s".format(k.offHoldMs / 1000f))
            Slider(k.offHoldMs.toFloat(), { edit(k.copy(offHoldMs = (it / 100).toInt() * 100)) }, valueRange = 1000f..8000f)
            KV("Apagado automático", if (k.autoOffMin == 0) "Nunca" else "${k.autoOffMin} min sin moverse")
            Slider(k.autoOffMin.toFloat(), { edit(k.copy(autoOffMin = (it / 5).toInt() * 5)) }, valueRange = 0f..240f)
            Note("El apagado automático no actúa mientras graba, carga o hay sesión abierta.")
        }

        Row(Modifier.fillMaxWidth().padding(12.dp), horizontalArrangement = Arrangement.spacedBy(10.dp)) {
            Button({ scope.launch { send(CascoConfig.writeRequest(k), "Guardado en el casco") } }, enabled = dirty && !busy, modifier = Modifier.weight(1f)) {
                Text(if (busy) "Guardando…" else "Guardar en el casco")
            }
            OutlinedButton({ askDefaults = true }, enabled = !busy) { Text("Valores de fábrica") }
        }
        OutlinedButton({ scope.launch { send(CascoConfig.readRequest(), null) } }, Modifier.padding(horizontal = 12.dp), enabled = !busy) { Text("Descartar cambios") }
        Spacer(Modifier.size(24.dp))
    }
    if (askDefaults) ConfirmDialog("Valores de fábrica", "El casco vuelve a los colores, brillo, toques y tiempos de fábrica.",
        confirm = "Restablecer", onConfirm = { askDefaults = false; scope.launch { send(CascoConfig.defaultsRequest(), "Valores de fábrica restablecidos") } },
        onDismiss = { askDefaults = false })
}

@Composable
private fun RingPreview(k: CascoConfig) {
    val alpha = 0.35f + 0.65f * k.brightness / 100f
    val a = k.colors[LedColor.GPS_FIX.ordinal]
    val b = k.colors[LedColor.ACOMPANANTE.ordinal]
    Row(Modifier.fillMaxWidth().padding(vertical = 8.dp), horizontalArrangement = Arrangement.Center) {
        repeat(8) { i ->
            val on = k.ring != CascoConfig.RingMode.APAGADO
            val v = when (k.pattern) { CascoConfig.Pattern.ALTERNO -> if (i % 2 == 0) a else b; else -> a }
            Box(Modifier.padding(4.dp).size(22.dp).clip(CircleShape)
                .background(if (on) rgbColor(v).copy(alpha = alpha) else Color.DarkGray))
        }
    }
    Note("Así se ve con RTK fix. Brillo ${k.brightness} % · ${k.pattern.texto.lowercase()} · ${k.ring.texto.lowercase()}")
}

@Composable
private fun ColorEditor(value: Int, onChange: (Int) -> Unit) {
    Column(Modifier.fillMaxWidth().padding(start = 8.dp, bottom = 8.dp)) {
        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            PALETA.take(7).forEach { Swatch(it, it == value) { onChange(it) } }
        }
        Spacer(Modifier.size(6.dp))
        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            PALETA.drop(7).forEach { Swatch(it, it == value) { onChange(it) } }
        }
        listOf("R" to 16, "G" to 8, "B" to 0).forEach { (n, sh) ->
            val ch = (value shr sh) and 0xFF
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text("$n $ch", color = AvoColors.TextDim, fontSize = 12.sp, modifier = Modifier.width(52.dp))
                Slider(ch.toFloat(), { onChange((value and (0xFF shl sh).inv()) or (it.toInt() shl sh)) }, valueRange = 0f..255f)
            }
        }
    }
}

@Composable
private fun Swatch(v: Int, selected: Boolean, onClick: () -> Unit) {
    Box(Modifier.size(32.dp).clip(RoundedCornerShape(8.dp)).background(rgbColor(v))
        .border(if (selected) 3.dp else 1.dp, if (selected) AvoColors.Red else AvoColors.TextDim, RoundedCornerShape(8.dp))
        .clickable(onClick = onClick))
}

@Composable
private fun TapPicker(label: String, value: TapAction, onChange: (TapAction) -> Unit) {
    var open by remember { mutableStateOf(false) }
    Box {
        Row(Modifier.fillMaxWidth().clickable { open = true }.padding(vertical = 8.dp), verticalAlignment = Alignment.CenterVertically) {
            Text(label, color = AvoColors.TextDim, fontSize = 14.sp, modifier = Modifier.width(90.dp))
            Text(value.texto, color = AvoColors.Text, fontSize = 15.sp, modifier = Modifier.weight(1f))
            Text("▾", color = AvoColors.TextDim)
        }
        DropdownMenu(open, { open = false }) {
            TapAction.entries.forEach { a -> DropdownMenuItem(text = { Text(a.texto) }, onClick = { open = false; onChange(a) }) }
        }
    }
}
