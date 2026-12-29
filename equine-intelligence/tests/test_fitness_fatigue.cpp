// FF1 (TRAINING 1.36.0, KB 1.65.0): respuesta propia a la carga, modelo forma–fatiga de Banister. Referencias a mano.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long D0 = 20500;   // 2026-02-16

SessionResult sr(int i, long day, double ext, double trimp = NAN, double v200 = NAN) {
  SessionResult r;
  r.s.id = "F" + std::to_string(i); r.s.horse = "LUNA"; r.s.day = D0 + day; r.s.date_utc = training_day_text(D0 + day) + "T09:00:00Z";
  r.load.external = ext; r.cg_trimp = trimp;
  if (std::isfinite(v200)) { r.s.cardio.present = true; r.s.cardio.quality = "BUENA"; r.s.cardio.v200 = v200; }
  return r;
}

// Historia sintética que cumple el modelo exactamente: carga cambiante por bloques y V200 cada 5 días.
std::vector<SessionResult> synthetic(double p0, double k1, double k2, int days, bool trimp) {
  std::vector<SessionResult> v;
  std::vector<std::pair<long, double>> W;
  for (int d = 0; d < days; d++) {
    int wk = d / 7;
    double w = (d % 7 == 6) ? 0 : (wk % 3 == 0 ? 60 : wk % 3 == 1 ? 120 : 30) + (d % 7 == 2 ? 80 : 0);   // bloques y un día fuerte
    double F = 0, G = 0;
    for (const auto& x : W) { F += x.second * std::exp(-(d - x.first) / 42.0); G += x.second * std::exp(-(d - x.first) / 7.0); }
    double y = (d % 5 == 4) ? p0 + k1 * F - k2 * G : NAN;
    if (w > 0 || std::isfinite(y)) v.push_back(sr(d, d, trimp ? 999 : w, trimp ? w : NAN, y));   // con TRIMP la externa no se usa
    if (w > 0) W.push_back({d, w});
  }
  return v;
}

}  // namespace

// Dos cargas a mano: 100 el día 0; V200 el día 7 → F = 100·e^(−7/42) = 84,6482; G = 100·e^(−1) = 36,7879.
EQ_TEST(fitness_fatigue, hand_fitness_and_fatigue) {
  TrainingConfig c; c.ff.min_points = 4;
  std::vector<SessionResult> v = {sr(0, 0, 100), sr(1, 7, 0, NAN, 9.5)};
  FitnessFatigueStatus t = training_fitness_fatigue(v, D0 + 7, c);
  CHECK(t.state == "POCOS_DATOS" && t.points == 1);
  CHECK(t.series.size() == 1);
  CHECK_NEAR(t.series[0].fitness, 84.6482, 0.001);
  CHECK_NEAR(t.series[0].fatigue, 36.7879, 0.001);   // la carga del mismo día de la V200 no entra
  CHECK(t.load_source == "CARGA_EXTERNA");
  json::Value j; std::string err;
  CHECK(json::parse(training_fitness_fatigue_json(t, c), &j, &err));
  CHECK(j["regla"].str() == "FF1" && j["estado"].str() == "POCOS_DATOS" && !j["disponible"].boolean(true));
  CHECK(j["k1"].type == json::Value::NUL && j["pico_sin_carga"]["dias"].type == json::Value::NUL);
  CHECK(j["parametros"]["etiquetas"]["tau"].str() == "I-especie");
}

