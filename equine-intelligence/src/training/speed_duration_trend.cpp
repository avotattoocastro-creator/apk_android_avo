// VD2 en la historia (TRAINING 1.38.0, KB 1.67.0, motor 2.0.0-dev80): modelo velocidad–duración con la curva de
// velocidad media máxima por duración de cada sesión (VD1, bloque «velocidad_duracion» del análisis).
//  1. Envolvente de la ventana (dias_ventana = 42 d [I]): para cada duración, la mayor v media máxima de las sesiones
//     de la ventana, con la sesión de la que sale.
//  2. Ajuste lineal distancia–tiempo d = CS·t + D′ (modelo de dos parámetros de la velocidad crítica; en caballos la
//     relación hiperbólica tiempo–intensidad ajustó mejor que la lineal y la exponencial, Lauderdale 1999 [E-r, trotones
//     en cinta, 30–240 s]) por mínimos cuadrados con los puntos de la envolvente con ajuste_min_s ≤ t ≤ ajuste_max_s
//     (30–240 s [I-raza]) y v ≥ v_min (8 m/s [I]); ≥ 3 duraciones [E-r] (Burnley 2023; Lipková 2025). VALIDO si
//     R² ≥ 0,98 [I], CS > 0 y D′ ≥ 0.
//  3. Tendencia: CS de esta ventana frente a la de la ventana anterior del mismo largo: Δ % = (CS − CS_ant)/CS_ant·100;
//     MAYOR / MENOR con |Δ| ≥ cambio_pct (5 % [I]), si no DENTRO_DEL_UMBRAL; marca INFO «VD2» si la última sesión con
//     curva es de los últimos 14 d [I].
// Contexto [E]: con los récords de cinco carreras británicas en llano (≈ 1–4 km, con jinete), CS ≈ 14,4 m/s y D′ ≈ 297 m
// (Burnley 2023); solo contexto, nunca umbral.
// Es una CS APARENTE: los trabajos de entrenamiento no son pruebas máximas y con datos de entrenamiento la CS sale por
// debajo de la real (Smyth 2020 [E-r, personas]); D′ es mucho menos repetible que la CS (Galbraith 2014; Karsten 2014
// [E-r, personas]). Todo INFO y SIN CALIBRAR: depende de lo que pida el jinete; nunca cambia el estado del caballo ni es
// una predicción de lesiones. NO VERIFICADO con caballos reales.
// Ejemplo (tests/test_speed_duration.cpp): envolvente v(t) = 14 + 300/t en 30, 60, 120 y 240 s → d = 14·t + 300:
// CS = 14 m/s, D′ = 300 m, D′/CS = 21,4 s, R² = 1.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <sstream>
#include "avo_eq/json.h"
#include "avo_eq/training.h"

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
std::string es(double v, int dec) { std::string s = num(v, dec); for (auto& ch : s) if (ch == '.') ch = ','; return s == "null" ? "—" : s; }
std::string sgn(double v, int dec) { return (v < 0 ? "−" : "+") + es(std::fabs(v), dec); }

const char* const EV_VD2 = "VD2: modelo de dos parámetros d = CS·t + D′; en caballos la relación tiempo–intensidad es hiperbólica (Lauderdale 1999, "
                           "8 trotones en cinta, pruebas de 30–240 s [E-r, I-raza]); récords de carreras de PSI con jinete: CS ≈ 14,4 m/s y "
                           "D′ ≈ 297 m (Burnley 2023 [E], solo contexto); ≥ 3 duraciones (Burnley 2023; Lipková 2025 [E-r]); con datos de "
                           "entrenamiento la CS sale por debajo (Smyth 2020 [E-r, personas]); D′ poco repetible (Galbraith 2014, Karsten 2014 "
                           "[E-r, personas]). Ventana, rango, R² y cortes [I], sin calibrar";

}  // namespace

