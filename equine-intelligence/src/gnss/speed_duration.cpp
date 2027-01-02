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

DPrimeBalance speed_duration_balance(const std::vector<double>& t, const std::vector<double>& d, const SpeedDurationConfig& c) {
  DPrimeBalance b;
  b.cs_m_s = c.cs_m_s; b.d_prime_m = c.d_prime_m;
  if (!c.balance_enabled) { b.reason = "desactivado por opción"; return b; }
  if (!(c.cs_m_s > 0) || !(c.d_prime_m > 0)) { b.reason = "sin CS y D′ propias: pásalas desde estado.velocidad_critica de la historia (VD2 VALIDO)"; return b; }
  const size_t n = std::min(t.size(), d.size());
  if (n < 2) { b.reason = "sin GNSS utilizable"; return b; }
  b.present = true;
  const double CS = c.cs_m_s, DP = c.d_prime_m;
  double bal = DP, mn = DP, tmn = t[0], run = 0;
  auto close_run = [&]() {
    if (run >= c.min_excursion_s - 1e-9) b.excursions++;
    b.longest_excursion_s = std::max(b.longest_excursion_s, run);
    run = 0;
  };
  for (size_t i = 1; i < n; i++) {
    const double dt = t[i] - t[i - 1];
    if (!(dt > 0)) continue;
    if (dt > c.max_gap_s) { b.gap_s += dt; close_run(); continue; }
    const double v = (d[i] - d[i - 1]) / dt;
    if (!std::isfinite(v) || v > c.physical_max_m_s) { b.intervals_rejected++; close_run(); continue; }
    if (v > CS) {
      bal -= (v - CS) * dt;
      b.time_above_s += dt; b.dist_above_m += (d[i] - d[i - 1]); run += dt;
    } else {
      close_run();
      if (bal < DP) bal = DP - (DP - bal) * std::exp(-(CS - std::max(v, 0.0)) * dt / DP);
    }
    if (bal < mn - 1e-12) { mn = bal; tmn = t[i]; }
  }
  close_run();
  b.min_m = mn; b.min_pct = mn / DP * 100.0; b.t_min_s = tmn;
  b.used_max_pct = 100.0 - b.min_pct;
  b.end_m = bal; b.end_pct = bal / DP * 100.0;
  b.exceeded = mn < 0;
  const double u = b.used_max_pct;
  b.cls = b.exceeded ? "SUPERADO" : u >= c.cut_max_pct ? "CERCA_DEL_MAXIMO" : u >= c.cut_strong_pct ? "FUERTE"
        : u >= c.cut_moderate_pct ? "MODERADO" : "SUAVE";
  return b;
}

SpeedDurationResult analyse_speed_duration(const GnssResult& g, const SpeedDurationConfig& c) {
  SpeedDurationResult r;
  if (!c.enabled) { r.reason = "desactivada por opción"; r.balance.reason = "velocidad_duracion desactivada"; return r; }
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
  r.balance = speed_duration_balance(t, d, c);   // VD4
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
  o << "]";
  {  // VD4
    const DPrimeBalance& b = r.balance;
    o << ",\"balance_d_prima\":{\"regla\":\"VD4\",\"modelo\":\"SKIBA_DIFERENCIAL_VELOCIDAD\",\"presente\":" << (b.present ? "true" : "false")
      << ",\"activo\":" << (c.balance_enabled ? "true" : "false") << ",\"nivel\":\"INFO\",\"validado\":false,\"cambia_estado\":false,\"motivo\":"
      << (b.reason.empty() ? std::string("null") : "\"" + json::escape(b.reason) + "\"")
      << ",\"cs_m_s\":" << num(b.cs_m_s, 3) << ",\"d_prima_m\":" << num(b.d_prime_m, 1)
      << ",\"parametros\":{\"tramo_min_s\":" << num(c.min_excursion_s) << ",\"corte_moderado_pct\":" << num(c.cut_moderate_pct)
      << ",\"corte_fuerte_pct\":" << num(c.cut_strong_pct) << ",\"corte_maximo_pct\":" << num(c.cut_max_pct)
      << ",\"etiquetas\":{\"modelo\":\"E-r (personas), I-raza\",\"cs_d_prima\":\"propias aparentes (VD2), sin calibrar\",\"tramo_min_s\":\"I\",\"cortes\":\"I\"}}";
    if (b.present) {
      o << ",\"minimo_m\":" << num(b.min_m, 1) << ",\"minimo_pct\":" << num(b.min_pct, 1) << ",\"t_minimo_s\":" << num(b.t_min_s, 2)
        << ",\"d_prima_usada_max_pct\":" << num(b.used_max_pct, 1) << ",\"final_m\":" << num(b.end_m, 1) << ",\"final_pct\":" << num(b.end_pct, 1)
        << ",\"tiempo_sobre_cs_s\":" << num(b.time_above_s, 1) << ",\"distancia_sobre_cs_m\":" << num(b.dist_above_m, 1)
        << ",\"tramos_sobre_cs\":" << b.excursions << ",\"tramo_sobre_cs_max_s\":" << num(b.longest_excursion_s, 1)
        << ",\"tiempo_en_huecos_s\":" << num(b.gap_s, 1) << ",\"intervalos_descartados\":" << b.intervals_rejected
        << ",\"superado\":" << (b.exceeded ? "true" : "false") << ",\"clase\":\"" << b.cls << "\"";
    } else {
      o << ",\"minimo_m\":null,\"minimo_pct\":null,\"t_minimo_s\":null,\"d_prima_usada_max_pct\":null,\"final_m\":null,\"final_pct\":null,"
           "\"tiempo_sobre_cs_s\":null,\"distancia_sobre_cs_m\":null,\"tramos_sobre_cs\":null,\"tramo_sobre_cs_max_s\":null,\"tiempo_en_huecos_s\":null,"
           "\"intervalos_descartados\":null,\"superado\":null,\"clase\":null";
    }
    o << ",\"nota\":\"balance aparente de D′ con la CS y D′ del propio caballo (modelo diferencial de Skiba, validado en personas, no en caballos); "
         "SUPERADO quiere decir que el modelo se queda corto para esta sesión, no agotamiento; solo informativo, sin calibrar; no cambia el estado "
         "del caballo ni es una predicción de lesiones\"}";
  }
  o << ",\"nota\":\"velocidad media máxima por duración de esta sesión: depende de lo que pidió el jinete (no es una prueba máxima); "
       "solo informativa, sin calibrar; no cambia el estado del caballo ni es una predicción de lesiones\"}";
  return o.str();
}

}  // namespace avoeq