// Datos que cumplen el modelo: el ajuste recupera p0 = 9, k1 = 0,002 y k2 = 0,006; el pico sin carga cae en el día de
// t* = τ1·τ2/(τ1 − τ2)·ln(k2·G·τ1 / (k1·F·τ2)) contado desde mañana (redondeo al entero mejor).
EQ_TEST(fitness_fatigue, exact_recovery_and_peak) {
  TrainingConfig c;
  std::vector<SessionResult> v = synthetic(9.0, 0.002, 0.006, 120, true);
  long at = D0 + 119;
  FitnessFatigueStatus t = training_fitness_fatigue(v, at, c);
  CHECK(t.state == "AJUSTADO" && t.available);
  CHECK(t.load_source == "TRIMP" && t.trimp_filled == 0);
  CHECK(t.points == 24);
  CHECK_NEAR(t.p0, 9.0, 1e-6);
  CHECK_NEAR(t.k1, 0.002, 1e-8);
  CHECK_NEAR(t.k2, 0.006, 1e-8);
  CHECK_NEAR(t.r2, 1.0, 1e-9);
  CHECK(std::fabs(t.corr_fg) <= 0.95);
  CHECK_NEAR(t.v200_now, 9.0 + 0.002 * t.fitness_now - 0.006 * t.fatigue_now, 1e-9);
  double ts = 42.0 * 7.0 / 35.0 * std::log(0.006 * t.fatigue_now * 42.0 / (0.002 * t.fitness_now * 7.0));
  CHECK(ts > 0);
  CHECK(std::abs(t.peak_day_offset - (1 + (int)std::lround(ts))) <= 1);
  CHECK(t.projection.size() == 21);
  CHECK_NEAR(t.projection[0].v200, t.v200_now, 1e-12);
  CHECK(t.peak_gain >= 0);
  REPORT("FF1 ejemplo: F %.3f G %.3f v_hoy %.4f pico %d d %.4f t* %.3f\n", t.fitness_now, t.fatigue_now, t.v200_now, t.peak_day_offset, t.v200_peak, ts);
  // la proyección sin carga: forma y fatiga caen con sus τ
  double d5 = 9.0 + 0.002 * t.fitness_now * std::exp(-4 / 42.0) - 0.006 * t.fatigue_now * std::exp(-4 / 7.0);
  CHECK_NEAR(t.projection[4].v200, d5, 1e-9);
  json::Value j; std::string err;
  CHECK(json::parse(training_fitness_fatigue_json(t, c), &j, &err));
  CHECK(j["estado"].str() == "AJUSTADO" && j["fuente_carga"].str() == "TRIMP" && j["serie"].a.size() == 24);
  CHECK_NEAR(j["k2"].num(0), 0.006, 1e-6);
  CHECK(j["texto"].str().find("sin calibrar") != std::string::npos);
}

// Sin TRIMP en todas: carga externa (mismo resultado con la misma carga); con un 10 % sin TRIMP, relleno por la razón.
EQ_TEST(fitness_fatigue, load_source_and_fill) {
  TrainingConfig c;
  std::vector<SessionResult> v = synthetic(9.0, 0.002, 0.006, 120, false);
  FitnessFatigueStatus t = training_fitness_fatigue(v, D0 + 119, c);
  CHECK(t.load_source == "CARGA_EXTERNA" && t.state == "AJUSTADO");
  CHECK_NEAR(t.k2, 0.006, 1e-8);
  // TRIMP = 2 × externa en todas menos una: se rellena con la razón 2 → el mismo ajuste con k a la mitad
  for (auto& r : v) r.cg_trimp = 2 * r.load.external;
  v[3].cg_trimp = NAN;
  t = training_fitness_fatigue(v, D0 + 119, c);
  CHECK(t.load_source == "TRIMP" && t.trimp_filled == 1);
  CHECK_NEAR(t.k1, 0.001, 1e-8);
  CHECK_NEAR(t.k2, 0.003, 1e-8);
  CHECK(!t.notes.empty());
  // forzar externa
  c.ff.load_source = "EXTERNA";
  t = training_fitness_fatigue(v, D0 + 119, c);
  CHECK(t.load_source == "CARGA_EXTERNA");
  CHECK_NEAR(t.k1, 0.002, 1e-8);
}

