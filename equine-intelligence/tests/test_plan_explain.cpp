// Planificador, capa 3 (TRAINING 1.22.0, KB 1.49.0): explicación por día, confianza EX2, proyección EX1 de A1/A2 y
// guarda de la V200 EX3. Valores calculados a mano en los comentarios.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long E0 = 20500;   // 2026-02-16 (lunes)

SessionSummary pday(long day, double gallop_m, double canter_m) {
  SessionSummary s;
  s.id = "X" + std::to_string(day); s.horse = "BRISA"; s.day = day; s.date_utc = training_day_text(day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480; s.moving_s = 1980; s.distance_m = 8000;
  s.gait[0].speed_mean = 1.6; s.gait[1].speed_mean = 3.6; s.gait[2].speed_mean = 9.0;
  s.race.present = true; s.race.breed = "PSI";
  s.race.kb_band_m[0] = canter_m; s.race.kb_band_m[1] = 0; s.race.kb_band_m[2] = gallop_m;
  s.race.kb_canter_m = canter_m; s.race.kb_gallop_m = gallop_m; s.race.kb_bone_pct = 0.2;
  return s;
}
// 41 días (E0 … E0+40), rápido cada 4 días (d % 4 == 0) y 1000 m de canter diarios.
std::vector<SessionSummary> history(double gallop_m) {
  std::vector<SessionSummary> h;
  for (int d = 0; d <= 40; d++) h.push_back(pday(E0 + d, d % 4 == 0 ? gallop_m : 0, 1000));
  return h;
}
TrainingConfig cfg(const std::string& opts) {
  TrainingConfig c; json::Value v; std::string err;
  if (!opts.empty()) { CHECK(json::parse(opts, &v, &err)); CHECK(training_config_from_json(v, &c, &err)); }
  c.planner.calendar_week = false;   // los 7 días siguientes a la referencia, como las pruebas de la capa 2
  return c;
}
bool has_note(const WeekPlan& w, const char* rule) {
  for (const auto& n : w.notes) if (n.rule == rule) return true;
  return false;
}
bool limited(const PlanExplanation& e, const char* f) {
  for (const auto& x : e.limited_by) if (x == f) return true;
  return false;
}
const PlanProjection* proj(const PlanExplanation& e, const char* rule) {
  for (const auto& p : e.proj) if (p.rule == rule) return &p;
  return nullptr;
}

}  // namespace

EQ_TEST(plan_explain, confidence_levels) {
  TrainingConfig c;
  CHECK(training_plan_confidence(6, 0.8, c) == "ALTA");
  CHECK(training_plan_confidence(5, 1.0, c) == "MEDIA");
  CHECK(training_plan_confidence(3, 0.5, c) == "MEDIA");
  CHECK(training_plan_confidence(2, 1.0, c) == "BAJA");
  CHECK(training_plan_confidence(8, 0.49, c) == "BAJA");
  CHECK(training_plan_confidence(8, std::nan(""), c) == "BAJA");
}

