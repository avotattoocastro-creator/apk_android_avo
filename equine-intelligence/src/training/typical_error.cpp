// Error típico PROPIO y repetibilidad en la historia (TRAINING 1.10.0, KB 1.37.0, motor 2.0.0-dev46).
//  RB1  el TE propio de cada métrica se calcula en BLOQUES de ≥ 3 sesiones comparables con ≤ 7 d entre ellas (y ≤ 21 d
//       de principio a fin), con temperatura anotada en las métricas de FC y |ΔT| ≤ 5 °C dentro del bloque; fuera de
//       los bloques el TE es «no propio» (diseño de Poinsard 2026 [E-r], trotones [I-raza]; cortes [I]).
//       TE = DE intra-bloque agrupada: s² = Σ_b Σ_k (ln x − media_b)² / Σ_b (n_b − 1); TE % = 100·(e^s − 1)
//       (Hopkins 2000 [E], log para expresarlo como CV); también en unidades: DE intra-bloque agrupada de x.
//       Cambio mínimo detectable al 95 %: CMD = 1,96·√2·TE (Poinsard 2026 [E]).
//  TE2  TE por defecto de V200/VHRmax: 3 % (opción te_v200_pct) en sesiones estandarizadas (superficie, jinete y
//       temperatura anotados y meseta tras calentamiento suficiente, WU1) y 4,5 % en las demás [E-r/I].
//  MV1  el TE de V200/VHRmax solo se calcula dentro del mismo método (CRUCE_200_10S, REGRESION…) [E métodos / I].
// En A9 se usa el TE propio de los bloques de la LÍNEA BASE (sin las 3 sesiones evaluadas, para no confundir la caída con
// ruido); si no hay, el de TE2. Para A7 y A8 solo se informa si su umbral fijo queda dentro del ruido propio.
// Todo SIN CALIBRAR [I]: descriptivo, nivel INFO, nunca cambia el estado del caballo. No es una predicción de lesiones.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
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
std::string session_kind(const SessionSummary& s) { return s.counts_as_race() ? "CARRERA_O_TRIAL" : "TRABAJO"; }

const double MDC_K = 1.96 * 1.4142135623730951;   // 1,96·√2

const char* const EV_RB1 = "RB1 [E-r/I-raza/I]: bloques de ≥ 3 sesiones con ≤ 7 d entre ellas y temperatura registrada (Poinsard 2026, "
                           "18 trotones, 36 bloques, 126 sesiones); TE = DE intra-bloque agrupada en escala log (Hopkins 2000 [E]); "
                           "CMD95 = 1,96·√2·TE (Poinsard 2026 [E]); duración máxima del bloque 21 d y TE mínimo 1 % [I]";
const char* const EV_TE2 = "TE2 [E-r/I]: TE de V200 por defecto 3 % con condiciones estandarizadas (diferencias ≤ 2 % entre días, "
                           "Vermeulen & Evans 2006; < 5 % en cinta, Seeherman & Morris 1990) y 4,5 % sin estandarizar (4–5 %) [I]";

}  // namespace

