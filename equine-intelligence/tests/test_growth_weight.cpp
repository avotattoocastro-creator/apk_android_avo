// SO3: peso frente a la tendencia propia de crecimiento en potros (TRAINING 1.16.0, KB 1.43.0).
// Valores de referencia calculados a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long G0 = 20500;   // 2026-02-16

void add(TrainingConfig* c, long d, double kg) { TrainingConfig::Weighing w; w.day = G0 + d; w.kg = kg; c->bw.weighings.push_back(w); }

// Potro de 2 años que crece 0,5 kg/d (400 kg el día 0) hasta el día 41 y pesa 412 / 412,5 / 413 kg los días 42–44.
TrainingConfig growing_colt(int age) {
  TrainingConfig c;
  c.planner.age_years = age;
  for (int d = 0; d <= 41; d++) add(&c, d, 400 + 0.5 * d);
  add(&c, 42, 412); add(&c, 43, 412.5); add(&c, 44, 413);
  return c;
}
const std::vector<SessionSummary> kNone;

}  // namespace

// Ajuste: días 0–37 (fit_to = 44 − 7 = 37; desde 37 − 56 + 1 = −18) → recta exacta, pendiente 0,5 kg/d (3,5 kg/semana),
// 418,5 kg el día 37. Esperado: día 42 = 421, 43 = 421,5, 44 = 422. Desvíos: (412 − 421)/421 = −2,1378 %,
// (412,5 − 421,5)/421,5 = −2,1352 %, (413 − 422)/422 = −2,1327 % → 3 mañanas ≤ −2 % → SO3 AVISO, dirección BAJA.
// PE2 en cambio: mediana de los días 37–43 {412, 412,5, 418,5, 419, 419,5, 420, 420,5} = 419 → 413 = −1,43 %: NORMAL.
EQ_TEST(peso_crecimiento, so3_detects_loss_hidden_by_flat_median) {
  TrainingConfig c = growing_colt(2);
  BodyWeightStatus w = training_body_weight(kNone, G0 + 44, false, c);
  const WeightGrowth& g = w.growth;
  CHECK(g.applies && g.evaluated);
  CHECK(g.age_years == 2 && g.age_origin == "EDAD_ANOS");
  CHECK(g.n == 38 && g.fit_to == G0 + 37 && g.fit_from == G0 - 18 && g.fit_last == G0 + 37);
  CHECK_NEAR(g.slope_kg_day, 0.5, 1e-9);
  CHECK(!g.slope_clamped);
  CHECK_NEAR(g.intercept_kg, 418.5, 1e-9);
  CHECK_NEAR(g.resid_sd_kg, 0, 1e-6);
  CHECK(g.extrap_days == 7);
  CHECK_NEAR(g.expected_kg, 422, 1e-9);
  CHECK_NEAR(g.dev_pct, 100.0 * (413 - 422) / 422, 1e-9);
  CHECK(g.grade == "AVISO" && g.direction == "BAJA" && g.run == 3 && g.run_from == G0 + 42);
  // PE2 no lo ve
  CHECK(w.grade == "NORMAL" && w.direction.empty());
  CHECK_NEAR(w.last_dev_pct, 100.0 * (413 - 419) / 419, 1e-9);
  bool so3 = false; for (const auto& m : w.marks) if (m.rule == "SO3" && m.level == "AVISO") so3 = true;
  CHECK(so3);
  // serie: desvío frente a la tendencia solo en los pesajes posteriores al ajuste
  bool ok42 = false, none10 = false;
  for (const auto& p : w.series) {
    if (p.day == G0 + 42) ok42 = std::fabs(p.trend_kg - 421) < 1e-9 && std::fabs(p.trend_dev_pct - 100.0 * (412 - 421) / 421) < 1e-9;
    if (p.day == G0 + 30) none10 = std::isnan(p.trend_kg) && std::isnan(p.trend_dev_pct);
  }
  CHECK(ok42 && none10);
  // SO1: con A9 la bajada frente a la tendencia cuenta como la señal de peso
  BodyWeightStatus w9 = training_body_weight(kNone, G0 + 44, true, c);
  CHECK(w9.so1);
  bool so1 = false; for (const auto& m : w9.marks) if (m.rule == "SO1" && m.text.find("SO3") != std::string::npos) so1 = true;
  CHECK(so1);
}

