#!/usr/bin/env python3
"""AVO CASCO 5.0.0 — comprobaciones estáticas sobre el árbol ya parcheado (se ejecuta dentro de él).
Reglas de firmware de la revisión previa a fabricación del casco (claude/AVO_BACK_V5_REVISION_PRE_FABRICACION) y
contratos que no pueden cambiar. No sustituye a la prueba en la placa."""
import pathlib
import re

S = pathlib.Path("AVO_CHEST_V3_5_0/src")
L = pathlib.Path("lib/avo_core/src")
src = {p.name: p.read_text() for p in S.iterdir() if p.suffix in (".cpp", ".h")}
pins, hal, back, ui = src["board_pins.h"], src["hal_board.cpp"], src["casco_back.cpp"], src["ui.cpp"]


def pin(name):
    return int(re.search(rf"#define {name} (\d+)", pins).group(1))


# Mapa de pines del casco (avo_back_v5_pcb.py, diccionario GPIO de U4)
expected = {"PIN_I2C_SDA": 42, "PIN_I2C_SCL": 41, "PIN_SD_CLK": 12, "PIN_SD_CMD": 13, "PIN_SD_D0": 14, "PIN_SD_D1": 15,
            "PIN_SD_D2": 16, "PIN_SD_D3": 17, "PIN_SD_PWR_N": 21, "PIN_PWR_HOLD": 46, "PIN_TOUCH": 11, "PIN_VBUS_DET": 18,
            "PIN_CHG_PG": 38, "PIN_CHG_STAT": 39, "PIN_BAT_ADC": 2, "PIN_HALL": 1, "PIN_IMU_INT1": 4, "PIN_ZED_RX": 5,
            "PIN_ZED_TX": 6, "PIN_ZED_RX2": 3, "PIN_ZED_TX2": 8, "PIN_ZED_PPS": 7, "PIN_ZED_RST": 9, "PIN_ZED_EN": 10,
            "PIN_LED_DIN": 47, "PIN_LED_PWR": 48}
for k, v in expected.items():
    assert pin(k) == v, f"{k} = {pin(k)}, la placa dice {v}"
for psram in (35, 36, 37):   # PSRAM octal del N16R8
    assert not re.search(rf"#define PIN_\w+ {psram}\b", pins), f"GPIO{psram} es de la PSRAM"
assert "#define PIN_BOOT_BTN PIN_TOUCH" in pins and "#define PIN_PWR_SENSE PIN_TOUCH" in pins

# Regla 1: PWR_HOLD a 1 en initVariant (antes de setup) y retenido
iv = hal[hal.index('extern "C" void initVariant()'):hal.index("namespace board {")]
assert "gpio_set_level((gpio_num_t)PIN_PWR_HOLD, 1)" in iv and "gpio_hold_en((gpio_num_t)PIN_PWR_HOLD)" in iv
assert iv.index("PIN_PWR_HOLD, 1") < iv.index("PIN_LED_PWR"), "PWR_HOLD tiene que ser lo primero"
# Regla 2: antes de bajar ZED_EN, TX hacia el ZED a 0
off = back[back.index("static void zed_power_off"):back.index("void power_off_peripherals")]
assert off.index("gpio_set_level((gpio_num_t)PIN_ZED_TX, 0)") < off.index("gpio_set_level((gpio_num_t)PIN_ZED_EN, 0)")
assert off.index("gpio_set_level((gpio_num_t)PIN_ZED_TX2, 0)") < off.index("gpio_set_level((gpio_num_t)PIN_ZED_EN, 0)")
# Regla 3: líneas de la microSD en entrada antes de cortar su alimentación
pof = back[back.index("void power_off_peripherals"):back.index("void set_battery_mv")]
assert pof.index("pinMode(p, INPUT)") < pof.index("gpio_set_level((gpio_num_t)PIN_SD_PWR_N, 1)")
# Regla 4: encendido escalonado (ZED a 1,5 s, anillo a 2,5 s) y corte por batería (PowerPolicy del pecho, 3,45 V)
assert "ZED_ON_DELAY_MS = 1500" in back and "now - t0 < 2500" in ui
# Regla 5: anillo con DIN a 0 apagado y brillo máximo 30 %
assert "#define LED_MAX_BRIGHT 77" in pins and "digitalWrite(PIN_LED_DIN, LOW)" in ui and "LED_MAX_BRIGHT / 255.0f" in ui
# Regla 6: RESET_N del ZED nunca se mueve (solo en entrada)
assert "PIN_ZED_RST" not in back and "gpio_set_direction((gpio_num_t)PIN_ZED_RST, GPIO_MODE_INPUT)" in hal
# Regla 7: el MAX17048 se lee a partir de 3 s
assert "millis() - s_boot_ms >= 3000" in hal

