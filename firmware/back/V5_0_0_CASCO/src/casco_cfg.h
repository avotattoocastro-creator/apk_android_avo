// AVO CASCO 5.1.0 — configuración del casco desde las apps (petición del usuario, 29/12/2026).
//
// Contrato CASCO_CFG v1 (el mismo blob en BLE 0x65 y en USB «AVO1 CCFG»). 52 B, enteros little-endian:
//   0  u8  versión (1)              1  u8  longitud del blob (52)
//   2  u8  brillo 5..100 (% del máximo seguro LED_MAX_BRIGHT = 30 % de la potencia de los LED)
//   3  u8  patrón de estado: 0 alterno · 1 fijo · 2 giro · 3 respiración
//   4  u8  velocidad: paso en décimas de segundo, 2..50 (10 = 1 s)
//   5  u8  anillo: 0 siempre · 1 apagado mientras graba · 2 apagado (solo encendido/apagado, carga, móvil, OTA y batería)
//   6  u8  acción de 1 toque      7  u8  acción de 2 toques      8  u8  acción de 3 toques
//          0 nada · 1 brillo (25/50/75/100 %) · 2 grabar/parar · 3 marca · 4 ver batería · 5 anillo sí/no · 6 conectar móvil
//          Siempre queda una forma de conectar un móvil: si ninguna acción es la 6, la de 3 toques pasa a ser la 6.
//   9  u8  reservado (0)
//   10 u16 ms de pulsación para encender (500..5000)      12 u16 ms para apagar (1000..8000)
//   14 u16 apagado automático en minutos sin moverse, sin grabar y sin cargar (0 = nunca, máx. 240)
//   16 11 × RGB (33 B): GPS sin datos · GPS sin fix · GPS 3D · GPS float · GPS RTK fix · color acompañante (grabando)
//          · cargando · cargada · encendido · apagado · base de las animaciones de encendido/apagado
//   49 3 B reservados (0)
// Mensaje BLE 0x65 CASCO_CFG: u8 acción (1 leer · 2 escribir + blob · 3 valores de fábrica). La respuesta OK lleva el
// blob tal como queda guardado (ya corregido). Una versión mayor se acepta leyendo solo los campos conocidos.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace casco_cfg {

enum Color : uint8_t {
  C_GNSS_NONE = 0, C_GNSS_NOFIX, C_GNSS_3D, C_GNSS_FLOAT, C_GNSS_FIX, C_BASE, C_CHARGING, C_CHARGED, C_POWER_ON,
  C_POWER_OFF, C_HOLD, C_COUNT
};
enum Action : uint8_t { A_NONE = 0, A_BRIGHTNESS, A_REC_TOGGLE, A_MARKER, A_BATTERY, A_RING_TOGGLE, A_PAIR, A_COUNT };
enum Pattern : uint8_t { P_ALTERNATE = 0, P_SOLID, P_SPIN, P_BREATHE, P_COUNT };
enum RingMode : uint8_t { R_ALWAYS = 0, R_OFF_REC, R_OFF, R_COUNT };

struct Cfg {
  uint8_t brightness, pattern, speed_ds, ring_mode;
  uint8_t tap[3];
  uint16_t on_hold_ms, off_hold_ms, auto_off_min;
  uint8_t rgb[C_COUNT][3];
};

static const uint8_t VERSION = 1;
static const size_t BLOB_LEN = 52;
static const uint8_t BLE_MSG = 0x65;

void defaults(Cfg* c);
void sanitize(Cfg* c);
size_t encode(const Cfg& c, uint8_t* out);            // escribe BLOB_LEN bytes
bool decode(const uint8_t* p, size_t n, Cfg* out);    // corrige los valores fuera de rango

void load();                     // NVS (una vez; seguro llamarlo varias veces)
const Cfg& get();
bool set(const Cfg& c);          // corrige, guarda en NVS y sube gen()
bool set_brightness(uint8_t pct);
uint32_t gen();

}  // namespace casco_cfg
