// SAT2 en la historia (TRAINING 1.33.0, KB 1.62.0, motor 2.0.0-dev75): saturación de la cincha (SAT1) por sesión y
// criterio de decisión del rango del acelerómetro de la cincha BETA.
//  - Por sesión: bloque SAT1 del análisis (trabajo_pista.cincha.saturacion_galope con «evaluada»): muestras de galope,
//    saturadas (≥ 7,9 g en algún eje bruto, BNO085 ±8 g [E]), tramos de galope, tramos con más del 0,1 % de muestras
//    saturadas («no fiables»), peor tramo y zancadas con el pico no fiable.
//  - Ventana de dias_ventana (60 d [I]) hasta la fecha de referencia. Sesión RÁPIDA si su v_max ≥ v_rapida (15 m/s [I],
//    el galope rápido del protocolo de campo §6 duovicies; en árabes [I-raza]).
//  - Por banda (rápidas / resto): % saturado conjunto = 100·Σ saturadas/Σ muestras; fracción de sesiones con algún tramo
//    no fiable y su límite superior de Wilson al 95 % (Wilson 1927 [E], método); peor tramo.
//  - Estado por las RÁPIDAS: SIN_DATOS (ninguna sesión con SAT1) | POCOS_DATOS (< min_rapidas, 3 [I]) | FRECUENTE
//    (fracción > frac_frecuente, «más de 1 de cada 3 trabajos» del protocolo [I]) | DESPRECIABLE (ningún tramo no fiable y
//    % conjunto < limite_tramo_pct) | OCASIONAL (el resto).
//  - FRECUENTE ⇒ sugerencia de hardware: los picos verticales de la cincha ±8 g no valen a esa velocidad; valorar ±16 g en
//    la cincha BETA (LSM6DSV16X), como los sensores de contraste de Parkes 2019 (±20 g en el sacro) y Fercher 2024 (±16 g).
// Indicador del SENSOR, nunca del caballo: INFO, sin calibrar, nunca cambia el estado ni es una predicción de lesiones.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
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

const char* const EV_SAT2 = "SAT2: SAT1 de cada sesión (BNO085/BNO080 ±8 g, hoja de datos Hillcrest rev 1.3 [E]; umbral 7,9 g y 0,1 % por tramo "
                            "[I]) llevado a la historia. Criterio del protocolo de campo del PROTOTIPO: más de 1 de cada 3 trabajos rápidos "
                            "(≥ 15 m/s) con algún tramo no fiable ⇒ valorar ±16 g en la cincha BETA [I]. Pico del tronco de PSI al galope en g "
                            "sin publicar [NV]; sensores de contraste ±20 g (Parkes 2019, sacro) y ±16 g (Fercher 2024, caña) [E, indirecto]. "
                            "Límite de Wilson al 95 % (Wilson 1927 [E], método). Indicador del sensor, no del caballo; sin calibrar";

void add(SatBand* b, const SessionSummary& s) {
  const RaceSummary& R = s.race;
  b->sessions++;
  b->samples += R.sat_gallop_n; b->saturated += R.sat_gallop_sat;
  b->runs += R.sat_runs; b->runs_bad += R.sat_runs_bad; b->clipped += R.sat_clipped;
  if (R.sat_runs_bad > 0) b->with_bad++;
  if (std::isfinite(R.sat_max_run_pct) && (!std::isfinite(b->worst_run_pct) || R.sat_max_run_pct > b->worst_run_pct)) b->worst_run_pct = R.sat_max_run_pct;
}

void finish(SatBand* b) {
  if (b->sessions <= 0) return;
  if (b->samples > 0) b->pooled_pct = 100.0 * (double)b->saturated / (double)b->samples;
  b->frac_bad = (double)b->with_bad / b->sessions;
  b->frac_bad_upper = training_wilson_upper(b->with_bad, b->sessions);
}