// No se aplica a caballos de más edad ni sin edad; desactivable por opción.
EQ_TEST(peso_crecimiento, so3_only_for_young_horses_with_age) {
  BodyWeightStatus w3 = training_body_weight(kNone, G0 + 44, false, growing_colt(3));
  CHECK(!w3.growth.applies && !w3.growth.evaluated && w3.growth.grade == "SIN_DATOS");
  CHECK(w3.growth.reason.find("edad 3") != std::string::npos);
  CHECK(!training_body_weight(kNone, G0 + 44, true, growing_colt(3)).so1);   // PE2 normal y SO3 no aplica
  TrainingConfig nc = growing_colt(-1);
  BodyWeightStatus wn = training_body_weight(kNone, G0 + 44, false, nc);
  CHECK(!wn.growth.applies && wn.growth.reason.find("sin edad") != std::string::npos);
  TrainingConfig off = growing_colt(2); off.bw.growth_enabled = false;
  CHECK(!training_body_weight(kNone, G0 + 44, false, off).growth.evaluated);
  // edad por fecha de nacimiento: nacido en 2024 → 2 años en 2026
  TrainingConfig fb = growing_colt(-1);
  CHECK(training_parse_day("2024-04-10", &fb.planner.birth_day)); fb.planner.has_birth = true;
  BodyWeightStatus wb = training_body_weight(kNone, G0 + 44, false, fb);
  CHECK(wb.growth.evaluated && wb.growth.age_years == 2 && wb.growth.age_origin == "FECHA_NACIMIENTO");
}

// Pendiente negativa en el ajuste: se recorta a 0 (se espera peso estable). Días 0–41: 450 − 0,2·d; días 42–44: 430.
// Media del ajuste (días 0–37) = 450 − 0,2·18,5 = 446,3 → (430 − 446,3)/446,3 = −3,652 % → AVISO (no ALTO).
EQ_TEST(peso_crecimiento, so3_negative_slope_is_clamped) {
  TrainingConfig c; c.planner.age_years = 2;
  for (int d = 0; d <= 41; d++) add(&c, d, 450 - 0.2 * d);
  add(&c, 42, 430); add(&c, 43, 430); add(&c, 44, 430);
  BodyWeightStatus w = training_body_weight(kNone, G0 + 44, false, c);
  const WeightGrowth& g = w.growth;
  CHECK(g.evaluated && g.slope_clamped);
  CHECK_NEAR(g.raw_slope_kg_day, -0.2, 1e-9);
  CHECK_NEAR(g.slope_kg_day, 0, 1e-12);
  CHECK_NEAR(g.expected_kg, 446.3, 1e-9);
  CHECK_NEAR(g.dev_pct, 100.0 * (430 - 446.3) / 446.3, 1e-9);
  CHECK(g.grade == "AVISO" && g.run == 3);
  bool note = false; for (const auto& n : w.notes) if (n.find("SO3") != std::string::npos) note = true;
  CHECK(note);
}

// Subida frente a la tendencia: INFO, nunca AVISO. Pocos pesajes o extrapolación larga: sin evaluar.
EQ_TEST(peso_crecimiento, so3_gain_is_info_and_insufficient_data) {
  TrainingConfig c; c.planner.age_years = 2;
  for (int d = 0; d <= 41; d++) add(&c, d, 400 + 0.5 * d);
  add(&c, 42, 432); add(&c, 43, 432); add(&c, 44, 432);   // esperado 421–422 → +2,6 %, +2,5 %, +2,4 %
  BodyWeightStatus w = training_body_weight(kNone, G0 + 44, false, c);
  CHECK(w.growth.direction == "SUBE" && w.growth.grade == "AVISO");
  bool info = false, aviso = false;
  for (const auto& m : w.marks) if (m.rule == "SO3") { if (m.level == "INFO") info = true; if (m.level == "AVISO") aviso = true; }
  CHECK(info && !aviso);
  // 3 pesajes en el ajuste
  TrainingConfig s; s.planner.age_years = 2;
  add(&s, 0, 400); add(&s, 20, 410); add(&s, 37, 418); add(&s, 42, 410); add(&s, 43, 410); add(&s, 44, 410);
  BodyWeightStatus ws = training_body_weight(kNone, G0 + 44, false, s);
  CHECK(ws.growth.applies && !ws.growth.evaluated && ws.growth.n == 3);
  CHECK(ws.growth.reason.find("pocos pesajes") != std::string::npos);
  // ajuste de 6 pesajes en 10 días: no abarca 21 d
  TrainingConfig t; t.planner.age_years = 2;
  for (int d = 28; d <= 37; d += 2) add(&t, d, 410 + 0.5 * d);
  add(&t, 37, 428.5); add(&t, 44, 425);
  BodyWeightStatus wt = training_body_weight(kNone, G0 + 44, false, t);
  CHECK(!wt.growth.evaluated && wt.growth.reason.find("abarca") != std::string::npos);
  // último pesaje del ajuste a 30 d del último pesaje: no se extrapola
  TrainingConfig e; e.planner.age_years = 2; e.bw.growth_fit_days = 90;
  for (int d = 0; d <= 24; d += 4) add(&e, d, 400 + 0.5 * d);
  add(&e, 54, 420); add(&e, 55, 420); add(&e, 56, 420);
  BodyWeightStatus we = training_body_weight(kNone, G0 + 56, false, e);
  CHECK(!we.growth.evaluated && we.growth.reason.find("no se extrapola") != std::string::npos);
}

