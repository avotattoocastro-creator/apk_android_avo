// VD1 (KB 1.67.0): curva de velocidad media máxima por duración de la sesión. Ver include/avo_eq/speed_duration.h.
#include "avo_eq/speed_duration.h"
#include <algorithm>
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

}  // namespace

SpeedDurationResult analyse_speed_duration(const GnssResult& g, const SpeedDurationConfig& c) {
  SpeedDurationResult r;
  if (!c.enabled) { r.reason = "desactivada por opción"; return r; }
  // épocas utilizables con tiempo y distancia
  std::vector<double> t, d;
  const size_t n = std::min(g.t.size(), g.dist.size());
  for (size_t i = 0; i < n; i++) {
    if (i < g.usable.size() && !g.usable[i]) continue;
    if (!std::isfinite(g.t[i]) || !std::isfinite(g.dist[i])) continue;
    if (!t.empty() && !(g.t[i] > t.back())) continue;
    t.push_back(g.t[i]); d.push_back(g.dist[i]);
  }
  for (double D : c.durations_s) { SpeedDurationPoint p; p.duration_s = D; r.curve.push_back(p); }
  if (t.size() < 2) { r.reason = "sin GNSS utilizable"; return r; }
  r.present = true;
  // tramos continuos [a, b] (índices) sin huecos > max_gap_s
  std::vector<std::pair<size_t, size_t>> seg;
  size_t a = 0;
  for (size_t i = 1; i <= t.size(); i++) {
    if (i == t.size() || t[i] - t[i - 1] > c.max_gap_s) { if (i - 1 > a) seg.push_back({a, i - 1}); a = i; }
  }
  for (const auto& s : seg) r.longest_segment_s = std::max(r.longest_segment_s, t[s.second] - t[s.first]);
  for (auto& p : r.curve) {
    const double D = p.duration_s;
    if (!(D > 0)) continue;
    for (const auto& s : seg) {
      if (t[s.second] - t[s.first] < D - 1e-9) continue;
      size_t j = s.first;
      for (size_t i = s.first; i <= s.second; i++) {
        const double te = t[i] + D;
        if (te > t[s.second] + 1e-9) break;
        if (j < i) j = i;
        while (j + 1 <= s.second && t[j + 1] <= te + 1e-12) j++;
        double de;
        if (j == s.second || std::fabs(t[j] - te) < 1e-12) de = d[j];
        else de = d[j] + (d[j + 1] - d[j]) * (te - t[j]) / (t[j + 1] - t[j]);
        const double v = (de - d[i]) / D;
        if (!std::isfinite(v)) continue;
        if (v > c.physical_max_m_s) { r.windows_rejected++; continue; }
        if (!std::isfinite(p.v_m_s) || v > p.v_m_s + 1e-12) { p.v_m_s = v; p.t0_s = t[i]; p.distance_m = v * D; }
      }
    }
  }
  return r;
}

std::string speed_duration_json(const SpeedDurationResult& r, const SpeedDurationConfig& c) {
  std::ostringstream o;
  o << "{\"regla\":\"VD1\",\"version\":\"" << SPEED_DURATION_VERSION << "\",\"algoritmo\":\"AVO_SPEED_DURATION_V1\",\"presente\":"
    << (r.present ? "true" : "false") << ",\"activa\":" << (c.enabled ? "true" : "false")
    << ",\"nivel\":\"INFO\",\"validado\":false,\"cambia_estado\":false,\"motivo\":"
    << (r.reason.empty() ? std::string("null") : "\"" + json::escape(r.reason) + "\"")
    << ",\"parametros\":{\"duraciones_s\":[";
  for (size_t i = 0; i < c.durations_s.size(); i++) o << (i ? "," : "") << num(c.durations_s[i]);
  o << "],\"hueco_max_s\":" << num(c.max_gap_s) << ",\"v_fisica_max_m_s\":" << num(c.physical_max_m_s)
    << ",\"etiquetas\":{\"duraciones_s\":\"I\",\"hueco_max_s\":\"I\",\"v_fisica_max_m_s\":\"E/I\"}}"
    << ",\"tramo_continuo_max_s\":" << num(r.longest_segment_s, 1) << ",\"ventanas_descartadas\":" << r.windows_rejected << ",\"curva\":[";
  for (size_t i = 0; i < r.curve.size(); i++) {
    const auto& p = r.curve[i];
    o << (i ? "," : "") << "{\"duracion_s\":" << num(p.duration_s) << ",\"v_media_max_m_s\":" << num(p.v_m_s, 3)
      << ",\"distancia_m\":" << num(p.distance_m, 1) << ",\"t_inicio_s\":" << num(p.t0_s, 2) << "}";
  }
  o << "],\"nota\":\"velocidad media máxima por duración de esta sesión: depende de lo que pidió el jinete (no es una prueba máxima); "
       "solo informativa, sin calibrar; no cambia el estado del caballo ni es una predicción de lesiones\"}";
  return o.str();
}

}  // namespace avoeq
