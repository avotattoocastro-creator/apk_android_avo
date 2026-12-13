// AVO PPK aplicado 1.0.0: corrección PPK − receptor interpolada a las épocas NAV-PVT (ver ppk_apply.h).
#include "avo_eq/ppk_apply.h"
#include <algorithm>
#include <cmath>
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
    anchors.push_back({tp, p.lat_deg - g.lat_deg, p.lon_deg - g.lon_deg, p.h_m - g.height_m, p.q,
                       std::sqrt(p.sdn * p.sdn + p.sde * p.sde)});
  }
  std::sort(anchors.begin(), anchors.end(), [](const Anchor& a, const Anchor& b) { return a.t_ms < b.t_ms; });
  st.anchors = (uint32_t)anchors.size();
  if (anchors.empty()) return st;
  const double gap = c.max_gap_s * 1000.0;
  for (const auto& pr : idx) {
    GnssEpoch& e = s->gnss[pr.second];
    if (!usable(e)) continue;
    const double t = pr.first;
    auto hi = std::lower_bound(anchors.begin(), anchors.end(), t, [](const Anchor& a, double x) { return a.t_ms < x; });
    const Anchor* a = nullptr;
    const Anchor* b = nullptr;
    if (hi != anchors.end() && std::fabs(hi->t_ms - t) <= tol) { a = b = &*hi; }
    else if (hi != anchors.begin() && std::fabs((hi - 1)->t_ms - t) <= tol) { a = b = &*(hi - 1); }
    else if (hi != anchors.end() && hi != anchors.begin()) {
      a = &*(hi - 1); b = &*hi;
      if (b->t_ms - a->t_ms > gap) { a = b = nullptr; }
    }
    if (!a) continue;
    const double w = (b == a || b->t_ms <= a->t_ms) ? 0.0 : (t - a->t_ms) / (b->t_ms - a->t_ms);
    const double dlat = a->dlat + w * (b->dlat - a->dlat);
    const double dlon = a->dlon + w * (b->dlon - a->dlon);
    const double dh = a->dh + w * (b->dh - a->dh);
    e.lat_deg += dlat;
    e.lon_deg += dlon;
    e.height_m += dh;
    e.hmsl_m += dh;
    const bool fix = a->q == 1 && b->q == 1;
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
  o << "{\"aplicado\":" << (st.applied > 0 ? "true" : "false") << ",\"version\":\"1.0.0\",\"base\":\"" << json::escape(st.base)
    << "\",\"linea_base_km\":" << st.baseline_km << ",\"huella\":\"" << st.hash << "\",\"epocas_ppk\":" << st.ppk_epochs
    << ",\"ppk_fix\":" << st.ppk_fix << ",\"ppk_float\":" << st.ppk_float << ",\"anclas\":" << st.anchors
    << ",\"epocas_gnss\":" << st.gnss_epochs << ",\"epocas_corregidas\":" << st.applied << ",\"corregidas_fix\":" << st.applied_fix
    << ",\"corregidas_float\":" << st.applied_float << ",\"tiempo_real\":{\"fix\":" << st.rt_fix << ",\"float\":" << st.rt_float
    << ",\"dgnss\":" << st.rt_dgnss << ",\"autonomo\":" << st.rt_autonomous << ",\"sin_solucion\":" << st.rt_none << "}"
    << ",\"nota\":\"posiciones corregidas con el PPK (corrección PPK − receptor interpolada entre épocas PPK); la velocidad sigue siendo la Doppler del receptor\"}";
  return o.str();
}

}  // namespace avoeq
