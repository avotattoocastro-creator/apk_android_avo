// AVO CASCO — «pantalla» del casco: anillo de SK6812SIDE-A (8 en el PROTOTIPO A, 7 en la REV B) tras el TPS61023.
// Misma interfaz ui:: que la pantalla del pecho. Brillo máximo 30 % (revisión de la placa: F1 y calor).
//
//   Prioridad (de arriba abajo, gana la primera que se cumple)
//   apagándose ............ rojo que se va apagando
//   manteniendo el táctil . todos en blanco y pasan a rojo uno a uno; con todos en rojo se apaga (3 s) (5.0.7)
//   encender (5.0.7) ...... mantener el táctil: todos en blanco y pasan a verde uno a uno; con todos en verde, encendido
//   OTA ................... azul girando
//   cargando (USB/DOCK) ... barrido naranja LED a LED (2 s) y 10 s apagado · cargada: verde de 0 a 100 % en 3 s y vuelta (5.0.4)
//   conectar un móvil ..... morado girando (3 toques) · morado parpadeando: el móvil espera confirmación (1 toque)
//   batería baja .......... un LED rojo parpadeando encima del estado GNSS
//   estado (5.0.5) ........ LED alternos: pares verde, impares GPS (rojo sin fix · azul fix 3D o float · verde RTK FIX)
//   grabando .............. lo mismo, pero se intercambian cada segundo
//   5.0.3: 2 toques = brillo 25 → 50 → 75 → 100 % del máximo seguro (30 %); se ve 1,2 s en blanco y se guarda.
//   5.1.0: colores, brillo, patrón, velocidad, modo del anillo, tiempos del táctil y acciones de 1/2/3 toques se
//          eligen en la app (casco_cfg). Por defecto, todo igual que la 5.0.7.
#include <Arduino.h>
#include <Preferences.h>
#include <math.h>
#include "app_state.h"
#include "board_pins.h"
#include "services.h"
#include "sys_util.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_task_wdt.h"
#include "hal_board.h"
#include "casco_cfg.h"   // 5.1.0: colores, brillo, patrón y tiempos desde las apps
#include <esp_system.h>

extern TaskHandle_t g_task_handles[];

