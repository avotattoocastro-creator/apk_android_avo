// Planificador, capa 3 ampliada (TRAINING 1.30.0, KB 1.59.0): proyección de 60 d con la semana propuesta (EX4 A3,
// EX5 P5, EX6 A6C y A5/A6) y distancia de las carreras previstas (EX7). Valores calculados a mano en los comentarios.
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

// Semana F0+90 … F0+96 (referencia F0+89) con rápidos propuestos los días 91 y 94 a fast_m metros.
WeekPlan week(double fast_m, bool race93 = false) {
  WeekPlan w;
  w.available = true; w.from_day = F0 + 90; w.to_day = F0 + 96; w.plan_from_day = F0 + 90;
  w.fast_max_m = fast_m;
  for (long d = 90; d <= 96; d++) {
    PlanDay x; x.day = F0 + d;
    x.type = (d == 91 || d == 94) ? "RAPIDO" : (race93 && d == 93) ? "CARRERA" : "LENTO";
    w.days.push_back(x);
  }
  return w;
}
// Días F0 … F0+89 con 1000 m de canter; galope g(d) metros (0: sin galope).
template <class G> Daily daily(G g) {
  Daily m;
  for (long d = 0; d <= 89; d++) m[F0 + d] = {g(d), 1000.0};
  return m;
}
const PlanProjectionLong* get(const WeekPlan& w, const char* rule) {
  for (const auto& p : w.ex.proj_long) if (p.rule == rule) return &p;
  return nullptr;
}
bool has_note(const WeekPlan& w, const char* rule) {
  for (const auto& n : w.notes) if (n.rule == rule) return true;
  return false;
}

}  // namespace

