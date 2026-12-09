// ML1 (KB 1.45.0, motor 2.0.0-dev54): mano de galope por sentido de la curva, en recta y en tiempo, y sentido de la pista.
// EXPERIMENTAL [I]: la mano de LEAD_V1 sale de un solo sensor en la cincha y no hay ninguna exactitud publicada de la
// detección con un solo sensor en el tronco [NV] (estudio 20/11 17:09); falta validarla con vídeo ≥ 120 fps. Referencia
// de contexto (no umbral): Parkes, Pfau, Weller & Witte 2020 (PLoS One 15:e0244105) [E], 7 PSI en pista antihoraria,
// 1.931 zancadas a 6,0–13,7 m/s: 359 en mano derecha (de fuera), 195 de 1.130 en curva (17,3 %) y 164 de 801 en recta
// (20,5 %); curva = radio ≤ 200 m. Nunca es un riesgo de lesión ni un diagnóstico.
#include <cmath>
#include <cstdio>
#include <sstream>
#include "avo_eq/json.h"
#include "avo_eq/racing.h"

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
double pct(int a, int n) { return n > 0 ? 100.0 * a / n : NAN; }
}  // namespace

LeadMl1 racing_lead_ml1(const std::vector<Stride>& strides, const TurnStats& t, const std::string& calibration, const RacingConfig& c) {
  LeadMl1 m;
  m.calibration = calibration;
  m.trend_ok = calibration == "OPCION";
  for (const auto& s : strides) {
    if (s.lead == 0) continue;
    double d = std::isfinite(s.duration_s) && s.duration_s > 0 ? s.duration_s : 0;
    if (s.lead > 0) m.time_left_s += d; else m.time_right_s += d;
    if (s.in_curve && std::isfinite(s.yaw_deg_s) && s.yaw_deg_s != 0) {
      if (s.yaw_deg_s > 0) { m.curve_left_known++; if (s.lead < 0) m.curve_left_outside++; }
      else { m.curve_right_known++; if (s.lead > 0) m.curve_right_outside++; }
    } else if (!s.in_curve) {
      if (s.lead > 0) m.straight_left++; else m.straight_right++;
    }
  }
  m.curve_left_outside_pct = pct(m.curve_left_outside, m.curve_left_known);
  m.curve_right_outside_pct = pct(m.curve_right_outside, m.curve_right_known);
  m.curve_outside_pct = pct(m.curve_left_outside + m.curve_right_outside, m.curve_left_known + m.curve_right_known);
  if (std::isfinite(m.curve_left_outside_pct) && std::isfinite(m.curve_right_outside_pct))
    m.outside_asym_pp = m.curve_left_outside_pct - m.curve_right_outside_pct;
  m.straight_left_pct = pct(m.straight_left, m.straight_left + m.straight_right);
  double tt = m.time_left_s + m.time_right_s;
  if (tt > 0) m.time_left_pct = 100.0 * m.time_left_s / tt;
  // sentido de la pista: la opción manda; si no, deducido de los grados girados en galope
  double deg = t.left_deg + t.right_deg;
  if (deg > 0) m.turn_share_left = t.left_deg / deg;
  if (c.track_direction == "ANTIHORARIO" || c.track_direction == "HORARIO") {
    m.track_direction = c.track_direction; m.track_direction_source = "OPCION";
  } else if (deg >= c.ml1_dir_min_deg && std::isfinite(m.turn_share_left)) {
    if (m.turn_share_left >= c.ml1_dir_min_share) { m.track_direction = "ANTIHORARIO"; m.track_direction_source = "DEDUCIDO"; }
    else if (1 - m.turn_share_left >= c.ml1_dir_min_share) { m.track_direction = "HORARIO"; m.track_direction_source = "DEDUCIDO"; }
  }
  // en recta, la mano «contraria» es la de fuera de la pista (derecha en antihoraria, izquierda en horaria)
  int ns = m.straight_left + m.straight_right;
  if (m.track_direction == "ANTIHORARIO") m.straight_counter_pct = pct(m.straight_right, ns);
  else if (m.track_direction == "HORARIO") m.straight_counter_pct = pct(m.straight_left, ns);
  return m;
}

std::string racing_lead_ml1_json(const LeadMl1& m, const RacingConfig& c) {
  std::ostringstream o;
  o << "{\"regla\":\"ML1\",\"experimental\":true,\"validado\":false"
    << ",\"curva_izquierda\":{\"zancadas\":" << m.curve_left_known << ",\"mano_de_fuera\":" << m.curve_left_outside << ",\"mano_de_fuera_pct\":" << num(m.curve_left_outside_pct, 1) << "}"
    << ",\"curva_derecha\":{\"zancadas\":" << m.curve_right_known << ",\"mano_de_fuera\":" << m.curve_right_outside << ",\"mano_de_fuera_pct\":" << num(m.curve_right_outside_pct, 1) << "}"
    << ",\"curva_mano_de_fuera_pct\":" << num(m.curve_outside_pct, 1) << ",\"asimetria_curvas_pp\":" << num(m.outside_asym_pp, 1)
    << ",\"recta\":{\"zancadas_izquierda\":" << m.straight_left << ",\"zancadas_derecha\":" << m.straight_right << ",\"izquierda_pct\":" << num(m.straight_left_pct, 1)
    << ",\"mano_contraria_pct\":" << num(m.straight_counter_pct, 1) << "}"
    << ",\"tiempo_izquierda_s\":" << num(m.time_left_s, 1) << ",\"tiempo_derecha_s\":" << num(m.time_right_s, 1) << ",\"tiempo_izquierda_pct\":" << num(m.time_left_pct, 1)
    << ",\"sentido_pista\":" << q(m.track_direction) << ",\"sentido_fuente\":" << q(m.track_direction_source) << ",\"giro_galope_izquierda_fraccion\":" << num(m.turn_share_left)
    << ",\"apto_tendencia\":" << (m.trend_ok ? "true" : "false")
    << ",\"parametros\":{\"sentido_fraccion_min\":" << num(c.ml1_dir_min_share) << ",\"sentido_grados_min\":" << num(c.ml1_dir_min_deg) << "}"
    << ",\"etiquetas\":{\"deteccion_mano\":\"[I] sin validar con vídeo\",\"sentido_fraccion_min\":\"[I]\",\"sentido_grados_min\":\"[I]\",\"curva\":\"[I] |giro| ≥ giro mínimo de LEAD_V1\"}"
    << ",\"texto\":\"experimental, sin validar con vídeo; no es un riesgo de lesión" << (m.trend_ok ? "" : m.calibration == "CURVAS" ? "; con autocalibración en curvas el % de mano de fuera queda acotado y no sirve para la tendencia (fija signo_mano)"
                                   : "; mano sin calibrar en esta sesión") << "\"}";
  return o.str();
}

}  // namespace avoeq
