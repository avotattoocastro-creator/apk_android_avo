// Planificador, capa 3 (TRAINING 1.31.0, KB 1.60.0): EX8, horizonte de varias semanas repitiendo la semana tipo
// (A1, A2, A3, P5, A6B y A6C con sus umbrales vigentes). Valores calculados a mano en los comentarios.
#include <cmath>
#include <map>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long F0 = 20500;   // 2026-02-16
using Daily = std::map<long, std::pair<double, double>>;

// Semana F0+90 … F0+96 con rápidos los días 91 y 94 (fast_m) o todo LENTO.
WeekPlan week(double fast_m, bool fast = true, bool race93 = false) {
  WeekPlan w;
  w.available = true; w.from_day = F0 + 90; w.to_day = F0 + 96; w.plan_from_day = F0 + 90;
  w.fast_max_m = fast_m;
  for (long d = 90; d <= 96; d++) {
    PlanDay x; x.day = F0 + d;
    x.type = (fast && (d == 91 || d == 94)) ? "RAPIDO" : (race93 && d == 93) ? "CARRERA" : "LENTO";
    w.days.push_back(x);
  }
  return w;
}
template <class G> Daily daily(G g, long last = 89) {
  Daily m;
  for (long d = 0; d <= last; d++) m[F0 + d] = {g(d), 1000.0};
  return m;
}
const PlanHorizonRule* rule(const PlanHorizon& h, int k, const char* r) {
  for (const auto& x : h.wk[k - 1].rules) if (x.rule == r) return &x;
  return nullptr;
}
const PlanHorizonFirst* first(const PlanHorizon& h, const char* r) {
  for (const auto& f : h.first) if (f.rule == r) return &f;
  return nullptr;
}
bool has_note(const WeekPlan& w, const char* r) {
  for (const auto& n : w.notes) if (n.rule == r) return true;
  return false;
}

}  // namespace