void band_json(std::ostringstream& o, const SatBand& b) {
  o << "{\"sesiones\":" << b.sessions << ",\"con_tramos_no_fiables\":" << b.with_bad << ",\"fraccion_no_fiable\":" << num(b.frac_bad, 4)
    << ",\"fraccion_no_fiable_max95\":" << num(b.frac_bad_upper, 4) << ",\"muestras_galope\":" << b.samples << ",\"saturadas_galope\":" << b.saturated
    << ",\"saturadas_pct\":" << num(b.pooled_pct, 4) << ",\"tramos_galope\":" << b.runs << ",\"tramos_no_fiables\":" << b.runs_bad
    << ",\"peor_tramo_pct\":" << num(b.worst_run_pct, 4) << ",\"zancadas_pico_no_fiable\":" << b.clipped << "}";
}

}  // namespace

// Límite superior del intervalo de Wilson (puntuación) de una proporción k/n. NaN si n ≤ 0.
double training_wilson_upper(int k, int n, double z) {
  if (n <= 0 || k < 0 || k > n) return NAN;
  const double p = (double)k / n, z2 = z * z, nn = (double)n;
  const double centre = p + z2 / (2 * nn);
  const double half = z * std::sqrt(p * (1 - p) / nn + z2 / (4 * nn * nn));
  return std::min(1.0, (centre + half) / (1 + z2 / nn));
}

SaturationTrendStatus training_saturation_trend(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  const auto& P = c.sat2;
  SaturationTrendStatus r; r.enabled = P.enabled;
  if (!P.enabled) { r.state = "SIN_DATOS"; r.text = "Desactivado por opción."; return r; }
  r.to_day = at; r.from_day = at - P.window_days + 1;
  std::map<std::string, SatSurface> surf;
  for (const auto& s : ok) {
    if (s.day > at) break;
    if (s.day < r.from_day || !s.race.present || !s.race.sat_eval || s.race.sat_gallop_n <= 0) continue;
    const bool fast = std::isfinite(s.race.vmax) && s.race.vmax >= P.v_fast_m_s - 1e-9;
    add(fast ? &r.fast : &r.slow, s);
    if (fast) {
      SatSurface& x = surf[s.surface];
      x.surface = s.surface; x.sessions++; if (s.race.sat_runs_bad > 0) x.with_bad++;
    }
    SatPoint p; p.id = s.id; p.surface = s.surface; p.day = s.day; p.vmax = s.race.vmax; p.fast = fast;
    p.pct = 100.0 * (double)s.race.sat_gallop_sat / (double)s.race.sat_gallop_n; p.max_run_pct = s.race.sat_max_run_pct;
    p.runs = s.race.sat_runs; p.runs_bad = s.race.sat_runs_bad; p.clipped = s.race.sat_clipped;
    r.series.push_back(p);
  }
  if ((int)r.series.size() > P.max_series) r.series.erase(r.series.begin(), r.series.end() - P.max_series);
  finish(&r.fast); finish(&r.slow);
  for (const auto& x : surf) r.surfaces.push_back(x.second);
  if (r.fast.sessions + r.slow.sessions == 0) {
    r.text = "Sin sesiones con la saturación de la cincha evaluada (SAT1) en los últimos " + std::to_string(P.window_days) + " d.";
    return r;
  }
  r.available = true;
  char b[420];
  if (r.fast.sessions < P.min_fast) {
    r.state = "POCOS_DATOS";
    snprintf(b, sizeof(b), "Saturación de la cincha: %d trabajos rápidos (v máx ≥ %s m/s) con SAT1 en %d d; hacen falta %d para decidir el rango del sensor.",
             r.fast.sessions, es(P.v_fast_m_s, 1).c_str(), P.window_days, P.min_fast);
    r.text = b;
    return r;
  }
  if (r.fast.frac_bad > P.frequent_frac + 1e-12) { r.state = "FRECUENTE"; r.suggest_16g = true; }
  else if (r.fast.with_bad == 0 && std::isfinite(r.fast.pooled_pct) && r.fast.pooled_pct < P.run_limit_pct) r.state = "DESPRECIABLE";
  else r.state = "OCASIONAL";
  snprintf(b, sizeof(b), "Saturación de la cincha: %d de %d trabajos rápidos con algún tramo de galope por encima del %s %% de muestras saturadas "
           "(hasta %s de cada 10 con el 95 %%); %s %% de las muestras de galope rápido saturadas. ",
           r.fast.with_bad, r.fast.sessions, es(P.run_limit_pct, 2).c_str(), es(10.0 * r.fast.frac_bad_upper, 1).c_str(), es(r.fast.pooled_pct, 3).c_str());
  r.text = b;
  if (r.state == "FRECUENTE") r.text += "Los picos verticales de la cincha ±8 g no valen a esa velocidad: valorar ±16 g en la cincha BETA (decisión de hardware). ";
  else if (r.state == "DESPRECIABLE") r.text += "El rango de ±8 g basta a estas velocidades. ";
  else r.text += "Saturación ocasional: los picos afectados ya salen marcados por SAT1. ";
  r.text += "Indicador del sensor, no del caballo; sin calibrar.";
  return r;
}