// Maduro, 600 m cada 4 días, referencia E0+40; semana E0+41 … E0+47: SUAVE,LENTO,RAPIDO,SUAVE,LENTO,RAPIDO,LIBRE.
// EX2: semanas con datos = 6 (k = 0…5 cubren E0−1 … E0+40); 28 sesiones en 28 d, todas con carga → ALTA; sin edad → MEDIA.
// EX1: ventana E0+18 … E0+47. Galope hecho: días 20, 24, 28, 32, 36, 40 → 6 × 600 = 3600; propuesto 2 × 600 (mediana
// propia) = 1200 → 4800 < 5400 (90 % de 6 km) → DENTRO. Canter: 23 días × 1000 = 23000 + (2 rápidos + 2 lentos) × 1000
// = 27000 < 40000 → DENTRO.
EQ_TEST(plan_explain, mature_week_explained) {
  TrainingResult r = analyse_training(history(600), training_day_text(E0 + 40), cfg(""));
  const WeekPlan& w = r.week;
  const PlanExplanation& e = w.ex;
  CHECK(w.available && e.available && w.min_gap_used == 3);
  CHECK(e.weeks_window == 8 && e.weeks_with_data == 6);
  CHECK(e.sessions_28d == 28 && e.sessions_28d_load == 28);
  CHECK_NEAR(e.coverage_28d, 1.0, 1e-12);
  CHECK(e.data_confidence == "ALTA" && e.confidence == "MEDIA" && limited(e, "EDAD") && !limited(e, "SIN_CALIBRAR"));
  CHECK(e.text.find("Confianza media: 6 de 8 semanas") == 0);
  const PlanProjection* g = proj(e, "A2_GALOPE_30D");
  const PlanProjection* k = proj(e, "A1_CANTER_30D");
  CHECK(g && k);
  CHECK(g->from_day == E0 + 18 && g->to_day == E0 + 47);
  CHECK_NEAR(g->done_m, 3600, 1e-9); CHECK_NEAR(g->planned_m, 1200, 1e-9); CHECK_NEAR(g->projected_m, 4800, 1e-9);
  CHECK_NEAR(g->watch_m, 5400, 1e-9); CHECK_NEAR(g->limit_m, 6000, 1e-9);
  CHECK(g->state == "DENTRO" && g->reason.empty());
  CHECK_NEAR(k->done_m, 23000, 1e-9); CHECK_NEAR(k->planned_m, 4000, 1e-9); CHECK_NEAR(k->projected_m, 27000, 1e-9);
  CHECK(k->state == "DENTRO");
  CHECK(!has_note(w, "PLANIFICADOR_EX1") && !has_note(w, "PLANIFICADOR_EX3"));
  // por día
  CHECK(w.days[0].type == "SUAVE" && w.days[0].days_since_hard == 1);
  CHECK(w.days[1].type == "LENTO" && w.days[1].days_since_hard == 2 && w.days[1].why.find("solo 2 días") != std::string::npos);
  CHECK(w.days[2].type == "RAPIDO" && w.days[2].days_since_hard == 3);
  CHECK(w.days[2].why.find("rápido 1 de 2") == 0 && w.days[2].why.find("mínimo 3 (RT1)") != std::string::npos);
  CHECK(w.days[2].evidence.find("P1: E") == 0 && w.days[2].evidence.find("RT1: E-r") != std::string::npos);
  CHECK(w.days[5].type == "RAPIDO" && w.days[5].why.find("rápido 2 de 2") == 0);
  CHECK(w.days[6].type == "LIBRE" && w.days[6].why == "día libre 1 de 1 de la semana (P2)");
  CHECK(w.days[6].evidence.find("P2: E") != std::string::npos);
  // la propuesta y el estado no cambian con la explicación
  TrainingResult off = analyse_training(history(600), training_day_text(E0 + 40), cfg("{\"planificador\":{\"explicacion\":false}}"));
  CHECK(off.level == r.level && off.week.days.size() == w.days.size() && !off.week.ex.available);
  for (size_t i = 0; i < w.days.size(); i++) CHECK(off.week.days[i].type == w.days[i].type && off.week.days[i].why.empty());
  // JSON
  TrainingConfig c = cfg("");
  std::string js = training_to_json(r, c);
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  const json::Value& sw = v["estado"]["planificador"]["semana_siguiente"];
  const json::Value& ex = sw["explicacion"];
  CHECK(ex["disponible"].boolean(false) && ex["confianza"].str() == "MEDIA" && ex["confianza_datos"].str() == "ALTA");
  CHECK(ex["semanas_con_datos"].num() == 6 && ex["edad_conocida"].type == json::Value::BOOL && !ex["edad_conocida"].b);
  CHECK(ex["proyeccion_30d"].a.size() == 2 && ex["proyeccion_30d"][1]["proyectado_m"].num() == 4800);
  CHECK(ex["proyeccion_30d"][1]["motivo"].is_null() && ex["v200"]["estado"].str() == "SIN_DATOS" && ex["v200"]["ultima"].is_null());
  CHECK(ex["v200"]["autoriza_subir_carga"].type == json::Value::BOOL && !ex["v200"]["autoriza_subir_carga"].b);
  CHECK(ex["parametros"]["tope"].str() == "MEDIA" && ex["validado"].type == json::Value::BOOL && !ex["validado"].b);
  CHECK(sw["dias"][2]["por_que"].str().find("rápido 1 de 2") == 0 && sw["dias"][2]["dias_desde_esfuerzo"].num() == 3);
  std::string js_off = training_to_json(off, cfg("{\"planificador\":{\"explicacion\":false}}"));
  CHECK(js_off.find("\"explicacion\"") == std::string::npos && js_off.find("\"por_que\"") == std::string::npos);
}

