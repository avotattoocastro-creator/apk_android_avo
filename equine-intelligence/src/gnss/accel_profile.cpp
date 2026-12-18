// PA1 (KB 1.54.0): perfil aceleración–velocidad «in situ» de la sesión. Ver avo_eq/accel_profile.h.
#include "avo_eq/accel_profile.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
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

double speed_of(const GnssResult& g, size_t i) {
  if (i < g.speed.size() && std::isfinite(g.speed[i])) return g.speed[i];
  return NAN;
}
bool usable(const GnssResult& g, size_t i) {
  if (i >= g.t.size()) return false;
  if (!g.usable.empty()) return i < g.usable.size() && g.usable[i] != 0;
  return true;
}

}  // namespace

bool accel_profile_linear_fit(const std::vector<double>& x, const std::vector<double>& y, double* a0, double* b, double* r2, double* sd) {
  const size_t n = std::min(x.size(), y.size());
  if (n < 2) return false;
  double mx = 0, my = 0;
  for (size_t i = 0; i < n; i++) { mx += x[i]; my += y[i]; }
  mx /= n; my /= n;
  double sxx = 0, sxy = 0, syy = 0;
  for (size_t i = 0; i < n; i++) { sxx += (x[i] - mx) * (x[i] - mx); sxy += (x[i] - mx) * (y[i] - my); syy += (y[i] - my) * (y[i] - my); }
  if (!(sxx > 1e-12)) return false;
  const double bb = sxy / sxx, aa = my - bb * mx;
  double ssr = 0;
  for (size_t i = 0; i < n; i++) { const double r = y[i] - (aa + bb * x[i]); ssr += r * r; }
  if (a0) *a0 = aa;
  if (b) *b = bb;
  if (r2) *r2 = syy > 1e-12 ? 1.0 - ssr / syy : 1.0;
  if (sd) *sd = n > 2 ? std::sqrt(ssr / (n - 2)) : 0.0;
  return true;
}

