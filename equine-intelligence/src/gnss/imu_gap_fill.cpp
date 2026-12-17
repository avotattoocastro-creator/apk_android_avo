// RI1 (KB 1.53.0): relleno de huecos cortos de la velocidad GNSS con la cadencia de la cincha. Ver avo_eq/imu_gap_fill.h.
#include "avo_eq/imu_gap_fill.h"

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

double speed_of(const GnssResult& g, size_t i) {
  if (i < g.speed.size() && std::isfinite(g.speed[i])) return g.speed[i];
  if (i < g.speed_raw.size() && std::isfinite(g.speed_raw[i])) return g.speed_raw[i];
  return NAN;
}
bool usable(const GnssResult& g, size_t i) {
  if (i >= g.t.size()) return false;
  if (!g.usable.empty()) return i < g.usable.size() && g.usable[i] != 0;
  return std::isfinite(speed_of(g, i));
}

// Ventana de cadencia más cercana a t (para el aire y la σ).
const FusedWindow* nearest(const std::vector<const FusedWindow*>& w, double t) {
  const FusedWindow* best = nullptr; double bd = 1e18;
  for (const auto* x : w) { const double d = std::fabs(x->t_gnss - t); if (d < bd) { bd = d; best = x; } }
  return best;
}

}  // namespace

double cadence_at(const std::vector<const FusedWindow*>& w, double t, double max_gap_s) {
  if (w.empty() || !std::isfinite(t)) return NAN;
  size_t hi = std::lower_bound(w.begin(), w.end(), t, [](const FusedWindow* a, double x) { return a->t_gnss < x; }) - w.begin();
  if (hi < w.size() && std::fabs(w[hi]->t_gnss - t) < 1e-9) return w[hi]->cadence_hz;
  const bool has_lo = hi > 0, has_hi = hi < w.size();
  if (has_lo && has_hi && w[hi]->t_gnss - w[hi - 1]->t_gnss <= max_gap_s) {
    const double a = (t - w[hi - 1]->t_gnss) / (w[hi]->t_gnss - w[hi - 1]->t_gnss);
    return w[hi - 1]->cadence_hz + a * (w[hi]->cadence_hz - w[hi - 1]->cadence_hz);
  }
  // un solo lado (inicio o fin de la serie, o separación grande): solo muy cerca de un centro
  if (has_lo && t - w[hi - 1]->t_gnss <= 0.5 * max_gap_s) return w[hi - 1]->cadence_hz;
  if (has_hi && w[hi]->t_gnss - t <= 0.5 * max_gap_s) return w[hi]->cadence_hz;
  return NAN;
}