// Caso A: galope 500 m cada 4 días (0 … 88), canter 1000 m diarios; semana tipo 2 × 800 m (91 y 94), canter 1000 m.
// A2 (galope 30 d): s1 [67,96] 6×500 + 1600 = 4600 (DENTRO, CERCA desde 5400); s2 [74,103] 2000 + 3200 = 5200; s3
//   [81,110] 1000 + 4800 = 5800 CERCA; s4 [88,117] 500 + 6400 = 6900 > 6000 SUPERA.
// A3: s1 4600/3500 (40 … 64) = 1,3143 CERCA; s2 5200/4000 = 1,3 CERCA; s3 5800/4000 = 1,45 SUPERA; s4 6900/3500 SUPERA.
// P5 (P75 120): s1 (6500 + 1600)/60 = 135, fuera del último mes 3500/30 = 116,7 → CERCA; s2 (6000 + 3200)/60 = 153,3 y
//   4000/30 = 133,3 > 120 → SUPERA. A1: 30 000 m siempre → DENTRO. A6B: 15 días de galope → DENTRO.
// A6C: s1 al 94: 16/23 + 1 = 1,6957; s2 al 101: 16/24 + 1 = 1,6667; s4 al 115: 17/24 + 1 = 1,7083 → DENTRO.
EQ_TEST(plan_horizon, repeated_week) {
  TrainingConfig c;
  Daily m = daily([](long d) { return d % 4 == 0 ? 500.0 : 0.0; });
  WeekPlan w = week(800);
  w.p5_p75_m = 120;
  training_plan_project_horizon(&w, m, F0 + 89, F0, c);
  const PlanHorizon& h = w.ex.horizon;
  CHECK(h.available && h.weeks == 4 && h.wk.size() == 4 && h.first.size() == 6);
  CHECK_NEAR(h.week_gallop_m, 1600, 1e-9); CHECK_NEAR(h.week_canter_m, 7000, 1e-9); CHECK(h.week_fast_days == 2);
  CHECK(h.wk[3].from_day == F0 + 111 && h.wk[3].to_day == F0 + 117);
  CHECK_NEAR(h.wk[1].gallop_m, 1600, 1e-9); CHECK_NEAR(h.wk[1].canter_m, 7000, 1e-9);
  const double a2[] = {4600, 5200, 5800, 6900};
  const char* a2s[] = {"DENTRO", "DENTRO", "CERCA", "SUPERA"};
  for (int k = 1; k <= 4; k++) { CHECK_NEAR(rule(h, k, "A2_GALOPE_30D")->value, a2[k - 1], 1e-9); CHECK(rule(h, k, "A2_GALOPE_30D")->state == a2s[k - 1]); }
  CHECK_NEAR(rule(h, 1, "A2_GALOPE_30D")->watch, 5400, 1e-9);
  const double a3[] = {4600.0 / 3500, 1.3, 1.45, 6900.0 / 3500};
  const char* a3s[] = {"CERCA", "CERCA", "SUPERA", "SUPERA"};
  for (int k = 1; k <= 4; k++) { CHECK_NEAR(rule(h, k, "A3_RAMPA")->value, a3[k - 1], 1e-12); CHECK(rule(h, k, "A3_RAMPA")->state == a3s[k - 1]); }
  CHECK_NEAR(rule(h, 1, "PLANIFICADOR_P5")->value, 135, 1e-9);
  CHECK(rule(h, 1, "PLANIFICADOR_P5")->state == "CERCA" && rule(h, 1, "PLANIFICADOR_P5")->reason.find("último mes") != std::string::npos);
  CHECK_NEAR(rule(h, 2, "PLANIFICADOR_P5")->value, 9200.0 / 60, 1e-9); CHECK(rule(h, 2, "PLANIFICADOR_P5")->state == "SUPERA");
  for (int k = 1; k <= 4; k++) {
    CHECK_NEAR(rule(h, k, "A1_CANTER_30D")->value, 30000, 1e-9); CHECK(rule(h, k, "A1_CANTER_30D")->state == "DENTRO");
    CHECK(rule(h, k, "A6B_POCO_GALOPE_60D")->state == "DENTRO" && rule(h, k, "A6C_COCIENTE_GALOPE")->state == "DENTRO");
  }
  CHECK_NEAR(rule(h, 1, "A6B_POCO_GALOPE_60D")->value, 15, 1e-12);
  CHECK_NEAR(rule(h, 1, "A6C_COCIENTE_GALOPE")->value, 16.0 / 23 + 1, 1e-12);
  CHECK_NEAR(rule(h, 2, "A6C_COCIENTE_GALOPE")->value, 16.0 / 24 + 1, 1e-12);
  CHECK_NEAR(rule(h, 4, "A6C_COCIENTE_GALOPE")->value, 17.0 / 24 + 1, 1e-12);
  CHECK(first(h, "A3_RAMPA")->week_watch == 1 && first(h, "A3_RAMPA")->week_over == 3 && first(h, "A3_RAMPA")->day_over == F0 + 110);
  CHECK(first(h, "A2_GALOPE_30D")->week_watch == 3 && first(h, "A2_GALOPE_30D")->week_over == 4);
  CHECK(first(h, "PLANIFICADOR_P5")->week_over == 2);
  CHECK(first(h, "A1_CANTER_30D")->week_watch < 0 && first(h, "A1_CANTER_30D")->week_over < 0 && first(h, "A1_CANTER_30D")->day_over < 0);
  CHECK(h.state == "SUPERA");
  CHECK(h.text.find("A3 en la semana 3") != std::string::npos && h.text.find("sin saltar: A1, A6B, A6C") != std::string::npos);
  CHECK(has_note(w, "PLANIFICADOR_EX8"));
  // horizonte de 2 semanas: solo P5 llega a SUPERA (semana 2); A3 y A2 no
  TrainingConfig c2; c2.planner.ex_horizon_weeks = 2;
  WeekPlan w2 = week(800); w2.p5_p75_m = 120;
  training_plan_project_horizon(&w2, m, F0 + 89, F0, c2);
  CHECK(w2.ex.horizon.wk.size() == 2 && first(w2.ex.horizon, "A3_RAMPA")->week_over < 0 && first(w2.ex.horizon, "PLANIFICADOR_P5")->week_over == 2);
  // con 300 m por rápido: s4 [88,117] 500 + 8 × 300 = 2900 → A2 DENTRO; A3 2900/3500 → DENTRO
  WeekPlan w3 = week(300);
  training_plan_project_horizon(&w3, m, F0 + 89, F0, c);
  CHECK(rule(w3.ex.horizon, 4, "A2_GALOPE_30D")->state == "DENTRO");
  CHECK_NEAR(rule(w3.ex.horizon, 4, "A3_RAMPA")->value, 2900.0 / 3500, 1e-12);
  CHECK(rule(w3.ex.horizon, 1, "PLANIFICADOR_P5")->state == "SIN_DATOS");   // sin P75 propio
}