# Enlace interno: el pecho nunca transmite por radio, la espalda solo a las cinchas
u = src["uart_link.cpp"]
assert "return casco_back::to_back(d, n);" in u and "esp_now_send" not in u.split("static bool radio_send")[1].split("}")[0]
assert "casco_back::on_air(" in u and "void loopback_rx(" in u
assert "r.pair_id = casco_back::pair_id();" in u
# Táctil: 3 s apaga; 2 toques sesión; el despertar del sueño es en ALTO
c = src["controller.cpp"]
assert "AVO_BTN_PRESSED(digitalRead(PIN_BOOT_BTN))" in c and "esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_BOOT_BTN, 1)" in c
assert "static PowerKey s_pwr(3000);" in c

# Identidad y contratos
v = (L / "avo_version.h").read_text()
assert '"AVO-CASCO"' in v and '"5.1.0"' in v and "0x050100" in v
assert re.fullmatch(r"\d+\.\d+\.\d+", re.search(r'AVO_FW_VERSION "([^"]+)"', v).group(1)), "versión X.Y.Z sin sufijos"
o = src["ota.cpp"]
assert '"AVO_CASCO_V5_ESP32S3"' in o and "AVOCHEST-IMG" not in o
bp = (L / "avo_ble_proto.h").read_text()
assert "TELEMETRY_V3_LEN = 83 + 1 + 14 + 4 + 8 + 4 + 2" in bp   # 116 B, como el pecho
assert '\\"name\\":\\"AVO-CHEST\\"' in src["usb_sync.cpp"]          # USB AVO1: el nombre que buscan las apps no cambia
for gone in ("ui_fb.cpp", "ui_model.cpp", "ui_dash.cpp"):
    assert gone not in src
# IMU de la cabeza y PPS (5.0.0: desde la primera versión, para no tener otro firmware después)
im = src["casco_imu.cpp"] + src["casco_imu.h"]
assert pin("PIN_ZED_PPS") == 7 and pin("PIN_IMU_INT1") == 4
assert "WHO_AM_I = 0x0F, LSM_ID = 0x70" in im                      # el mismo valor que la cincha REV D
assert "HEAD_IMU_ID = 4" in im and "HEAD_FMT = 3" in im and "HEAD_UNITS = 3" in im and "HEAD_GIRTH_ID = 0xCA" in im
hb = int(re.search(r"HEAD_BATCH = (\d+)", im).group(1))
assert 24 + hb * 12 <= 250 - 16 - 15 - 4, "el lote de la cabeza no cabe en una trama del enlace"
assert "board::i2c_lock" in im                                    # comparte el bus con el MAX17048
cb = src["casco_back.cpp"]
assert "attachInterrupt(PIN_ZED_PPS, pps_isr, RISING)" in cb and "IRAM_ATTR pps_isr" in cb
assert "FrameType::TIME_SYNC" in cb and "FrameType::IMU_SAMPLE" in cb and "set_pvt_observer" in cb
bc = (L / "avo_back_core.cpp").read_text() + (L / "avo_back_core.h").read_text()
assert "s.pps_state = pps_state_;" in bc and "g.pps_locked = pps_state_ == 2" in bc and "bool send_extra(" in bc
assert "CAP_PPS | CAP_TIME_SYNC | CAP_IMU" in bc
assert 'boot_log("imu", casco_imu::init())' in src["app_main.cpp"]
# 5.0.1: toque, reposo del ZED al cargar, medidor y modo banco
assert "#if AVO_CASCO\n    bool bench_new" in c and "s.power.bench = true" in c and "if (ok && !p.vbus) s.power.bench = false" in c
assert "casco_back::charge_hold(want);" in u and "(usb && !bench)" in u
assert "s_park_req" not in cb and "s_unpark_req" not in cb and "if (!s_final_off)" in cb
assert pof.index("s_final_off = true") < pof.index("zed_power_off"), "el ZED no puede volver a encenderse durante el apagado"
assert hal.count("gauge_probe(&ver)") == 2
# 5.0.2: ZED_EN con gpio_set_level (digitalWrite no escribe en pines sin pinMode en arduino-esp32 3.x)
assert "digitalWrite(PIN_ZED_EN" not in back and "gpio_set_level((gpio_num_t)PIN_ZED_EN, 1)" in back
assert "PIN_ZED_EN, GPIO_MODE_INPUT_OUTPUT" in hal
for name, t in src.items():   # pines que solo se configuran con gpio_set_direction en initVariant()
    for p_ in ("PIN_ZED_EN", "PIN_ZED_TX2", "PIN_PWR_HOLD"):
        assert ("digitalWrite(%s" % p_) not in t, "%s: digitalWrite(%s) sin pinMode" % (name, p_)