ImuGapFillResult analyse_imu_gap_fill(const GnssResult& g, const FusionResult& f, const ImuGapFillConfig& c) {
  ImuGapFillResult r;
  if (!c.enabled) { r.reason = "desactivado"; return r; }
  const size_t n = g.t.size();
  if (n < 2) { r.reason = "sin datos GNSS"; return r; }
  r.present = true;
  r.gnss_distance_m = g.dist.empty() ? NAN : g.dist.back();

  // ventanas con cadencia VÁLIDA (cualquier estado salvo sin sincronía), una sola IMU: la de más ventanas
  std::map<int, int> per_imu;
  auto has_cad = [](const FusedWindow& w) { return std::isfinite(w.t_gnss) && std::isfinite(w.cadence_hz) && w.cadence_hz > 0 && w.status != "SIN_SINCRONIA"; };
  for (const auto& w : f.windows) if (has_cad(w)) per_imu[w.imu_id]++;
  std::vector<const FusedWindow*> W;
  if (!per_imu.empty()) {
    int imu = per_imu.begin()->first, best = per_imu.begin()->second;
    for (const auto& kv : per_imu) if (kv.second > best) { best = kv.second; imu = kv.first; }
    for (const auto& w : f.windows) if (has_cad(w) && w.imu_id == imu) W.push_back(&w);
    std::sort(W.begin(), W.end(), [](const FusedWindow* a, const FusedWindow* b) { return a->t_gnss < b->t_gnss; });
  }

  // mediana de v/f en las épocas utilizables a ≤ edge_window_s del borde (hacia fuera del hueco)
  auto edge_length = [&](size_t i, int dir) {
    std::vector<double> L;
    const double t_edge = g.t[i];
    for (long k = (long)i; k >= 0 && k < (long)n; k += dir) {
      if (std::fabs(g.t[(size_t)k] - t_edge) > c.edge_window_s + 1e-9) break;
      if (!usable(g, (size_t)k)) { if (k != (long)i) break; else continue; }
      const double v = speed_of(g, (size_t)k), fz = cadence_at(W, g.t[(size_t)k], c.cadence_max_gap_s);
      if (std::isfinite(v) && std::isfinite(fz) && fz > 0) L.push_back(v / fz);
    }
    return L.empty() ? NAN : dsp::median(L);
  };

  size_t prev = n;
  for (size_t i = 0; i < n; i++) {
    if (!usable(g, i)) continue;
    if (prev < n && g.t[i] - g.t[prev] > c.min_gap_s) {
      ImuGap h;
      const size_t a = prev, b = i;
      h.t0 = g.t[a]; h.t1 = g.t[b]; h.duration_s = h.t1 - h.t0;
      h.v0 = speed_of(g, a); h.v1 = speed_of(g, b);
      h.f0 = cadence_at(W, h.t0, c.cadence_max_gap_s); h.f1 = cadence_at(W, h.t1, c.cadence_max_gap_s);
      h.l0 = edge_length(a, -1); h.l1 = edge_length(b, +1);
      if (a < g.x_e.size() && b < g.x_e.size() && a < g.y_n.size() && b < g.y_n.size())
        h.chord_m = std::hypot(g.x_e[b] - g.x_e[a], g.y_n[b] - g.y_n[a]);
      if (std::isfinite(h.v0) && std::isfinite(h.v1)) h.distance_linear_m = 0.5 * (h.v0 + h.v1) * h.duration_s;
      const FusedWindow* w0 = W.empty() ? nullptr : nearest(W, h.t0);
      const FusedWindow* w1 = W.empty() ? nullptr : nearest(W, h.t1);
      const std::string g0 = w0 && std::fabs(w0->t_gnss - h.t0) <= c.cadence_max_gap_s ? gait_label(w0->gait) : "";
      const std::string g1 = w1 && std::fabs(w1->t_gnss - h.t1) <= c.cadence_max_gap_s ? gait_label(w1->gait) : "";
      h.gait = g0 == g1 ? g0 : "";
      // cobertura de la cadencia dentro del hueco
      bool cad_ok = std::isfinite(h.f0) && std::isfinite(h.f1);
      const double step = 0.05;
      const int ns = std::max(1, (int)std::ceil(h.duration_s / step));
      std::vector<double> fz(ns + 1);
      for (int k = 0; k <= ns && cad_ok; k++) { fz[k] = cadence_at(W, h.t0 + h.duration_s * k / ns, c.cadence_max_gap_s); if (!std::isfinite(fz[k])) cad_ok = false; }
      const double vmean = 0.5 * (h.v0 + h.v1), lmean = 0.5 * (h.l0 + h.l1);
      const double dv = std::fabs(h.v1 - h.v0);
      if (!(std::isfinite(h.v0) && std::isfinite(h.v1)) || h.v0 < c.min_speed_m_s || h.v1 < c.min_speed_m_s) {
        h.reason = "bordes por debajo de la velocidad mínima o sin velocidad"; r.not_moving++;
      } else if (h.duration_s > c.max_gap_s) {
        char m[120]; snprintf(m, sizeof(m), "hueco de %.1f s, mayor que el máximo de %.1f s", h.duration_s, c.max_gap_s); h.reason = m; r.too_long++;
      } else if (!cad_ok || !std::isfinite(h.l0) || !std::isfinite(h.l1)) {
        h.reason = "sin cadencia válida de la cincha en todo el hueco"; r.no_cadence++;
      } else if (h.gait.empty()) {
        h.reason = "aire distinto o desconocido en los bordes"; r.unstable++;
      } else if (dv > std::min(c.max_dv_m_s, c.max_dv_rel * vmean) || dv / h.duration_s > c.max_accel_m_s2) {
        h.reason = "la velocidad cambia demasiado entre los bordes (arranque, frenada o cambio de ritmo)"; r.unstable++;
      } else if (std::fabs(h.l1 - h.l0) / lmean > c.max_dl_rel) {
        h.reason = "la longitud de zancada cambia demasiado entre los bordes"; r.unstable++;
      } else if (h.gait == "GALOPE" && vmean >= c.plaus_min_speed_m_s && (h.l0 < c.plaus_min_m || h.l0 > c.plaus_max_m || h.l1 < c.plaus_min_m || h.l1 > c.plaus_max_m)) {
        h.reason = "longitud de zancada de los bordes fuera del rango plausible a galope rápido: revisar la sincronía"; r.unstable++;
      } else {
        double d = 0, z = 0, vprev = NAN;
        for (int k = 0; k <= ns; k++) {
          const double u = (double)k / ns;
          const double v = fz[k] * (h.l0 + u * (h.l1 - h.l0));
          if (k > 0) { d += 0.5 * (vprev + v) * h.duration_s / ns; z += 0.5 * (fz[k - 1] + fz[k]) * h.duration_s / ns; }
          vprev = v;
        }
        h.distance_imu_m = d; h.strides = z; h.speed_imu_m_s = d / h.duration_s;
        if (h.distance_linear_m > 0) h.imu_vs_linear_pct = (d - h.distance_linear_m) / h.distance_linear_m * 100.0;
        std::vector<double> ef;
        for (const auto* x : W)
          if (x->t_gnss >= h.t0 - c.cadence_max_gap_s && x->t_gnss <= h.t1 + c.cadence_max_gap_s && std::isfinite(x->cadence_sigma))
            ef.push_back(x->cadence_sigma / x->cadence_hz);
        const double e_f = ef.empty() ? 0.0 : dsp::median(ef);
        const double e_l = std::fabs(h.l1 - h.l0) / (2.0 * lmean);
        h.rel_uncertainty = std::sqrt(c.speed_rel_error * c.speed_rel_error + e_l * e_l + e_f * e_f);
        h.uncertainty_m = d * h.rel_uncertainty;
        h.filled = true;
      }
      h.state = h.filled ? "RELLENADO" : "NO_RELLENADO";
      r.detected++; r.gap_time_s += h.duration_s;
      if (h.filled) {
        r.filled++; r.filled_time_s += h.duration_s; r.filled_distance_m += h.distance_imu_m;
        if (std::isfinite(h.chord_m)) r.filled_chord_m += h.chord_m;
      }
      r.gaps.push_back(h);
    }
    prev = i;
  }
  if (std::isfinite(r.gnss_distance_m)) {
    r.distance_with_fill_m = r.gnss_distance_m + r.filled_distance_m;
    if (r.gnss_distance_m > 0) r.added_pct = r.filled_distance_m / r.gnss_distance_m * 100.0;
  }
  char b[320];
  if (r.detected == 0) snprintf(b, sizeof(b), "Sin cortes de la señal GNSS de más de %.1f s.", c.min_gap_s);
  else if (r.filled == 0)
    snprintf(b, sizeof(b), "%d corte(s) de la señal GNSS (%.1f s); ninguno se puede rellenar con la cincha. Distancia GNSS sin puentear.", r.detected, r.gap_time_s);
  else
    snprintf(b, sizeof(b), "%d corte(s) de la señal GNSS (%.1f s); %d rellenado(s) con la cadencia de la cincha: +%.0f m estimados (%.1f %% de la distancia GNSS). "
                           "Solo informativo, sin calibrar: la distancia del análisis no cambia.",
             r.detected, r.gap_time_s, r.filled, r.filled_distance_m, std::isfinite(r.added_pct) ? r.added_pct : 0.0);
  r.text = b;
  return r;
}

