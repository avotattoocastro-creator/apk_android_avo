// ZT1 (KB 1.50.0): longitud de zancada por tramos de ≥ 100–200 m. Ver avo_eq/stride_segments.h.
#include "avo_eq/stride_segments.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <sstream>
#include "avo_eq/dsp.h"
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

const char* gait_label(Gait g) { return g == Gait::TROT ? "TROTE" : g == Gait::CANTER_GALLOP ? "GALOPE" : ""; }

double med(std::vector<double> v) { return v.empty() ? NAN : dsp::median(v); }

}  // namespace

double distance_at(const GnssResult& g, double t) {
  const size_t n = std::min(g.t.size(), g.dist.size());
  if (n == 0 || !std::isfinite(t)) return NAN;
  // primera época con t ≥ t
  size_t hi = std::lower_bound(g.t.begin(), g.t.begin() + n, t) - g.t.begin();
  if (hi < n && std::fabs(g.t[hi] - t) < 1e-9) {
    if (std::isfinite(g.dist[hi])) return g.dist[hi];
    hi++;   // época exacta sin distancia: se interpola entre las vecinas
  }
  if (hi == 0 || hi >= n) return NAN;
  // épocas válidas a cada lado (sin saltar más de 1 s: la distancia acumulada no se interpola sobre huecos largos)
  size_t lo = hi - 1;
  while (lo > 0 && !std::isfinite(g.dist[lo]) && t - g.t[lo] < 1.0) lo--;
  size_t up = hi;
  while (up + 1 < n && !std::isfinite(g.dist[up]) && g.t[up] - t < 1.0) up++;
  if (!std::isfinite(g.dist[lo]) || !std::isfinite(g.dist[up]) || !(g.t[up] > g.t[lo])) return NAN;
  const double w = (t - g.t[lo]) / (g.t[up] - g.t[lo]);
  return g.dist[lo] + w * (g.dist[up] - g.dist[lo]);
}