// Caso A: rápido cada 4 días (d % 4 == 0): 500 m hasta el día 66 y 800 m desde el 67. Semana: 2 × 800 m (91 y 94).
// EX4 (A3): ventana F0+67 … F0+96; hechos 68, 72, 76, 80, 84, 88 = 6 × 800 = 4800; propuestos 1600 → 6400.
//   Anteriores F0+37 … F0+66: 40, 44, 48, 52, 56, 60, 64 = 7 × 500 = 3500. Cociente 6400/3500 = 1,828571 > 1,4 → SUPERA.
//   Margen = 1,4 × 3500 − 4800 = 100 m.
// EX5 (P5) con P75 propio de 60 m/día: ventana F0+37 … F0+96 (60 d): 3500 + 4800 + 1600 = 9900 → 165 m/día; fuera del
//   último mes (F0+37 … F0+66) 3500/30 = 116,67 > 60 → SUPERA; margen max(0, 3600 − 8300) = 0.
//   Con P75 150: 165 > 150 pero 116,67 < 150 → CERCA (solo el último mes). Con P75 200: CERCA desde 180 → DENTRO.
// EX6 (A6C) al último rápido propuesto F0+94: 60 d = F0+35 … F0+94: 36 … 88 (14) + 91 + 94 = 16; 90 d = F0+5 … F0+94:
//   8 … 88 (21) + 2 = 23 → 16/23 + 1 = 1,695652 > 1,65 → DENTRO. A5/A6: último real 88, primer propuesto 91 → 3 d, DENTRO.
EQ_TEST(plan_projection, ramp_p5_ratio_return) {
  TrainingConfig c;
  Daily m = daily([](long d) { return d % 4 == 0 ? (d <= 66 ? 500.0 : 800.0) : 0.0; });
  WeekPlan w = week(800);
  w.p5_p75_m = 60;
  training_plan_project_long(&w, m, F0 + 89, F0, c);
  CHECK(w.ex.proj_long.size() == 4);
  const PlanProjectionLong* a3 = get(w, "A3_RAMPA");
  CHECK(a3 && a3->from_day == F0 + 67 && a3->to_day == F0 + 96);
  CHECK_NEAR(a3->done_m, 4800, 1e-9); CHECK_NEAR(a3->planned_m, 1600, 1e-9); CHECK_NEAR(a3->projected_m, 6400, 1e-9);
  CHECK_NEAR(a3->prev_m, 3500, 1e-9); CHECK_NEAR(a3->value, 6400.0 / 3500.0, 1e-12);
  CHECK_NEAR(a3->limit, 1.4, 1e-12); CHECK_NEAR(a3->watch, 1.26, 1e-12); CHECK_NEAR(a3->room_m, 100, 1e-9);
  CHECK(a3->state == "SUPERA" && a3->unit == "COCIENTE" && a3->text.find("cociente 1.83") != std::string::npos);
  CHECK(has_note(w, "PLANIFICADOR_EX4"));
  const PlanProjectionLong* p5 = get(w, "PLANIFICADOR_P5");
  CHECK(p5 && p5->from_day == F0 + 37);
  CHECK_NEAR(p5->done_m, 8300, 1e-9); CHECK_NEAR(p5->projected_m, 9900, 1e-9); CHECK_NEAR(p5->value, 165, 1e-9);
  CHECK_NEAR(p5->older_mean_m, 3500.0 / 30.0, 1e-9); CHECK_NEAR(p5->room_m, 0, 1e-12);
  CHECK(p5->state == "SUPERA" && has_note(w, "PLANIFICADOR_EX5"));
  const PlanProjectionLong* r = get(w, "A6C_COCIENTE_GALOPE");
  CHECK(r && r->g60 == 16 && r->g90 == 23 && r->to_day == F0 + 94 && r->from_day == F0 + 5);
  CHECK_NEAR(r->value, 16.0 / 23.0 + 1.0, 1e-12); CHECK_NEAR(r->watch, 1.65, 1e-12);
  CHECK(r->state == "DENTRO");
  const PlanProjectionLong* v = get(w, "A5A6_VUELTA");
  CHECK(v && v->first_fast_day == F0 + 91 && v->from_day == F0 + 88);
  CHECK_NEAR(v->value, 3, 1e-12); CHECK(v->state == "DENTRO" && !has_note(w, "PLANIFICADOR_EX6"));

  WeekPlan w2 = week(800); w2.p5_p75_m = 150;
  training_plan_project_long(&w2, m, F0 + 89, F0, c);
  CHECK(get(w2, "PLANIFICADOR_P5")->state == "CERCA" && get(w2, "PLANIFICADOR_P5")->reason.find("último mes") != std::string::npos);
  CHECK(!has_note(w2, "PLANIFICADOR_EX5"));
  WeekPlan w3 = week(800); w3.p5_p75_m = 200;
  training_plan_project_long(&w3, m, F0 + 89, F0, c);
  CHECK(get(w3, "PLANIFICADOR_P5")->state == "DENTRO");
  CHECK_NEAR(get(w3, "PLANIFICADOR_P5")->room_m, 200.0 * 60 - 8300, 1e-9);
  // con 300 m propuestos: 4800 + 600 = 5400 / 3500 = 1,542857 → SUPERA igual; con 0 rápidos de más (tope 0): ver EX4 CERCA
  // CERCA: anteriores 3500, hechos 4800 → 4800/3500 = 1,3714 ≥ 1,26 y ≤ 1,4 si no se propone nada
  WeekPlan w4 = week(800);
  for (auto& x : w4.days) x.type = "LENTO";
  training_plan_project_long(&w4, m, F0 + 89, F0, c);
  CHECK(get(w4, "A3_RAMPA")->state == "CERCA");
  CHECK_NEAR(get(w4, "A3_RAMPA")->value, 4800.0 / 3500.0, 1e-12);
  CHECK(get(w4, "A6C_COCIENTE_GALOPE")->state == "SIN_DATOS" && get(w4, "A5A6_VUELTA")->state == "SIN_DATOS");
}

