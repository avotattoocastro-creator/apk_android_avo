// AVO PPK aplicado 1.0.0: corrección PPK − receptor interpolada a las épocas NAV-PVT (ver ppk_apply.h).
#include "avo_eq/ppk_apply.h"
#include <algorithm>
#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#include <cstdio>
#include <sstream>
#include "avo_eq/json.h"

namespace avoeq {

namespace {
const double WEEK_MS = 604800000.0;

// Diferencia a − b en ms dentro de la semana GPS (cruce de semana incluido).
double wdiff(double a, double b) {
  double d = std::fmod(a - b, WEEK_MS);
  if (d > WEEK_MS / 2) d -= WEEK_MS;
  if (d < -WEEK_MS / 2) d += WEEK_MS;
  return d;
}

bool usable(const GnssEpoch& e) { return e.fix_ok() && e.fix_type >= 2 && e.fix_type <= 4; }

struct Anchor { double t_ms; double dlat, dlon, dh; int q; double sh; };

std::string fnv_hex(const std::string& s) {
  uint64_t h = 1469598103934665603ull;
  for (unsigned char c : s) { h ^= c; h *= 1099511628211ull; }
  char b[20];
  std::snprintf(b, sizeof(b), "%016llx", (unsigned long long)h);
  return b;
}
}  // namespace

bool ppk_parse_result(const std::string& text, PpkApplyConfig* out, std::string* error) {
  json::Value v;
  std::string err;
  if (!json::parse(text, &v, &err)) { if (error) *error = "PPK no válido: " + err; return false; }
  if (v["formato"].str() != "avo-ppk") { if (error) *error = "el fichero no es un resultado avo-ppk"; return false; }
  const json::Value& ep = v["epocas"];
  if (ep.type != json::Value::ARR || ep.a.empty()) { if (error) *error = "el resultado PPK no trae épocas"; return false; }
  out->epochs.clear();
  out->epochs.reserve(ep.a.size());
  for (const json::Value& e : ep.a) {
    PpkEpoch p;
    p.week = (int)e["semana"].num(0);
    p.tow_s = e["tow_s"].num(-1);
    p.lat_deg = e["lat"].num(NAN);
    p.lon_deg = e["lon"].num(NAN);
    p.h_m = e["h"].num(NAN);
    p.q = (int)e["q"].num(0);
    p.ns = (int)e["ns"].num(0);
    p.sdn = e["sdn"].num(0);
    p.sde = e["sde"].num(0);
    p.sdu = e["sdu"].num(0);
    p.ratio = e["ratio"].num(0);
    if (!(p.tow_s >= 0) || !std::isfinite(p.lat_deg) || !std::isfinite(p.lon_deg) || !std::isfinite(p.h_m)) continue;
    if (std::fabs(p.lat_deg) > 90 || std::fabs(p.lon_deg) > 180) continue;
    out->epochs.push_back(p);
  }
  if (out->epochs.empty()) { if (error) *error = "el resultado PPK no trae épocas válidas"; return false; }
  out->base = v["base"]["nombre"].str();
  out->baseline_km = v["base"]["linea_base_km"].num(0);
  out->hash = fnv_hex(text);
  return true;
}

PpkApplyStats ppk_apply(Session* s, const PpkApplyConfig& c) {
  PpkApplyStats st;
  if (!c.any()) return st;
  st.present = true;
  st.base = c.base;
  st.hash = c.hash;
  st.baseline_km = c.baseline_km;
  st.smooth_s = c.smooth_s;
  st.gnss_epochs = (uint32_t)s->gnss.size();
  for (const PpkEpoch& p : c.epochs) {
    st.ppk_epochs++;
    if (p.q == 1) st.ppk_fix++; else if (p.q == 2) st.ppk_float++;
  }
  // solución en tiempo real (antes de tocar nada)
  for (const GnssEpoch& e : s->gnss) {
    if (!usable(e)) { st.rt_none++; continue; }
    const uint8_t cs = e.carr_soln();
    if (cs == 2) st.rt_fix++; else if (cs == 1) st.rt_float++; else if (e.diff()) st.rt_dgnss++; else st.rt_autonomous++;
  }
  if (s->gnss.empty()) return st;
  const double t0 = (double)s->gnss.front().itow_ms;
  // épocas NAV-PVT ordenadas por tiempo (relativo a la primera, cruce de semana resuelto)
  std::vector<std::pair<double, size_t>> idx;
  idx.reserve(s->gnss.size());
  for (size_t i = 0; i < s->gnss.size(); i++) idx.push_back({wdiff((double)s->gnss[i].itow_ms, t0), i});
  std::sort(idx.begin(), idx.end());
  // anclas: épocas PPK FIX/FLOAT que coinciden con una época NAV-PVT utilizable
  const double tol = c.match_tol_s * 1000.0;
  std::vector<Anchor> anchors;
  for (const PpkEpoch& p : c.epochs) {
    if (p.q != 1 && p.q != 2) continue;
    const double tp = wdiff(p.tow_s * 1000.0, t0);
    auto it = std::lower_bound(idx.begin(), idx.end(), std::make_pair(tp - tol, (size_t)0));
    size_t best = SIZE_MAX;
    double bd = tol + 1;
    for (; it != idx.end() && it->first <= tp + tol; ++it) {
      const double d = std::fabs(it->first - tp);
      if (d < bd && usable(s->gnss[it->second])) { bd = d; best = it->second; }
    }
    if (best == SIZE_MAX) continue;
    const GnssEpoch& g = s->gnss[best];
    const double dn = (p.lat_deg - g.lat_deg) * 111320.0;
    const double de = (p.lon_deg - g.lon_deg) * 111320.0 * std::cos(g.lat_deg * M_PI / 180.0);
    if (std::sqrt(dn * dn + de * de) > c.max_corr_m) { st.rejected++; continue; }   // PPK y receptor no casan: no se usa
    anchors.push_back({tp, p.lat_deg - g.lat_deg, p.lon_deg - g.lon_deg, p.h_m - g.height_m, p.q,
                       std::sqrt(p.sdn * p.sdn + p.sde * p.sde)});
  }
  std::sort(anchors.begin(), anchors.end(), [](const Anchor& a, const Anchor& b) { return a.t_ms < b.t_ms; });
  st.anchors = (uint32_t)anchors.size();
  if (anchors.empty()) return st;
  // 1.1.0: tramos de anclas seguidas (separadas ≤ max_gap_s)
  const double gap = c.max_gap_s * 1000.0;
  std::vector<size_t> run_of(anchors.size());
  std::vector<std::pair<size_t, size_t>> runs;
  for (size_t k = 0; k < anchors.size(); k++) {
    if (k == 0 || anchors[k].t_ms - anchors[k - 1].t_ms > gap) runs.push_back({k, k});
    else runs.back().second = k;
    run_of[k] = runs.size() - 1;
  }
  // primera y última época utilizable (en los extremos de la sesión no hay solución en tiempo real con la que empalmar)
  double t_first = 0, t_last = 0;
  bool any_usable = false;
  for (const auto& pr : idx) {
    if (!usable(s->gnss[pr.second])) continue;
    if (!any_usable) t_first = pr.first;
    t_last = pr.first;
    any_usable = true;
  }
  const double win = c.smooth_s * 1000.0, taper = c.taper_s * 1000.0;
  for (const auto& pr : idx) {
    GnssEpoch& e = s->gnss[pr.second];
    if (!usable(e)) continue;
    const double t = pr.first;
    // tramo que contiene t (± tol en los extremos)
    auto hi = std::lower_bound(anchors.begin(), anchors.end(), t, [](const Anchor& a, double x) { return a.t_ms < x; });
    size_t ih = (size_t)(hi - anchors.begin());
    const Anchor* a = nullptr;
    const Anchor* b = nullptr;
    size_t run = SIZE_MAX;
    if (ih < anchors.size() && std::fabs(anchors[ih].t_ms - t) <= tol) { a = b = &anchors[ih]; run = run_of[ih]; }
    else if (ih > 0 && std::fabs(anchors[ih - 1].t_ms - t) <= tol) { a = b = &anchors[ih - 1]; run = run_of[ih - 1]; }
    else if (ih > 0 && ih < anchors.size() && run_of[ih] == run_of[ih - 1]) { a = &anchors[ih - 1]; b = &anchors[ih]; run = run_of[ih]; }
    if (!a) continue;
    // corrección suavizada: media ponderada (núcleo de coseno ± win, peso 1/σ²) de las anclas del mismo tramo
    double sw = 0, slat = 0, slon = 0, sh = 0;
    const size_t r0 = runs[run].first, r1 = runs[run].second;
    auto lo = std::lower_bound(anchors.begin() + (long)r0, anchors.begin() + (long)r1 + 1, t - win,
                               [](const Anchor& x, double y) { return x.t_ms < y; });
    for (auto it = lo; it != anchors.begin() + (long)r1 + 1 && it->t_ms <= t + win; ++it) {
      // núcleo de coseno (sin escalón al entrar en la ventana); σ mínima de 5 cm para que una FIX no domine de golpe
      const double u = win > 0 ? std::fabs(it->t_ms - t) / win : 0.0;
      if (u >= 1.0) continue;
      const double k = 0.5 * (1.0 + std::cos(M_PI * u));
      const double sg = std::max(0.05, it->sh);
      const double w = k / (sg * sg);
      sw += w; slat += w * it->dlat; slon += w * it->dlon; sh += w * it->dh;
    }
    if (!(sw > 0)) continue;
    // empalme gradual con la solución en tiempo real en los bordes del tramo (no en los extremos de la sesión)
    double f = 1.0;
    if (taper > 0) {
      const double ta = anchors[r0].t_ms, tb = anchors[r1].t_ms;
      if (ta - tol > t_first) f = std::min(f, std::max(0.0, (t - ta) / taper));
      if (tb + tol < t_last) f = std::min(f, std::max(0.0, (tb - t) / taper));
    }
    if (f <= 0) continue;
    const double dh = f * sh / sw;
    e.lat_deg += f * slat / sw;
    e.lon_deg += f * slon / sw;
    e.height_m += dh;
    e.hmsl_m += dh;
    const bool fix = a->q == 1 && b->q == 1 && f >= 1.0;
    e.flags = (uint8_t)((e.flags & 0x3F) | ((fix ? 2 : 1) << 6) | 0x03);   // carrSoln, diffSoln y gnssFixOK
    e.hacc_m = std::max(0.005, std::max(a->sh, b->sh));
    st.applied++;
    if (fix) st.applied_fix++; else st.applied_float++;
  }
  return st;
}

std::string ppk_apply_json(const PpkApplyStats& st) {
  std::ostringstream o;
  o.setf(std::ios::fixed);
  o.precision(2);
  if (!st.present) return "{\"aplicado\":false}";
  o << "{\"aplicado\":" << (st.applied > 0 ? "true" : "false") << ",\"version\":\"1.1.0\",\"base\":\"" << json::escape(st.base)
    << "\",\"linea_base_km\":" << st.baseline_km << ",\"huella\":\"" << st.hash << "\",\"epocas_ppk\":" << st.ppk_epochs
    << ",\"ppk_fix\":" << st.ppk_fix << ",\"ppk_float\":" << st.ppk_float << ",\"anclas\":" << st.anchors << ",\"anclas_descartadas\":" << st.rejected << ",\"suavizado_s\":" << st.smooth_s
    << ",\"epocas_gnss\":" << st.gnss_epochs << ",\"epocas_corregidas\":" << st.applied << ",\"corregidas_fix\":" << st.applied_fix
    << ",\"corregidas_float\":" << st.applied_float << ",\"tiempo_real\":{\"fix\":" << st.rt_fix << ",\"float\":" << st.rt_float
    << ",\"dgnss\":" << st.rt_dgnss << ",\"autonomo\":" << st.rt_autonomous << ",\"sin_solucion\":" << st.rt_none << "}"
    << ",\"nota\":\"posiciones corregidas con el PPK (corrección PPK − receptor suavizada con peso 1/σ² y empalme gradual en los bordes); la velocidad sigue siendo la Doppler del receptor\"}";
  return o.str();
}

}  // namespace avoeq
