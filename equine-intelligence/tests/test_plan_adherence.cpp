// EX10 (TRAINING 1.35.0, KB 1.64.0): cumplimiento del plan, propuesto frente a hecho en las semanas cerradas.
// Valores a mano en los comentarios. E0 = 2026-02-16 (lunes); la referencia es el lunes E0+42, así que las semanas
// cerradas son E0+35 (k = 1) … E0 (k = 6); para k = 6 no hay historia antes del lunes → SIN_PLAN y se corta.
#include <cmath>
#include <set>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long E0 = 20500;   // 2026-02-16 (lunes)

SessionSummary pday(long day, double gallop_m) {
  SessionSummary s;
  s.id = "A" + std::to_string(day); s.horse = "BRISA"; s.day = day; s.date_utc = training_day_text(day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480; s.moving_s = 1980; s.distance_m = 8000;
  s.gait[0].speed_mean = 1.6; s.gait[1].speed_mean = 3.6; s.gait[2].speed_mean = 9.0;
  s.race.present = true; s.race.breed = "PSI";
  s.race.kb_band_m[0] = 1000; s.race.kb_band_m[1] = 0; s.race.kb_band_m[2] = gallop_m;
  s.race.kb_canter_m = 1000; s.race.kb_gallop_m = gallop_m; s.race.kb_bone_pct = 0.2;
  return s;
}
// 6 semanas: sesión de lunes a sábado (domingo libre) y rápidos de 400 m en los días de la semana indicados (0 = lunes).
std::vector<SessionSummary> history(const std::set<int>& fast_wd, double fast_m = 400, int weeks = 6) {
  std::vector<SessionSummary> h;
  for (int d = 0; d < 7 * weeks; d++) {
    int wd = d % 7;
    if (wd == 6) continue;
    h.push_back(pday(E0 + d, fast_wd.count(wd) ? fast_m : 0));
  }
  return h;
}
TrainingConfig cfg(const std::string& opts) {
  TrainingConfig c; json::Value v; std::string err;
  if (!opts.empty()) { CHECK(json::parse(opts, &v, &err)); CHECK(training_config_from_json(v, &c, &err)); }
  return c;
}
bool has_note(const WeekPlan& w, const char* rule) {
  for (const auto& n : w.notes) if (n.rule == rule) return true;
  return false;
}

}  // namespace

// Rápidos martes y viernes. Propuesta rehecha el domingo: el último rápido fue el viernes (W−3) → primer día con ≥ 3 días
// de separación el lunes W y el siguiente el jueves W+3. Hechos el martes W+1 y el viernes W+4: los dos a 1 día → 2 de 2
// coincidentes (0 el mismo día), 100 %; separaciones 4 y 3 días ≥ 3 → SIGUE. 5 semanas evaluadas, 5 SIGUE → SIGUE,
// mediana 2 hechos frente a 2 de objetivo → COMO_LA_PAUTA, sin pauta EX10; faltan 8 − 5 = 3 semanas para calibrar EX2.
EQ_TEST(plan_ex10, follows_plan) {
  TrainingResult r = analyse_training(history({1, 4}), training_day_text(E0 + 42), cfg(""));
  const PlanAdherence& a = r.week.adh;
  CHECK(r.week.available && a.enabled);
  CHECK(a.wk.size() == 6 && a.wk.back().state == "SIN_PLAN");
  const PlanAdherenceWeek& w1 = a.wk[0];
  CHECK(w1.from_day == E0 + 35 && w1.to_day == E0 + 41 && w1.state == "SIGUE" && w1.phase == "NORMAL");
  CHECK(w1.fast_target == 2 && w1.fast_planned == 2 && w1.fast_done == 2 && w1.fast_matched == 2 && w1.fast_same_day == 0);
  CHECK(w1.planned[0] == "RAPIDO" && w1.planned[3] == "RAPIDO" && w1.done[1] == "RAPIDO" && w1.done[4] == "RAPIDO" && w1.done[6] == "LIBRE");
  CHECK(w1.min_gap_done == 3 && w1.short_gaps == 0 && w1.over_cap == 0 && w1.free_done == 1 && w1.sessions == 6);
  CHECK_NEAR(w1.adherence_pct, 100.0, 1e-12); CHECK_NEAR(w1.coverage, 1.0, 1e-12); CHECK_NEAR(w1.fast_done_m, 800.0, 1e-9);
  CHECK(a.weeks_evaluated == 5 && a.weeks_follow == 5 && a.state == "SIGUE" && a.practice == "COMO_LA_PAUTA");
  CHECK(a.fast_planned == 10 && a.fast_done == 10 && a.fast_extra == 0 && a.fast_missed == 0 && a.weeks_to_calibrate == 3);
  CHECK_NEAR(a.mean_pct, 100.0, 1e-12); CHECK_NEAR(a.median_done_per_week, 2.0, 1e-12);
  CHECK(!has_note(r.week, "PLANIFICADOR_EX10"));
  for (const auto& x : r.week.days) CHECK(x.type == "RAPIDO" || x.type == "LENTO" || x.type == "SUAVE" || x.type == "LIBRE");
  // JSON
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(r, cfg("")), &v, &err));
  const json::Value& j = v["estado"]["planificador"]["semana_siguiente"]["cumplimiento"];
  CHECK(j["regla"].str() == "EX10" && j["estado"].str() == "SIGUE" && !j["validado"].boolean(true));
  CHECK(j["semanas_evaluadas"].num() == 5 && j["semanas"].a.size() == 6);
  CHECK(j["semanas"][0]["propuesta"].a.size() == 7 && j["semanas"][0]["hecho"][1].str() == "RAPIDO");
  CHECK(j["semanas"][0]["separacion_min_hecha_dias"].num() == 3);
  CHECK(j["semanas"][5]["estado"].str() == "SIN_PLAN" && j["semanas"][5]["rapido_max_m"].type == json::Value::NUL);
  CHECK(j["parametros"]["tolerancia_dias"].num() == 1 && j["parametros"]["etiquetas"]["todos"].str() == "I");
}