// Caso B: galope (600 m) en 0, 4, …, 28 y el día 60. Al último propuesto F0+94: 60 d → 60, 91, 94 = 3; 90 d (F0+5 …)
// → 8 … 28 (6) + 60 + 91 + 94 = 9 → 3/9 + 1 = 1,3333 ≤ 1,6 → SUPERA y pauta EX6. A5/A6: 91 − 60 = 31 d → DENTRO.
// A3: anteriores F0+37 … F0+66 = 600 (día 60); ventana F0+67 … F0+96 = 0 + 1200 → 2,0 > 1,4 → SUPERA.
EQ_TEST(plan_projection, spaced_gallop_a6c) {
  TrainingConfig c;
  Daily m = daily([](long d) { return (d <= 28 && d % 4 == 0) || d == 60 ? 600.0 : 0.0; });
  WeekPlan w = week(600);
  training_plan_project_long(&w, m, F0 + 89, F0, c);
  const PlanProjectionLong* r = get(w, "A6C_COCIENTE_GALOPE");
  CHECK(r->g60 == 3 && r->g90 == 9);
  CHECK_NEAR(r->value, 4.0 / 3.0, 1e-12);
  CHECK(r->state == "SUPERA" && has_note(w, "PLANIFICADOR_EX6"));
  CHECK_NEAR(get(w, "A5A6_VUELTA")->value, 31, 1e-12);
  CHECK(get(w, "A5A6_VUELTA")->state == "DENTRO");
  CHECK_NEAR(get(w, "A3_RAMPA")->value, 2.0, 1e-12);
  CHECK(get(w, "A3_RAMPA")->state == "SUPERA");
  CHECK(get(w, "PLANIFICADOR_P5")->state == "SIN_DATOS" && get(w, "PLANIFICADOR_P5")->reason.find("180 d") != std::string::npos);
}

// Caso C: vuelta tras descanso. Galope solo hasta el día 20 → primer propuesto 91: 71 d ≥ 60 → CERCA (A5) con pauta.
// Solo el día 0 → 91 d ≥ 90 → SUPERA (A6). A3 sin galope en los 30 d anteriores → DENTRO con motivo.
EQ_TEST(plan_projection, return_after_rest) {
  TrainingConfig c;
  Daily m = daily([](long d) { return d <= 20 && d % 4 == 0 ? 600.0 : 0.0; });
  WeekPlan w = week(400);
  training_plan_project_long(&w, m, F0 + 89, F0, c);
  const PlanProjectionLong* v = get(w, "A5A6_VUELTA");
  CHECK_NEAR(v->value, 71, 1e-12); CHECK_NEAR(v->limit, 90, 1e-12); CHECK_NEAR(v->watch, 60, 1e-12);
  CHECK(v->state == "CERCA" && v->unit == "DIAS");
  bool a5 = false;
  for (const auto& n : w.notes) if (n.rule == "PLANIFICADOR_EX6" && n.text.find("A5") != std::string::npos) a5 = true;
  CHECK(a5);
  const PlanProjectionLong* a3 = get(w, "A3_RAMPA");
  CHECK(a3->state == "DENTRO" && a3->reason.find("A3 no aplica") != std::string::npos && std::isnan(a3->value));
  Daily m2 = daily([](long d) { return d == 0 ? 600.0 : 0.0; });
  WeekPlan w2 = week(400);
  training_plan_project_long(&w2, m2, F0 + 89, F0, c);
  CHECK_NEAR(get(w2, "A5A6_VUELTA")->value, 91, 1e-12);
  CHECK(get(w2, "A5A6_VUELTA")->state == "SUPERA");
  bool eco = false;
  for (const auto& n : w2.notes) if (n.rule == "PLANIFICADOR_EX6" && n.text.find("ecografía") != std::string::npos) eco = true;
  CHECK(eco);
  // sin ningún galope real: se cuenta desde la primera sesión con carga (F0) → 91 d
  Daily m3 = daily([](long) { return 0.0; });
  WeekPlan w3 = week(400);
  training_plan_project_long(&w3, m3, F0 + 89, F0, c);
  CHECK_NEAR(get(w3, "A5A6_VUELTA")->value, 91, 1e-12);
  CHECK(get(w3, "A5A6_VUELTA")->text.find("primera sesión") != std::string::npos);
}