// Datos que dan forma con efecto negativo (k1 < 0) → NO_IDENTIFICABLE; |r(F, G)| por encima del máximo → igual.
// V200 malas o ausentes → SIN_DATOS.
EQ_TEST(fitness_fatigue, not_identifiable_and_no_data) {
  TrainingConfig c;
  std::vector<SessionResult> v = synthetic(9.0, -0.002, 0.006, 120, false);
  FitnessFatigueStatus t = training_fitness_fatigue(v, D0 + 119, c);
  CHECK(t.state == "NO_IDENTIFICABLE" && !t.available);
  CHECK_NEAR(t.k1, -0.002, 1e-8);
  CHECK(!t.text.empty() && std::isnan(t.v200_now) && t.peak_day_offset == -1);
  TrainingConfig c2; c2.ff.max_corr = 0.4;   // r(F, G) de la historia sintética = 0,4622
  std::vector<SessionResult> v2 = synthetic(9.0, 0.002, 0.006, 120, false);
  FitnessFatigueStatus t2 = training_fitness_fatigue(v2, D0 + 119, c2);
  CHECK_NEAR(t2.corr_fg, 0.4622, 0.0001);
  CHECK(t2.state == "NO_IDENTIFICABLE" && t2.text.find("van juntas") != std::string::npos);
  // sin V200
  std::vector<SessionResult> w = {sr(0, 0, 50), sr(1, 3, 40)};
  t = training_fitness_fatigue(w, D0 + 3, c);
  CHECK(t.state == "SIN_DATOS" && t.points == 0);
  // V200 de un ECG no utilizable no cuenta
  w.push_back(sr(2, 5, 30, NAN, 9.1)); w.back().s.cardio.quality = "POBRE";
  t = training_fitness_fatigue(w, D0 + 5, c);
  CHECK(t.state == "SIN_DATOS");
  // pocas en el tiempo: 8 V200 en 14 días
  std::vector<SessionResult> z;
  for (int d = 0; d < 16; d++) z.push_back(sr(d, d, 40 + 10 * (d % 3), NAN, d >= 2 ? 9.0 : NAN));
  t = training_fitness_fatigue(z, D0 + 15, c);
  CHECK(t.state == "POCOS_DATOS" && t.points == 14 && t.span_days == 13);
  // sin sesiones y apagado
  t = training_fitness_fatigue({}, D0, c);
  CHECK(t.state == "SIN_DATOS");
  c.ff.enabled = false;
  t = training_fitness_fatigue(v, D0 + 59, c);
  CHECK(t.state == "DESACTIVADO");
}

EQ_TEST(fitness_fatigue, options) {
  TrainingConfig c; json::Value v; std::string err;
  CHECK(json::parse("{\"respuesta_carga\":{\"tau_forma_d\":50,\"tau_fatiga_d\":10,\"min_v200\":10,\"fuente\":\"EXTERNA\",\"horizonte_dias\":14}}", &v, &err));
  CHECK(training_config_from_json(v, &c, &err));
  CHECK_NEAR(c.ff.tau_fitness_d, 50, 1e-12); CHECK_NEAR(c.ff.tau_fatigue_d, 10, 1e-12);
  CHECK(c.ff.min_points == 10 && c.ff.load_source == "EXTERNA" && c.ff.horizon_days == 14);
  TrainingConfig d;
  CHECK(json::parse("{\"respuesta_carga\":false}", &v, &err)); CHECK(training_config_from_json(v, &d, &err)); CHECK(!d.ff.enabled);
  TrainingConfig e;
  CHECK(json::parse("{\"respuesta_carga\":{\"tau_forma_d\":10,\"tau_fatiga_d\":12}}", &v, &err)); CHECK(!training_config_from_json(v, &e, &err));
  CHECK(json::parse("{\"respuesta_carga\":{\"fuente\":\"OTRA\"}}", &v, &err)); CHECK(!training_config_from_json(v, &e, &err));
  CHECK(json::parse("{\"respuesta_carga\":{\"min_v200\":2}}", &v, &err)); CHECK(!training_config_from_json(v, &e, &err));
  CHECK(json::parse("{\"respuesta_carga\":3}", &v, &err)); CHECK(!training_config_from_json(v, &e, &err));
}

// En la historia completa: estado.respuesta_carga aparece y no cambia el nivel del caballo.
EQ_TEST(fitness_fatigue, in_history_json) {
  std::vector<SessionSummary> ss;
  for (int d = 0; d < 70; d += 2) {
    SessionSummary s; s.id = "H" + std::to_string(d); s.horse = "LUNA"; s.date_utc = training_day_text(D0 + d) + "T09:00:00Z";
    s.gait[0].duration_s = 900; s.gait[1].duration_s = 300 + 60 * (d % 6); s.gait[2].duration_s = 120 + 30 * ((d / 7) % 3);
    s.moving_s = s.gait[0].duration_s + s.gait[1].duration_s + s.gait[2].duration_s; s.distance_m = 6000; s.surface = "ARENA";
    if (d % 6 == 0) { s.cardio.present = true; s.cardio.quality = "BUENA"; s.cardio.v200 = 9.0 + 0.01 * (d % 5); }
    ss.push_back(s);
  }
  TrainingConfig c;
  TrainingResult r = analyse_training(ss, training_day_text(D0 + 69), c);
  json::Value j; std::string err;
  CHECK(json::parse(training_to_json(r, c), &j, &err));
  const json::Value& k = j["estado"]["respuesta_carga"];
  CHECK(k["regla"].str() == "FF1");
  CHECK(k["v200_puntos"].num(0) == 12);
  CHECK(!k["estado"].str().empty());
  CHECK(k["fuente_carga"].str() == "CARGA_EXTERNA");
}