namespace ui {

struct Rgb { uint8_t r, g, b; };
static const Rgb OFF = {0, 0, 0}, RED = {255, 0, 0}, AMBER = {255, 110, 0}, YELLOW = {200, 200, 0}, CYAN = {0, 200, 200},
                 GREEN = {0, 255, 0}, BLUE = {0, 60, 255}, PURPLE = {170, 0, 255}, ORANGE = {255, 70, 0}, WHITE = {255, 255, 255};

static volatile bool s_off = false;     // casco_ring_off(): apagado definitivo
static volatile bool s_wifi_pause = false;
static bool s_powered = false, s_rmt = false;
static rmt_data_t s_sym[LED_COUNT * 24];
static volatile uint32_t s_level_show_until = 0;  // aviso del nivel nuevo
static volatile uint32_t s_batt_show_until = 0;   // 5.1.0: acción «ver batería»
static volatile bool s_ring_user_off = false;     // 5.1.0: acción «anillo sí/no» (no se guarda)
static volatile bool s_boot_green = false;        // 5.0.7: encendido confirmado, verde hasta el primer modo normal

static void ring_power(bool on) {
  if (on == s_powered) return;
  if (on) {
    digitalWrite(PIN_LED_PWR, HIGH);   // TPS61023 a 4,20 V
    delay(2);
    if (!s_rmt) s_rmt = rmtInit(PIN_LED_DIN, RMT_TX_MODE, RMT_MEM_NUM_BLOCKS_1, 10000000);   // 100 ns por tic
  } else {
    if (s_rmt) { rmtDeinit(PIN_LED_DIN); s_rmt = false; }
    pinMode(PIN_LED_DIN, OUTPUT);
    digitalWrite(PIN_LED_DIN, LOW);    // regla 5: DIN a 0 con el anillo apagado (no alimentar los LED por la entrada)
    digitalWrite(PIN_LED_PWR, LOW);
  }
  s_powered = on;
}

// SK6812: orden GRB, 0 = 0,3 µs alto + 0,9 µs bajo, 1 = 0,6 + 0,6 µs.
static void show(const Rgb* px) {
  bool any = false;
  for (int i = 0; i < LED_COUNT; i++) any |= px[i].r || px[i].g || px[i].b;
  if (!any) { ring_power(false); return; }
  ring_power(true);
  if (!s_rmt) return;
  int k = 0;
  for (int i = 0; i < LED_COUNT; i++) {
    const uint8_t c[3] = {px[i].g, px[i].r, px[i].b};
    for (uint8_t byte : c)
      for (int bit = 7; bit >= 0; bit--) {
        const bool one = (byte >> bit) & 1;
        s_sym[k].level0 = 1; s_sym[k].duration0 = one ? 6 : 3;
        s_sym[k].level1 = 0; s_sym[k].duration1 = one ? 6 : 9;
        k++;
      }
  }
  rmtWrite(PIN_LED_DIN, s_sym, k, 20);
}

static Rgb scale(Rgb c, float f) {
  if (f < 0) f = 0;
  if (f > 1) f = 1;
  const float m = f * casco_cfg::get().brightness / 100.0f * LED_MAX_BRIGHT / 255.0f;   // nunca por encima del 30 %
  return {(uint8_t)(c.r * m), (uint8_t)(c.g * m), (uint8_t)(c.b * m)};
}

static bool operator==(const Rgb& a, const Rgb& b) { return a.r == b.r && a.g == b.g && a.b == b.b; }

static Rgb cc(casco_cfg::Color k) {   // 5.1.0: color elegido en la app
  const uint8_t* v = casco_cfg::get().rgb[k];
  return {v[0], v[1], v[2]};
}

static void fill(Rgb* px, Rgb c) { for (int i = 0; i < LED_COUNT; i++) px[i] = c; }

static void frame(const AppSnapshot& s, uint32_t now, Rgb* px) {
  fill(px, OFF);
  const float breathe = 0.55f + 0.45f * sinf(now * 0.004f);   // ≈ 1,5 s
  const int spin = (int)((now / 120) % LED_COUNT);
  const bool blink = (now / 500) % 2;
  if (s.power.shutdown_requested) {
    const float f = s.power.shutdown_phase >= 4 ? 0.0f : 1.0f - s.power.shutdown_phase * 0.2f;
    fill(px, scale(cc(casco_cfg::C_POWER_OFF), f));
    return;
  }
  if (s.power.pwr_hold_permille > 150) {   // 5.0.7: todos en blanco y se van poniendo en rojo uno a uno; a los 3 s se apaga
    const int n = (int)(((s.power.pwr_hold_permille - 150) * LED_COUNT + 849) / 850);
    for (int i = 0; i < LED_COUNT; i++) px[i] = scale(cc(i < n ? casco_cfg::C_POWER_OFF : casco_cfg::C_HOLD), 0.7f);
    return;
  }
  if (!s.sys.display_on) return;   // 5.0.1: ningún toque lo apaga; solo lo enciende
  if ((int32_t)(s_level_show_until - now) > 0) {   // 5.0.3: nivel de brillo recién elegido
    const int n = (casco_cfg::get().brightness * LED_COUNT + 99) / 100;
    for (int i = 0; i < n && i < LED_COUNT; i++) px[i] = scale(WHITE, 1.0f);
    return;
  }
  if ((int32_t)(s_batt_show_until - now) > 0) {   // 5.1.0: «ver batería»: LED encendidos según el %, verde/amarillo/rojo
    const int pct = s.power.pmu.batt_pct;
    if (pct < 0) { if (blink) px[0] = scale(WHITE, 1.0f); return; }
    const int n = (pct * LED_COUNT + 99) / 100;
    const Rgb c = pct > 50 ? GREEN : (pct > 20 ? YELLOW : RED);
    for (int i = 0; i < n && i < LED_COUNT; i++) px[i] = scale(c, 1.0f);
    return;
  }
  if (s.ble.ota_active) {
    for (int i = 0; i < 3; i++) px[(spin + i) % LED_COUNT] = scale(BLUE, 1.0f - i * 0.3f);
    return;
  }
  // 5.0.4 (petición del usuario, 23/12): cargando por USB o DOCK (solo carga, o despierto sin modo banco ni sesión)
  //   cargando ...... barrido naranja LED a LED de 2 s y 10 s apagado, en bucle (5.0.7); el resto del tiempo apagado
  //   cargada ....... todos en verde, de 0 a 100 % en 3 s y de vuelta a 0 en otros 3 s
  const bool rec_now = s.storage.rec == RecStatus::RECORDING;
  if (s.power.charge_boot || (s.power.pmu.vbus && !s.power.bench && !rec_now)) {
    const int pct = s.power.pmu.batt_pct;
    if (s.power.pmu.vbus && !s.power.pmu.charging && pct >= 95) {
      const uint32_t t = now % 6000;
      fill(px, scale(cc(casco_cfg::C_CHARGED), t < 3000 ? t / 3000.0f : (6000 - t) / 3000.0f));
      return;
    }
    const uint32_t step = 2000 / LED_COUNT;   // 5.0.6: el barrido dura 2 s (250 ms por LED con 8)
    const uint32_t t = now % 12000;   // 5.0.7: 2 s de barrido y 10 s apagado
    if (t < (uint32_t)LED_COUNT * step) px[t / step] = scale(cc(casco_cfg::C_CHARGING), 1.0f);
    return;
  }
  if (s.ble.pair_mode) {
    for (int i = 0; i < 2; i++) px[(spin + i) % LED_COUNT] = scale(PURPLE, 1.0f - i * 0.4f);
    return;
  }
  if (s.ble.claim_pending) { if (blink) fill(px, scale(PURPLE, 0.8f)); return; }
  // Estado GNSS (lo que importa al jinete): del NAV-PVT que llega por la espalda interna.
  // 5.1.0: los 5 estados tienen color propio, elegido en la app (por defecto el de la 5.0.5: rojo / azul / verde).
  const casco_cfg::Cfg& cfg = casco_cfg::get();
  const bool rec = s.storage.rec == RecStatus::RECORDING;
  if (s_ring_user_off || cfg.ring_mode == casco_cfg::R_OFF || (cfg.ring_mode == casco_cfg::R_OFF_REC && rec)) return;
  casco_cfg::Color gk = casco_cfg::C_GNSS_NONE;
  const bool zed_ok = s.link.status_valid && s.link.back.zed_detail == 3;
  if (zed_ok && s.gnss.have && sys::ms() - s.gnss.rx_ms < 3000) {
    const uint8_t carr = (s.gnss.s.flags >> 6) & 3;
    if (s.gnss.s.fix_type < 3 || !s.gnss.s.gnss_fix_ok()) gk = casco_cfg::C_GNSS_NOFIX;
    else if (carr == 2) gk = casco_cfg::C_GNSS_FIX;
    else if (carr == 1) gk = casco_cfg::C_GNSS_FLOAT;
    else gk = casco_cfg::C_GNSS_3D;
  } else if (zed_ok) gk = casco_cfg::C_GNSS_NOFIX;
  const Rgb g = cc(gk), base = cc(casco_cfg::C_BASE);
  const float lvl = rec ? 1.0f : 0.6f;
  const uint32_t step = (uint32_t)cfg.speed_ds * 100;   // ms por paso
  const uint32_t k = now / step;
  switch (cfg.pattern) {
    case casco_cfg::P_SOLID:     // todo del color del GPS; grabando, un LED del color acompañante parpadea
      fill(px, scale(g, lvl));
      if (rec && (k % 2)) px[0] = scale(base, 1.0f);
      break;
    case casco_cfg::P_SPIN:      // GPS de fondo; grabando, un punto del color acompañante da vueltas
      fill(px, scale(g, rec ? 0.5f : lvl));
      if (rec) px[k % LED_COUNT] = scale(base, 1.0f);
      break;
    case casco_cfg::P_BREATHE: { // GPS; grabando, respira (un ciclo cada 8 pasos)
      const float f = rec ? 0.55f + 0.45f * sinf(2.0f * 3.14159f * (float)(now % (step * 8)) / (float)(step * 8)) : lvl;
      fill(px, scale(g, f));
      break;
    }
    default: {                   // 5.0.5: alternos acompañante / GPS; grabando se intercambian a cada paso
      const int phase = rec ? (int)(k % 2) : 0;
      for (int i = 0; i < LED_COUNT; i++) px[i] = scale(((i + phase) % 2) == 0 ? base : g, lvl);
      break;
    }
  }
  if (s.power.level == avo::PowerLevel::LOWBAT || s.power.level == avo::PowerLevel::CRITICAL)
    px[LED_COUNT / 2] = blink ? scale(RED, 1.0f) : OFF;
}

static void task(void*) {
  esp_task_wdt_add(nullptr);
  static Rgb px[LED_COUNT];
  AppSnapshot* snap = new AppSnapshot();
  const uint32_t t0 = sys::ms();
  for (;;) {
    const uint32_t now = sys::ms();
    if (s_off) {
      fill(px, OFF);
      show(px);
    } else if (now - t0 < 2500) {   // regla 4: el anillo es lo último en encenderse (tras el ZED)
      fill(px, s_boot_green ? scale(cc(casco_cfg::C_POWER_ON), 0.7f) : OFF);   // 5.0.7: tras encender con el táctil sigue en verde
      show(px);
    } else {
      appstate::get(snap);
      frame(*snap, now, px);
      show(px);
    }
    esp_task_wdt_reset();
    vTaskDelay(pdMS_TO_TICKS(s_wifi_pause ? 250 : 50));
  }
}

bool init() {
  casco_cfg::load();   // 5.1.0 (incluye el nivel de brillo antiguo de avo_ui/lvl)
  if (!s_boot_green) {   // 5.0.7: si el encendido dejó el anillo en verde, no se apaga aquí
    pinMode(PIN_LED_PWR, OUTPUT);
    digitalWrite(PIN_LED_PWR, LOW);
    pinMode(PIN_LED_DIN, OUTPUT);
    digitalWrite(PIN_LED_DIN, LOW);
  }
  return xTaskCreatePinnedToCore(task, "ui", 4096, nullptr, 3, &g_task_handles[TID_UI], 1) == pdPASS;
}

void casco_ring_off() {
  s_off = true;
  vTaskDelay(pdMS_TO_TICKS(120));   // la tarea apaga el elevador y deja DIN a 0
  digitalWrite(PIN_LED_PWR, LOW);   // por si la tarea no llegó a hacerlo
}

// 5.0.7 (petición del usuario, 28/12/2026): encender con pulsación larga. Al despertar por el táctil (no por USB ni por
// un reinicio de OTA/watchdog) el anillo se enciende en blanco y los LED pasan a verde uno a uno mientras se mantiene el
// dedo; a los ON_HOLD_MS desde el arranque queda encendido. Si se suelta antes, devuelve false y app_main lo apaga.
// Se ejecuta en setup(), antes que ui::init() y que el ZED (regla 4: nada más está encendido mientras tanto).
bool casco_power_on_hold() {
  casco_cfg::load();
  const uint32_t ON_HOLD_MS = casco_cfg::get().on_hold_ms;   // 5.1.0: configurable desde la app
  const esp_reset_reason_t rr = esp_reset_reason();
  if (rr != ESP_RST_POWERON && rr != ESP_RST_DEEPSLEEP) return true;   // OTA, watchdog o reinicio: sin confirmar
  if ((board::pmu_poweron_status() & 0x01) == 0) return true;          // encendido por USB/pogo (solo carga)
  pinMode(PIN_LED_PWR, OUTPUT);   // 5.0.2: en arduino-esp32 3.x digitalWrite solo funciona tras pinMode
  pinMode(PIN_LED_DIN, OUTPUT);
  pinMode(PIN_TOUCH, INPUT);
  Rgb px[LED_COUNT];
  uint32_t released_since = 0;
  bool ok = false;
  for (;;) {
    const uint32_t t = millis();
    if (digitalRead(PIN_TOUCH) == HIGH) released_since = 0;
    else if (!released_since) released_since = t ? t : 1;
    else if (t - released_since > 80) break;   // soltado (con 80 ms de margen contra rebotes)
    if (t >= ON_HOLD_MS) { ok = true; break; }
    const int n = (int)((t * LED_COUNT + ON_HOLD_MS - 1) / ON_HOLD_MS);
    for (int i = 0; i < LED_COUNT; i++) px[i] = scale(cc(i < n ? casco_cfg::C_POWER_ON : casco_cfg::C_HOLD), 0.7f);
    show(px);
    delay(20);
  }
  if (ok) {   // todos en verde mientras siga el dedo (máx. 10 s): así el mismo toque no cuenta como apagado
    fill(px, scale(cc(casco_cfg::C_POWER_ON), 0.7f));
    show(px);
    const uint32_t t0 = millis();
    while (digitalRead(PIN_TOUCH) == HIGH && millis() - t0 < 10000) delay(20);
    delay(150);
    s_boot_green = true;   // se queda en verde hasta que la tarea del anillo pase al modo que toque
  } else {
    fill(px, OFF);
    show(px);
  }
  Serial.printf("[AVO CASCO] encendido por pulsacion larga: %s\n", ok ? "confirmado" : "cancelado");
  return ok;
}

void show_passkey(uint32_t, bool) {}   // BLE sin pantalla (NO_INPUT_OUTPUT): la autorización es con el táctil
// Acción «brillo» (5.0.3; 5.1.0 en la configuración): 25 → 50 → 75 → 100 → 25 %, guardado en NVS.
void casco_next_brightness() {
  const uint8_t b = casco_cfg::get().brightness;
  const uint8_t nb = b >= 100 ? 25 : (uint8_t)((b / 25 + 1) * 25);
  casco_cfg::set_brightness(nb);
  s_level_show_until = sys::ms() + 1200;
  Serial.printf("[AVO CASCO] brillo del anillo %d %% del maximo\n", nb);
}
// 5.1.0: acción «ver batería» (3 s) y «anillo sí/no».
void casco_show_battery() { s_batt_show_until = sys::ms() + 3000; }
void casco_toggle_ring() { s_ring_user_off = !s_ring_user_off; }

void wake() { appstate::update([](AppSnapshot& s) { s.sys.display_on = true; }); }
void next_screen() {}
void home_screen() {}
void pause_for_wifi() { s_wifi_pause = true; }
void resume_after_wifi() { s_wifi_pause = false; }

}  // namespace ui