// Sin datos: sin carga, distancia propuesta desconocida, historia corta y carrera sin distancia.
EQ_TEST(plan_projection, missing_data) {
  TrainingConfig c;
  WeekPlan w = week(800);
  training_plan_project_long(&w, Daily(), F0 + 89, F0, c);
  CHECK(w.ex.proj_long.size() == 4);
  for (const auto& p : w.ex.proj_long) CHECK(p.state == "SIN_DATOS" && std::isnan(p.value) && !p.reason.empty());
  Daily m = daily([](long d) { return d % 4 == 0 ? 500.0 : 0.0; });
  WeekPlan u = week(std::nan(""));
  training_plan_project_long(&u, m, F0 + 89, F0, c);
  CHECK(get(u, "A3_RAMPA")->state == "SIN_DATOS" && std::isnan(get(u, "A3_RAMPA")->planned_m));
  CHECK(get(u, "A6C_COCIENTE_GALOPE")->state != "SIN_DATOS");   // los días sí se conocen
  WeekPlan s = week(800);
  training_plan_project_long(&s, m, F0 + 89, F0 + 50, c);   // historia desde F0+50: < 60 d al final de la semana
  CHECK(get(s, "A3_RAMPA")->state == "SIN_DATOS" && get(s, "A3_RAMPA")->reason.find("60 d") != std::string::npos);
  CHECK(get(s, "A6C_COCIENTE_GALOPE")->state == "SIN_DATOS");
  // carrera sin distancia el día 93: A3 SIN_DATOS; con distancia 1600 (opción): entra entera como galope
  WeekPlan r = week(800, true);
  training_plan_project_long(&r, m, F0 + 89, F0, c);
  CHECK(get(r, "A3_RAMPA")->state == "SIN_DATOS");
  TrainingConfig c2;
  c2.planner.race_distance_m = {{F0 + 93, 1600}};
  WeekPlan r2 = week(800, true);
  training_plan_project_long(&r2, m, F0 + 89, F0, c2);
  // hechos F0+67 … F0+89: 68 … 88 = 6 × 500 = 3000; propuestos 800 + 1600 + 800 = 3200 → 6200
  CHECK_NEAR(get(r2, "A3_RAMPA")->planned_m, 3200, 1e-9); CHECK_NEAR(get(r2, "A3_RAMPA")->projected_m, 6200, 1e-9);
  CHECK(get(r2, "A6C_COCIENTE_GALOPE")->g60 == 14 + 3);
  c2.planner.race_gallop_fraction = 0.75;
  WeekPlan r3 = week(800, true);
  training_plan_project_long(&r3, m, F0 + 89, F0, c2);
  CHECK_NEAR(get(r3, "A3_RAMPA")->planned_m, 2800, 1e-9);
  CHECK(std::isnan(training_plan_race_distance(c, F0 + 93)));
  CHECK_NEAR(training_plan_race_distance(c2, F0 + 93), 1600, 1e-12);
}