AccelProfileResult analyse_accel_profile(const GnssResult& g, const AccelProfileConfig& c) {
  AccelProfileResult r;
  if (!c.enabled) { r.reason = "desactivado"; return r; }
  if (g.t.empty() || g.accel.size() != g.t.size() || g.speed.size() != g.t.size()) { r.reason = "sin GNSS con velocidad y aceleración"; return r; }
  r.present = true;

  // 1. candidatos
  std::map<int, std::vector<AccelProfilePoint>> bins;
  for (size_t i = 0; i < g.t.size(); i++) {
    if (!usable(g, i)) continue;
    const double v = speed_of(g, i), a = g.accel[i];
    const double s = i < g.accel_sigma.size() ? g.accel_sigma[i] : NAN;
    if (!std::isfinite(v) || !std::isfinite(a) || v < c.min_speed_m_s || !(a > 0) || a > c.physical_max_m_s2) continue;
    if (std::isfinite(s) && s > c.sigma_max_m_s2) continue;
    r.candidates++;
    const int k = (int)std::floor((v - c.min_speed_m_s) / c.bin_m_s + 1e-9);
    AccelProfilePoint p; p.t = g.t[i]; p.v = v; p.a = a; p.a_sigma = s;
    bins[k].push_back(p);
  }
  // 2. k mayores por banda, separados en el tiempo
  for (auto& kv : bins) {
    auto& v = kv.second;
    std::stable_sort(v.begin(), v.end(), [](const AccelProfilePoint& x, const AccelProfilePoint& y) { return x.a > y.a; });
    std::vector<AccelProfilePoint> picked;
    for (const auto& p : v) {
      if ((int)picked.size() >= c.per_bin) break;
      bool far = true;
      for (const auto& o : picked) if (std::fabs(o.t - p.t) < c.min_sep_s) { far = false; break; }
      if (far) picked.push_back(p);
    }
    if (!picked.empty()) r.bins++;
    for (const auto& p : picked) r.points.push_back(p);
  }
  if (r.points.empty()) { r.reason = "sin aceleraciones utilizables por encima de la velocidad mínima"; r.text = "Perfil de aceleración: sin arrancadas utilizables en la sesión."; return r; }

  // 3. modelo lineal con quita de residuos fuera del IC 95 % y reajuste
  auto fit_used = [&](double* a0, double* b, double* r2, double* sd) {
    std::vector<double> x, y;
    for (const auto& p : r.points) if (p.used) { x.push_back(p.v); y.push_back(p.a); }
    return accel_profile_linear_fit(x, y, a0, b, r2, sd);
  };
  double a0 = NAN, b = NAN, r2 = NAN, sd = NAN;
  bool ok = fit_used(&a0, &b, &r2, &sd);
  if (ok && sd > 1e-9) {   // ajuste exacto (DE ≈ 0 por redondeo): no se quita nada
    int rem = 0;
    for (auto& p : r.points) if (std::fabs(p.a - (a0 + b * p.v)) > c.outlier_z * sd) { p.used = false; rem++; }
    int left = 0;
    for (const auto& p : r.points) left += p.used ? 1 : 0;
    if (rem > 0 && left >= 3) { r.removed = rem; ok = fit_used(&a0, &b, &r2, &sd); }
    else for (auto& p : r.points) p.used = true;
  }
  int used_bins = 0;
  { std::map<int, int> ub;
    for (const auto& p : r.points) {
      if (!p.used) continue;
      ub[(int)std::floor((p.v - c.min_speed_m_s) / c.bin_m_s + 1e-9)]++;
      if (!std::isfinite(r.v_min_obs) || p.v < r.v_min_obs) r.v_min_obs = p.v;
      if (!std::isfinite(r.v_max_obs) || p.v > r.v_max_obs) r.v_max_obs = p.v;
      if (!std::isfinite(r.a_max_obs) || p.a > r.a_max_obs) r.a_max_obs = p.a;
    }
    used_bins = (int)ub.size(); }

  // 4. modelo de potencia y meseta de baja velocidad
  std::vector<std::pair<double, double>> pw;   // (a·v, v)
  for (const auto& p : r.points) {
    if (!p.used) continue;
    if (p.v >= c.power_min_speed_m_s) pw.push_back({p.a * p.v, p.v});
    else if (!std::isfinite(r.low_speed_a_max) || p.a > r.low_speed_a_max) r.low_speed_a_max = p.a;
  }
  std::sort(pw.begin(), pw.end(), [](const std::pair<double, double>& x, const std::pair<double, double>& y) { return x.first > y.first; });
  r.power_points = (int)pw.size();
  if (!pw.empty()) {
    const size_t m = std::min<size_t>(3, pw.size());
    const size_t mid = (m - 1) / 2;   // 3 → el 2.º; 2 → el 1.º (conservador sería el menor; se avisa); 1 → el único
    r.power_env_w_kg = pw[mid].first; r.power_env_speed_m_s = pw[mid].second;
    if (m < 3) r.warnings.push_back("potencia con menos de 3 puntos por encima de la velocidad de potencia");
  }

  // 5. validez
  const double span = std::isfinite(r.v_max_obs) ? r.v_max_obs - r.v_min_obs : 0.0;
  if (!ok) r.reason = "ajuste no calculable";
  else if (used_bins < c.min_bins) { char x[120]; snprintf(x, sizeof(x), "solo %d bandas de velocidad con puntos (mínimo %d)", used_bins, c.min_bins); r.reason = x; }
  else if (span < c.min_span_m_s) { char x[120]; snprintf(x, sizeof(x), "rango de velocidad %.1f m/s (mínimo %.1f)", span, c.min_span_m_s); r.reason = x; }
  else if (!(b < 0)) r.reason = "la envolvente no baja con la velocidad: la sesión no tuvo arrancadas máximas en todo el rango";
  r.bins = used_bins;
  if (ok) { r.a0 = a0; r.slope = b; r.r2 = r2; r.resid_sd = sd; }
  r.valid = ok && r.reason.empty();
  if (r.valid) {
    r.s0 = -a0 / b;
    if (r.v_max_obs > 0) r.s0_extrapolation_pct = (r.s0 - r.v_max_obs) / r.v_max_obs * 100.0;
    if (r2 < c.r2_warn) r.warnings.push_back("envolvente poco lineal (R² bajo): usar la potencia antes que A0/S0");
    if (r.s0_extrapolation_pct > 25) r.warnings.push_back("S0 muy extrapolada (> 25 % sobre la velocidad máxima observada)");
  } else {
    r.slope = ok ? b : NAN; r.a0 = ok ? a0 : NAN;
  }

  char t[400];
  if (r.valid)
    snprintf(t, sizeof(t), "Perfil de aceleración (sin calibrar): A0 %.2f m/s², S0 %.1f m/s (extrapolada), potencia longitudinal %s W/kg; depende de que la sesión tenga arrancadas a fondo.",
             r.a0, r.s0, num(r.power_env_w_kg, 1).c_str());
  else
    snprintf(t, sizeof(t), "Perfil de aceleración no válido: %s.", r.reason.c_str());
  r.text = t;
  return r;
}