// Con edad: ALTA por los datos, MEDIA por el tope sin calibrar; con «tope»: "ALTA", ALTA.
EQ_TEST(plan_explain, cap_and_age) {
  TrainingConfig c = cfg("");
  c.planner.age_years = 4;
  TrainingResult a = analyse_training(history(600), training_day_text(E0 + 40), c);
  CHECK(a.week.ex.data_confidence == "ALTA" && a.week.ex.confidence == "MEDIA" && limited(a.week.ex, "SIN_CALIBRAR") && !limited(a.week.ex, "EDAD"));
  TrainingConfig c2 = cfg("{\"planificador\":{\"explicacion\":{\"tope\":\"ALTA\"}}}");
  c2.planner.age_years = 4;
  TrainingResult b = analyse_training(history(600), training_day_text(E0 + 40), c2);
  CHECK(b.week.ex.confidence == "ALTA" && b.week.ex.limited_by.empty());
  CHECK(b.week.ex.text.find("Confianza alta") == 0);
  // historia corta (E0 … E0+9): 2 semanas con datos → BAJA
  std::vector<SessionSummary> h;
  for (int d = 0; d <= 9; d++) h.push_back(pday(E0 + d, d % 4 == 0 ? 600 : 0, 1000));
  TrainingResult s = analyse_training(h, training_day_text(E0 + 9), c2);
  CHECK(s.week.ex.weeks_with_data == 2 && s.week.ex.confidence == "BAJA" && limited(s.week.ex, "SEMANAS_CON_DATOS"));
  // una sesión sin bloque de carga en los 28 d: cobertura 27/28 y aviso en la proyección
  std::vector<SessionSummary> m = history(600);
  m[35].race.kb_bone_pct = std::nan("");
  TrainingResult u = analyse_training(m, training_day_text(E0 + 40), c2);
  CHECK(u.week.ex.sessions_28d == 28 && u.week.ex.sessions_28d_load == 27);
  CHECK_NEAR(u.week.ex.coverage_28d, 27.0 / 28.0, 1e-12);
  CHECK(proj(u.week.ex, "A1_CANTER_30D")->reason.find("1 sesiones de la ventana sin bloque de carga") != std::string::npos);
  CHECK_NEAR(proj(u.week.ex, "A1_CANTER_30D")->done_m, 22000, 1e-9);
}

// EX1: 700 m cada 4 días → 6 × 700 = 4200 hechos + 2 × 700 = 1400 → 5600 ≥ 5400 → CERCA (A2 a la referencia: 8 × 700
// = 5600 ≤ 6000, no limita). 1100 m: A2 ya en LIMITAR (8800 en 30 d) → un solo rápido; 6600 + 1100 = 7700 → SUPERA.
EQ_TEST(plan_explain, projection_near_and_over) {
  TrainingResult n = analyse_training(history(700), training_day_text(E0 + 40), cfg(""));
  const PlanProjection* g = proj(n.week.ex, "A2_GALOPE_30D");
  CHECK(!n.week.limited && n.week.fast_planned == 2);
  CHECK_NEAR(g->projected_m, 5600, 1e-9);
  CHECK(g->state == "CERCA" && has_note(n.week, "PLANIFICADOR_EX1"));
  // A2 de siempre (VC3 apagada): con VC activas, el galope aislado es INFO y no limita la semana
  TrainingResult o = analyse_training(history(1100), training_day_text(E0 + 40), cfg("{\"base_cientifica\":{\"vc_aplicar\":false}}"));
  const PlanProjection* g2 = proj(o.week.ex, "A2_GALOPE_30D");
  CHECK(o.week.limited && o.week.fast_planned == 1);
  CHECK_NEAR(g2->done_m, 6600, 1e-9); CHECK_NEAR(g2->planned_m, 1100, 1e-9); CHECK_NEAR(g2->projected_m, 7700, 1e-9);
  CHECK(g2->state == "SUPERA");
  bool txt = false;
  for (const auto& x : o.week.notes)
    if (x.rule == "PLANIFICADOR_EX1" && x.text.find("7.7 km") != std::string::npos && x.text.find("A2") != std::string::npos) txt = true;
  CHECK(txt);
  // la explicación nunca cambia el estado
  CHECK(o.level == analyse_training(history(1100), training_day_text(E0 + 40), cfg("{\"planificador\":{\"explicacion\":false},\"base_cientifica\":{\"vc_aplicar\":false}}")).level);
}