// Opciones JSON y salida en la historia completa.
EQ_TEST(plan_projection, options_and_json) {
  TrainingConfig c; json::Value v; std::string err;
  CHECK(json::parse("{\"carreras_previstas\":[\"2026-03-01\",{\"fecha\":\"2026-03-15\",\"distancia_m\":1400},{\"fecha\":\"2026-03-29\"}],"
                    "\"planificador\":{\"explicacion\":{\"proyeccion_60d\":false,\"a6c_margen_cerca\":0.1,\"carrera_fraccion_galope\":0.9}}}", &v, &err));
  CHECK(training_config_from_json(v, &c, &err));
  CHECK(c.kb.planned_race_days.size() == 3 && c.planner.race_distance_m.size() == 1);
  long d15 = 0; CHECK(training_parse_day("2026-03-15", &d15));
  CHECK(c.planner.race_distance_m[0].first == d15 && c.planner.race_distance_m[0].second == 1400);
  CHECK(!c.planner.ex_long); CHECK_NEAR(c.planner.ex_a6c_watch_margin, 0.1, 1e-12); CHECK_NEAR(c.planner.race_gallop_fraction, 0.9, 1e-12);
  const char* bad[] = {"{\"carreras_previstas\":[{\"fecha\":\"2026-03-15\",\"distancia_m\":100}]}",
                       "{\"carreras_previstas\":[{\"distancia_m\":1600}]}",
                       "{\"planificador\":{\"explicacion\":{\"proyeccion_60d\":1}}}",
                       "{\"planificador\":{\"explicacion\":{\"carrera_fraccion_galope\":1.2}}}",
                       "{\"planificador\":{\"explicacion\":{\"a6c_margen_cerca\":-0.1}}}"};
  for (const char* b : bad) {
    TrainingConfig x; json::Value y;
    CHECK(json::parse(b, &y, &err));
    CHECK(!training_config_from_json(y, &x, &err) && !err.empty());
  }
  // historia de 70 días con rápido de 600 m cada 4 días → la explicación trae proyeccion_60d con 4 entradas
  std::vector<SessionSummary> h;
  for (int d = 0; d <= 69; d++) {
    SessionSummary s;
    s.id = "P" + std::to_string(d); s.horse = "BRISA"; s.day = F0 + d; s.date_utc = training_day_text(F0 + d) + "T09:00:00Z";
    s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480; s.moving_s = 1980; s.distance_m = 8000;
    s.gait[0].speed_mean = 1.6; s.gait[1].speed_mean = 3.6; s.gait[2].speed_mean = 9.0;
    s.race.present = true; s.race.breed = "PSI";
    double g = d % 4 == 0 ? 600 : 0;
    s.race.kb_band_m[0] = 1000; s.race.kb_band_m[1] = 0; s.race.kb_band_m[2] = g;
    s.race.kb_canter_m = 1000; s.race.kb_gallop_m = g; s.race.kb_bone_pct = 0.2;
    h.push_back(s);
  }
  TrainingConfig tc; tc.planner.calendar_week = false;
  TrainingResult r = analyse_training(h, training_day_text(F0 + 69), tc);
  CHECK(r.week.available && r.week.ex.proj_long.size() == 4);
  // A3: régimen estable, ventana de 30 d ≈ anteriores → DENTRO o CERCA, nunca SIN_DATOS
  CHECK(get(r.week, "A3_RAMPA")->state != "SIN_DATOS");
  std::string js = training_to_json(r, tc);
  json::Value o;
  CHECK(json::parse(js, &o, &err));
  const json::Value& ex = o["estado"]["planificador"]["semana_siguiente"]["explicacion"];
  CHECK(ex["proyeccion_60d"].type == json::Value::ARR && ex["proyeccion_60d"].a.size() == 4);
  CHECK(ex["proyeccion_60d"][0]["regla"].str() == "A3_RAMPA" && ex["proyeccion_60d"][0]["unidad"].str() == "COCIENTE");
  CHECK(ex["proyeccion_60d"][1]["estado"].str() == "SIN_DATOS" && ex["proyeccion_60d"][1]["valor"].is_null());   // P5 < 180 d
  CHECK(ex["carreras_con_distancia"].num() == 0 && ex["parametros"]["proyeccion_60d"].boolean(false));
  CHECK(ex["parametros"]["etiquetas"]["carrera_fraccion_galope"].str() == "I");
  // proyección apagada: null y la propuesta no cambia
  TrainingConfig off = tc; off.planner.ex_long = false;
  TrainingResult r2 = analyse_training(h, training_day_text(F0 + 69), off);
  CHECK(r2.week.ex.proj_long.empty() && r2.level == r.level);
  for (size_t i = 0; i < r.week.days.size(); i++) CHECK(r.week.days[i].type == r2.week.days[i].type);
  json::Value o2;
  CHECK(json::parse(training_to_json(r2, off), &o2, &err));
  CHECK(o2["estado"]["planificador"]["semana_siguiente"]["explicacion"]["proyeccion_60d"].is_null());
}