// Caso B: A6B. Galope 600 m solo los días 40, 50 y 60; semana tipo sin rápidos.
// s1 [37,96]: 3 días → CERCA (≤ 2 + 1); s2 [44,103]: 2 días → SUPERA. A6C: último galope 60, a 36 d (> 30) → no vigente.
// A3 s1: anteriores [37,66] 1800, ventana 0 → por debajo del mínimo → DENTRO con motivo.
EQ_TEST(plan_horizon, low_gallop_a6b) {
  TrainingConfig c;
  Daily m = daily([](long d) { return d == 40 || d == 50 || d == 60 ? 600.0 : 0.0; });
  WeekPlan w = week(800, false);
  training_plan_project_horizon(&w, m, F0 + 89, F0, c);
  const PlanHorizon& h = w.ex.horizon;
  CHECK(h.available && h.week_fast_days == 0);
  CHECK_NEAR(rule(h, 1, "A6B_POCO_GALOPE_60D")->value, 3, 1e-12); CHECK(rule(h, 1, "A6B_POCO_GALOPE_60D")->state == "CERCA");
  CHECK_NEAR(rule(h, 2, "A6B_POCO_GALOPE_60D")->value, 2, 1e-12); CHECK(rule(h, 2, "A6B_POCO_GALOPE_60D")->state == "SUPERA");
  CHECK(first(h, "A6B_POCO_GALOPE_60D")->week_watch == 1 && first(h, "A6B_POCO_GALOPE_60D")->week_over == 2);
  CHECK(rule(h, 1, "A6C_COCIENTE_GALOPE")->state == "DENTRO" && rule(h, 1, "A6C_COCIENTE_GALOPE")->reason.find("no vigente") != std::string::npos);
  CHECK(rule(h, 1, "A3_RAMPA")->state == "DENTRO" && rule(h, 1, "A3_RAMPA")->reason.find("mínimo") != std::string::npos);
  CHECK(has_note(w, "PLANIFICADOR_EX8"));
  // opción: CERCA con 0 días de margen → s1 (3 días) DENTRO
  TrainingConfig c2; c2.planner.ex_horizon_a6b_watch_days = 0;
  WeekPlan w2 = week(800, false);
  training_plan_project_horizon(&w2, m, F0 + 89, F0, c2);
  CHECK(rule(w2.ex.horizon, 1, "A6B_POCO_GALOPE_60D")->state == "DENTRO");
}

