// EX10 (TRAINING 1.35.0, KB-1 1.64.0): cumplimiento del plan semanal, propuesto frente a hecho.
// Para cada una de las últimas c.planner.adh_weeks semanas naturales (lunes–domingo) ya cerradas antes de la semana de la
// fecha de referencia, se rehace la propuesta que el planificador habría dado el domingo anterior (historia hasta ese
// día, los 7 días siguientes, sin explicación) y se compara con lo realizado: rápidos propuestos y hechos, coincidentes
// a ±adh_tolerance_days, rápidos sobre el tope propuesto (DM1/P7), separaciones más cortas que la pauta, días libres y
// carreras. Todo [I] y sin calibrar: describe la práctica real frente a la pauta para calibrar EX2 y los parámetros del
// planificador con ≥ 8 semanas (falta de PLANIFICADOR_EXPLICACION_EX1_EX3). Nunca cambia la propuesta ni el estado del
// caballo, no juzga al entrenador y no predice lesiones. Contexto (otra especie, [I-especie]): lo planificado y lo
// realizado no siempre coinciden (Brink 2014, Inoue 2022), por eso se mide en lugar de suponerlo.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <sstream>
#include "avo_eq/training.h"

namespace avoeq {
namespace {

const double kNaN = std::nan("");

std::string num(double v) {
  if (std::isnan(v) || std::isinf(v)) return "null";
  char b[48]; snprintf(b, sizeof(b), "%.6g", v); return b;
}
std::string q(const std::string& s) { return "\"" + json::escape(s) + "\""; }
std::string opt(int v) { return v < 0 ? std::string("null") : std::to_string(v); }
double med(std::vector<double> v) {
  if (v.empty()) return kNaN;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}
long monday_of(long day) { return day - ((day % 7) + 7 + 3) % 7; }   // día 0 = 1970-01-01 (jueves)

const char* kEv = "propuesto frente a hecho: diseño AVO [I]; en otras especies lo planificado y lo realizado no siempre "
                  "coinciden (Brink 2014, Inoue 2022) [I-especie]; sin estudios en PSI ni árabes [NV]";

}  // namespace

void training_plan_adherence(WeekPlan* w, const std::vector<SessionSummary>& ok, const std::vector<KbDay>& kbdays, long at,
                             const TrainingConfig& c) {
  const auto& P = c.planner;
  PlanAdherence& a = w->adh;
  a = PlanAdherence();
  a.weeks_requested = P.adh_weeks;
  if (P.adh_weeks <= 0) { a.state = "DESACTIVADO"; return; }
  a.enabled = true;
  const double gmin = c.kb.gallop_session_min_m;
  // Lo realizado por día (toda la historia hasta «at»).
  std::map<long, double> gallop;          // día → metros de galope rápido (solo sesiones con bloque de carga)
  std::map<long, int> sess, sess_load;
  std::set<long> race_days;
  for (const auto& d : kbdays) {
    if (d.day > at) continue;
    sess[d.day]++;
    if (!std::isnan(d.bone_pct)) { sess_load[d.day]++; gallop[d.day] += std::isnan(d.gallop_m) ? 0 : d.gallop_m; }
    if (d.race) race_days.insert(d.day);
  }
  auto done_type = [&](long d) -> std::string {
    if (race_days.count(d)) return "CARRERA";
    auto it = gallop.find(d);
    if (it != gallop.end() && it->second >= gmin) return "RAPIDO";
    if (sess.count(d)) return "LENTO";
    return "LIBRE";
  };
  TrainingConfig cc = c;                  // propuesta retrospectiva: 7 días desde el lunes, sin capa 3
  cc.planner.calendar_week = false; cc.planner.horizon_days = 7; cc.planner.explain = false;
  const long cur_mon = monday_of(at);
  std::vector<double> done_pw, target_pw, pcts;
  char b[520];
  for (int k = 1; k <= P.adh_weeks; k++) {
    PlanAdherenceWeek x;
    x.from_day = cur_mon - 7L * k; x.to_day = x.from_day + 6;
    const long eve = x.from_day - 1;
    std::vector<SessionSummary> okt;
    for (const auto& s : ok) if (s.day <= eve) okt.push_back(s);
    std::vector<KbDay> kbt;
    for (const auto& d : kbdays) if (d.day <= eve) kbt.push_back(d);
    for (long d = x.from_day; d <= x.to_day; d++) {
      x.sessions += sess.count(d) ? sess[d] : 0;
      x.sessions_load += sess_load.count(d) ? sess_load[d] : 0;
      x.done.push_back(done_type(d));
    }
    if (okt.empty()) {
      x.state = "SIN_PLAN"; x.reason = "sin historia antes de la semana";
      a.wk.push_back(x);
      break;                              // las semanas anteriores tampoco tienen historia
    }
    KbStatus kb = kb_evaluate(kbt, eve, okt.front().day, c.kb);
    WeekPlan pw = training_plan_week(okt, kbt, eve, okt.front().day, kb, cc);
    if (!pw.available) { x.state = "SIN_PLAN"; x.reason = pw.reason; a.wk.push_back(x); continue; }
    x.phase = pw.phase; x.fast_target = pw.fast_target; x.fast_planned = pw.fast_planned;
    x.fast_max_m = pw.fast_max_m; x.min_gap_used = pw.min_gap_used;
    std::vector<long> pf, df;
    for (const auto& d : pw.days) {
      x.planned.push_back(d.type);
      if (d.type == "RAPIDO") pf.push_back(d.day);
      if (d.type == "CARRERA") x.races_planned++;
      if (d.type == "LIBRE") x.free_planned++;
    }
    double fm = 0;
    for (int h = 0; h < 7; h++) {
      long d = x.from_day + h;
      const std::string& t = x.done[h];
      if (t == "RAPIDO") {
        df.push_back(d); fm += gallop[d];
        if (std::isfinite(x.fast_max_m) && gallop[d] > x.fast_max_m * (1 + P.adh_cap_tolerance_pct / 100.0)) x.over_cap++;
      }
      if (t == "CARRERA") x.races_done++;
      if (t == "LIBRE") x.free_done++;
    }
    x.fast_done = (int)df.size();
    x.fast_done_m = x.sessions_load > 0 ? fm : kNaN;
    // Coincidencias: cada rápido propuesto con el hecho más cercano a ±tolerancia (sin repetir).
    std::vector<bool> used(df.size(), false);
    for (long p : pf) {
      int best = -1; long bd = 1000;
      for (size_t i = 0; i < df.size(); i++) {
        long dd = std::labs(df[i] - p);
        if (!used[i] && dd <= P.adh_tolerance_days && dd < bd) { best = (int)i; bd = dd; }
      }
      if (best >= 0) { used[best] = true; x.fast_matched++; if (bd == 0) x.fast_same_day++; }
    }
    // Separaciones: rápidos hechos seguidos (el anterior puede ser de la semana previa) más juntos que la pauta.
    long prev = -1;
    for (const auto& e : gallop) if (e.first <= eve && e.second >= gmin && !race_days.count(e.first)) prev = e.first;
    for (long d : df) {
      if (prev >= 0) {
        int g = (int)(d - prev);
        if (x.min_gap_done < 0 || g < x.min_gap_done) x.min_gap_done = g;
        if (g < x.min_gap_used) x.short_gaps++;
      }
      prev = d;
    }
    x.coverage = x.sessions > 0 ? (double)x.sessions_load / x.sessions : kNaN;
    int den = std::max(x.fast_planned, x.fast_done);
    x.adherence_pct = den == 0 ? 100.0 : 100.0 * x.fast_matched / den;
    if (x.sessions == 0) { x.state = "SIN_SESIONES"; x.reason = "sin sesiones registradas (descanso o sin grabar)"; }
    else if (x.coverage < P.adh_min_coverage) {
      snprintf(b, sizeof(b), "solo %d de %d sesiones con bloque de carga GNSS: no se sabe qué rápidos se hicieron", x.sessions_load, x.sessions);
      x.state = "INCOMPLETA"; x.reason = b;
    } else {
      bool follow = x.adherence_pct >= P.adh_follow_pct && x.over_cap == 0 && x.short_gaps == 0;
      x.state = follow ? "SIGUE" : "DIFIERE";
      std::string r;
      if (x.fast_done > x.fast_matched) r += std::to_string(x.fast_done - x.fast_matched) + " rápido(s) fuera de lo propuesto; ";
      if (x.fast_planned > x.fast_matched) r += std::to_string(x.fast_planned - x.fast_matched) + " rápido(s) propuesto(s) sin hacer; ";
      if (x.over_cap) r += std::to_string(x.over_cap) + " por encima del tope de " + num(x.fast_max_m) + " m; ";
      if (x.short_gaps) r += std::to_string(x.short_gaps) + " con menos de " + std::to_string(x.min_gap_used) + " días desde el anterior; ";
      if (r.empty()) r = "lo hecho coincide con lo propuesto";
      else r.resize(r.size() - 2);
      x.reason = r;
      a.weeks_evaluated++;
      if (follow) a.weeks_follow++;
      a.fast_planned += x.fast_planned; a.fast_done += x.fast_done; a.fast_matched += x.fast_matched;
      a.over_cap += x.over_cap; a.short_gaps += x.short_gaps;
      pcts.push_back(x.adherence_pct);
      done_pw.push_back(x.fast_done); target_pw.push_back(x.fast_target);
    }
    a.wk.push_back(x);
  }
  a.fast_extra = a.fast_done - a.fast_matched;
  a.fast_missed = a.fast_planned - a.fast_matched;
  if (!pcts.empty()) { double s = 0; for (double v : pcts) s += v; a.mean_pct = s / pcts.size(); }
  a.median_done_per_week = med(done_pw);
  a.median_target_per_week = med(target_pw);
  a.weeks_to_calibrate = std::max(0, P.ex_weeks_window - a.weeks_evaluated);
  if (a.weeks_evaluated == 0) {
    a.state = "SIN_DATOS";
    a.text = "ninguna semana cerrada con sesiones y bloque de carga para comparar lo propuesto con lo hecho";
    return;
  }
  if (a.weeks_evaluated < P.adh_min_weeks) {
    a.state = "POCAS_SEMANAS";
    snprintf(b, sizeof(b), "%d semana(s) evaluada(s), %d como la propuesta (%.0f %% de rápidos coincidentes de media); hacen falta %d para valorar la práctica",
             a.weeks_evaluated, a.weeks_follow, a.mean_pct, P.adh_min_weeks);
    a.text = b;
    return;
  }
  double diff = a.median_done_per_week - a.median_target_per_week;
  a.practice = diff >= P.adh_target_gap ? "MAS_RAPIDOS" : diff <= -P.adh_target_gap ? "MENOS_RAPIDOS" : "COMO_LA_PAUTA";
  a.state = (double)a.weeks_follow >= P.adh_follow_weeks_fraction * a.weeks_evaluated ? "SIGUE" : "DIFIERE";
  snprintf(b, sizeof(b), "%d de %d semanas como la propuesta (%.0f %% de rápidos coincidentes de media); la cuadra hace %.3g rápidos por semana (mediana) y la pauta propone %.3g",
           a.weeks_follow, a.weeks_evaluated, a.mean_pct, a.median_done_per_week, a.median_target_per_week);
  a.text = b;
  if (a.short_gaps) a.text += "; " + std::to_string(a.short_gaps) + " rápido(s) más juntos que la pauta";
  if (a.over_cap) a.text += "; " + std::to_string(a.over_cap) + " rápido(s) por encima del tope propuesto";
  a.text += " (sin calibrar)";
  if (a.state == "DIFIERE" || a.practice != "COMO_LA_PAUTA") {
    std::string t = "la práctica de las últimas semanas difiere de la propuesta: " + a.text;
    if (a.practice == "MAS_RAPIDOS" || a.practice == "MENOS_RAPIDOS")
      t += "; si es la rutina de la cuadra, ajustar «rapidos_semana» del planificador para que la propuesta sea realista";
    w->notes.push_back({"PLANIFICADOR_EX10", t, kEv});
  }
}

std::string training_plan_adherence_json(const PlanAdherence& a, const TrainingConfig& c) {
  const auto& P = c.planner;
  std::ostringstream o;
  o << "{\"regla\":\"EX10\",\"estado\":" << q(a.state) << ",\"texto\":" << (a.text.empty() ? std::string("null") : q(a.text))
    << ",\"semanas_pedidas\":" << a.weeks_requested << ",\"semanas_evaluadas\":" << a.weeks_evaluated
    << ",\"semanas_sigue\":" << a.weeks_follow << ",\"semanas_para_calibrar\":" << a.weeks_to_calibrate
    << ",\"cumplimiento_medio_pct\":" << num(a.mean_pct)
    << ",\"rapidos_propuestos\":" << a.fast_planned << ",\"rapidos_hechos\":" << a.fast_done << ",\"rapidos_coinciden\":" << a.fast_matched
    << ",\"rapidos_extra\":" << a.fast_extra << ",\"rapidos_omitidos\":" << a.fast_missed
    << ",\"rapidos_sobre_tope\":" << a.over_cap << ",\"separaciones_cortas\":" << a.short_gaps
    << ",\"rapidos_semana_hechos_mediana\":" << num(a.median_done_per_week)
    << ",\"rapidos_semana_objetivo_mediana\":" << num(a.median_target_per_week)
    << ",\"practica\":" << (a.practice.empty() ? std::string("null") : q(a.practice)) << ",\"semanas\":[";
  for (size_t i = 0; i < a.wk.size(); i++) {
    const PlanAdherenceWeek& x = a.wk[i];
    o << (i ? "," : "") << "{\"desde\":" << q(kb_day_text(x.from_day)) << ",\"hasta\":" << q(kb_day_text(x.to_day))
      << ",\"estado\":" << q(x.state) << ",\"motivo\":" << q(x.reason) << ",\"fase\":" << (x.phase.empty() ? std::string("null") : q(x.phase))
      << ",\"rapidos_objetivo\":" << x.fast_target << ",\"rapidos_propuestos\":" << x.fast_planned
      << ",\"rapidos_hechos\":" << x.fast_done << ",\"rapidos_coinciden\":" << x.fast_matched << ",\"mismo_dia\":" << x.fast_same_day
      << ",\"carreras_previstas\":" << x.races_planned << ",\"carreras_hechas\":" << x.races_done
      << ",\"libres_propuestos\":" << x.free_planned << ",\"libres_hechos\":" << x.free_done
      << ",\"sesiones\":" << x.sessions << ",\"sesiones_con_carga\":" << x.sessions_load << ",\"cobertura_carga\":" << num(x.coverage)
      << ",\"rapido_max_m\":" << num(x.fast_max_m) << ",\"rapido_hecho_m\":" << num(x.fast_done_m)
      << ",\"rapidos_sobre_tope\":" << x.over_cap << ",\"separaciones_cortas\":" << x.short_gaps
      << ",\"separacion_pauta_dias\":" << opt(x.min_gap_used) << ",\"separacion_min_hecha_dias\":" << opt(x.min_gap_done)
      << ",\"cumplimiento_pct\":" << num(x.adherence_pct) << ",\"propuesta\":[";
    for (size_t k = 0; k < x.planned.size(); k++) o << (k ? "," : "") << q(x.planned[k]);
    o << "],\"hecho\":[";
    for (size_t k = 0; k < x.done.size(); k++) o << (k ? "," : "") << q(x.done[k]);
    o << "]}";
  }
  o << "],\"parametros\":{\"semanas\":" << P.adh_weeks << ",\"tolerancia_dias\":" << P.adh_tolerance_days
    << ",\"tolerancia_tope_pct\":" << num(P.adh_cap_tolerance_pct) << ",\"umbral_sigue_pct\":" << num(P.adh_follow_pct)
    << ",\"cobertura_min\":" << num(P.adh_min_coverage) << ",\"semanas_min\":" << P.adh_min_weeks
    << ",\"fraccion_semanas_sigue\":" << num(P.adh_follow_weeks_fraction) << ",\"diferencia_objetivo\":" << num(P.adh_target_gap)
    << ",\"etiquetas\":{\"todos\":\"I\",\"contexto\":\"I-especie (Brink 2014, Inoue 2022)\"}}"
    << ",\"validado\":false,\"nota\":\"descriptivo y sin calibrar: compara la propuesta que se habría dado con lo realizado; no cambia la propuesta ni el estado, no juzga al entrenador y no predice lesiones\"}";
  return o.str();
}

}  // namespace avoeq