StrideSegmentsResult analyse_stride_segments(const GnssResult& g, const FusionResult& f, const StrideSegmentConfig& c,
                                             const SpeedQualityConfig& sq, double cadence_window_s,
                                             const std::vector<Stride>* marks) {
  StrideSegmentsResult r;
  if (!c.enabled) { r.reason = "desactivado"; return r; }
  if (g.t.empty() || g.dist.empty()) { r.reason = "sin datos GNSS"; return r; }
  // ventanas útiles: OK, cadencia y tiempo GNSS válidos, trote o galope, v ≥ v_min; una sola IMU (la de más ventanas)
  std::map<int, int> per_imu;
  auto useful = [&](const FusedWindow& w) {
    return w.status == "OK" && std::isfinite(w.t_gnss) && std::isfinite(w.cadence_hz) && w.cadence_hz > 0 && std::isfinite(w.speed) &&
           w.speed >= c.min_speed_m_s && (w.gait == Gait::TROT || w.gait == Gait::CANTER_GALLOP);
  };
  for (const auto& w : f.windows) if (useful(w)) per_imu[w.imu_id]++;
  if (per_imu.empty()) { r.reason = "sin ventanas de cadencia válidas a trote o galope (hace falta la cincha y el GNSS sincronizados)"; return r; }
  int imu = per_imu.begin()->first, best = per_imu.begin()->second;
  for (const auto& kv : per_imu) if (kv.second > best) { best = kv.second; imu = kv.first; }
  std::vector<const FusedWindow*> W;
  for (const auto& w : f.windows) if (useful(w) && w.imu_id == imu) W.push_back(&w);
  std::sort(W.begin(), W.end(), [](const FusedWindow* a, const FusedWindow* b) { return a->t_gnss < b->t_gnss; });

  auto build = [&](size_t a, size_t b) {   // tramo entre los centros de las ventanas a y b (a < b)
    StrideSegment s;
    s.gait = gait_label(W[a]->gait);
    s.t0 = W[a]->t_gnss; s.t1 = W[b]->t_gnss; s.duration_s = s.t1 - s.t0;
    s.distance_m = distance_at(g, s.t1) - distance_at(g, s.t0);
    double n = 0, fs = 0, sfs = 0; int nsf = 0;
    std::vector<double> lw;
    for (size_t i = a; i <= b; i++) {
      if (i < b) n += 0.5 * (W[i]->cadence_hz + W[i + 1]->cadence_hz) * (W[i + 1]->t_gnss - W[i]->t_gnss);
      fs += W[i]->cadence_hz;
      if (std::isfinite(W[i]->cadence_sigma)) { sfs += W[i]->cadence_sigma; nsf++; }
      if (std::isfinite(W[i]->stride_length_m)) lw.push_back(W[i]->stride_length_m);
    }
    s.windows = (int)(b - a + 1);
    s.strides = n;
    if (n > 0 && s.distance_m > 0 && s.duration_s > 0) {
      s.stride_length_m = s.distance_m / n; s.cadence_hz = n / s.duration_s; s.speed_m_s = s.distance_m / s.duration_s;
      const double fmean = fs / s.windows;
      const double indep = std::max(1.0, cadence_window_s > 0 ? s.duration_s / cadence_window_s : 1.0);
      const double ef = nsf > 0 && fmean > 0 ? (sfs / nsf) / fmean / std::sqrt(indep) : 0.0;
      s.rel_uncertainty = std::sqrt(c.speed_rel_error * c.speed_rel_error + ef * ef);
      s.uncertainty_m = s.stride_length_m * s.rel_uncertainty;
    }
    s.window_length_median_m = med(lw);
    if (std::isfinite(s.stride_length_m) && s.window_length_median_m > 0)
      s.difference_pct = (s.stride_length_m - s.window_length_median_m) / s.window_length_median_m * 100.0;
    if (marks && !marks->empty() && s.duration_s > 0) {   // contraste STRIDE_V2: zancadas marcadas solapadas con el tramo
      double cov = 0, nm = 0;
      for (const auto& m : *marks) {
        const double d = m.t1 - m.t0;
        if (!(d > 0)) continue;
        const double ov = std::min(m.t1, s.t1) - std::max(m.t0, s.t0);
        if (ov <= 0) continue;
        cov += ov; nm += ov / d;
      }
      s.marks_coverage = std::min(1.0, cov / s.duration_s);
      if (s.marks_coverage >= c.marks_min_coverage && nm > 0 && s.distance_m > 0) {
        s.marks_strides = nm; s.marks_length_m = s.distance_m / nm;
        if (std::isfinite(s.stride_length_m)) s.marks_difference_pct = (s.stride_length_m - s.marks_length_m) / s.marks_length_m * 100.0;
      }
    }
    s.geometry = segment_geometry(g, s.t0, s.t1, sq);
    if (s.gait == "GALOPE" && std::isfinite(s.speed_m_s) && s.speed_m_s >= c.plaus_min_speed_m_s && std::isfinite(s.stride_length_m))
      s.plausibility = (s.stride_length_m >= c.plaus_min_m && s.stride_length_m <= c.plaus_max_m) ? "DENTRO" : "FUERA_DE_RANGO";
    if (!std::isfinite(s.stride_length_m)) s.reason = "sin distancia GNSS o sin zancadas en el tramo";
    else if (s.plausibility == "FUERA_DE_RANGO") s.reason = "longitud fuera del rango plausible a galope rápido: revisar la sincronía o la cadencia";
    else if (s.geometry.confidence != "ALTA" && !c.include_reduced) s.reason = "velocidad GNSS de confianza reducida (curva o aceleración, GN1)";
    s.used = s.reason.empty();
    return s;
  };

  size_t i0 = 0;
  while (i0 < W.size()) {
    size_t i1 = i0;   // fin de la racha: mismo aire y sin huecos > hueco_max_s
    while (i1 + 1 < W.size() && W[i1 + 1]->gait == W[i0]->gait && W[i1 + 1]->t_gnss - W[i1]->t_gnss <= c.max_gap_s) i1++;
    r.runs++;
    std::vector<StrideSegment> run;
    size_t s = i0, last = i0;
    for (size_t i = i0 + 1; i <= i1; i++) {
      const double d = distance_at(g, W[i]->t_gnss) - distance_at(g, W[s]->t_gnss);
      if (std::isfinite(d) && d >= c.min_distance_m) { run.push_back(build(s, i)); last = s; s = i; }
    }
    if (run.empty()) r.discarded_short++;
    else if (s < i1) run.back() = build(last, i1);   // el resto corto se une al último tramo
    for (auto& x : run) r.segments.push_back(x);
    i0 = i1 + 1;
  }
  for (const auto& x : r.segments) {
    if (x.plausibility == "FUERA_DE_RANGO") r.out_of_range++;
    else if (std::isfinite(x.stride_length_m) && x.geometry.confidence != "ALTA" && !c.include_reduced) r.reduced++;
  }
  if (r.segments.empty()) {
    char b[200]; snprintf(b, sizeof(b), "ninguna racha de trote o galope alcanza %.0f m seguidos con cadencia válida", c.min_distance_m);
    r.reason = b; r.text = std::string("Sin tramos para la longitud de zancada: ") + b + ".";
    return r;
  }
  r.present = true;
  for (const char* gname : {"TROTE", "GALOPE"}) {
    StrideGaitSummary sm; sm.gait = gname;
    std::vector<double> L, v, fz, u, lw, md;
    for (const auto& s : r.segments) {
      if (s.gait != gname) continue;
      sm.segments++;
      if (!s.used) continue;
      sm.used++; sm.distance_m += s.distance_m;
      L.push_back(s.stride_length_m); v.push_back(s.speed_m_s); fz.push_back(s.cadence_hz); u.push_back(s.rel_uncertainty);
      if (std::isfinite(s.window_length_median_m)) lw.push_back(s.window_length_median_m);
      if (std::isfinite(s.marks_difference_pct)) md.push_back(s.marks_difference_pct);
    }
    sm.marks_segments = (int)md.size(); sm.marks_difference_pct_median = med(md);
    if (sm.segments == 0) continue;
    if (!L.empty()) {
      sm.stride_length_median_m = med(L);
      sm.stride_length_min_m = *std::min_element(L.begin(), L.end()); sm.stride_length_max_m = *std::max_element(L.begin(), L.end());
      sm.speed_median_m_s = med(v); sm.cadence_median_hz = med(fz); sm.rel_uncertainty_median = med(u);
      sm.window_length_median_m = med(lw);
      if (sm.window_length_median_m > 0) sm.difference_pct = (sm.stride_length_median_m - sm.window_length_median_m) / sm.window_length_median_m * 100.0;
    }
    r.by_gait.push_back(sm);
  }
  std::string t;
  for (const auto& sm : r.by_gait) {
    char b[240];
    if (sm.used > 0)
      snprintf(b, sizeof(b), "%s: %d de %d tramos de ≥ %.0f m, zancada %.2f m (mediana, ± %.1f %%) a %.1f m/s. ", sm.gait == "TROTE" ? "Trote" : "Galope",
               sm.used, sm.segments, c.min_distance_m, sm.stride_length_median_m, 100.0 * sm.rel_uncertainty_median, sm.speed_median_m_s);
    else snprintf(b, sizeof(b), "%s: %d tramos, ninguno de confianza suficiente. ", sm.gait == "TROTE" ? "Trote" : "Galope", sm.segments);
    t += b;
  }
  r.text = t + "Longitud promediada por tramos (GN1); sin calibrar, solo informativo.";
  return r;
}

