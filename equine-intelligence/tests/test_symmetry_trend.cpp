// SY1 (TRAINING 1.34.0, KB 1.63.0): tendencia propia de la simetría de la cincha al trote. Referencias a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long D0 = 20600;
SessionSummary sess(int i, long day, double amp, double timing, int windows = 10, const std::string& surf = "ARENA") {
  SessionSummary s;
  s.id = "S" + std::to_string(i); s.horse = "LUNA"; s.date_utc = training_day_text(D0 + day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 300;
  s.moving_s = 1800; s.distance_m = 7000; s.surface = surf; s.has_imu = true;
  if (std::isfinite(amp)) {
    s.sym.present = true; s.sym.imu = 1; s.sym.windows = windows; s.sym.amp = amp; s.sym.amp_iqr = 0.05;
    s.sym.timing = timing; s.sym.half = 0.93;
  }
  return s;
}

std::vector<SessionSummary> base() {
  return {sess(0, 0, 0.50, 0.050),     // primera sesión apta: habituación, fuera de la línea base
          sess(1, 5, 0.10, 0.010), sess(2, 10, 0.12, 0.000), sess(3, 15, 0.08, 0.020), sess(4, 20, 0.11, 0.010),
          sess(9, 22, 0.90, 0.200, 3),  // 3 ventanas (< 5): no apta
          sess(5, 25, 0.30, 0.012)};
}

}  // namespace

// S5 frente a S1–S4: amplitud mediana 0,105; MAD·1,4826 = 0,014826 < suelo 0,03 → z = 0,195/0,03 = 6,5 (cambio).
// Temporal: mediana 0,01; 0,007413 < 0,01 → z = 0,002/0,01 = 0,2. Persistencia en S3–S5: S3 sin comparables (2),
// S4 z = 0,01/0,03 = 0,333 → solo S5 → CAMBIO_PUNTUAL.
EQ_TEST(symmetry_trend, sy1_point_change_by_hand) {
  std::vector<SessionSummary> h = base();
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  const SymmetryTrendStatus& t = r.sy1;
  CHECK(t.available && t.state == "CAMBIO_PUNTUAL");
  CHECK(t.last_id == "S5" && t.surface == "ARENA" && t.last_windows == 10);
  CHECK(t.comparables.size() == 4 && t.comparables[0] == "S1" && t.comparables[3] == "S4");
  CHECK(t.excluded_first == "S0");
  CHECK_NEAR(t.amp.baseline, 0.105, 1e-12);
  CHECK(t.amp.floor_used);
  CHECK_NEAR(t.amp.spread, 0.03, 1e-12);
  CHECK_NEAR(t.amp.z, 6.5, 1e-9);
  CHECK(t.amp.change && t.amp.same_sign == 1);
  CHECK_NEAR(t.timing.baseline, 0.01, 1e-12);
  CHECK_NEAR(t.timing.z, 0.2, 1e-9);
  CHECK(!t.timing.change);
  CHECK(t.evaluated == 2 && !t.coincides_note);
  CHECK(t.series.size() == 6 && t.series[0].id == "S0" && std::isnan(t.series[0].z_amp));
  CHECK_NEAR(t.series[4].z_amp, 1.0 / 3.0, 1e-9);   // S4
  CHECK(t.text.find("no indica qué extremidad") != std::string::npos);

  json::Value v; std::string err;
  TrainingConfig c;
  CHECK(json::parse(training_symmetry_trend_json(t, c), &v, &err));
  CHECK(v["regla"].str() == "SY1" && v["nivel"].str() == "INFO" && !v["cambia_estado"].boolean(true) && !v["validado"].boolean(true));
  CHECK_NEAR(v["amplitud"]["z"].num(0), 6.5, 1e-9);
  CHECK(v["amplitud"]["suelo_usado"].boolean(false));
  CHECK(v["parametros"]["etiquetas"]["misma_superficie"].str() == "E-r (Hardeman 2019)");
  CHECK(v["ultima"]["id"].str() == "S5" && v["primera_excluida"].str() == "S0");
  // El bloque sale en la historia con su nombre
  json::Value hv;
  CHECK(json::parse(training_to_json(r, TrainingConfig()), &hv, &err));
  CHECK(hv["estado"]["simetria_tendencia"]["estado"].str() == "CAMBIO_PUNTUAL");
}