std::string imu_gap_fill_json(const ImuGapFillResult& r, const ImuGapFillConfig& c) {
  std::ostringstream o;
  o << "{\"presente\":" << (r.present ? "true" : "false") << ",\"version\":\"" << IMU_GAP_FILL_VERSION << "\",\"regla\":\"RI1\""
    << ",\"parametros\":{\"hueco_min_s\":" << num(c.min_gap_s, 2) << ",\"hueco_max_s\":" << num(c.max_gap_s, 2) << ",\"v_min_m_s\":" << num(c.min_speed_m_s, 2)
    << ",\"dv_max_m_s\":" << num(c.max_dv_m_s, 2) << ",\"dv_max_rel\":" << num(c.max_dv_rel, 3) << ",\"a_max_m_s2\":" << num(c.max_accel_m_s2, 2)
    << ",\"dl_max_rel\":" << num(c.max_dl_rel, 3) << ",\"ventana_borde_s\":" << num(c.edge_window_s, 2) << ",\"cadencia_hueco_max_s\":" << num(c.cadence_max_gap_s, 2)
    << ",\"error_velocidad_rel\":" << num(c.speed_rel_error, 4) << ",\"rango_plausible_m\":[" << num(c.plaus_min_m, 2) << "," << num(c.plaus_max_m, 2) << "]"
    << ",\"rango_plausible_v_min_m_s\":" << num(c.plaus_min_speed_m_s, 2) << ",\"rango_plausible_etiqueta\":\"E\",\"etiqueta\":\"I\",\"calibrado\":false}";
  if (!r.present) { o << ",\"motivo\":" << q(r.reason.empty() ? "sin datos" : r.reason) << ",\"nivel\":\"INFO\",\"texto\":null}"; return o.str(); }
  o << ",\"huecos\":" << r.detected << ",\"rellenados\":" << r.filled << ",\"no_rellenados\":{\"largos\":" << r.too_long << ",\"parado\":" << r.not_moving
    << ",\"sin_cadencia\":" << r.no_cadence << ",\"inestables\":" << r.unstable << "}"
    << ",\"tiempo_huecos_s\":" << num(r.gap_time_s, 2) << ",\"tiempo_rellenado_s\":" << num(r.filled_time_s, 2)
    << ",\"distancia_gnss_m\":" << num(r.gnss_distance_m, 1) << ",\"distancia_rellenada_m\":" << num(r.filled_distance_m, 1)
    << ",\"cuerda_rellenada_m\":" << num(r.filled_chord_m, 1) << ",\"distancia_con_relleno_m\":" << num(r.distance_with_fill_m, 1)
    << ",\"anadido_pct\":" << num(r.added_pct, 2) << ",\"aplicado\":false,\"tramos\":[";
  for (size_t i = 0; i < r.gaps.size(); i++) {
    const auto& h = r.gaps[i];
    o << (i ? "," : "") << "{\"t0\":" << num(h.t0, 2) << ",\"t1\":" << num(h.t1, 2) << ",\"duracion_s\":" << num(h.duration_s, 2) << ",\"aire\":" << q(h.gait)
      << ",\"v_borde_m_s\":[" << num(h.v0, 2) << "," << num(h.v1, 2) << "],\"cadencia_borde_hz\":[" << num(h.f0, 3) << "," << num(h.f1, 3) << "]"
      << ",\"longitud_borde_m\":[" << num(h.l0, 3) << "," << num(h.l1, 3) << "],\"cuerda_m\":" << num(h.chord_m, 1)
      << ",\"distancia_imu_m\":" << num(h.distance_imu_m, 1) << ",\"distancia_lineal_m\":" << num(h.distance_linear_m, 1)
      << ",\"imu_frente_lineal_pct\":" << num(h.imu_vs_linear_pct, 2) << ",\"zancadas\":" << num(h.strides, 2) << ",\"velocidad_imu_m_s\":" << num(h.speed_imu_m_s, 2)
      << ",\"incertidumbre_rel\":" << num(h.rel_uncertainty, 4) << ",\"incertidumbre_m\":" << num(h.uncertainty_m, 2)
      << ",\"estado\":" << q(h.state) << ",\"motivo\":" << q(h.reason) << "}";
  }
  o << "],\"nivel\":\"INFO\",\"texto\":" << q(r.text) << "}";
  return o.str();
}

}  // namespace avoeq
