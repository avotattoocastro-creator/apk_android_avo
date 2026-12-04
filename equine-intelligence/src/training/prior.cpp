// Prior poblacional ES1 y ES3 en la historia (TRAINING 1.13.0, KB 1.40.0, motor 2.0.0-dev49).
//  ES1  referencia de la población ESTRATIFICADA POR RAZA Y EDAD, no por sexo: PSI 2 / 3 / 4+ años y árabes 3 / 4 / 5+
//       (los árabes maduran ≈ 1 año después: Sobczyńska 2010 [E-r], QREC 2025–26 [OFICIAL]; edad pico PSI 4,45 años,
//       Gramm & Marksteiner 2010 [E]). Con la media propia de la V200 (x̄ de n sesiones del mismo método, MV1), el ruido
//       dentro del caballo σ (TE de V200: propio RB1 o TE2) y el prior (μ_pop, τ) del estrato:
//         μ* = (n·x̄/σ² + μ_pop/τ²) / (n/σ² + 1/τ²)            (Efron & Morris 1975 [E]; kb_shrink_mean)
//         peso propio w = (n/σ²) / (n/σ² + 1/τ²);  n½ = σ²/τ² (sesiones con las que el dato propio pesa el 50 %)
//         z = (x̄ − μ_pop) / √(τ² + σ²/n);  percentil = 100·Φ(z)
//       En PSI de 2 años y árabes de 3, τ² × 1,5–2 (por defecto 2): la V200 sube ≈ +11 % en 5 meses (Kobayashi 2000
//       [E-r]) y el prior debe contraer menos [I]. Prior por defecto SOLO para PSI_2 (Kobayashi 2000: 623 ± 55 →
//       691 ± 64 m/min; μ 10,95 m/s, DE agrupada 0,995 m/s [E-r]; con n ≈ 112 el ± solo puede ser DE [I]). Los demás
//       estratos, con la media y DE de la cuadra («prior_poblacional.estratos»).
//  ES3  FC máxima de la población común, sin sexo: μ 220 lpm (215–226: Massie 2024 [E], Mukai 2007 [E-r]) y DE entre
//       caballos ≈ 8 lpm [E-r/I], siempre «no propia». La FC pico máxima propia se sitúa frente a ella: > μ + 3·DE =
//       posible artefacto del ECG (revisar); < μ − 2,5·DE con ≥ N trabajos rápidos = quizá no alcanzó su máxima [I].
// Todo SIN CALIBRAR [I]: descriptivo, nivel INFO, nunca cambia el estado del caballo ni el umbral de A9. El sexo NO se
// usa (ES2 sigue PROPUESTA). No es una predicción de lesiones.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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
int year_of(long day) { return std::atoi(training_day_text(day).substr(0, 4).c_str()); }
double phi(double z) { return 0.5 * std::erfc(-z / std::sqrt(2.0)); }
bool usable_ecg(const SessionSummary& s) {
  return s.cardio.present && s.cardio.quality != "NO_UTILIZABLE" && s.cardio.quality != "POBRE";
}
bool fast_session(const SessionSummary& s, const KbRuleConfig& kc) {
  return s.race.present && ((std::isfinite(s.race.kb_gallop_m) && s.race.kb_gallop_m >= kc.gallop_session_min_m) || s.race.fast_efforts > 0);
}

const char* const EV_ES1 = "ES1 [E/E-r/I]: prior por raza y edad, no por sexo (edad pico PSI 4,45 años, Gramm & Marksteiner 2010 [E]; "
                           "árabes ≈ 1 año más tarde, Sobczyńska 2010 [E-r] y QREC 2025–26 [OFICIAL]); PSI de 2 años: V200 623 ± 55 → "
                           "691 ± 64 m/min en 5 meses (Kobayashi 2000 [E-r], resumen); contracción de Efron & Morris 1975 [E]; "
                           "factor de τ² en jóvenes y cortes de percentil [I]";
const char* const EV_ES3 = "ES3 [E/E-r/I]: FC máxima común sin sexo 215–226 lpm (Massie 2024: 221 ± 8 → 226 ± 7 lpm en potros de 2 años, "
                           "sin efecto del sexo [E]; Mukai 2007: 213,6 ± 1,7 EE, n 23 ⇒ DE ≈ 8,2 [E-r, cálculo]); μ 220 y DE 8 [I]; "
                           "cortes de 3 y 2,5 DE [I]";

}  // namespace

std::string training_prior_stratum(const std::string& breed, int age) {
  if (age < 0) return "";
  if (breed == "PSI") return age <= 2 ? "PSI_2" : age == 3 ? "PSI_3" : "PSI_4_MAS";
  if (breed == "ARABE") return age <= 3 ? "ARABE_3" : age == 4 ? "ARABE_4" : "ARABE_5_MAS";
  return "";
}

