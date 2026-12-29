// AVO CASCO 5.1.0 — configuración del casco (ver casco_cfg.h).
#include "casco_cfg.h"
#include <Preferences.h>
#include <string.h>

namespace casco_cfg {

static Cfg s_cfg;
static bool s_loaded = false;
static volatile uint32_t s_gen = 1;

static void rgb(Cfg* c, Color k, uint8_t r, uint8_t g, uint8_t b) { c->rgb[k][0] = r; c->rgb[k][1] = g; c->rgb[k][2] = b; }

void defaults(Cfg* c) {   // = comportamiento de la 5.0.7
  memset(c, 0, sizeof(*c));
  c->brightness = 100;
  c->pattern = P_ALTERNATE;
  c->speed_ds = 10;
  c->ring_mode = R_ALWAYS;
  c->tap[0] = A_NONE;
  c->tap[1] = A_BRIGHTNESS;
  c->tap[2] = A_PAIR;
  c->on_hold_ms = 2000;
  c->off_hold_ms = 3000;
  c->auto_off_min = 0;
  rgb(c, C_GNSS_NONE, 255, 0, 0);
  rgb(c, C_GNSS_NOFIX, 255, 0, 0);
  rgb(c, C_GNSS_3D, 0, 60, 255);
  rgb(c, C_GNSS_FLOAT, 0, 60, 255);
  rgb(c, C_GNSS_FIX, 0, 255, 0);
  rgb(c, C_BASE, 0, 255, 0);
  rgb(c, C_CHARGING, 255, 70, 0);
  rgb(c, C_CHARGED, 0, 255, 0);
  rgb(c, C_POWER_ON, 0, 255, 0);
  rgb(c, C_POWER_OFF, 255, 0, 0);
  rgb(c, C_HOLD, 255, 255, 255);
}

template <typename T> static T clampv(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

void sanitize(Cfg* c) {
  c->brightness = clampv<uint8_t>(c->brightness, 5, 100);
  if (c->pattern >= P_COUNT) c->pattern = P_ALTERNATE;
  c->speed_ds = clampv<uint8_t>(c->speed_ds, 2, 50);
  if (c->ring_mode >= R_COUNT) c->ring_mode = R_ALWAYS;
  bool pair = false;
  for (int i = 0; i < 3; i++) {
    if (c->tap[i] >= A_COUNT) c->tap[i] = A_NONE;
    if (c->tap[i] == A_PAIR) pair = true;
  }
  if (!pair) c->tap[2] = A_PAIR;   // siempre se puede conectar un móvil
  c->on_hold_ms = clampv<uint16_t>(c->on_hold_ms, 500, 5000);
  c->off_hold_ms = clampv<uint16_t>(c->off_hold_ms, 1000, 8000);
  c->auto_off_min = clampv<uint16_t>(c->auto_off_min, 0, 240);
}

static void put16(uint8_t* p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static uint16_t get16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }

size_t encode(const Cfg& c, uint8_t* out) {
  memset(out, 0, BLOB_LEN);
  out[0] = VERSION;
  out[1] = (uint8_t)BLOB_LEN;
  out[2] = c.brightness;
  out[3] = c.pattern;
  out[4] = c.speed_ds;
  out[5] = c.ring_mode;
  out[6] = c.tap[0];
  out[7] = c.tap[1];
  out[8] = c.tap[2];
  put16(out + 10, c.on_hold_ms);
  put16(out + 12, c.off_hold_ms);
  put16(out + 14, c.auto_off_min);
  memcpy(out + 16, c.rgb, sizeof(c.rgb));
  return BLOB_LEN;
}

bool decode(const uint8_t* p, size_t n, Cfg* out) {
  if (!p || n < 49 || p[0] < 1 || p[1] < 49 || p[1] > n) return false;
  Cfg c;
  defaults(&c);
  c.brightness = p[2];
  c.pattern = p[3];
  c.speed_ds = p[4];
  c.ring_mode = p[5];
  c.tap[0] = p[6];
  c.tap[1] = p[7];
  c.tap[2] = p[8];
  c.on_hold_ms = get16(p + 10);
  c.off_hold_ms = get16(p + 12);
  c.auto_off_min = get16(p + 14);
  memcpy(c.rgb, p + 16, sizeof(c.rgb));
  sanitize(&c);
  *out = c;
  return true;
}

void load() {
  if (s_loaded) return;
  s_loaded = true;
  defaults(&s_cfg);
  Preferences p;
  if (p.begin("avo_casco", true)) {
    uint8_t b[BLOB_LEN];
    const size_t n = p.getBytesLength("cfg") == BLOB_LEN ? p.getBytes("cfg", b, BLOB_LEN) : 0;
    p.end();
    Cfg c;
    if (n == BLOB_LEN && decode(b, n, &c)) { s_cfg = c; return; }
  }
  if (p.begin("avo_ui", true)) {   // 5.0.3–5.0.7: solo había nivel de brillo (0..3)
    const uint8_t v = p.getUChar("lvl", 3);
    p.end();
    s_cfg.brightness = (uint8_t)(((v > 3 ? 3 : v) + 1) * 25);
  }
}

const Cfg& get() { load(); return s_cfg; }

bool set(const Cfg& in) {
  load();
  Cfg c = in;
  sanitize(&c);
  uint8_t b[BLOB_LEN];
  encode(c, b);
  Preferences p;
  bool ok = p.begin("avo_casco", false);
  if (ok) { ok = p.putBytes("cfg", b, BLOB_LEN) == BLOB_LEN; p.end(); }
  s_cfg = c;
  s_gen++;
  return ok;
}

bool set_brightness(uint8_t pct) {
  Cfg c = get();
  c.brightness = pct;
  return set(c);
}

uint32_t gen() { return s_gen; }

}  // namespace casco_cfg