// S6 (0,28) frente a S1–S5: mediana 0,11, MAD·1,4826 = 0,014826 → suelo; z = 0,17/0,03 = 5,667; S5 también ≥ 2 en el
// mismo sentido → CAMBIO_PERSISTENTE. Con valoración RARO coincide.
EQ_TEST(symmetry_trend, sy1_persistent_and_note) {
  std::vector<SessionSummary> h = base();
  SessionSummary s6 = sess(6, 28, 0.28, 0.010); s6.state = "RARO";
  h.push_back(s6);
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  const SymmetryTrendStatus& t = r.sy1;
  CHECK(t.state == "CAMBIO_PERSISTENTE");
  CHECK_NEAR(t.amp.baseline, 0.11, 1e-12);
  CHECK_NEAR(t.amp.z, 0.17 / 0.03, 1e-9);
  CHECK(t.amp.same_sign == 2 && t.evaluated == 3);
  CHECK(t.coincides_note);
  CHECK(t.text.find("2 de las 3") != std::string::npos);
  CHECK(t.text.find("Coincide con una valoración") != std::string::npos);
  // Sin vocabulario clínico en el texto propio
  for (const char* w : {"cojera", "lesión", "dolor", "diagn"}) CHECK(t.text.find(w) == std::string::npos);
}

// Superficie distinta: sin comparables en PLAYA → POCOS_DATOS; con misma_superficie=false vuelve a evaluarse.
EQ_TEST(symmetry_trend, sy1_surface_and_options) {
  std::vector<SessionSummary> h = base();
  h.back().surface = "PLAYA";
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  CHECK(r.sy1.available && r.sy1.state == "POCOS_DATOS" && r.sy1.comparables.empty() && std::isnan(r.sy1.amp.z));

  TrainingConfig c; std::string err; json::Value o;
  CHECK(json::parse("{\"simetria_tendencia\":{\"misma_superficie\":false,\"k\":3,\"excluir_primera\":false}}", &o, &err));
  CHECK(training_config_from_json(o, &c, &err));
  CHECK(!c.sy1.same_surface && !c.sy1.skip_first && c.sy1.k == 3);
  TrainingResult r2 = analyse_training(h, "", c);
  // Con S0 dentro: {0,50; 0,10; 0,12; 0,08; 0,11} → mediana 0,11; desviaciones 0,39 0,01 0,01 0,03 0 → MAD 0,01 → suelo.
  CHECK(r2.sy1.comparables.size() == 5 && r2.sy1.excluded_first.empty());
  CHECK_NEAR(r2.sy1.amp.z, (0.30 - 0.11) / 0.03, 1e-9);
  CHECK(r2.sy1.state == "CAMBIO_PUNTUAL");

  TrainingConfig bad;
  json::Value o2; CHECK(json::parse("{\"simetria_tendencia\":{\"k\":9}}", &o2, &err));
  CHECK(!training_config_from_json(o2, &bad, &err));
  json::Value o3; CHECK(json::parse("{\"simetria_tendencia\":{\"min_comparables\":5,\"max_comparables\":3}}", &o3, &err));
  CHECK(!training_config_from_json(o3, &bad, &err));
  json::Value o4; CHECK(json::parse("{\"simetria_tendencia\":false}", &o4, &err));
  TrainingConfig off; CHECK(training_config_from_json(o4, &off, &err));
  TrainingResult r3 = analyse_training(h, "", off);
  CHECK(!r3.sy1.enabled && !r3.sy1.available && r3.sy1.state == "SIN_DATOS");
}

