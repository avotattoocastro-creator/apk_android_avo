// GN1 (KB 1.38.0): calidad de la velocidad GNSS por época y por tramo. Ver avo_eq/speed_quality.h.
#include "avo_eq/speed_quality.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include "avo_eq/json.h"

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

template <typename T> T at(const std::vector<T>& v, size_t i, T def) { return i < v.size() ? v[i] : def; }

}  // namespace

uint8_t speed_quality_flags(double speed, double curvature, double curvature_sigma, double accel, const SpeedQualityConfig& c) {
  uint8_t f = 0;
  if (!std::isfinite(speed)) return 0;
  if (std::isfinite(curvature) && c.radius_max_m > 0) {
    const double k = std::fabs(curvature);
    const double sk = std::isfinite(curvature_sigma) ? curvature_sigma : 0.0;
    if (k >= 1.0 / c.radius_max_m && k >= c.kappa_k_sigma * sk) f |= SQ_CURVE;
  }
  if (std::isfinite(accel) && std::fabs(accel) >= c.accel_max_m_s2) f |= SQ_ACCEL;
  return f;
}

SegmentGeometry segment_geometry(const GnssResult& g, double t0, double t1, const SpeedQualityConfig& c) {
  SegmentGeometry s; s.t0 = t0; s.t1 = t1;
  if (!(t1 > t0)) return s;
  double D = 0, Dc = 0, Da = 0, Dl = 0, rmin = NAN, amax = NAN;
  const size_t n = g.t.size();
  for (size_t i = 0; i + 1 < n; i++) {
    if (g.t[i] < t0 - 1e-9 || g.t[i] >= t1 - 1e-9) continue;
    const double d0 = at(g.dist, i, (double)NAN), d1 = at(g.dist, i + 1, (double)NAN), v = at(g.speed, i, (double)NAN);
    if (!std::isfinite(d0) || !std::isfinite(d1) || !std::isfinite(v) || d1 < d0) continue;
    // la distancia de la última época se recorta a t1 (tramos que no caen en una época exacta)
    double dd = d1 - d0;
    if (g.t[i + 1] > t1 && g.t[i + 1] > g.t[i]) dd *= (t1 - g.t[i]) / (g.t[i + 1] - g.t[i]);
    if (dd <= 0) continue;
    const uint8_t f = speed_quality_flags(v, at(g.curvature, i, (double)NAN), at(g.curvature_sigma, i, (double)NAN), at(g.accel, i, (double)NAN), c);
    D += dd;
    if (f & SQ_CURVE) { Dc += dd; const double r = 1.0 / std::fabs(g.curvature[i]); if (std::isnan(rmin) || r < rmin) rmin = r; }
    if (f & SQ_ACCEL) Da += dd;
    if (f) Dl += dd;
    const double a = at(g.accel, i, (double)NAN);
    if (std::isfinite(a) && (std::isnan(amax) || std::fabs(a) > amax)) amax = std::fabs(a);
  }
  if (!(D > 0)) return s;
  s.present = true; s.distance_m = D;
  s.curve_fraction = Dc / D; s.accel_fraction = Da / D; s.low_fraction = Dl / D;
  s.radius_min_m = rmin; s.accel_abs_max = amax;
  s.geometry = s.curve_fraction < c.straight_max_fraction ? "RECTA" : s.curve_fraction >= c.curve_min_fraction ? "CURVA" : "MIXTA";
  s.confidence = s.low_fraction < c.straight_max_fraction ? "ALTA" : "REDUCIDA";
  return s;
}

double low_confidence_fraction(const std::vector<double>& t, const std::vector<uint8_t>& low, double t0, double t1) {
  int k = 0, m = 0;
  for (size_t i = 0; i < t.size() && i < low.size(); i++) {
    if (t[i] < t0 - 1e-9 || t[i] > t1 + 1e-9) continue;
    k++; if (low[i]) m++;
  }
  return k ? (double)m / k : NAN;
}