// Días ya hechos de la semana y carreras: la semana tipo toma la carga real de los días pasados.
// Referencia F0+91: día 90 (0, 1000) y 91 (700, 1500) hechos; 94 RAPIDO propuesto a 800 m (canter mediano de días de
// galope de 30 d = 1000). Semana tipo: galope 1500, canter 1000 + 1500 + 5 × 1000 = 7500.
EQ_TEST(plan_horizon, done_days_and_races) {
  TrainingConfig c;
  Daily m = daily([](long d) { return d % 4 == 0 ? 500.0 : 0.0; });
  m[F0 + 90] = {0.0, 1000.0}; m[F0 + 91] = {700.0, 1500.0};
  WeekPlan w = week(800);
  w.days[0].done = true; w.days[1].done = true;
  training_plan_project_horizon(&w, m, F0 + 91, F0, c);
  const PlanHorizon& h = w.ex.horizon;
  CHECK(h.available);
  CHECK_NEAR(h.week_gallop_m, 1500, 1e-9); CHECK_NEAR(h.week_canter_m, 7500, 1e-9); CHECK(h.week_fast_days == 2);
  CHECK_NEAR(h.wk[0].gallop_m, 1500, 1e-9); CHECK_NEAR(h.wk[1].gallop_m, 1500, 1e-9); CHECK_NEAR(h.wk[1].canter_m, 7500, 1e-9);
  // carrera el 93 (sin distancia) y otra prevista el 107 con 1600 m: s1 galope 1600 (la carrera no suma), s2 1600 (el
  // día 100 cuenta como LENTO), s3 1600 + 1600 = 3200.
  TrainingConfig cr;
  cr.kb.planned_race_days = {F0 + 93, F0 + 107};
  cr.planner.race_distance_m = {{F0 + 107, 1600}};
  WeekPlan r = week(800, true, true);
  training_plan_project_horizon(&r, daily([](long d) { return d % 4 == 0 ? 500.0 : 0.0; }), F0 + 89, F0, cr);
  const PlanHorizon& hr = r.ex.horizon;
  CHECK(hr.available && hr.races_in_horizon == 2 && hr.races_without_distance);
  CHECK_NEAR(hr.wk[0].gallop_m, 1600, 1e-9); CHECK_NEAR(hr.wk[1].gallop_m, 1600, 1e-9); CHECK_NEAR(hr.wk[2].gallop_m, 3200, 1e-9);
  CHECK_NEAR(hr.wk[0].canter_m, 6000, 1e-9);   // el día de carrera sin canter
  CHECK_NEAR(hr.wk[1].canter_m, 7000, 1e-9);   // el 100 como LENTO
  CHECK(hr.text.find("sin distancia") != std::string::npos);
}

// Sin datos: sin carga, sin distancia rápida, horizonte apagado e historia corta.
EQ_TEST(plan_horizon, missing_data) {
  TrainingConfig c;
  WeekPlan w = week(800);
  training_plan_project_horizon(&w, Daily(), F0 + 89, F0, c);
  CHECK(!w.ex.horizon.available && w.ex.horizon.reason.find("bloque de carga") != std::string::npos && w.ex.horizon.wk.empty());
  Daily m = daily([](long d) { return d % 4 == 0 ? 500.0 : 0.0; });
  WeekPlan u = week(std::nan(""));
  training_plan_project_horizon(&u, m, F0 + 89, F0, c);
  CHECK(!u.ex.horizon.available && u.ex.horizon.reason.find("distancia rápida") != std::string::npos);
  TrainingConfig off; off.planner.ex_horizon_weeks = 0;
  WeekPlan o = week(800);
  training_plan_project_horizon(&o, m, F0 + 89, F0, off);
  CHECK(!o.ex.horizon.available && o.ex.horizon.reason == "desactivado" && !has_note(o, "PLANIFICADOR_EX8"));
  // historia desde F0+50: A3 y A6B sin datos en la semana 1 (to − 59 = F0+37 < F0+50), con datos en la 3 (F0+51 ≥ F0+50)
  WeekPlan s = week(800);
  training_plan_project_horizon(&s, m, F0 + 89, F0 + 50, c);
  CHECK(rule(s.ex.horizon, 1, "A3_RAMPA")->state == "SIN_DATOS" && std::isnan(rule(s.ex.horizon, 1, "A3_RAMPA")->value));
  CHECK(rule(s.ex.horizon, 1, "A6B_POCO_GALOPE_60D")->state == "SIN_DATOS");
  CHECK(rule(s.ex.horizon, 3, "A3_RAMPA")->state != "SIN_DATOS");
}

