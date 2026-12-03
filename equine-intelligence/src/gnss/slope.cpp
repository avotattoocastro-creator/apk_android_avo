// PD1 (KB 1.39.0): pendiente del recorrido desde la altitud RTK de la espalda. Ver avo_eq/slope.h.
#include "avo_eq/slope.h"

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

std::vector<double> slope_altitudes(const Session& s, const GnssResult& g, const SlopeConfig& c) {
  const size_t n = g.t.size();
  std::vector<double> h(n, NAN);
  for (size_t i = 0; i < n && i < s.gnss.size(); i++) {
    if (!at(g.usable, i, (uint8_t)0)) continue;
    const GnssEpoch& e = s.gnss[i];
    if (c.fixed_only && rtk_state(e) != RtkState::FIXED) continue;
    if (!c.fixed_only && rtk_state(e) != RtkState::FIXED && rtk_state(e) != RtkState::FLOAT) continue;
    if (!(e.vacc_m >= 0 && e.vacc_m <= c.vacc_max_m) || !std::isfinite(e.hmsl_m)) continue;
    h[i] = e.hmsl_m;
  }
  return h;
}

double slope_fit(const std::vector<double>& d, const std::vector<double>& h, size_t i0, size_t i1) {
  double sx = 0, sy = 0, sxx = 0, sxy = 0; int k = 0;
  double dmin = NAN, dmax = NAN;
  for (size_t i = i0; i <= i1 && i < d.size() && i < h.size(); i++) {
    if (!std::isfinite(d[i]) || !std::isfinite(h[i])) continue;
    sx += d[i]; sy += h[i]; sxx += d[i] * d[i]; sxy += d[i] * h[i]; k++;
    if (std::isnan(dmin) || d[i] < dmin) dmin = d[i];
    if (std::isnan(dmax) || d[i] > dmax) dmax = d[i];
  }
  if (k < 3 || !(dmax - dmin > 1e-6)) return NAN;
  const double den = k * sxx - sx * sx;
  if (!(std::fabs(den) > 1e-12)) return NAN;
  return (k * sxy - sx * sy) / den;
}

std::string slope_profile(double grade_pct, double max_window_pct, const SlopeConfig& c) {
  if (!std::isfinite(grade_pct)) return "";
  if (grade_pct >= c.flat_pct) return "SUBIDA";
  if (grade_pct <= -c.flat_pct) return "BAJADA";
  if (std::isfinite(max_window_pct) && std::fabs(max_window_pct) >= c.rolling_pct) return "ONDULADO";
  return "LLANO";
}

SlopeSegment slope_segment(const GnssResult& g, const std::vector<double>& alt, double t0, double t1, const SlopeConfig& c) {
  SlopeSegment s; s.t0 = t0; s.t1 = t1;
  if (!(t1 > t0)) { s.reason = "tramo vacío"; return s; }
  const size_t n = g.t.size();
  std::vector<double> d, h;   // puntos con altitud válida del tramo (d creciente)
  double dfirst = NAN, dlast = NAN, Dcov = 0;
  long prev = -1;
  for (size_t i = 0; i < n; i++) {
    if (g.t[i] < t0 - 1e-9 || g.t[i] > t1 + 1e-9) continue;
    const double di = at(g.dist, i, (double)NAN);
    if (!std::isfinite(di)) continue;
    if (std::isnan(dfirst)) dfirst = di;
    dlast = di;
    if (prev >= 0 && std::isfinite(at(alt, (size_t)prev, (double)NAN)) && std::isfinite(at(alt, i, (double)NAN)) && di > g.dist[prev]) Dcov += di - g.dist[prev];
    prev = (long)i;
    if (std::isfinite(at(alt, i, (double)NAN))) { d.push_back(di); h.push_back(alt[i]); }
  }
  if (!std::isfinite(dfirst) || !(dlast > dfirst)) { s.reason = "sin distancia en el tramo"; return s; }
  s.present = true;
  s.distance_m = dlast - dfirst;
  s.coverage = Dcov / s.distance_m;
  s.points = (int)d.size();
  if (d.size() >= 3) {
    const double gr = slope_fit(d, h, 0, d.size() - 1);
    if (std::isfinite(gr)) { s.grade_pct = 100.0 * gr; s.net_m = gr * s.distance_m; }
    // pendiente sostenida: ventanas de window_m con paso window_m/4 (cobertura ≥ 80 % de la ventana)
    const double W = c.window_m, step = std::max(1.0, W / 4.0);
    size_t a = 0;
    for (double ds = d.front(); ds + W <= d.back() + 1e-9; ds += step) {
      while (a < d.size() && d[a] < ds) a++;
      size_t b = a;
      while (b + 1 < d.size() && d[b + 1] <= ds + W) b++;
      if (a >= d.size() || b <= a + 1 || d[b] - d[a] < 0.8 * W) continue;
      const double w = slope_fit(d, h, a, b);
      if (std::isfinite(w) && (std::isnan(s.max_window_pct) || std::fabs(100.0 * w) > std::fabs(s.max_window_pct))) s.max_window_pct = 100.0 * w;
    }
    // desnivel acumulado: media móvil ±smooth_m (dos punteros) y umbral de histéresis
    std::vector<double> sm(d.size());
    size_t lo = 0, hi = 0; double sum = 0;
    for (size_t i = 0; i < d.size(); i++) {
      while (hi < d.size() && d[hi] <= d[i] + c.smooth_m) { sum += h[hi]; hi++; }
      while (lo < hi && d[lo] < d[i] - c.smooth_m) { sum -= h[lo]; lo++; }
      sm[i] = sum / (double)(hi - lo);
    }
    double anchor = sm[0], gain = 0, loss = 0;
    for (size_t i = 1; i < sm.size(); i++) {
      if (sm[i] - anchor >= c.gain_hysteresis_m) { gain += sm[i] - anchor; anchor = sm[i]; }
      else if (anchor - sm[i] >= c.gain_hysteresis_m) { loss += anchor - sm[i]; anchor = sm[i]; }
    }
    s.gain_m = gain; s.loss_m = loss;
  }
  if (s.distance_m < c.min_distance_m) { s.reason = "tramo corto"; return s; }
  if (!(s.coverage >= c.min_coverage)) { s.reason = "altitud RTK insuficiente en el tramo"; return s; }
  if (!std::isfinite(s.grade_pct)) { s.reason = "sin pendiente calculable"; return s; }
  s.profile = slope_profile(s.grade_pct, s.max_window_pct, c);
  return s;
}