TeEstimate training_te_blocks(const std::vector<TePoint>& pts, bool fc, const TrainingConfig& c) {
  const auto& P = c.te;
  TeEstimate e;
  std::vector<TePoint> v;
  for (const auto& p : pts) {
    if (!std::isfinite(p.value) || !(p.value > 0)) continue;
    if (fc && P.require_temperature && !std::isfinite(p.temp_c)) { e.no_temp++; continue; }
    v.push_back(p);
  }
  std::stable_sort(v.begin(), v.end(), [](const TePoint& a, const TePoint& b) { return a.day < b.day; });
  double ss_log = 0, ss_raw = 0;
  auto close = [&](const std::vector<TePoint>& b) {
    if ((int)b.size() < P.block_min_sessions) return;
    double ml = 0, mr = 0;
    for (const auto& p : b) { ml += std::log(p.value); mr += p.value; }
    ml /= (double)b.size(); mr /= (double)b.size();
    double sl = 0, sr = 0;
    for (const auto& p : b) { sl += (std::log(p.value) - ml) * (std::log(p.value) - ml); sr += (p.value - mr) * (p.value - mr); }
    ss_log += sl; ss_raw += sr;
    int df = (int)b.size() - 1;
    e.df += df; e.blocks++; e.sessions += (int)b.size();
    TeBlock t; t.from = b.front().day; t.to = b.back().day; t.n = (int)b.size(); t.mean = mr;
    t.cv_pct = 100.0 * (std::exp(std::sqrt(sl / df)) - 1.0);
    e.detail.push_back(t);
  };
  std::vector<TePoint> cur;
  for (const auto& p : v) {
    bool split = !cur.empty() && (p.day - cur.back().day > P.block_gap_days || p.day - cur.front().day > P.block_max_span_days ||
                                  (fc && std::isfinite(p.temp_c) && std::isfinite(cur.front().temp_c) &&
                                   std::fabs(p.temp_c - cur.front().temp_c) > P.block_temp_match_c));
    if (split) { close(cur); cur.clear(); }
    cur.push_back(p);
  }
  close(cur);
  if (e.df >= std::max(1, P.min_df)) {
    e.own = true;
    e.te_pct = 100.0 * (std::exp(std::sqrt(ss_log / e.df)) - 1.0);
    e.te_abs = std::sqrt(ss_raw / e.df);
  }
  return e;
}

bool training_te2_standardized(const SessionSummary& s) {
  return !s.surface.empty() && !s.rider.empty() && std::isfinite(s.temperature_c) && s.cardio.v200_warmup_ok;
}