// Opciones JSON y salida en la historia completa.
EQ_TEST(plan_horizon, options_and_json) {
  TrainingConfig c; json::Value v; std::string err;
  CHECK(json::parse("{\"planificador\":{\"explicacion\":{\"horizonte_semanas\":6,\"horizonte_a6b_cerca_dias\":2}}}", &v, &err));
  CHECK(training_config_from_json(v, &c, &err));
  CHECK(c.planner.ex_horizon_weeks == 6 && c.planner.ex_horizon_a6b_watch_days == 2);
  const char* bad[] = {"{\"planificador\":{\"explicacion\":{\"horizonte_semanas\":13}}}",
                       "{\"planificador\":{\"explicacion\":{\"horizonte_semanas\":2.5}}}",
                       "{\"planificador\":{\"explicacion\":{\"horizonte_a6b_cerca_dias\":-1}}}"};
  for (const char* b : bad) {
    TrainingConfig x; json::Value y;
    CHECK(json::parse(b, &y, &err));
    CHECK(!training_config_from_json(y, &x, &err) && !err.empty());
  }
  std::vector<SessionSummary> hs;
  for (int d = 0; d <= 69; d++) {
    SessionSummary s;
    s.id = "H" + std::to_string(d); s.horse = "BRISA"; s.day = F0 + d; s.date_utc = training_day_text(F0 + d) + "T09:00:00Z";
    s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480; s.moving_s = 1980; s.distance_m = 8000;
    s.gait[0].speed_mean = 1.6; s.gait[1].speed_mean = 3.6; s.gait[2].speed_mean = 9.0;
    s.race.present = true; s.race.breed = "PSI";
    double g = d % 4 == 0 ? 600 : 0;
    s.race.kb_band_m[0] = 1000; s.race.kb_band_m[1] = 0; s.race.kb_band_m[2] = g;
    s.race.kb_canter_m = 1000; s.race.kb_gallop_m = g; s.race.kb_bone_pct = 0.2;
    hs.push_back(s);
  }
  TrainingConfig tc; tc.planner.calendar_week = false;
  TrainingResult r = analyse_training(hs, training_day_text(F0 + 69), tc);
  CHECK(r.week.available && r.week.ex.horizon.available && r.week.ex.horizon.wk.size() == 4);
  json::Value o;
  CHECK(json::parse(training_to_json(r, tc), &o, &err));
  const json::Value& ps = o["estado"]["planificador"]["semana_siguiente"]["explicacion"]["proyeccion_semanas"];
  CHECK(ps.type == json::Value::OBJ && ps["disponible"].boolean(false) && ps["semanas_horizonte"].num() == 4);
  CHECK(ps["semanas"].a.size() == 4 && ps["semanas"][0]["reglas"].a.size() == 6 && ps["primera_semana"].a.size() == 6);
  CHECK(ps["semanas"][0]["reglas"][0]["regla"].str() == "A1_CANTER_30D" && ps["semanas"][0]["reglas"][0]["unidad"].str() == "M");
  CHECK(ps["semanas"][0]["reglas"][3]["estado"].str() == "SIN_DATOS" && ps["semanas"][0]["reglas"][3]["valor"].is_null());   // P5 < 180 d
  CHECK(!ps["validado"].boolean(true) && !ps["texto"].str().empty());
  CHECK(o["estado"]["planificador"]["semana_siguiente"]["explicacion"]["parametros"]["etiquetas"]["horizonte_semanas"].str() == "I");
  // apagado: null y la propuesta y el estado no cambian
  TrainingConfig off = tc; off.planner.ex_horizon_weeks = 0;
  TrainingResult r2 = analyse_training(hs, training_day_text(F0 + 69), off);
  CHECK(r2.level == r.level && r2.week.days.size() == r.week.days.size());
  for (size_t i = 0; i < r.week.days.size(); i++) CHECK(r.week.days[i].type == r2.week.days[i].type);
  json::Value o2;
  CHECK(json::parse(training_to_json(r2, off), &o2, &err));
  CHECK(o2["estado"]["planificador"]["semana_siguiente"]["explicacion"]["proyeccion_semanas"].is_null());
}