SlopeResult analyse_slope(const Session& s, const GnssResult& g, const RacingResult& r, const SlopeConfig& c) {
  SlopeResult out;
  if (!c.enabled) { out.reason = "desactivada por opción"; return out; }
  const size_t n = g.t.size();
  if (n < 3) { out.reason = "sin GNSS"; return out; }
  std::vector<double> alt = slope_altitudes(s, g, c);
  int usable = 0, valid = 0;
  for (size_t i = 0; i < n; i++) {
    if (at(g.usable, i, (uint8_t)0)) usable++;
    if (std::isfinite(alt[i])) {
      valid++;
      if (std::isnan(out.alt_min_m) || alt[i] < out.alt_min_m) out.alt_min_m = alt[i];
      if (std::isnan(out.alt_max_m) || alt[i] > out.alt_max_m) out.alt_max_m = alt[i];
    }
  }
  out.valid_fraction = usable ? (double)valid / usable : NAN;
  if (valid < 10) {
    char b[160]; snprintf(b, sizeof(b), "sin altitud RTK%s con vAcc ≤ %.2f m", c.fixed_only ? " FIXED" : "", c.vacc_max_m);
    out.reason = b; return out;
  }
  out.present = true;
  // tramo en movimiento de la sesión
  double m0 = NAN, m1 = NAN;
  for (size_t i = 0; i < n; i++) {
    const double v = at(g.speed, i, (double)NAN);
    if (std::isfinite(v) && v >= c.moving_min_m_s) { if (std::isnan(m0)) m0 = g.t[i]; m1 = g.t[i]; }
  }
  if (std::isfinite(m0)) out.session = slope_segment(g, alt, m0, m1, c);
  else out.session.reason = "sin tramo en movimiento";
  double best_v = -1;
  for (const auto& e : r.efforts) {
    SlopeWork w; w.id = e.id; w.type = e.type; w.seg = slope_segment(g, alt, e.t0, e.t1, c);
    out.works.push_back(w);
    if (e.type == "TRABAJO_RAPIDO" && std::isfinite(e.vmax) && e.vmax > best_v) { best_v = e.vmax; out.reference_work = e.id; }
  }
  const SlopeSegment* ref = nullptr;
  for (const auto& w : out.works) if (w.id == out.reference_work && !w.seg.profile.empty()) ref = &w.seg;
  if (ref) { out.profile = ref->profile; out.profile_origin = "TRABAJO"; out.grade_pct = ref->grade_pct; }
  else if (!out.session.profile.empty()) { out.profile = out.session.profile; out.profile_origin = "SESION"; out.grade_pct = out.session.grade_pct; }
  if (out.profile == "SUBIDA") {
    out.hr_extra_bpm = c.hr_bpm_per_pct * out.grade_pct;
    out.hr_extra_lo = c.hr_bpm_per_pct_lo * out.grade_pct; out.hr_extra_hi = c.hr_bpm_per_pct_hi * out.grade_pct;
  }
  for (const auto& sp : g.splits) {
    SlopeSegment z = slope_segment(g, alt, sp.t0, sp.t1, c);
    out.split_grade_pct.push_back(z.present && z.coverage >= c.min_coverage ? z.grade_pct : NAN);
  }
  char b[420];
  if (out.profile.empty())
    snprintf(b, sizeof(b), "sin perfil de pendiente (%s): la sesión se compara sin criterio de pendiente",
             out.session.reason.empty() ? "sin tramo clasificable" : out.session.reason.c_str());
  else if (out.profile == "SUBIDA")
    snprintf(b, sizeof(b), "%s en SUBIDA (%+.1f %%): la FC a igual velocidad es ≈ %.0f lpm más alta (orientativo, %.0f–%.0f lpm); A7, A8 y A9 "
             "solo lo comparan con sesiones del mismo perfil; sin corrección de la V200; sin calibrar",
             out.profile_origin == "TRABAJO" ? "trabajo rápido" : "sesión", out.grade_pct, out.hr_extra_bpm, out.hr_extra_lo, out.hr_extra_hi);
  else
    snprintf(b, sizeof(b), "%s %s (pendiente neta %+.1f %%): A7, A8 y A9 solo lo comparan con sesiones del mismo perfil; sin calibrar",
             out.profile_origin == "TRABAJO" ? "trabajo rápido" : "sesión", out.profile.c_str(), out.grade_pct);
  out.text = b;
  return out;
}

