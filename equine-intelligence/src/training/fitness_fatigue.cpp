// FF1 en la historia (TRAINING 1.36.0, KB 1.65.0, motor 2.0.0-dev78): respuesta PROPIA a la carga con el modelo
// impulso–respuesta de Banister (forma − fatiga), ajustado a la V200 del propio caballo.
//  - Modelo (Banister 1975; forma de Clarke & Skiba 2013 y Scarf 2019 [I-especie]):
//      F(d) = Σ_{j: día_j < d} w_j · e^{−(d − día_j)/τ1}     (forma)
//      G(d) = Σ_{j: día_j < d} w_j · e^{−(d − día_j)/τ2}     (fatiga)
//      V200(d) = p0 + k1·F(d) − k2·G(d)
//    w_j = carga de la sesión j: TRIMP de CG1 (FC del ECG de la cincha) si al menos el 80 % de las sesiones lo tiene, o
//    la carga externa por aires (GNSS) si no. Las sesiones sin TRIMP en el modo TRIMP se rellenan con la carga externa
//    por la mediana propia TRIMP/externa [I]. La V200 de un día solo usa la carga de los días ANTERIORES.
//  - τ1 = 42 d y τ2 = 7 d son valores humanos habituales [I-especie]; en caballos no hay constantes publicadas [NV].
//    Con τ fijas, p0, k1 y k2 salen por mínimos cuadrados lineales (3 parámetros): se exigen ≥ 8 V200 en ≥ 28 d,
//    k1 > 0, k2 > 0 y |r(F, G)| ≤ 0,95 (si no, forma y fatiga no se separan) [I].
//  - Proyección sin carga desde el día de referencia (1..21 días): V200(t) = p0 + k1·F·e^{−t/τ1} − k2·G·e^{−t/τ2} con F
//    y G de hoy; el día con la V200 prevista más alta es el «pico previsto sin carga». Solo orienta el afinamiento.
// Todo INFO y SIN CALIBRAR: nunca cambia el estado ni la propuesta del planificador, y no es una predicción de carrera.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include "avo_eq/json.h"
#include "avo_eq/training.h"