std::string accel_profile_json(const AccelProfileResult& r, const AccelProfileConfig& c) {
  std::ostringstream o;
  o << "{\"presente\":" << (r.present ? "true" : "false") << ",\"version\":\"" << ACCEL_PROFILE_VERSION << "\",\"regla\":\"PA1\""
    << ",\"fuente\":\"TRAYECTORIA_GNSS\",\"parametros\":{\"v_min_m_s\":" << num(c.min_speed_m_s, 2) << ",\"v_min_etiqueta\":\"I-raza\""
    << ",\"banda_m_s\":" << num(c.bin_m_s, 2) << ",\"puntos_por_banda\":" << c.per_bin << ",\"puntos_por_banda_etiqueta\":\"I-raza\""
    << ",\"separacion_min_s\":" << num(c.min_sep_s, 2) << ",\"sigma_max_m_s2\":" << num(c.sigma_max_m_s2, 2)
    << ",\"a_fisica_max_m_s2\":" << num(c.physical_max_m_s2, 1) << ",\"z_residuos\":" << num(c.outlier_z, 2) << ",\"z_residuos_etiqueta\":\"I-raza\""
    << ",\"v_potencia_m_s\":" << num(c.power_min_speed_m_s, 2) << ",\"v_potencia_etiqueta\":\"I-raza\""
    << ",\"bandas_min\":" << c.min_bins << ",\"rango_min_m_s\":" << num(c.min_span_m_s, 2) << ",\"r2_aviso\":" << num(c.r2_warn, 2)
    << ",\"etiqueta\":\"I\",\"calibrado\":false}";
  if (!r.present) { o << ",\"valido\":false,\"motivo\":" << q(r.reason.empty() ? "sin datos" : r.reason) << ",\"nivel\":\"INFO\",\"texto\":null}"; return o.str(); }
  o << ",\"valido\":" << (r.valid ? "true" : "false") << ",\"motivo\":" << q(r.reason)
    << ",\"candidatos\":" << r.candidates << ",\"bandas\":" << r.bins << ",\"puntos\":" << r.points.size() << ",\"quitados_ic95\":" << r.removed
    << ",\"v_min_observada_m_s\":" << num(r.v_min_obs, 2) << ",\"v_max_observada_m_s\":" << num(r.v_max_obs, 2) << ",\"a_max_observada_m_s2\":" << num(r.a_max_obs, 2)
    << ",\"lineal\":{\"a0_m_s2\":" << num(r.valid ? r.a0 : NAN, 3) << ",\"s0_m_s\":" << num(r.s0, 2) << ",\"pendiente_s_1\":" << num(r.valid ? r.slope : NAN, 4)
    << ",\"r2\":" << num(r.valid ? r.r2 : NAN, 3) << ",\"de_residuos_m_s2\":" << num(r.valid ? r.resid_sd : NAN, 3)
    << ",\"s0_extrapolacion_pct\":" << num(r.s0_extrapolation_pct, 1) << ",\"etiqueta\":\"I-raza\",\"modelo\":\"Morin 2021 (personas)\"}"
    << ",\"potencia\":{\"p_envolvente_w_kg\":" << num(r.power_env_w_kg, 2) << ",\"v_p_envolvente_m_s\":" << num(r.power_env_speed_m_s, 2)
    << ",\"puntos\":" << r.power_points << ",\"a_max_baja_velocidad_m_s2\":" << num(r.low_speed_a_max, 2)
    << ",\"masa\":\"caballo + jinete\",\"sin_rozamiento_ni_pendiente\":true,\"etiqueta\":\"I-raza\",\"modelo\":\"Williams 2009 (ponis de polo)\"}"
    << ",\"envolvente\":[";
  for (size_t i = 0; i < r.points.size(); i++) {
    const auto& p = r.points[i];
    o << (i ? "," : "") << "{\"t\":" << num(p.t, 2) << ",\"v_m_s\":" << num(p.v, 2) << ",\"a_m_s2\":" << num(p.a, 3) << ",\"usado\":" << (p.used ? "true" : "false") << "}";
  }
  o << "],\"avisos\":[";
  for (size_t i = 0; i < r.warnings.size(); i++) o << (i ? "," : "") << q(r.warnings[i]);
  o << "],\"nivel\":\"INFO\",\"texto\":" << q(r.text) << "}";
  return o.str();
}

}  // namespace avoeq