SpeedQualityResult analyse_speed_quality(const GnssResult& g, const SpeedQualityConfig& c) {
  SpeedQualityResult r;
  const size_t n = g.t.size();
  if (!c.enabled || n < 2) return r;
  r.flags.assign(n, 0); r.low.assign(n, 0);
  double vmax = NAN;
  for (size_t i = 0; i < n; i++) { const double v = at(g.speed, i, (double)NAN); if (std::isfinite(v) && (std::isnan(vmax) || v > vmax)) vmax = v; }
  if (std::isnan(vmax) || vmax < c.min_speed_m_s) return r;
  r.present = true;
  r.v_fast_m_s = c.fast_fraction * vmax;
  double dt_nom = 0.1;
  { std::vector<double> d; for (size_t i = 1; i < n && d.size() < 200; i++) if (g.t[i] > g.t[i - 1]) d.push_back(g.t[i] - g.t[i - 1]);
    if (!d.empty()) { std::nth_element(d.begin(), d.begin() + d.size() / 2, d.end()); dt_nom = d[d.size() / 2]; } }
  for (size_t i = 0; i < n; i++) {
    const double v = at(g.speed, i, (double)NAN);
    if (!(std::isfinite(v) && v >= c.min_speed_m_s)) continue;
    const uint8_t f = speed_quality_flags(v, at(g.curvature, i, (double)NAN), at(g.curvature_sigma, i, (double)NAN), at(g.accel, i, (double)NAN), c);
    r.flags[i] = f; r.low[i] = f ? 1 : 0;
    const double dt = i + 1 < n ? std::min(std::max(g.t[i + 1] - g.t[i], 0.0), 2 * dt_nom) : dt_nom;
    r.moving_s += dt;
    if (f & SQ_CURVE) r.curve_s += dt;
    if (f & SQ_ACCEL) r.accel_s += dt;
    if (f) r.low_s += dt;
    if (v >= r.v_fast_m_s) { r.fast_s += dt; if (f) r.fast_low_s += dt; }
  }
  r.low_fraction = r.moving_s > 0 ? r.low_s / r.moving_s : NAN;
  r.fast_low_fraction = r.fast_s > 0 ? r.fast_low_s / r.fast_s : NAN;
  for (const auto& sp : g.splits) {
    SegmentGeometry s = segment_geometry(g, sp.t0, sp.t1, c);
    if (s.geometry == "RECTA") r.splits_straight++; else if (s.geometry == "CURVA") r.splits_curve++; else if (s.geometry == "MIXTA") r.splits_mixed++;
    r.splits.push_back(s);
  }
  char b[320];
  snprintf(b, sizeof(b), "%.0f %% del tiempo en movimiento y %.0f %% del tramo rápido con velocidad GNSS de confianza reducida (curva de radio < %.0f m "
           "o |a| ≥ %.1f m/s²); umbrales de diseño sin calibrar, solo informativo",
           100.0 * (std::isfinite(r.low_fraction) ? r.low_fraction : 0.0), 100.0 * (std::isfinite(r.fast_low_fraction) ? r.fast_low_fraction : 0.0),
           c.radius_max_m, c.accel_max_m_s2);
  r.text = b;
  return r;
}

std::string speed_quality_json(const SpeedQualityResult& r, const SpeedQualityConfig& c) {
  std::ostringstream o;
  o << "{\"presente\":" << (r.present ? "true" : "false") << ",\"version\":\"" << SPEED_QUALITY_VERSION << "\",\"regla\":\"GN1\""
    << ",\"parametros\":{\"radio_max_m\":" << num(c.radius_max_m, 1) << ",\"radio_max_etiqueta\":\"E/I\",\"k_sigma_curvatura\":" << num(c.kappa_k_sigma, 2)
    << ",\"aceleracion_max_m_s2\":" << num(c.accel_max_m_s2, 2) << ",\"aceleracion_max_etiqueta\":\"I\",\"v_min_m_s\":" << num(c.min_speed_m_s, 2)
    << ",\"fraccion_rapida\":" << num(c.fast_fraction, 2) << ",\"fraccion_recta_max\":" << num(c.straight_max_fraction, 2)
    << ",\"fraccion_curva_min\":" << num(c.curve_min_fraction, 2) << ",\"fraccion_meseta_baja_confianza\":" << num(c.plateau_low_fraction, 2)
    << ",\"excluir_mesetas_v200\":" << (c.exclude_v200_plateaus ? "true" : "false") << ",\"etiqueta\":\"I\",\"calibrado\":false}";
  if (!r.present) { o << ",\"motivo\":\"sin velocidad GNSS en movimiento\"}"; return o.str(); }
  o << ",\"en_movimiento_s\":" << num(r.moving_s, 1) << ",\"en_curva_s\":" << num(r.curve_s, 1) << ",\"aceleracion_alta_s\":" << num(r.accel_s, 1)
    << ",\"baja_confianza_s\":" << num(r.low_s, 1) << ",\"fraccion_baja_confianza\":" << num(r.low_fraction, 3)
    << ",\"tramo_rapido\":{\"v_desde_m_s\":" << num(r.v_fast_m_s, 2) << ",\"duracion_s\":" << num(r.fast_s, 1) << ",\"baja_confianza_s\":" << num(r.fast_low_s, 1)
    << ",\"fraccion_baja_confianza\":" << num(r.fast_low_fraction, 3) << "}"
    << ",\"parciales\":{\"recta\":" << r.splits_straight << ",\"curva\":" << r.splits_curve << ",\"mixta\":" << r.splits_mixed << ",\"lista\":[";
  for (size_t i = 0; i < r.splits.size(); i++) {
    const SegmentGeometry& s = r.splits[i];
    o << (i ? "," : "") << "{\"t0\":" << num(s.t0, 2) << ",\"t1\":" << num(s.t1, 2) << ",\"geometria\":" << q(s.geometry) << ",\"confianza\":" << q(s.confidence)
      << ",\"fraccion_curva\":" << num(s.curve_fraction, 3) << ",\"fraccion_aceleracion\":" << num(s.accel_fraction, 3)
      << ",\"radio_min_m\":" << num(s.radius_min_m, 1) << ",\"aceleracion_abs_max_m_s2\":" << num(s.accel_abs_max, 2) << "}";
  }
  o << "]},\"v200\":{\"mesetas\":" << r.v200_plateaus << ",\"mesetas_baja_confianza\":" << r.v200_plateaus_low
    << ",\"mesetas_excluidas\":" << r.v200_plateaus_excluded << ",\"cruce_baja_confianza\":" << (r.v200_cross_low < 0 ? "null" : r.v200_cross_low ? "true" : "false") << "}"
    << ",\"nivel\":\"INFO\",\"texto\":" << q(r.text) << "}";
  return o.str();
}

}  // namespace avoeq
