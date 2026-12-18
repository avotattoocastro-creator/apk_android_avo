// PA2 en la historia (TRAINING 1.25.0, KB 1.54.0, motor 2.0.0-dev66): tendencia PROPIA del perfil aceleración–velocidad
// de la sesión (PA1, bloque «perfil_aceleracion» del análisis).
//  - Métrica principal: potencia de la envolvente p = a·v (W/kg de caballo + jinete): en caballos la aceleración máxima por
//    encima de ≈ 5 m/s sigue un límite de potencia (Williams 2009, ponis de polo [I-raza]); secundaria: A0 (Morin 2021 [I-raza]).
//  - Comparables: perfil válido, misma superficie y franja de playa, velocidad máxima observada del perfil dentro de
//    ±15 % de la de la última sesión [I] (el perfil depende de hasta qué velocidad llegó la sesión), en 90 d [I]; las 10
//    más recientes [I]; ≥ 3 [I].
//  - Cambio = (última − mediana de las comparables) / mediana · 100. Ruido: CMD95 = 1,96·√2·TE (Hopkins 2000 [E]) con TE
//    por defecto 6 % [I] «no propio»: no hay TE entre días del perfil A–V en caballos [NV].
//  - Estado: SIN_DATOS (sin perfil válido) | SIN_LINEA_BASE | DENTRO_DEL_RUIDO | MAYOR | MENOR (por la potencia).
// Todo INFO y SIN CALIBRAR: una sesión sin arrancadas a fondo da un perfil bajo que NO es pérdida de capacidad; nunca
// cambia el estado del caballo ni es una predicción de lesiones.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include "avo_eq/json.h"
#include "avo_eq/training.h"