namespace avoeq {
namespace {

std::string num(double v, int dec = 4) {
  if (!std::isfinite(v)) return "null";
  char b[40]; snprintf(b, sizeof(b), "%.*f", dec, v);
  std::string s = b;
  if (s.find('.') != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
  if (s == "-0") s = "0";
  return s;
}
std::string q(const std::string& s) { return s.empty() ? "null" : "\"" + json::escape(s) + "\""; }
std::string es(double v, int dec) { std::string s = num(v, dec); for (auto& ch : s) if (ch == '.') ch = ','; return s == "null" ? "—" : s; }

double median(std::vector<double> v) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

const char* const EV_FF1 = "FF1: modelo impulso–respuesta de Banister (forma − fatiga; Clarke & Skiba 2013, Scarf 2019 [I-especie]); "
                           "τ1 42 d y τ2 7 d humanas por defecto [I-especie]; constantes en caballos sin publicar [NV]; mínimos y cortes [I], sin calibrar";

bool v200_ok(const SessionSummary& s) {
  const auto& C = s.cardio;
  return C.present && (C.quality == "BUENA" || C.quality == "UTILIZABLE") && std::isfinite(C.v200) && C.v200 > 0;
}

}  // namespace

FitnessFatigueStatus training_fitness_fatigue(const std::vector<SessionResult>& sessions, long at, const TrainingConfig& c) {
  const auto& P = c.ff;
  FitnessFatigueStatus t;
  t.enabled = P.enabled;
  if (!P.enabled) { t.state = "DESACTIVADO"; return t; }
  // Carga por sesión (solo hasta la fecha de referencia y dentro de la ventana de carga).
  std::vector<const SessionResult*> S;
  for (const auto& r : sessions) if (r.s.day <= at && r.s.day > at - P.load_days) S.push_back(&r);
  if (S.empty()) { t.text = "sin sesiones"; return t; }
  int with_trimp = 0;
  std::vector<double> ratio;
  for (const auto* r : S)
    if (std::isfinite(r->cg_trimp) && r->cg_trimp >= 0) {
      with_trimp++;
      if (r->load.external > 0) ratio.push_back(r->cg_trimp / r->load.external);
    }
  double frac = (double)with_trimp / S.size();
  bool use_trimp = P.load_source == "TRIMP" || (P.load_source == "AUTO" && frac >= P.min_trimp_fraction);
  if (P.load_source == "EXTERNA") use_trimp = false;
  double rmed = median(ratio);
  if (use_trimp && !(rmed > 0) && with_trimp < (int)S.size()) use_trimp = false;   // no se puede rellenar
  t.load_source = use_trimp ? "TRIMP" : "CARGA_EXTERNA";
  std::vector<std::pair<long, double>> W;   // día, carga
  for (const auto* r : S) {
    double w;
    if (use_trimp) {
      if (std::isfinite(r->cg_trimp) && r->cg_trimp >= 0) w = r->cg_trimp;
      else { w = r->load.external * rmed; t.trimp_filled++; }
    } else w = r->load.external;
    if (!std::isfinite(w) || w < 0) w = 0;
    W.push_back({r->s.day, w});
  }
  auto fg = [&](long d, long upto, double* F, double* G) {   // cargas con día < d y ≤ upto
    *F = 0; *G = 0;
    for (const auto& x : W)
      if (x.first < d && x.first <= upto) {
        double dt = (double)(d - x.first);
        *F += x.second * std::exp(-dt / P.tau_fitness_d);
        *G += x.second * std::exp(-dt / P.tau_fatigue_d);
      }
  };
  // Puntos de rendimiento (V200 propia).
  for (const auto* r : S) {
    if (r->s.day <= at - P.fit_days || !v200_ok(r->s)) continue;
    FfPoint p; p.day = r->s.day; p.id = r->s.id; p.v200 = r->s.cardio.v200;
    fg(p.day, at, &p.fitness, &p.fatigue);
    t.series.push_back(p);
  }
  t.points = (int)t.series.size();
  if (t.points == 0) { t.text = "sin V200 utilizables del ECG de la cincha"; return t; }
  t.v200_last = t.series.back().v200;
  t.span_days = (int)(t.series.back().day - t.series.front().day);
  if (t.points < P.min_points || t.span_days < P.min_span_days) {
    t.state = "POCOS_DATOS";
    char b[200]; snprintf(b, sizeof(b), "respuesta a la carga (FF1): %d V200 en %d días; hacen falta %d en ≥ %d días", t.points, t.span_days, P.min_points, P.min_span_days);
    t.text = b;
    return t;
  }
  // Mínimos cuadrados y = p0 + a·F + b·G (a = k1, b = −k2) con regresores centrados.
  size_t n = t.series.size();
  double mF = 0, mG = 0, mY = 0;
  for (const auto& p : t.series) { mF += p.fitness; mG += p.fatigue; mY += p.v200; }
  mF /= n; mG /= n; mY /= n;
  double sff = 0, sgg = 0, sfg = 0, sfy = 0, sgy = 0, syy = 0;
  for (const auto& p : t.series) {
    double df = p.fitness - mF, dg = p.fatigue - mG, dy = p.v200 - mY;
    sff += df * df; sgg += dg * dg; sfg += df * dg; sfy += df * dy; sgy += dg * dy; syy += dy * dy;
  }
  double det = sff * sgg - sfg * sfg;
  if (!(sff > 0) || !(sgg > 0) || !(det > 1e-12 * sff * sgg)) {
    t.state = "NO_IDENTIFICABLE";
    t.text = "respuesta a la carga (FF1): la carga no varía lo bastante para separar forma y fatiga";
    return t;
  }
  t.corr_fg = sfg / std::sqrt(sff * sgg);
  double a = (sgg * sfy - sfg * sgy) / det, bb = (sff * sgy - sfg * sfy) / det;
  t.k1 = a; t.k2 = -bb; t.p0 = mY - a * mF - bb * mG;
  double sse = 0;
  for (auto& p : t.series) { p.fitted = t.p0 + t.k1 * p.fitness - t.k2 * p.fatigue; sse += (p.v200 - p.fitted) * (p.v200 - p.fitted); }
  int dof = (int)n - 3;
  double s2 = sse / dof;
  t.se_k1 = std::sqrt(s2 * sgg / det); t.se_k2 = std::sqrt(s2 * sff / det);
  t.r2 = syy > 0 ? 1.0 - sse / syy : NAN;
  t.rmse = std::sqrt(sse / n);
  fg(at + 1, at, &t.fitness_now, &t.fatigue_now);
  if (!(t.k1 > 0) || !(t.k2 > 0) || std::fabs(t.corr_fg) > P.max_corr) {
    t.state = "NO_IDENTIFICABLE";
    char b[260];
    if (std::fabs(t.corr_fg) > P.max_corr)
      snprintf(b, sizeof(b), "respuesta a la carga (FF1): forma y fatiga van juntas (r = %s > %s); hace falta variar más la carga entre semanas", es(t.corr_fg, 3).c_str(), es(P.max_corr, 2).c_str());
    else
      snprintf(b, sizeof(b), "respuesta a la carga (FF1): el ajuste no da forma y fatiga positivas (k1 %s, k2 %s); sin interpretación", es(t.k1, 5).c_str(), es(t.k2, 5).c_str());
    t.text = b;
    return t;
  }
  t.available = true;
  t.state = "AJUSTADO";
  t.net_now = t.k1 * t.fitness_now - t.k2 * t.fatigue_now;
  t.v200_now = t.p0 + t.net_now;
  double best = -1e300; int bt = 0;
  for (int d = 1; d <= P.horizon_days; d++) {
    double v = t.p0 + t.k1 * t.fitness_now * std::exp(-(d - 1) / P.tau_fitness_d) - t.k2 * t.fatigue_now * std::exp(-(d - 1) / P.tau_fatigue_d);
    t.projection.push_back({d, v});
    if (v > best + 1e-12) { best = v; bt = d; }
  }
  t.peak_day_offset = bt; t.v200_peak = best; t.peak_gain = best - t.v200_now;
  char b[400];
  snprintf(b, sizeof(b), "respuesta a la carga (FF1, sin calibrar): V200 prevista mañana %s m/s (última medida %s); sin carga, la más alta "
           "sería dentro de %d días (%s m/s, %s%s m/s). Modelo humano, no validado en caballos",
           es(t.v200_now, 2).c_str(), es(t.v200_last, 2).c_str(), t.peak_day_offset, es(t.v200_peak, 2).c_str(),
           t.peak_gain < 0 ? "−" : "+", es(std::fabs(t.peak_gain), 2).c_str());
  t.text = b;
  if (t.trimp_filled > 0) t.notes.push_back(std::to_string(t.trimp_filled) + " sesiones sin TRIMP rellenadas con la carga externa por la razón propia TRIMP/externa [I]");
  if (std::isfinite(t.r2) && t.r2 < 0.5) t.notes.push_back("ajuste débil (R² < 0,5): la V200 depende de más cosas que la carga");
  return t;
}

std::string training_fitness_fatigue_json(const FitnessFatigueStatus& t, const TrainingConfig& c) {
  const auto& P = c.ff;
  std::ostringstream o;
  o << "{\"regla\":\"FF1\",\"activo\":" << (t.enabled ? "true" : "false") << ",\"disponible\":" << (t.available ? "true" : "false")
    << ",\"estado\":" << q(t.state) << ",\"fuente_carga\":" << q(t.load_source) << ",\"v200_puntos\":" << t.points
    << ",\"dias_cubiertos\":" << t.span_days << ",\"sesiones_trimp_rellenadas\":" << t.trimp_filled
    << ",\"p0_m_s\":" << num(t.p0) << ",\"k1\":" << num(t.k1, 7) << ",\"k2\":" << num(t.k2, 7)
    << ",\"ee_k1\":" << num(t.se_k1, 7) << ",\"ee_k2\":" << num(t.se_k2, 7) << ",\"r2\":" << num(t.r2) << ",\"rmse_m_s\":" << num(t.rmse)
    << ",\"r_forma_fatiga\":" << num(t.corr_fg) << ",\"forma_hoy\":" << num(t.fitness_now, 3) << ",\"fatiga_hoy\":" << num(t.fatigue_now, 3)
    << ",\"efecto_neto_m_s\":" << num(t.net_now) << ",\"v200_prevista_m_s\":" << num(t.v200_now) << ",\"v200_ultima_m_s\":" << num(t.v200_last)
    << ",\"pico_sin_carga\":{\"dias\":" << (t.peak_day_offset >= 0 ? std::to_string(t.peak_day_offset) : "null")
    << ",\"v200_m_s\":" << num(t.v200_peak) << ",\"ganancia_m_s\":" << num(t.peak_gain) << "},\"proyeccion\":[";
  for (size_t i = 0; i < t.projection.size(); i++)
    o << (i ? "," : "") << "{\"dias\":" << t.projection[i].day_offset << ",\"v200_m_s\":" << num(t.projection[i].v200) << "}";
  o << "],\"serie\":[";
  for (size_t i = 0; i < t.series.size(); i++) {
    const FfPoint& p = t.series[i];
    o << (i ? "," : "") << "{\"fecha\":" << q(training_day_text(p.day)) << ",\"id\":" << q(p.id) << ",\"v200_m_s\":" << num(p.v200)
      << ",\"forma\":" << num(p.fitness, 3) << ",\"fatiga\":" << num(p.fatigue, 3) << ",\"ajustada_m_s\":" << num(p.fitted) << "}";
  }
  o << "],\"texto\":" << q(t.text) << ",\"notas\":[";
  for (size_t i = 0; i < t.notes.size(); i++) o << (i ? "," : "") << q(t.notes[i]);
  o << "],\"parametros\":{\"tau_forma_d\":" << num(P.tau_fitness_d) << ",\"tau_fatiga_d\":" << num(P.tau_fatigue_d)
    << ",\"dias_ajuste\":" << P.fit_days << ",\"dias_carga\":" << P.load_days << ",\"min_v200\":" << P.min_points
    << ",\"min_dias\":" << P.min_span_days << ",\"r_max\":" << num(P.max_corr) << ",\"horizonte_dias\":" << P.horizon_days
    << ",\"min_fraccion_trimp\":" << num(P.min_trimp_fraction) << ",\"fuente\":" << q(P.load_source)
    << ",\"etiquetas\":{\"modelo\":\"I-especie\",\"tau\":\"I-especie\",\"minimos\":\"I\",\"caballos\":\"NV\"}}"
    << ",\"evidencia\":" << q(EV_FF1)
    << ",\"nota\":\"informativo y sin calibrar; no cambia el estado ni el plan, y no es una predicción de carrera\"}";
  return o.str();
}

}  // namespace avoeq