static void seg_json(std::ostringstream& o, const SlopeSegment& s) {
  o << "{\"t0\":" << num(s.t0, 2) << ",\"t1\":" << num(s.t1, 2) << ",\"distancia_m\":" << num(s.distance_m, 1)
    << ",\"cobertura_altitud\":" << num(s.coverage, 3) << ",\"pendiente_pct\":" << num(s.grade_pct, 2) << ",\"desnivel_neto_m\":" << num(s.net_m, 2)
    << ",\"desnivel_positivo_m\":" << num(s.gain_m, 2) << ",\"desnivel_negativo_m\":" << num(s.loss_m, 2)
    << ",\"pendiente_max_tramo_pct\":" << num(s.max_window_pct, 2) << ",\"perfil\":" << q(s.profile)
    << ",\"motivo\":" << q(s.profile.empty() ? s.reason : "") << "}";
}

std::string slope_json(const SlopeResult& r, const SlopeConfig& c) {
  std::ostringstream o;
  o << "{\"presente\":" << (r.present ? "true" : "false") << ",\"version\":\"" << SLOPE_VERSION << "\",\"regla\":\"PD1\""
    << ",\"parametros\":{\"solo_fix\":" << (c.fixed_only ? "true" : "false") << ",\"vacc_max_m\":" << num(c.vacc_max_m, 3)
    << ",\"llano_pct\":" << num(c.flat_pct, 2) << ",\"ondulado_pct\":" << num(c.rolling_pct, 2) << ",\"ventana_m\":" << num(c.window_m, 1)
    << ",\"distancia_min_m\":" << num(c.min_distance_m, 1) << ",\"cobertura_min\":" << num(c.min_coverage, 2)
    << ",\"histeresis_m\":" << num(c.gain_hysteresis_m, 2) << ",\"suavizado_m\":" << num(c.smooth_m, 1)
    << ",\"fc_lpm_por_pct\":" << num(c.hr_bpm_per_pct, 1) << ",\"fc_lpm_por_pct_rango\":[" << num(c.hr_bpm_per_pct_lo, 1) << "," << num(c.hr_bpm_per_pct_hi, 1) << "]"
    << ",\"v_movimiento_m_s\":" << num(c.moving_min_m_s, 2)
    << ",\"etiquetas\":{\"llano\":\"I\",\"ondulado\":\"E/I\",\"vacc\":\"I\",\"ventana\":\"I\",\"fc_lpm_por_pct\":\"E-OFICIAL\",\"resto\":\"I\"},\"calibrado\":false}";
  if (!r.present) { o << ",\"motivo\":" << q(r.reason) << ",\"perfil\":null,\"nivel\":\"INFO\"}"; return o.str(); }
  o << ",\"fraccion_altitud_valida\":" << num(r.valid_fraction, 3) << ",\"altitud_min_m\":" << num(r.alt_min_m, 2) << ",\"altitud_max_m\":" << num(r.alt_max_m, 2)
    << ",\"perfil\":" << q(r.profile) << ",\"perfil_origen\":" << q(r.profile_origin) << ",\"pendiente_pct\":" << num(r.grade_pct, 2)
    << ",\"trabajo_referencia\":" << (r.reference_work < 0 ? std::string("null") : std::to_string(r.reference_work))
    << ",\"fc_extra_orientativa_lpm\":" << num(r.hr_extra_bpm, 1)
    << ",\"fc_extra_rango_lpm\":" << (std::isfinite(r.hr_extra_bpm) ? "[" + num(r.hr_extra_lo, 1) + "," + num(r.hr_extra_hi, 1) + "]" : std::string("null"))
    << ",\"sesion\":";
  seg_json(o, r.session);
  o << ",\"trabajos\":[";
  for (size_t i = 0; i < r.works.size(); i++) {
    o << (i ? "," : "") << "{\"id\":" << r.works[i].id << ",\"tipo\":" << q(r.works[i].type) << ",\"tramo\":";
    seg_json(o, r.works[i].seg);
    o << "}";
  }
  o << "],\"parciales_pendiente_pct\":[";
  for (size_t i = 0; i < r.split_grade_pct.size(); i++) o << (i ? "," : "") << num(r.split_grade_pct[i], 2);
  o << "],\"nivel\":\"INFO\",\"texto\":" << q(r.text) << ",\"nota\":\"orientativo: no corrige la V200 ni sube el estado; altitud de la antena en "
       "el jinete (no del caballo)\"}";
  return o.str();
}

}  // namespace avoeq