// Rápidos lunes, miércoles y viernes. Propuesta W y W+3; W → W (mismo día), W+3 → W+2 (el primero a 1 día) → 2 de 3,
// 66,7 % < 75 %; separaciones 3, 2 y 2 → 2 cortas (< 3) → DIFIERE. 5 semanas DIFIERE → DIFIERE; mediana 3 hechos
// frente a 2 → MAS_RAPIDOS y pauta EX10 que sugiere ajustar «rapidos_semana».
EQ_TEST(plan_ex10, more_fast_days_than_plan) {
  TrainingResult r = analyse_training(history({0, 2, 4}, 300), training_day_text(E0 + 42), cfg(""));
  const PlanAdherence& a = r.week.adh;
  const PlanAdherenceWeek& w1 = a.wk[0];
  CHECK(w1.fast_target == 2 && w1.fast_done == 3 && w1.fast_matched == 2 && w1.fast_same_day == 1);
  CHECK_NEAR(w1.adherence_pct, 200.0 / 3.0, 1e-9);
  CHECK(w1.short_gaps == 2 && w1.min_gap_done == 2 && w1.state == "DIFIERE");
  CHECK(w1.reason.find("1 rápido(s) fuera de lo propuesto") != std::string::npos);
  CHECK(w1.reason.find("2 con menos de 3 días") != std::string::npos);
  CHECK(a.weeks_evaluated == 5 && a.weeks_follow == 0 && a.state == "DIFIERE" && a.practice == "MAS_RAPIDOS");
  CHECK(a.fast_extra == 5 && a.short_gaps == 10);
  CHECK_NEAR(a.median_done_per_week, 3.0, 1e-12); CHECK_NEAR(a.median_target_per_week, 2.0, 1e-12);
  CHECK(has_note(r.week, "PLANIFICADOR_EX10"));
  bool txt = false;
  for (const auto& n : r.week.notes) if (n.rule == "PLANIFICADOR_EX10" && n.text.find("rapidos_semana") != std::string::npos && n.text.find("sin calibrar") != std::string::npos) txt = true;
  CHECK(txt);
  CHECK(r.level == analyse_training(history({0, 2, 4}, 300), training_day_text(E0 + 42), cfg("{\"planificador\":{\"cumplimiento\":false}}")).level);
}