bool training_vd_fit_line(const std::vector<double>& t, const std::vector<double>& d, double* cs, double* dp, double* r2, double* sd) {
  const size_t n = std::min(t.size(), d.size());
  if (n < 2) return false;
  double mt = 0, md = 0;
  for (size_t i = 0; i < n; i++) { mt += t[i]; md += d[i]; }
  mt /= (double)n; md /= (double)n;
  double stt = 0, std_ = 0, sdd = 0;
  for (size_t i = 0; i < n; i++) { stt += (t[i] - mt) * (t[i] - mt); std_ += (t[i] - mt) * (d[i] - md); sdd += (d[i] - md) * (d[i] - md); }
  if (!(stt > 0)) return false;
  const double b = std_ / stt, a = md - b * mt;
  double ss = 0;
  for (size_t i = 0; i < n; i++) { const double e = d[i] - (a + b * t[i]); ss += e * e; }
  *cs = b; *dp = a;
  *r2 = sdd > 0 ? 1.0 - ss / sdd : 1.0;
  *sd = n > 2 ? std::sqrt(ss / (double)(n - 2)) : NAN;
  return true;
}

VdFit training_vd_window(const std::vector<SessionSummary>& ok, long from_day, long to_day, const TrainingConfig& c) {
  const auto& P = c.vd;
  VdFit f; f.from_day = from_day; f.to_day = to_day;
  std::map<double, VdEnvPoint> env;
  for (const auto& s : ok) {
    if (s.day < from_day || s.day > to_day || s.vd.empty()) continue;
    f.sessions++;
    for (const auto& p : s.vd) {
      auto it = env.find(p.first);
      if (it == env.end() || p.second > it->second.v_m_s) {
        VdEnvPoint e; e.duration_s = p.first; e.v_m_s = p.second; e.day = s.day; e.id = s.id;
        env[p.first] = e;
      }
    }
  }
  if (f.sessions == 0) return f;
  std::vector<double> t, d;
  for (auto& kv : env) {
    VdEnvPoint& e = kv.second;
    e.used = e.duration_s >= P.fit_min_s - 1e-9 && e.duration_s <= P.fit_max_s + 1e-9 && e.v_m_s >= P.min_speed_m_s;
    if (e.used) { t.push_back(e.duration_s); d.push_back(e.v_m_s * e.duration_s); }
    f.envelope.push_back(e);
  }
  f.points = (int)t.size();
  if (f.points < P.min_points) { f.state = "POCOS_PUNTOS"; return f; }
  double cs, dp, r2, sd;
  if (!training_vd_fit_line(t, d, &cs, &dp, &r2, &sd)) { f.state = "AJUSTE_NO_VALIDO"; return f; }
  f.cs_m_s = cs; f.d_prime_m = dp; f.r2 = r2; f.resid_sd_m = sd;
  f.d_prime_s = cs > 0 ? dp / cs : NAN;
  for (auto& e : f.envelope) if (e.used) e.residual_m = e.v_m_s * e.duration_s - (dp + cs * e.duration_s);
  f.state = (cs > 0 && dp >= 0 && r2 >= P.r2_min) ? "VALIDO" : "AJUSTE_NO_VALIDO";
  return f;
}