namespace avoeq {
namespace {

std::string num(double v, int dec = 3) {
  if (!std::isfinite(v)) return "null";
  char b[40]; snprintf(b, sizeof(b), "%.*f", dec, v);
  std::string s = b;
  if (s.find('.') != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
  if (s == "-0") s = "0";
  return s;
}
std::string q(const std::string& s) { return s.empty() ? "null" : "\"" + json::escape(s) + "\""; }
std::string es(double v, int dec) { std::string s = num(v, dec); for (auto& ch : s) if (ch == '.') ch = ','; return s == "null" ? "—" : s; }
std::string sgn(double v, int dec) { return (v < 0 ? "−" : "+") + es(std::fabs(v), dec); }

double median(std::vector<double> v) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  const size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

bool has_profile(const SessionSummary& s) { return std::isfinite(s.pa_power) && s.pa_power > 0 && std::isfinite(s.pa_vmax) && s.pa_vmax > 0; }

const char* const EV_PA2 = "PA2: potencia de la envolvente aceleración–velocidad (a·v) de cada sesión (PA1); límite de potencia por encima de ≈ 5 m/s "
                           "en ponis de polo (Williams 2009 [I-raza]); perfil lineal A0/S0 de Morin 2021 en personas [I-raza]. Sin perfil A–V "
                           "publicado en PSI o árabes ni TE entre días [NV]: TE por defecto 6 % [I]. CMD95 = 1,96·√2·TE (Hopkins 2000 [E]). "
                           "Cortes [I], sin calibrar";

}  // namespace

AccelTrendStatus training_accel_trend(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  const auto& P = c.pa;
  AccelTrendStatus r; r.enabled = P.enabled;
  if (!P.enabled) { r.state = "SIN_DATOS"; r.text = "Desactivado por opción."; return r; }
  long li = -1;
  for (size_t i = 0; i < ok.size(); i++) { if (ok[i].day > at) break; if (has_profile(ok[i])) li = (long)i; }
  if (li < 0) { r.text = "Sin sesiones con perfil de aceleración válido."; return r; }
  const SessionSummary& s = ok[li];
  r.available = true; r.last_id = s.id; r.last_day = s.day; r.surface = s.surface; r.beach_band = s.beach_band;
  r.last_power = s.pa_power; r.last_a0 = s.pa_a0; r.last_s0 = s.pa_s0; r.last_vmax = s.pa_vmax;
  // comparables anteriores, de la más reciente a la más antigua
  std::vector<double> pw, a0;
  for (long i = li - 1; i >= 0; i--) {
    const SessionSummary& z = ok[i];
    if (!has_profile(z) || s.day - z.day > P.window_days) continue;
    PaPoint p; p.day = z.day; p.id = z.id; p.a0 = z.pa_a0; p.s0 = z.pa_s0; p.power = z.pa_power; p.vmax = z.pa_vmax;
    p.comparable = z.surface == s.surface && z.beach_band == s.beach_band &&
                   std::fabs(z.pa_vmax - s.pa_vmax) <= P.vmax_match_pct / 100.0 * s.pa_vmax + 1e-9 && (int)pw.size() < P.max_baseline;
    if (p.comparable) { pw.push_back(z.pa_power); if (std::isfinite(z.pa_a0)) a0.push_back(z.pa_a0); }
    r.series.push_back(p);
  }
  std::reverse(r.series.begin(), r.series.end());
  { PaPoint p; p.day = s.day; p.id = s.id; p.a0 = s.pa_a0; p.s0 = s.pa_s0; p.power = s.pa_power; p.vmax = s.pa_vmax; p.comparable = true; r.series.push_back(p); }
  r.comparables = (int)pw.size();
  r.te_pct = P.te_default_pct;
  r.mdc_pct = 1.96 * std::sqrt(2.0) * r.te_pct;
  if (r.comparables < P.min_baseline) {
    r.state = "SIN_LINEA_BASE";
    char t[200]; snprintf(t, sizeof(t), "Perfil de aceleración: %d sesiones comparables (mínimo %d); sin tendencia todavía.", r.comparables, P.min_baseline);
    r.text = t; return r;
  }
  r.base_power = median(pw); r.base_a0 = median(a0);
  r.change_power_pct = (s.pa_power - r.base_power) / r.base_power * 100.0;
  if (std::isfinite(s.pa_a0) && std::isfinite(r.base_a0) && r.base_a0 > 0) r.change_a0_pct = (s.pa_a0 - r.base_a0) / r.base_a0 * 100.0;
  r.state = std::fabs(r.change_power_pct) < r.mdc_pct ? "DENTRO_DEL_RUIDO" : r.change_power_pct > 0 ? "MAYOR" : "MENOR";
  r.text = "Potencia de aceleración " + es(s.pa_power, 1) + " W/kg frente a " + es(r.base_power, 1) + " de " + std::to_string(r.comparables) +
           " sesiones comparables (" + sgn(r.change_power_pct, 1) + " %; " +
           (r.state == "DENTRO_DEL_RUIDO" ? std::string("dentro del ruido") : r.state == "MAYOR" ? std::string("mayor") : std::string("menor")) +
           ", cambio mínimo " + es(r.mdc_pct, 1) + " % con TE no propio). Sin calibrar: depende de que haya arrancadas a fondo.";
  return r;
}

std::string training_accel_trend_json(const AccelTrendStatus& t, const TrainingConfig& c) {
  const auto& P = c.pa;
  std::ostringstream o;
  o << "{\"regla\":\"PA2\",\"activo\":" << (t.enabled ? "true" : "false") << ",\"disponible\":" << (t.available ? "true" : "false")
    << ",\"estado\":" << q(t.state) << ",\"nivel\":\"INFO\",\"cambia_estado\":false,\"validado\":false"
    << ",\"ultima\":" ;
  if (t.available)
    o << "{\"id\":" << q(t.last_id) << ",\"dia\":" << t.last_day << ",\"superficie\":" << q(t.surface) << ",\"franja\":" << q(t.beach_band)
      << ",\"p_envolvente_w_kg\":" << num(t.last_power, 2) << ",\"a0_m_s2\":" << num(t.last_a0, 3) << ",\"s0_m_s\":" << num(t.last_s0, 2)
      << ",\"v_max_observada_m_s\":" << num(t.last_vmax, 2) << "}";
  else o << "null";
  o << ",\"comparables\":" << t.comparables << ",\"linea_base\":{\"p_envolvente_w_kg\":" << num(t.base_power, 2) << ",\"a0_m_s2\":" << num(t.base_a0, 3) << "}"
    << ",\"cambio_potencia_pct\":" << num(t.change_power_pct, 2) << ",\"cambio_a0_pct\":" << num(t.change_a0_pct, 2)
    << ",\"te_pct\":" << num(t.te_pct, 2) << ",\"te_propio\":false,\"cambio_minimo_detectable_pct\":" << num(t.mdc_pct, 2)
    << ",\"serie\":[";
  for (size_t i = 0; i < t.series.size(); i++) {
    const auto& p = t.series[i];
    o << (i ? "," : "") << "{\"id\":" << q(p.id) << ",\"dia\":" << p.day << ",\"p_envolvente_w_kg\":" << num(p.power, 2) << ",\"a0_m_s2\":" << num(p.a0, 3)
      << ",\"s0_m_s\":" << num(p.s0, 2) << ",\"v_max_observada_m_s\":" << num(p.vmax, 2) << ",\"comparable\":" << (p.comparable ? "true" : "false") << "}";
  }
  o << "],\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"min_comparables\":" << P.min_baseline << ",\"max_comparables\":" << P.max_baseline
    << ",\"dif_vmax_pct\":" << num(P.vmax_match_pct, 2) << ",\"te_defecto_pct\":" << num(P.te_default_pct, 2) << ",\"etiqueta\":\"I\",\"calibrado\":false}"
    << ",\"evidencia\":" << q(EV_PA2) << ",\"texto\":" << q(t.text) << "}";
  return o.str();
}

}  // namespace avoeq