// Sin simetría (o con pocas ventanas) → SIN_DATOS con campos null; el resumen compacto conserva el bloque.
EQ_TEST(symmetry_trend, sy1_no_data_and_roundtrip) {
  std::vector<SessionSummary> h = {sess(1, 0, NAN, NAN), sess(2, 3, 0.2, 0.01, 2)};
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  CHECK(!r.sy1.available && r.sy1.state == "SIN_DATOS");
  json::Value v; std::string err;
  CHECK(json::parse(training_symmetry_trend_json(r.sy1, TrainingConfig()), &v, &err));
  CHECK(v["ultima"].type == json::Value::NUL && v["amplitud"]["z"].type == json::Value::NUL);

  SessionSummary s = sess(7, 4, -0.0625, 0.0125, 12);
  json::Value sj; CHECK(json::parse(training_summary_to_json(s), &sj, &err));
  CHECK(sj["simetria_trote"].a.size() == 6);
  SessionSummary back; CHECK(training_summary_from_json(sj, &back, &err));
  CHECK(back.sym.present && back.sym.imu == 1 && back.sym.windows == 12);
  CHECK_NEAR(back.sym.amp, -0.0625, 1e-12);
  CHECK_NEAR(back.sym.timing, 0.0125, 1e-12);
  SessionSummary none = sess(8, 4, NAN, NAN);
  json::Value nj; CHECK(json::parse(training_summary_to_json(none), &nj, &err));
  CHECK(!nj.has("simetria_trote"));
}

// Lectura del grupo TROTE del bloque «simetria» del análisis: IMU de menor id; PASO, TODOS y sin mediana no cuentan.
EQ_TEST(symmetry_trend, sy1_reads_analysis_block) {
  const std::string a =
      "{\"formato\":\"avo-equine-analysis\",\"simetria\":{\"grupos\":["
      "{\"imu\":2,\"aire\":\"TROTE\",\"ventanas\":9,\"log_cociente_amplitud\":{\"mediana\":0.9,\"iqr\":0.1},\"asimetria_temporal\":{\"mediana\":0.2},\"similitud_mitades\":{\"mediana\":0.5}},"
      "{\"imu\":0,\"aire\":\"PASO\",\"ventanas\":13,\"log_cociente_amplitud\":{\"mediana\":0.47}},"
      "{\"imu\":0,\"aire\":\"TODOS\",\"ventanas\":29,\"log_cociente_amplitud\":{\"mediana\":0.48}},"
      "{\"imu\":0,\"aire\":\"TROTE\",\"ventanas\":16,\"log_cociente_amplitud\":{\"mediana\":0.4912,\"iqr\":0.06},\"asimetria_temporal\":{\"mediana\":-0.101},\"similitud_mitades\":{\"mediana\":0.91}},"
      "{\"imu\":1,\"aire\":\"TROTE\",\"ventanas\":12,\"log_cociente_amplitud\":{\"mediana\":null}}]}}";
  json::Value v; std::string err;
  CHECK(json::parse(a, &v, &err));
  SessionSummary s;
  CHECK(training_summary_from_analysis(v, TrainingConfig(), &s, &err));
  CHECK(s.sym.present && s.sym.imu == 0 && s.sym.windows == 16);
  CHECK_NEAR(s.sym.amp, 0.4912, 1e-12); CHECK_NEAR(s.sym.amp_iqr, 0.06, 1e-12);
  CHECK_NEAR(s.sym.timing, -0.101, 1e-12); CHECK_NEAR(s.sym.half, 0.91, 1e-12);
  CHECK(json::parse("{\"formato\":\"avo-equine-analysis\",\"simetria\":{\"grupos\":[]}}", &v, &err));
  SessionSummary e;
  CHECK(training_summary_from_analysis(v, TrainingConfig(), &e, &err));
  CHECK(!e.sym.present && training_summary_to_json(e).find("simetria_trote") == std::string::npos);
}