// EX3: V200 10,0 / 10,2 / 9,9 m/s en E0+10, +20, +30 y 10,6 en E0+38 → mediana 10,0, +6 % > 3 % → SUBE y pauta EX3.
// Con 9,5: −5 % → BAJA, sin pauta. Con otro método en las anteriores: n_referencia 0 → SIN_DATOS.
EQ_TEST(plan_explain, v200_guard) {
  auto with_v200 = [](double last, const char* ref_method) {
    std::vector<SessionSummary> h = history(600);
    const int idx[] = {10, 20, 30};
    const double v[] = {10.0, 10.2, 9.9};
    for (int i = 0; i < 3; i++) { auto& s = h[idx[i]].cardio; s.present = true; s.v200 = v[i]; s.v200_method = ref_method; }
    auto& l = h[38].cardio; l.present = true; l.v200 = last; l.v200_method = "CRUCE_200_10S";
    return h;
  };
  TrainingResult up = analyse_training(with_v200(10.6, "CRUCE_200_10S"), training_day_text(E0 + 40), cfg(""));
  const PlanExplanation& e = up.week.ex;
  CHECK(e.v200_state == "SUBE" && e.v200_ref_n == 3);
  CHECK_NEAR(e.v200_ref, 10.0, 1e-12); CHECK_NEAR(e.v200_change_pct, 6.0, 1e-9); CHECK_NEAR(e.v200_te_pct, 3.0, 1e-12);
  CHECK(has_note(up.week, "PLANIFICADOR_EX3"));
  TrainingResult down = analyse_training(with_v200(9.5, "CRUCE_200_10S"), training_day_text(E0 + 40), cfg(""));
  CHECK(down.week.ex.v200_state == "BAJA" && !has_note(down.week, "PLANIFICADOR_EX3"));
  CHECK_NEAR(down.week.ex.v200_change_pct, -5.0, 1e-9);
  TrainingResult other = analyse_training(with_v200(10.6, "REGRESION_FC_VELOCIDAD"), training_day_text(E0 + 40), cfg(""));
  CHECK(other.week.ex.v200_state == "SIN_DATOS" && other.week.ex.v200_ref_n == 0);
  CHECK_NEAR(other.week.ex.v200_last, 10.6, 1e-12);
  // la propuesta es la misma con y sin subida de la V200
  for (size_t i = 0; i < up.week.days.size(); i++) CHECK(up.week.days[i].type == down.week.days[i].type);
}

EQ_TEST(plan_explain, options) {
  TrainingConfig c = cfg("{\"planificador\":{\"explicacion\":{\"semanas\":10,\"semanas_alta\":8,\"semanas_media\":4,\"cobertura_alta\":0.9,\"cobertura_media\":0.6,\"cerca_fraccion\":0.8,\"v200_dias\":21}}}");
  CHECK(c.planner.explain && c.planner.ex_weeks_window == 10 && c.planner.ex_high_weeks == 8 && c.planner.ex_mid_weeks == 4);
  CHECK_NEAR(c.planner.ex_high_coverage, 0.9, 1e-12); CHECK_NEAR(c.planner.ex_watch_fraction, 0.8, 1e-12);
  CHECK(c.planner.ex_v200_days == 21);
  const char* bad[] = {"{\"planificador\":{\"explicacion\":{\"tope\":\"MUY_ALTA\"}}}",
                       "{\"planificador\":{\"explicacion\":{\"semanas_alta\":2,\"semanas_media\":3}}}",
                       "{\"planificador\":{\"explicacion\":{\"cobertura_alta\":1.5}}}",
                       "{\"planificador\":{\"explicacion\":{\"semanas\":3.5}}}",
                       "{\"planificador\":{\"explicacion\":\"si\"}}"};
  for (const char* b : bad) {
    TrainingConfig x; json::Value v; std::string err;
    CHECK(json::parse(b, &v, &err));
    CHECK(!training_config_from_json(v, &x, &err) && !err.empty());
  }
}