std::string stride_segments_json(const StrideSegmentsResult& r, const StrideSegmentConfig& c) {
  std::ostringstream o;
  o << "{\"presente\":" << (r.present ? "true" : "false") << ",\"version\":\"" << STRIDE_SEGMENTS_VERSION << "\",\"regla\":\"ZT1\""
    << ",\"parametros\":{\"distancia_min_m\":" << num(c.min_distance_m, 1) << ",\"distancia_min_etiqueta\":\"I\",\"hueco_max_s\":" << num(c.max_gap_s, 2)
    << ",\"v_min_m_s\":" << num(c.min_speed_m_s, 2) << ",\"error_velocidad_rel\":" << num(c.speed_rel_error, 4) << ",\"error_velocidad_etiqueta\":\"I\""
    << ",\"rango_plausible_m\":[" << num(c.plaus_min_m, 2) << "," << num(c.plaus_max_m, 2) << "],\"rango_plausible_v_min_m_s\":" << num(c.plaus_min_speed_m_s, 2)
    << ",\"rango_plausible_etiqueta\":\"E\",\"incluir_reducida\":" << (c.include_reduced ? "true" : "false")
    << ",\"cobertura_marcas_min\":" << num(c.marks_min_coverage, 2) << ",\"etiqueta\":\"I\",\"calibrado\":false}";
  if (!r.present) { o << ",\"motivo\":" << q(r.reason.empty() ? "sin datos" : r.reason) << ",\"nivel\":\"INFO\",\"texto\":" << q(r.text) << "}"; return o.str(); }
  o << ",\"rachas\":" << r.runs << ",\"rachas_cortas_descartadas\":" << r.discarded_short << ",\"tramos_fuera_de_rango\":" << r.out_of_range
    << ",\"tramos_confianza_reducida\":" << r.reduced << ",\"por_aire\":[";
  for (size_t i = 0; i < r.by_gait.size(); i++) {
    const auto& s = r.by_gait[i];
    o << (i ? "," : "") << "{\"aire\":" << q(s.gait) << ",\"tramos\":" << s.segments << ",\"tramos_usados\":" << s.used << ",\"distancia_m\":" << num(s.distance_m, 1)
      << ",\"longitud_zancada_m\":" << num(s.stride_length_median_m, 3) << ",\"longitud_min_m\":" << num(s.stride_length_min_m, 3)
      << ",\"longitud_max_m\":" << num(s.stride_length_max_m, 3) << ",\"velocidad_m_s\":" << num(s.speed_median_m_s, 2)
      << ",\"cadencia_hz\":" << num(s.cadence_median_hz, 3) << ",\"incertidumbre_rel\":" << num(s.rel_uncertainty_median, 4)
      << ",\"longitud_por_ventanas_m\":" << num(s.window_length_median_m, 3) << ",\"diferencia_pct\":" << num(s.difference_pct, 2)
      << ",\"contraste_marcas\":{\"tramos\":" << s.marks_segments << ",\"diferencia_pct\":" << num(s.marks_difference_pct_median, 2) << "}}";
  }
  o << "],\"tramos\":[";
  for (size_t i = 0; i < r.segments.size(); i++) {
    const auto& s = r.segments[i];
    o << (i ? "," : "") << "{\"aire\":" << q(s.gait) << ",\"t0\":" << num(s.t0, 2) << ",\"t1\":" << num(s.t1, 2) << ",\"duracion_s\":" << num(s.duration_s, 2)
      << ",\"distancia_m\":" << num(s.distance_m, 1) << ",\"zancadas\":" << num(s.strides, 2) << ",\"longitud_zancada_m\":" << num(s.stride_length_m, 3)
      << ",\"incertidumbre_m\":" << num(s.uncertainty_m, 3) << ",\"incertidumbre_rel\":" << num(s.rel_uncertainty, 4)
      << ",\"cadencia_hz\":" << num(s.cadence_hz, 3) << ",\"velocidad_m_s\":" << num(s.speed_m_s, 2) << ",\"ventanas\":" << s.windows
      << ",\"longitud_por_ventanas_m\":" << num(s.window_length_median_m, 3) << ",\"diferencia_pct\":" << num(s.difference_pct, 2)
      << ",\"marcas\":{\"cobertura\":" << num(s.marks_coverage, 3) << ",\"zancadas\":" << num(s.marks_strides, 2)
      << ",\"longitud_zancada_m\":" << num(s.marks_length_m, 3) << ",\"diferencia_pct\":" << num(s.marks_difference_pct, 2) << "}"
      << ",\"geometria\":" << q(s.geometry.geometry) << ",\"confianza_gnss\":" << q(s.geometry.confidence)
      << ",\"plausibilidad\":" << q(s.plausibility) << ",\"usado\":" << (s.used ? "true" : "false") << ",\"motivo\":" << q(s.reason) << "}";
  }
  o << "],\"nivel\":\"INFO\",\"texto\":" << q(r.text) << "}";
  return o.str();
}

}  // namespace avoeq