PriorStatus training_population_prior(const std::vector<SessionSummary>& ok, long at, const TypicalErrorStatus& te, const TrainingConfig& c) {
  const auto& P = c.prior;
  PriorStatus p;
  p.enabled = P.enabled;
  if (!P.enabled) return p;
  char b[480];
  // raza: opción o la última de trabajo_pista; edad: la del planificador (fecha de nacimiento o edad de carreras)
  if (!P.breed.empty()) { p.breed = P.breed; p.breed_origin = "OPCION"; }
  else for (const auto& s : ok) if (s.day <= at && s.race.present && !s.race.breed.empty()) { p.breed = s.race.breed; p.breed_origin = "SESIONES"; }
  if (c.planner.has_birth) { p.age_years = year_of(at) - year_of(c.planner.birth_day); p.age_origin = "FECHA_NACIMIENTO"; }
  else if (c.planner.age_years >= 0) { p.age_years = c.planner.age_years; p.age_origin = "EDAD_ANOS"; }
  p.stratum = training_prior_stratum(p.breed, p.age_years);
  p.young = p.stratum == "PSI_2" || p.stratum == "ARABE_3";
  if (p.stratum.empty()) {
    if (p.age_years < 0) p.notes.push_back("sin edad del caballo (opción fecha_nacimiento o edad_anos): no se elige el estrato de la población");
    if (p.breed.empty() || (p.breed != "PSI" && p.breed != "ARABE"))
      p.notes.push_back("raza desconocida o GENERICO: la población de referencia solo existe para PSI y árabes de carreras");
  }

  // ---- ES1: V200 ----
  PriorV200& v = p.v200;
  long li = -1;
  for (size_t i = 0; i < ok.size(); i++) {
    if (ok[i].day > at) break;
    const auto& z = ok[i];
    if (usable_ecg(z) && std::isfinite(z.cardio.v200) && z.cardio.v200 > 0 && !z.cardio.v200_method.empty()) li = (long)i;
  }
  if (li < 0) v.reason = "ninguna V200 con ECG utilizable";
  else {
    const SessionSummary& L = ok[li];
    v.method = L.cardio.v200_method; v.last_id = L.id; v.last_day = L.day;
    double sum = 0; std::vector<double> xs;
    for (size_t i = 0; i <= (size_t)li; i++) {
      const auto& z = ok[i];
      if (!usable_ecg(z) || !std::isfinite(z.cardio.v200) || !(z.cardio.v200 > 0) || z.cardio.v200_method != v.method) continue;
      if (L.day - z.day > P.window_days) continue;
      xs.push_back(z.cardio.v200); sum += z.cardio.v200;
    }
    v.n = (int)xs.size();
    v.own_mean = sum / v.n;
    if (v.n >= 2) {
      double ss = 0; for (double x : xs) ss += (x - v.own_mean) * (x - v.own_mean);
      v.own_sd = std::sqrt(ss / (v.n - 1));
    }
    // σ dentro del caballo: TE de V200 de la historia (propio o TE2) si es del mismo método; si no, el 3 % por defecto
    for (const auto& m : te.metrics)
      if (m.metric == "V200" && m.method == v.method && std::isfinite(m.te_pct_used) && m.origin != "SIN_TE") {
        v.sigma = m.te_pct_used / 100.0 * v.own_mean; v.sigma_origin = m.origin;
      }
    if (!std::isfinite(v.sigma)) { v.sigma = c.kb.v200_te_pct / 100.0 * v.own_mean; v.sigma_origin = "POR_DEFECTO_V200_TE"; }
    v.available = true;
    const TrainingConfig::PriorStratum* st = nullptr;
    for (const auto& s : P.strata) if (s.stratum == p.stratum && s.metric == "V200" && std::isfinite(s.mean) && s.sd > 0) st = &s;
    if (p.stratum.empty()) v.reason = "sin estrato (raza o edad desconocidas): solo la media propia";
    else if (!st) {
      snprintf(b, sizeof(b), "sin prior de V200 para %s: configurar prior_poblacional.estratos con la media y la DE de la cuadra "
               "(solo hay referencia publicada para PSI de 2 años)", p.stratum.c_str());
      v.reason = b;
    } else {
      v.has_prior = true;
      v.mu_pop = st->mean; v.sd_pop = st->sd;
      double tau2 = st->sd * st->sd * (p.young ? P.young_tau2_factor : 1.0);
      v.tau = std::sqrt(tau2);
      v.prior_method = st->method; v.prior_label = st->label; v.prior_source = st->source;
      v.same_method = !st->method.empty() && st->method == v.method;
      double s2 = v.sigma * v.sigma;
      v.shrunk = kb_shrink_mean(v.n, v.own_mean, s2, v.mu_pop, tau2);
      double wp = v.n / s2, wq = 1.0 / tau2;
      v.own_weight = wp / (wp + wq);
      v.n_half = s2 / tau2;
      v.z = (v.own_mean - v.mu_pop) / std::sqrt(tau2 + s2 / v.n);
      v.percentile = 100.0 * phi(v.z);
      v.position = v.percentile < P.low_pct ? "BAJA" : v.percentile > P.high_pct ? "ALTA" : "DENTRO";
      snprintf(b, sizeof(b), "V200 media propia %.2f m/s (n %d, %s) en el percentil %.0f de la referencia %s (%.2f ± %.2f m/s, %s); "
               "línea base contraída %.2f m/s (peso propio %.0f %%); sin calibrar, no cambia A9",
               v.own_mean, v.n, v.method.c_str(), v.percentile, p.stratum.c_str(), v.mu_pop, v.tau, st->source.c_str(), v.shrunk, 100.0 * v.own_weight);
      p.notes.push_back(b);
      if (!v.same_method)
        p.notes.push_back("el prior de V200 viene de otro método (" + (st->method.empty() ? std::string("sin método") : st->method) + ", frente a " + v.method +
                          "): la posición frente a la población es solo orientativa (MV1)");
      if (p.young) p.notes.push_back("caballo joven (" + p.stratum + "): la V200 sube con la preparación; τ² ampliado para contraer menos (ES1)");
    }
  }

  // ---- ES3: FC máxima común ----
  PriorHrMax& h = p.hrmax;
  for (const auto& s : ok) {
    if (s.day > at || !usable_ecg(s) || !std::isfinite(s.cardio.hr_peak) || !(s.cardio.hr_peak > 0)) continue;
    h.sessions++;
    if (fast_session(s, c.kb)) h.fast_sessions++;
    if (!std::isfinite(h.own_max) || s.cardio.hr_peak > h.own_max) { h.own_max = s.cardio.hr_peak; h.own_id = s.id; h.own_day = s.day; }
  }
  h.low = P.hr_max_mean - P.hr_max_low_sd * P.hr_max_sd;
  h.high = P.hr_max_mean + P.hr_max_high_sd * P.hr_max_sd;
  if (h.sessions == 0) h.position = "SIN_DATOS";
  else {
    h.available = true;
    h.z = (h.own_max - P.hr_max_mean) / P.hr_max_sd;
    h.percentile = 100.0 * phi(h.z);
    if (h.own_max > h.high) {
      h.position = "POR_ENCIMA_DE_LO_PLAUSIBLE";
      snprintf(b, sizeof(b), "FC pico de %.0f lpm (%s) por encima de %.0f lpm (μ + %.1f·DE de la población): revisar posible artefacto del ECG "
               "antes de usarla como FC máxima; sin calibrar", h.own_max, training_day_text(h.own_day).c_str(), h.high, P.hr_max_high_sd);
      p.notes.push_back(b);
    } else if (h.own_max < h.low && h.fast_sessions >= c.cg.hr_max_min_sessions) {
      h.position = "POR_DEBAJO";
      snprintf(b, sizeof(b), "FC pico máxima de %.0f lpm en %d trabajos rápidos, por debajo de %.0f lpm: quizá aún no ha alcanzado su FC máxima "
               "(la FC máxima por defecto puede exagerar el TRIMP); sin calibrar", h.own_max, h.fast_sessions, h.low);
      p.notes.push_back(b);
    } else h.position = h.own_max < h.low ? "BAJA_POCOS_RAPIDOS" : "DENTRO";
  }
  return p;
}