SpeedDurationStatus training_speed_duration(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  const auto& P = c.vd;
  SpeedDurationStatus r; r.enabled = P.enabled;
  if (!P.enabled) { r.text = "Desactivado por opción."; return r; }
  for (const auto& s : ok) { if (s.day > at) break; if (!s.vd.empty()) { r.last_id = s.id; r.last_day = s.day; } }
  const long W = P.window_days;
  r.now = training_vd_window(ok, at - W + 1, at, c);
  r.prev = training_vd_window(ok, at - 2 * W + 1, at - W, c);
  if (r.now.state == "SIN_DATOS") {
    r.text = "Sin sesiones con curva de velocidad media máxima (VD1) en los últimos " + std::to_string(W) + " días.";
    return r;
  }
  r.available = true;
  const VdFit& f = r.now;
  if (f.state == "POCOS_PUNTOS") {
    r.text = "Velocidad crítica aparente (VD2, sin calibrar): solo " + std::to_string(f.points) + " duraciones entre " + num(P.fit_min_s, 0) + " y " +
             num(P.fit_max_s, 0) + " s a ≥ " + es(P.min_speed_m_s, 1) + " m/s en " + std::to_string(W) + " d; hacen falta " + std::to_string(P.min_points) + ".";
    return r;
  }
  if (f.state == "AJUSTE_NO_VALIDO") {
    r.text = "Velocidad crítica aparente (VD2, sin calibrar): el ajuste distancia–tiempo no es válido (R² " + es(f.r2, 3) + ", CS " + es(f.cs_m_s, 2) +
             " m/s, D′ " + es(f.d_prime_m, 0) + " m); faltan esfuerzos fuertes a distintas duraciones.";
    return r;
  }
  // notas
  { std::map<std::string, int> by;
    for (const auto& e : f.envelope) if (e.used) by[e.id]++;
    if (by.size() == 1) r.notes.push_back("todos los puntos del ajuste salen de una sola sesión: la CS describe esa sesión, no la ventana");
    double tmax = 0; for (const auto& e : f.envelope) if (e.used) tmax = std::max(tmax, e.duration_s);
    if (tmax < P.fit_max_s - 1e-9)
      r.notes.push_back("sin esfuerzos de " + num(P.fit_max_s, 0) + " s a ≥ " + es(P.min_speed_m_s, 1) + " m/s: el ajuste llega solo hasta " + num(tmax, 0) + " s"); }
  r.notes.push_back("los trabajos no son pruebas máximas: es una CS aparente (por debajo de la real) y D′ es poco repetible");
  char b[600];
  if (r.prev.state == "VALIDO") {
    r.change_cs_pct = (f.cs_m_s - r.prev.cs_m_s) / r.prev.cs_m_s * 100.0;
    if (r.prev.d_prime_m > 0) r.change_d_prime_pct = (f.d_prime_m - r.prev.d_prime_m) / r.prev.d_prime_m * 100.0;
    r.trend = r.change_cs_pct >= P.change_pct ? "MAYOR" : r.change_cs_pct <= -P.change_pct ? "MENOR" : "DENTRO_DEL_UMBRAL";
    snprintf(b, sizeof(b), "Velocidad crítica aparente (VD2, sin calibrar): %s m/s y D′ %s m (R² %s, %d duraciones de %d sesiones en %ld d), frente a "
             "%s m/s en los %ld d anteriores (%s %%). Depende de lo que se pidió al caballo: no es una prueba máxima.",
             es(f.cs_m_s, 2).c_str(), es(f.d_prime_m, 0).c_str(), es(f.r2, 3).c_str(), f.points, f.sessions, W, es(r.prev.cs_m_s, 2).c_str(), W,
             sgn(r.change_cs_pct, 1).c_str());
    r.text = b;
    if (r.trend != "DENTRO_DEL_UMBRAL" && r.last_day >= 0 && at - r.last_day <= P.marks_days) {
      snprintf(b, sizeof(b), "velocidad crítica aparente %s del %s %% frente a los %ld d anteriores (%s → %s m/s); comprobar que en las dos ventanas "
               "hubo esfuerzos parecidos; sin calibrar, no cambia el estado", r.trend == "MAYOR" ? "mayor" : "menor", es(std::fabs(r.change_cs_pct), 1).c_str(),
               W, es(r.prev.cs_m_s, 2).c_str(), es(f.cs_m_s, 2).c_str());
      r.marks.push_back({r.last_day, "VD2", b, EV_VD2});
    }
  } else {
    snprintf(b, sizeof(b), "Velocidad crítica aparente (VD2, sin calibrar): %s m/s y D′ %s m (R² %s, %d duraciones de %d sesiones en %ld d); sin ventana "
             "anterior válida para comparar. Depende de lo que se pidió al caballo: no es una prueba máxima.",
             es(f.cs_m_s, 2).c_str(), es(f.d_prime_m, 0).c_str(), es(f.r2, 3).c_str(), f.points, f.sessions, W);
    r.text = b;
  }
  return r;
}

namespace {
std::string fit_json(const VdFit& f) {
  std::ostringstream o;
  o << "{\"estado\":" << q(f.state) << ",\"desde\":" << q(training_day_text(f.from_day))
    << ",\"hasta\":" << q(training_day_text(f.to_day)) << ",\"sesiones\":" << f.sessions << ",\"puntos_ajuste\":" << f.points
    << ",\"cs_m_s\":" << num(f.cs_m_s, 3) << ",\"d_prima_m\":" << num(f.d_prime_m, 1) << ",\"d_prima_s\":" << num(f.d_prime_s, 1)
    << ",\"r2\":" << num(f.r2, 4) << ",\"de_residuos_m\":" << num(f.resid_sd_m, 2) << ",\"envolvente\":[";
  for (size_t i = 0; i < f.envelope.size(); i++) {
    const VdEnvPoint& e = f.envelope[i];
    o << (i ? "," : "") << "{\"duracion_s\":" << num(e.duration_s) << ",\"v_media_max_m_s\":" << num(e.v_m_s, 3) << ",\"fecha\":" << q(training_day_text(e.day))
      << ",\"sesion\":" << q(e.id) << ",\"en_ajuste\":" << (e.used ? "true" : "false") << ",\"residuo_m\":" << num(e.residual_m, 1) << "}";
  }
  o << "]}";
  return o.str();
}
}  // namespace