// JSON del análisis de la historia y validación de opciones.
EQ_TEST(peso_crecimiento, so3_json_and_options) {
  TrainingConfig c = growing_colt(2);
  BodyWeightStatus w = training_body_weight(kNone, G0 + 44, false, c);
  json::Value v; std::string err;
  CHECK(json::parse(training_body_weight_json(w, c), &v, &err));
  const json::Value& g = v["crecimiento"];
  CHECK(g["regla"].str() == "SO3" && g["evaluado"].b && !g["validado"].b);
  CHECK(g["edad_anos"].num(0) == 2 && g["grado"].str() == "AVISO");
  CHECK(std::fabs(g["pendiente_kg_semana"].num(0) - 3.5) < 1e-9);
  CHECK(std::fabs(g["esperado_kg"].num(0) - 422) < 1e-9);
  CHECK(std::fabs(g["desvio_pct"].num(0) - (-2.13)) < 1e-9);
  CHECK(g["ajuste"]["pesajes"].num(0) == 38 && g["ajuste"]["hasta"].str() == training_day_text(G0 + 37));
  CHECK(g["persistencia"]["mananas"].num(0) == 3 && g["persistencia"]["direccion"].str() == "BAJA");
  CHECK(v["parametros"]["etiquetas"]["crecimiento_dias_ajuste"].str() == "I");
  CHECK(v["parametros"]["crecimiento_edad_max_anos"].num(0) == 2);
  bool has = false; for (const auto& r : v["reglas"].a) if (r.str() == "SO3") has = true;
  CHECK(has);
  const json::Value& last = v["serie"].a.back();
  CHECK(std::fabs(last["tendencia_kg"].num(0) - 422) < 1e-9);
  // sin edad: crecimiento sin evaluar, campos null
  BodyWeightStatus wn = training_body_weight(kNone, G0 + 44, false, growing_colt(-1));
  json::Value vn; CHECK(json::parse(training_body_weight_json(wn, c), &vn, &err));
  CHECK(vn["crecimiento"]["edad_anos"].is_null() && vn["crecimiento"]["esperado_kg"].is_null() && vn["crecimiento"]["ajuste"].is_null());
  // opciones
  auto parse = [](const std::string& s, TrainingConfig* out) {
    json::Value x; std::string e;
    return json::parse(s, &x, &e) && training_config_from_json(x, out, &e);
  };
  TrainingConfig o;
  CHECK(parse("{\"peso_corporal\":{\"crecimiento\":false,\"crecimiento_edad_max_anos\":3,\"crecimiento_dias_ajuste\":42}}", &o));
  CHECK(!o.bw.growth_enabled && o.bw.growth_max_age == 3 && o.bw.growth_fit_days == 42);
  TrainingConfig b1, b2, b3;
  CHECK(!parse("{\"peso_corporal\":{\"crecimiento\":1}}", &b1));
  CHECK(!parse("{\"peso_corporal\":{\"crecimiento_dias_ajuste\":7}}", &b2));
  CHECK(!parse("{\"peso_corporal\":{\"crecimiento_dias_ajuste\":20,\"crecimiento_min_dias\":21}}", &b3));
}