std::string training_population_prior_json(const PriorStatus& p, const TrainingConfig& c) {
  const auto& P = c.prior;
  std::ostringstream o;
  auto opt_int = [](int x) { return x < 0 ? std::string("null") : std::to_string(x); };
  o << "{\"algoritmo\":\"AVO_POPULATION_PRIOR_V1\",\"reglas\":[\"ES1\",\"ES3\"],\"activo\":" << (P.enabled ? "true" : "false")
    << ",\"nivel\":\"INFO\",\"validado\":false,\"cambia_estado\":false,\"usa_sexo\":false"
    << ",\"raza\":" << q(p.breed) << ",\"raza_origen\":" << q(p.breed_origin) << ",\"edad_anos\":" << opt_int(p.age_years)
    << ",\"edad_origen\":" << q(p.age_origin) << ",\"estrato\":" << q(p.stratum) << ",\"joven\":" << (p.young ? "true" : "false")
    << ",\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"factor_tau2_jovenes\":" << num(P.young_tau2_factor)
    << ",\"fcmax_media\":" << num(P.hr_max_mean) << ",\"fcmax_de\":" << num(P.hr_max_sd) << ",\"fcmax_alta_de\":" << num(P.hr_max_high_sd)
    << ",\"fcmax_baja_de\":" << num(P.hr_max_low_sd) << ",\"percentil_bajo\":" << num(P.low_pct) << ",\"percentil_alto\":" << num(P.high_pct)
    << ",\"estratos\":[";
  for (size_t i = 0; i < P.strata.size(); i++) {
    const auto& s = P.strata[i];
    o << (i ? "," : "") << "{\"estrato\":" << q(s.stratum) << ",\"metrica\":" << q(s.metric) << ",\"media\":" << num(s.mean, 3)
      << ",\"de\":" << num(s.sd, 3) << ",\"metodo\":" << q(s.method) << ",\"etiqueta\":" << q(s.label) << ",\"fuente\":" << q(s.source) << "}";
  }
  o << "],\"etiquetas\":{\"formula_contraccion\":\"E\",\"estratos_raza_edad\":\"E/E-r/I\",\"prior_psi_2\":\"E-r\",\"factor_tau2_jovenes\":\"I\","
       "\"dias_ventana\":\"I\",\"percentiles\":\"I\",\"fcmax_media\":\"E/E-r/I\",\"fcmax_de\":\"E-r/I\",\"fcmax_cortes\":\"I\"}}";
  const PriorV200& v = p.v200;
  o << ",\"v200\":{\"disponible\":" << (v.available ? "true" : "false") << ",\"motivo\":" << q(v.reason) << ",\"metodo\":" << q(v.method)
    << ",\"ultima\":" << (v.last_day < 0 ? std::string("null") : "{\"fecha\":" + q(training_day_text(v.last_day)) + ",\"sesion\":" + q(v.last_id) + "}")
    << ",\"n\":" << v.n << ",\"media_propia\":" << num(v.own_mean, 3) << ",\"de_propia\":" << num(v.own_sd, 3)
    << ",\"sigma_dentro\":" << num(v.sigma, 4) << ",\"sigma_origen\":" << q(v.sigma_origin) << ",\"prior\":";
  if (!v.has_prior) o << "null";
  else o << "{\"media\":" << num(v.mu_pop, 3) << ",\"de\":" << num(v.sd_pop, 3) << ",\"tau\":" << num(v.tau, 4) << ",\"metodo\":" << q(v.prior_method)
         << ",\"mismo_metodo\":" << (v.same_method ? "true" : "false") << ",\"etiqueta\":" << q(v.prior_label) << ",\"fuente\":" << q(v.prior_source) << "}";
  o << ",\"linea_base_contraida\":" << num(v.shrunk, 3) << ",\"peso_propio\":" << num(v.own_weight, 4) << ",\"sesiones_peso_50\":" << num(v.n_half, 3)
    << ",\"z\":" << num(v.z, 3) << ",\"percentil\":" << num(v.percentile, 1) << ",\"posicion\":" << q(v.position)
    << ",\"etiqueta\":" << q(v.has_prior ? "E-r/I (sin calibrar)" : "I") << "}";
  const PriorHrMax& h = p.hrmax;
  o << ",\"fcmax\":{\"disponible\":" << (h.available ? "true" : "false") << ",\"poblacion\":{\"media\":" << num(P.hr_max_mean, 1)
    << ",\"de\":" << num(P.hr_max_sd, 1) << ",\"no_propia\":true,\"etiqueta\":\"E-r/I\"},\"sesiones\":" << h.sessions
    << ",\"trabajos_rapidos\":" << h.fast_sessions << ",\"pico_propio\":" << num(h.own_max, 1)
    << ",\"pico_fecha\":" << (h.own_day < 0 ? std::string("null") : q(training_day_text(h.own_day))) << ",\"pico_sesion\":" << q(h.own_id)
    << ",\"z\":" << num(h.z, 3) << ",\"percentil\":" << num(h.percentile, 1) << ",\"limite_bajo\":" << num(h.low, 1) << ",\"limite_alto\":" << num(h.high, 1)
    << ",\"posicion\":" << q(h.position) << ",\"etiqueta\":\"I (sin calibrar)\"}";
  o << ",\"notas\":[";
  for (size_t i = 0; i < p.notes.size(); i++) o << (i ? "," : "") << q(p.notes[i]);
  o << "],\"evidencia\":[" << q(EV_ES1) << "," << q(EV_ES3) << "]"
    << ",\"nota\":\"referencia de la población por raza y edad sin calibrar: sitúa a este caballo frente a otros de su edad y estabiliza "
       "la línea base cuando hay pocas sesiones; no usa el sexo, no sube el estado del caballo ni es una predicción de lesiones\"}";
  return o.str();
}

}  // namespace avoeq