std::string training_speed_duration_json(const SpeedDurationStatus& t, const TrainingConfig& c) {
  const auto& P = c.vd;
  std::ostringstream o;
  o << "{\"regla\":\"VD2\",\"algoritmo\":\"AVO_CRITICAL_SPEED_V1\",\"activa\":" << (P.enabled ? "true" : "false") << ",\"disponible\":" << (t.available ? "true" : "false")
    << ",\"nivel\":\"INFO\",\"validado\":false,\"cambia_estado\":false,\"estado\":" << q(t.now.state) << ",\"tendencia\":" << q(t.trend)
    << ",\"ultima_sesion\":" << q(t.last_id) << ",\"ultima_fecha\":" << (t.last_day >= 0 ? q(training_day_text(t.last_day)) : std::string("null"))
    << ",\"cs_m_s\":" << num(t.now.cs_m_s, 3) << ",\"d_prima_m\":" << num(t.now.d_prime_m, 1) << ",\"d_prima_s\":" << num(t.now.d_prime_s, 1)
    << ",\"r2\":" << num(t.now.r2, 4) << ",\"cambio_cs_pct\":" << num(t.change_cs_pct, 2) << ",\"cambio_d_prima_pct\":" << num(t.change_d_prime_pct, 1)
    << ",\"ventana\":" << fit_json(t.now) << ",\"ventana_anterior\":" << fit_json(t.prev)
    << ",\"contexto\":{\"fuente\":\"Burnley 2023 (récords de carreras de PSI con jinete, ≈ 1–4 km)\",\"cs_m_s\":14.4,\"d_prima_m\":297,\"etiqueta\":\"E\","
       "\"uso\":\"solo contexto, nunca umbral\"}"
    << ",\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"ajuste_min_s\":" << num(P.fit_min_s) << ",\"ajuste_max_s\":" << num(P.fit_max_s)
    << ",\"min_puntos\":" << P.min_points << ",\"r2_min\":" << num(P.r2_min) << ",\"v_min_m_s\":" << num(P.min_speed_m_s) << ",\"cambio_pct\":" << num(P.change_pct)
    << ",\"dias_marcas\":" << P.marks_days
    << ",\"etiquetas\":{\"modelo\":\"E-r\",\"dias_ventana\":\"I\",\"ajuste_min_s\":\"I-raza\",\"ajuste_max_s\":\"I-raza\",\"min_puntos\":\"E-r\",\"r2_min\":\"I\","
       "\"v_min_m_s\":\"I\",\"cambio_pct\":\"I\",\"dias_marcas\":\"I\",\"cs_en_psi_o_arabes\":\"NV\"}}"
    << ",\"marcas\":[";
  for (size_t i = 0; i < t.marks.size(); i++)
    o << (i ? "," : "") << "{\"fecha\":" << q(training_day_text(t.marks[i].day)) << ",\"regla\":" << q(t.marks[i].rule) << ",\"nivel\":\"INFO\",\"texto\":"
      << q(t.marks[i].text) << ",\"evidencia\":" << q(t.marks[i].evidence) << "}";
  o << "],\"notas\":[";
  for (size_t i = 0; i < t.notes.size(); i++) o << (i ? "," : "") << q(t.notes[i]);
  o << "],\"texto\":" << q(t.text) << ",\"evidencia\":" << q(EV_VD2)
    << ",\"nota\":\"velocidad crítica APARENTE, sin calibrar: con trabajos de entrenamiento (no pruebas máximas) sale por debajo de la real; depende de "
       "lo que pida el jinete; no sube el estado del caballo ni es una predicción de lesiones\"}";
  return o.str();
}

}  // namespace avoeq