TypicalErrorStatus training_typical_error(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  TypicalErrorStatus t;
  const auto& P = c.te;
  if (!P.enabled) { t.reason = "desactivado por opción"; return t; }
  auto band_of = [](const SessionSummary& z) { return z.beach_band; };
  struct M {
    const char* id; const char* unit; bool fc; int dec;
    std::function<double(const SessionSummary&)> get;
    std::function<std::string(const SessionSummary&)> method;   // MV1 (solo V200/VHRmax)
    bool te2; const char* fixed_rule; double fixed;
    // RB1-CF (TRAINING 1.32.0): condición extra de comparabilidad (z frente a la última s); vacía = ninguna
    std::function<bool(const SessionSummary&, const SessionSummary&)> extra;
  };
  // τ y THR100 solo con la misma vuelta a la calma (WU4) y calentamiento ±warmup_match_pct (WU3); tramo fijo con |Δv| ≤ fw_speed_match
  auto same_recovery = [&c](const SessionSummary& z, const SessionSummary& s) {
    if (z.cardio.cooldown_class.empty() || z.cardio.cooldown_class != s.cardio.cooldown_class) return false;
    double r = s.cardio.warmup_m, o = z.cardio.warmup_m;
    if (c.hrkin.warmup_match_pct > 0 && std::isfinite(r) && std::isfinite(o) && r > 0 && std::fabs(o - r) > c.hrkin.warmup_match_pct / 100.0 * r) return false;
    return true;
  };
  auto same_fw_speed = [&c](const SessionSummary& z, const SessionSummary& s) {
    return std::isfinite(z.cardio.fw_speed) && std::isfinite(s.cardio.fw_speed) && std::fabs(z.cardio.fw_speed - s.cardio.fw_speed) <= c.hrkin.fw_speed_match_m_s;
  };
  auto none = [](const SessionSummary&) { return std::string(); };
  const M ms[] = {
    {"V200", "m/s", true, 2, [](const SessionSummary& z) { return z.cardio.present ? z.cardio.v200 : NAN; },
     [](const SessionSummary& z) { return z.cardio.v200_method; }, true, "", NAN, nullptr},
    {"VHRMAX", "m/s", true, 2, [](const SessionSummary& z) { return z.cardio.present ? z.cardio.vhrmax : NAN; },
     [](const SessionSummary& z) { return z.cardio.vhrmax_method; }, true, "", NAN, nullptr},
    {"V150", "m/s", true, 2, [](const SessionSummary& z) { return z.cardio.present ? z.cardio.v150 : NAN; }, none, false, "", NAN, nullptr},   // CC1
    {"RECUPERACION_FC_1MIN", "lpm", true, 1, [](const SessionSummary& z) { return z.cardio.present ? z.cardio.recovery_hr[0] : NAN; }, none, false, "", NAN, nullptr},
    {"TAU_RECUPERACION", "s", true, 0, [](const SessionSummary& z) { return z.cardio.present ? z.cardio.tau_s : NAN; }, none, false, "", NAN, same_recovery},   // RB1-CF
    {"THR100", "s", true, 0, [](const SessionSummary& z) { return z.cardio.present ? z.cardio.thr100_s : NAN; }, none, false, "", NAN, same_recovery},
    {"FC_TRAMO_FIJO", "lpm", true, 1, [](const SessionSummary& z) { return z.cardio.present ? z.cardio.fw_hr : NAN; }, none, false, "", NAN, same_fw_speed},
    {"ZANCADA_V_REF_1", "m", false, 3, [](const SessionSummary& z) { return z.race.present ? z.race.sl_ref[0] : NAN; }, none, false, "A7", c.kb.stride_drop_m, nullptr},
    {"V_ULTIMOS_600M", "m/s", false, 2, [](const SessionSummary& z) { return z.race.present ? z.race.v_last_600 : NAN; }, none, false, "A8", c.kb.final_speed_drop, nullptr},
    {"V_ULTIMOS_200M", "m/s", false, 2, [](const SessionSummary& z) { return z.race.present ? z.race.vf_v_last_200 : NAN; }, none, false, "", NAN, nullptr},
  };
  bool any = false;
  char b[520];
  for (const auto& m : ms) {
    long li = -1;
    for (size_t i = 0; i < ok.size(); i++) {
      if (ok[i].day > at) break;
      double x = m.get(ok[i]);
      if (std::isfinite(x) && x > 0 && (!m.te2 || !m.method(ok[i]).empty())) li = (long)i;
    }
    if (li < 0) continue;
    any = true;
    const SessionSummary& s = ok[li];
    TeMetric r; r.metric = m.id; r.unit = m.unit; r.group = m.fc ? "FC" : "MECANICA";
    r.method = m.method(s); r.surface = s.surface; r.band = band_of(s); r.going = training_going_stratum(s.going);
    r.kind = m.fc ? "" : session_kind(s); r.last_id = s.id; r.last_day = s.day; r.last = m.get(s);
    // comparables: misma superficie, franja y método (MV1); las mecánicas además el mismo tipo de sesión; condiciones
    // (TC2/TC3 en FC, PC2/GO1 en mecánica) con training_comparables
    std::vector<size_t> idx = training_comparables(ok, (size_t)li, m.fc ? CondUse::FC : CondUse::MECANICA, [&](const SessionSummary& z) {
      double x = m.get(z);
      if (!std::isfinite(x) || !(x > 0)) return false;
      if (z.surface != s.surface || z.beach_band != s.beach_band || m.method(z) != m.method(s)) return false;
      if (!m.fc && z.counts_as_race() != s.counts_as_race()) return false;
      if (m.extra && !m.extra(z, s)) return false;
      return z.day <= s.day && s.day - z.day <= P.window_days; }, c, 0, nullptr);
    std::vector<TePoint> pts;
    for (size_t j : idx) { TePoint p; p.day = ok[j].day; p.value = m.get(ok[j]); p.temp_c = ok[j].temperature_c; pts.push_back(p); }
    r.comparables = (int)pts.size();
    r.est = training_te_blocks(pts, m.fc, c);
    if (r.est.own) {
      r.origin = "PROPIO";
      r.te_pct_used = std::max(r.est.te_pct, P.floor_pct);
      r.te_abs_used = std::max(r.est.te_abs, P.floor_pct / 100.0 * r.last);
    } else if (m.te2) {
      bool st = training_te2_standardized(s);
      r.origin = st ? "POR_DEFECTO_TE2_ESTANDAR" : "POR_DEFECTO_TE2_NO_ESTANDAR";
      r.te_pct_used = st ? c.kb.v200_te_pct : P.nonstd_pct;
      r.te_abs_used = r.te_pct_used / 100.0 * r.last;
    } else r.origin = "SIN_TE";
    if (std::isfinite(r.te_pct_used)) { r.mdc_pct = MDC_K * r.te_pct_used; r.mdc_abs = MDC_K * r.te_abs_used; }
    if (r.est.own) r.mdc_own_abs = MDC_K * r.est.te_abs;
    if (m.fixed_rule[0] && std::isfinite(m.fixed)) {
      r.fixed_rule = m.fixed_rule; r.fixed_threshold = m.fixed;
      if (r.origin == "PROPIO") {
        // se compara con el TE propio sin el mínimo del 1 % (el mínimo solo protege el umbral de A9)
        double own_mdc = r.mdc_own_abs;
        r.fixed_class = m.fixed >= own_mdc ? "POR_ENCIMA_DEL_RUIDO" : "DENTRO_DEL_RUIDO";
        if (r.fixed_class == "DENTRO_DEL_RUIDO") {
          snprintf(b, sizeof(b), "%s: el umbral fijo de %s (%s %s) es menor que el cambio mínimo detectable propio (%s %s, TE %s %%): "
                   "parte de sus avisos puede ser ruido de medida de este caballo; sin calibrar, no cambia el umbral", m.id, m.fixed_rule,
                   num(m.fixed, m.dec).c_str(), m.unit, num(own_mdc, m.dec).c_str(), m.unit, num(r.est.te_pct, 1).c_str());
          t.notes.push_back(b);
        }
      }
    }
    if (!r.est.own) {
      snprintf(b, sizeof(b), "%s: sin TE propio (%d bloques válidos, %d sesiones comparables%s); hacen falta ≥ %d sesiones comparables con ≤ %d d "
               "entre ellas%s", m.id, r.est.blocks, r.comparables,
               r.est.no_temp ? (", " + std::to_string(r.est.no_temp) + " sin temperatura").c_str() : "", P.block_min_sessions, P.block_gap_days,
               m.fc && P.require_temperature ? " y la temperatura anotada en la ficha de campo" : "");
      t.notes.push_back(b);
    }
    // detalle: solo los bloques recientes
    std::vector<TeBlock> keep;
    for (const auto& k : r.est.detail) if (at - k.to <= P.series_days) keep.push_back(k);
    r.est.detail = keep;
    t.metrics.push_back(r);
  }
  t.available = any;
  if (!any) t.reason = "ninguna sesión con V200, VHRmax, recuperación de la FC, τ, THR100, tramo fijo, zancada o velocidad final";
  return t;
}