# 5.0.3: 2 toques = brillo; la sesión ya no se empieza con toques (geocerca y app)
_d = c[c.index("case BootButton::DOUBLE:"):c.index("case BootButton::LONG:")]
assert "casco_action(casco_cfg::get().tap[1], now);" in _d and "SessionCmd::START" not in _d.split("#endif")[0]
assert "casco_cfg::get().brightness / 100.0f * LED_MAX_BRIGHT" in ui and "#define LED_MAX_BRIGHT 77" in pins
# 5.0.3: el apagado espera a que se suelte el táctil antes del sueño profundo (si no, se volvía a encender)
_po = hal[hal.index("void pmu_power_off()"):]
assert _po.index("gpio_set_level((gpio_num_t)PIN_PWR_HOLD, 0)") < _po.index("while (digitalRead(PIN_TOUCH) == HIGH")
# 5.0.4: animación de carga (barrido naranja cada 5 s; verde 0→100→0 % en 3 + 3 s al terminar)
assert "now % 12000" in ui and "now % 6000" in ui and "2000 / LED_COUNT" in ui
# 5.0.5: alternos verde / GPS de 3 colores; grabando se intercambian cada segundo; sin el LED azul del móvil
assert "(i + phase) % 2" in ui and "px[0] = scale(BLUE" not in ui
# 5.0.7: encender con pulsación larga y apagado blanco → rojo
assert "casco_power_on_hold" in ui and "ESP_RST_POWERON" in ui and "pmu_poweron_status() & 0x01" in ui
assert "i < n ? casco_cfg::C_POWER_OFF : casco_cfg::C_HOLD" in ui and "i < n ? casco_cfg::C_POWER_ON : casco_cfg::C_HOLD" in ui
am = src["app_main.cpp"]
assert am.index("ui::casco_power_on_hold()") < am.index("casco_back::init()"), "la confirmacion va antes del ZED"
assert "esp_deep_sleep_start()" in am
assert "s_boot_green ? scale(cc(casco_cfg::C_POWER_ON), 0.7f) : OFF" in ui and "if (!s_boot_green)" in ui   # verde hasta el modo normal
# 5.1.0: configuración desde las apps (CASCO_CFG 0x65 por BLE, «AVO1 CCFG» por USB)
cf = src["casco_cfg.cpp"]; ch = src["casco_cfg.h"]
assert "BLOB_LEN = 52" in ch and "BLE_MSG = 0x65" in ch
assert "if (!pair) c->tap[2] = A_PAIR;" in cf, "siempre debe quedar una forma de conectar un movil"
bp = (pathlib.Path("lib/avo_core/src") / "avo_ble_proto.h").read_text()
assert "CASCO_CFG = 0x65" in bp
bs = src["ble_service.cpp"]; us = src["usb_sync.cpp"]
assert "case BleMsg::CASCO_CFG:" in bs and "casco_cfg::decode(r.cur(), r.remaining(), &c)" in bs
assert '"#AVO1 CCFG %s"' in us and 'cmd_ccfg(t[2], k == 4 ? t[3] : nullptr)' in us
_s = c[c.index("case BootButton::SHORT:"):c.index("case BootButton::TRIPLE:")]
assert _s.index("ble::claim_pending()") < _s.index("casco_action(casco_cfg::get().tap[0], now)"), "confirmar el movil va antes"
assert "s_pwr = PowerKey(casco_cfg::get().off_hold_ms)" in c and 'controlled_shutdown("auto off")' in c
assert "casco_cfg::get().on_hold_ms" in ui and "casco_imu::last_motion_ms()" in c
# el blob: mismas posiciones que documentan las apps
import re
assert re.search(r"put16\(out \+ 10, c\.on_hold_ms\)", cf) and "memcpy(out + 16, c.rgb" in cf
print("PASS: casco 5.1.0 — reglas de la placa y contratos (estático; no sustituye a la prueba en la placa)")