std::string training_saturation_trend_json(const SaturationTrendStatus& t, const TrainingConfig& c) {
  const auto& P = c.sat2;
  std::ostringstream o;
  o << "{\"regla\":\"SAT2\",\"activo\":" << (t.enabled ? "true" : "false") << ",\"disponible\":" << (t.available ? "true" : "false")
    << ",\"estado\":" << q(t.state) << ",\"nivel\":\"INFO\",\"cambia_estado\":false,\"validado\":false,\"indicador_del_sensor\":true"
    << ",\"sugerir_16g\":" << (t.suggest_16g ? "true" : "false");
  if (t.enabled) o << ",\"desde_dia\":" << t.from_day << ",\"hasta_dia\":" << t.to_day;
  else o << ",\"desde_dia\":null,\"hasta_dia\":null";
  o << ",\"rapidas\":"; band_json(o, t.fast);
  o << ",\"resto\":"; band_json(o, t.slow);
  o << ",\"por_superficie\":[";
  for (size_t i = 0; i < t.surfaces.size(); i++)
    o << (i ? "," : "") << "{\"superficie\":" << q(t.surfaces[i].surface) << ",\"rapidas\":" << t.surfaces[i].sessions
      << ",\"con_tramos_no_fiables\":" << t.surfaces[i].with_bad << "}";
  o << "],\"serie\":[";
  for (size_t i = 0; i < t.series.size(); i++) {
    const auto& p = t.series[i];
    o << (i ? "," : "") << "{\"id\":" << q(p.id) << ",\"dia\":" << p.day << ",\"superficie\":" << q(p.surface) << ",\"v_max\":" << num(p.vmax, 2)
      << ",\"rapida\":" << (p.fast ? "true" : "false") << ",\"saturadas_pct\":" << num(p.pct, 4) << ",\"peor_tramo_pct\":" << num(p.max_run_pct, 4)
      << ",\"tramos_galope\":" << p.runs << ",\"tramos_no_fiables\":" << p.runs_bad << ",\"zancadas_pico_no_fiable\":" << p.clipped << "}";
  }
  o << "],\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"v_rapida_m_s\":" << num(P.v_fast_m_s, 2) << ",\"min_rapidas\":" << P.min_fast
    << ",\"frac_frecuente\":" << num(P.frequent_frac, 4) << ",\"limite_tramo_pct\":" << num(P.run_limit_pct, 3) << ",\"max_serie\":" << P.max_series
    << ",\"etiquetas\":{\"fondo_escala_8g\":\"E\",\"dias_ventana\":\"I\",\"v_rapida_m_s\":\"I (I-raza en árabes)\",\"min_rapidas\":\"I\",\"frac_frecuente\":\"I\","
       "\"limite_tramo_pct\":\"I\",\"wilson_95\":\"E (método)\"},\"calibrado\":false}"
    << ",\"evidencia\":" << q(EV_SAT2) << ",\"texto\":" << q(t.text) << "}";
  return o.str();
}

}  // namespace avoeq