// Potro de 2 años (DM1): tope de 400 m. Rápidos de 500 m > 400 × 1,10 = 440 → 2 sobre el tope por semana → DIFIERE aunque
// coincidan los días. Con tolerancia del 30 % (520 m) → SIGUE.
EQ_TEST(plan_ex10, over_cap_colt) {
  TrainingResult r = analyse_training(history({1, 4}, 500), training_day_text(E0 + 42), cfg("{\"edad_anos\":2}"));
  const PlanAdherenceWeek& w1 = r.week.adh.wk[0];
  CHECK(w1.phase == "POTRO_2_ANOS");
  CHECK_NEAR(w1.fast_max_m, 400.0, 1e-12);
  CHECK(w1.fast_matched == 2 && w1.over_cap == 2 && w1.state == "DIFIERE");
  CHECK(w1.reason.find("por encima del tope de 400 m") != std::string::npos);
  CHECK(r.week.adh.over_cap == 10);
  TrainingResult r2 = analyse_training(history({1, 4}, 500), training_day_text(E0 + 42),
                                       cfg("{\"edad_anos\":2,\"planificador\":{\"cumplimiento\":{\"tolerancia_tope_pct\":30}}}"));
  CHECK(r2.week.adh.wk[0].over_cap == 0 && r2.week.adh.wk[0].state == "SIGUE");
}

// Semana sin sesiones, semana sin bloque de carga, pocas semanas, apagado y opciones fuera de rango.
EQ_TEST(plan_ex10, edge_cases) {
  std::vector<SessionSummary> h;
  for (const auto& s : history({1, 4})) {
    if (s.day >= E0 + 28 && s.day <= E0 + 34) continue;              // k = 2: descanso
    SessionSummary x = s;
    if (s.day >= E0 + 35) x.race.kb_bone_pct = NAN;                   // k = 1: sin bloque de carga
    h.push_back(x);
  }
  TrainingResult r = analyse_training(h, training_day_text(E0 + 42), cfg(""));
  const PlanAdherence& a = r.week.adh;
  CHECK(a.wk[0].state == "INCOMPLETA" && a.wk[0].sessions == 6 && a.wk[0].sessions_load == 0);
  CHECK(std::isnan(a.wk[0].fast_done_m) && a.wk[0].reason.find("0 de 6") != std::string::npos);
  CHECK(a.wk[1].state == "SIN_SESIONES" && a.wk[1].sessions == 0);
  CHECK(a.weeks_evaluated == 3 && a.state == "POCAS_SEMANAS" && a.practice.empty());
  CHECK(a.text.find("hacen falta 4") != std::string::npos);
  CHECK(!has_note(r.week, "PLANIFICADOR_EX10"));

  // dos semanas de historia → una semana evaluada (la primera no tiene historia antes)
  TrainingResult r2 = analyse_training(history({1, 4}, 400, 2), training_day_text(E0 + 14), cfg(""));
  CHECK(r2.week.adh.weeks_evaluated == 1 && r2.week.adh.state == "POCAS_SEMANAS" && r2.week.adh.wk.size() == 2);
  // una sola semana → nada que evaluar
  TrainingResult r1 = analyse_training(history({1, 4}, 400, 1), training_day_text(E0 + 7), cfg(""));
  CHECK(r1.week.adh.weeks_evaluated == 0 && r1.week.adh.state == "SIN_DATOS" && std::isnan(r1.week.adh.mean_pct));

  TrainingResult r3 = analyse_training(history({1, 4}), training_day_text(E0 + 42), cfg("{\"planificador\":{\"cumplimiento\":{\"semanas\":0}}}"));
  CHECK(r3.week.adh.state == "DESACTIVADO" && r3.week.adh.wk.empty());
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(r3, cfg("{\"planificador\":{\"cumplimiento\":{\"semanas\":0}}}")), &v, &err));
  CHECK(v["estado"]["planificador"]["semana_siguiente"]["cumplimiento"]["estado"].str() == "DESACTIVADO");
  TrainingResult r4 = analyse_training(history({1, 4}), training_day_text(E0 + 42), cfg("{\"planificador\":{\"cumplimiento\":{\"semanas\":3}}}"));
  CHECK(r4.week.adh.wk.size() == 3 && r4.week.adh.weeks_evaluated == 3 && r4.week.adh.state == "POCAS_SEMANAS");

  for (const char* bad : {"{\"planificador\":{\"cumplimiento\":{\"semanas\":27}}}", "{\"planificador\":{\"cumplimiento\":{\"umbral_sigue_pct\":120}}}",
                          "{\"planificador\":{\"cumplimiento\":{\"tolerancia_dias\":1.5}}}", "{\"planificador\":{\"cumplimiento\":3}}"}) {
    json::Value b; TrainingConfig o;
    CHECK(json::parse(bad, &b, &err));
    CHECK(!training_config_from_json(b, &o, &err));
  }
}