std::string training_typical_error_json(const TypicalErrorStatus& t, const TrainingConfig& c) {
  const auto& P = c.te;
  std::ostringstream o;
  o << "{\"algoritmo\":\"AVO_TYPICAL_ERROR_V1\",\"reglas\":[\"RB1\",\"TE2\",\"MV1\"],\"disponible\":" << (t.available ? "true" : "false")
    << ",\"activo\":" << (P.enabled ? "true" : "false") << ",\"nivel\":\"INFO\",\"validado\":false,\"cambia_estado\":false,\"motivo\":" << q(t.reason)
    << ",\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"dias_entre_sesiones_bloque\":" << P.block_gap_days
    << ",\"min_sesiones_bloque\":" << P.block_min_sessions << ",\"dias_max_bloque\":" << P.block_max_span_days
    << ",\"exigir_temperatura\":" << (P.require_temperature ? "true" : "false") << ",\"temperatura_bloque_c\":" << num(P.block_temp_match_c)
    << ",\"min_gl\":" << P.min_df << ",\"te_minimo_pct\":" << num(P.floor_pct) << ",\"te2_estandar_pct\":" << num(c.kb.v200_te_pct)
    << ",\"te2_no_estandar_pct\":" << num(P.nonstd_pct) << ",\"usar_en_a9\":" << (P.use_in_a9 ? "true" : "false") << ",\"dias_serie\":" << P.series_days
    << ",\"etiquetas\":{\"formula_te\":\"E\",\"formula_cmd95\":\"E\",\"dias_entre_sesiones_bloque\":\"E-r/I-raza\",\"min_sesiones_bloque\":\"E-r/I\","
       "\"dias_max_bloque\":\"I\",\"exigir_temperatura\":\"E-r/I\",\"temperatura_bloque_c\":\"I\",\"min_gl\":\"I\",\"te_minimo_pct\":\"I\","
       "\"te2_estandar_pct\":\"E-r/I\",\"te2_no_estandar_pct\":\"I\",\"dias_ventana\":\"I\"}}";
  o << ",\"metricas\":[";
  for (size_t i = 0; i < t.metrics.size(); i++) {
    const TeMetric& m = t.metrics[i];
    int d = m.unit == "m" ? 3 : m.unit == "lpm" ? 1 : m.unit == "s" ? 0 : 2;
    o << (i ? "," : "") << "{\"metrica\":" << q(m.metric) << ",\"unidad\":" << q(m.unit) << ",\"grupo\":" << q(m.group)
      << ",\"metodo\":" << q(m.method) << ",\"superficie\":" << q(m.surface) << ",\"franja\":" << q(m.band) << ",\"tipo\":" << q(m.kind)
      << ",\"ultima\":{\"fecha\":" << q(training_day_text(m.last_day)) << ",\"sesion\":" << q(m.last_id) << ",\"valor\":" << num(m.last, d) << "}"
      << ",\"comparables\":" << m.comparables << ",\"bloques\":" << m.est.blocks << ",\"sesiones_en_bloques\":" << m.est.sessions
      << ",\"gl\":" << m.est.df << ",\"sin_temperatura\":" << m.est.no_temp << ",\"te_propio_pct\":" << num(m.est.te_pct, 2)
      << ",\"te_propio\":" << num(m.est.te_abs, d + 1) << ",\"origen\":" << q(m.origin) << ",\"te_pct\":" << num(m.te_pct_used, 2)
      << ",\"te\":" << num(m.te_abs_used, d + 1) << ",\"cambio_minimo_detectable_pct\":" << num(m.mdc_pct, 1)
      << ",\"cambio_minimo_detectable\":" << num(m.mdc_abs, d) << ",\"cambio_minimo_detectable_propio\":" << num(m.mdc_own_abs, d)
      << ",\"umbral_fijo\":";
    if (m.fixed_rule.empty()) o << "null";
    else o << "{\"regla\":" << q(m.fixed_rule) << ",\"valor\":" << num(m.fixed_threshold, d) << ",\"clase\":" << q(m.fixed_class) << "}";
    o << ",\"etiqueta\":" << q(m.origin == "PROPIO" ? "I (propio, sin calibrar)" : m.origin == "SIN_TE" ? "NV" : "E-r/I") << ",\"detalle_bloques\":[";
    for (size_t k = 0; k < m.est.detail.size(); k++) {
      const TeBlock& b = m.est.detail[k];
      o << (k ? "," : "") << "{\"desde\":" << q(training_day_text(b.from)) << ",\"hasta\":" << q(training_day_text(b.to)) << ",\"n\":" << b.n
        << ",\"media\":" << num(b.mean, d) << ",\"cv_pct\":" << num(b.cv_pct, 2) << "}";
    }
    o << "]}";
  }
  o << "],\"notas\":[";
  for (size_t i = 0; i < t.notes.size(); i++) o << (i ? "," : "") << q(t.notes[i]);
  o << "],\"evidencia\":[" << q(EV_RB1) << "," << q(EV_TE2) << "]"
    << ",\"nota\":\"error típico propio sin calibrar: dice cuánto varía la medida de este caballo entre días parecidos; un cambio menor que el "
       "cambio mínimo detectable puede ser ruido; no sube el estado del caballo ni es una predicción de lesiones\"}";
  return o.str();
}

}  // namespace avoeq
