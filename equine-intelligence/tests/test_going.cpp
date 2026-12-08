// GO2–GO4: going y estado del terreno (TRAINING 1.17.0, KB 1.44.0). Valores de referencia calculados a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

SessionSummary mk(int d, double sl, const std::string& going, const std::string& surface = "ARENA") {
  SessionSummary s; s.id = "G" + std::to_string(d); s.horse = "LUNA"; s.date_utc = training_day_text(20500 + 3 * d);
  s.gait[2].duration_s = 300; s.moving_s = 1800; s.surface = surface; s.going = going;
  s.race.present = true; s.race.breed = "PSI"; s.race.ref_speed[0] = 14; s.race.sl_ref[0] = sl;
  return s;
}
SessionSummary fast(int d, double v600, const std::string& going, double hs_m = NAN) {
  SessionSummary s = mk(d, NAN, going);
  s.race.fast_efforts = 1; s.race.v_last_600 = v600; s.race.kb_hs_m = hs_m;
  return s;
}
// 8 comparables: BUENO 6,40 6,42 6,38 6,41 (media 6,4025) y BLANDO 6,30 6,32 6,28 6,31 (media 6,3025).
std::vector<SessionSummary> pool_arena() {
  const double b[] = {6.40, 6.42, 6.38, 6.41}, s[] = {6.30, 6.32, 6.28, 6.31};
  std::vector<SessionSummary> v;
  for (int i = 0; i < 4; i++) { v.push_back(mk(2 * i, b[i], "BUENO")); v.push_back(mk(2 * i + 1, s[i], "BLANDO")); }
  return v;
}

}  // namespace

EQ_TEST(going, index_and_prior_shift_by_hand) {
  CHECK(training_going_index("FIRME") == 1 && training_going_index("BUENO") == 3 && training_going_index("PESADO") == 6);
  CHECK(training_going_index("") == 0 && training_going_index("MOJADO") == 0);
  TrainingConfig c;
  // L = 6,40 m → 31,25 zancadas/200 m; BLANDO +0,246 → 200/31,496 = 6,350013 (−0,049987 m)
  CHECK_NEAR(training_going_prior_shift(6.40, 5, c), -0.04998730, 1e-7);
  // PESADO +0,495 → 200/31,745 − 6,40 = −0,099795
  CHECK_NEAR(training_going_prior_shift(6.40, 6, c), -0.09979524, 1e-7);
  // entre BUENO_BLANDO y BLANDO: 0,5·0,034 + 0,5·0,246 = 0,14 → −0,028544
  CHECK_NEAR(training_going_prior_shift(6.40, 4.5, c), -0.02854412, 1e-7);
  CHECK_NEAR(training_going_prior_shift(6.40, 3, c), 0.0, 1e-12);
  CHECK_NEAR(training_going_prior_shift(6.40, 1, c), 0.01066735, 1e-7);   // FIRME −0,052 → zancada algo más larga
  CHECK(std::isnan(training_going_prior_shift(NAN, 5, c)) && std::isnan(training_going_prior_shift(6.4, NAN, c)));
}

// GO2 con pendiente propia: x = 3,3,3,3,5,5,5,5 → pendiente (6,3025 − 6,4025)/2 = −0,05 m por nivel, r² = 0,16/0,174.
// x_ref = 4; línea base bruta = (6,32 + 6,38)/2 = 6,35; ajustadas: 6,33 6,33 6,35 6,35 6,36 6,36 6,37 6,37 → 6,355.
EQ_TEST(going, go2_own_slope_explains_short_stride) {
  std::vector<SessionSummary> ss = pool_arena();
  ss.push_back(mk(8, 6.22, "PESADO"));   // bruta −0,13; ajustada 6,22 + 0,10 = 6,32 → −0,035
  TrainingConfig c;
  TrainingResult r = analyse_training(ss, "", c);
  const GoingGo2& g = r.going.go2;
  CHECK(r.going.session_id == "G8" && r.going.stratum == "PESADO");
  CHECK(g.model == "PROPIO" && g.covariate == "GOING" && g.n == 8 && g.levels == 2);
  CHECK_NEAR(g.slope, -0.05, 1e-9);
  CHECK_NEAR(g.r2, 0.16 / 0.174, 1e-9);
  CHECK_NEAR(g.x_ref, 4.0, 1e-12);
  CHECK_NEAR(g.baseline, 6.35, 1e-9);
  CHECK_NEAR(g.diff, -0.13, 1e-9);
  CHECK_NEAR(g.prior_shift_m, -0.10, 1e-9);
  CHECK_NEAR(g.stride_adj, 6.32, 1e-9);
  CHECK_NEAR(g.baseline_adj, 6.355, 1e-9);
  CHECK_NEAR(g.diff_adj, -0.035, 1e-9);
  CHECK(g.state == "EXPLICADA_POR_GOING" && g.text.find("no indica fatiga") != std::string::npos);
  CHECK(g.strata.size() == 4 && g.strata[1].stratum == "BUENO" && g.strata[1].n == 4);
  CHECK_NEAR(g.strata[1].median, 6.405, 1e-9);
  CHECK_NEAR(g.strata[2].median, 6.305, 1e-9);
  CHECK(g.strata[0].n == 0 && std::isnan(g.strata[0].median));
  CHECK(r.level == "NORMAL" || r.level == "VIGILAR" || r.level == "REVISAR");   // GO2 no aporta motivos
  for (const auto& m : r.reasons) CHECK(m.find("GO2") == std::string::npos);
  // la misma zancada en PESADO pero mucho más corta: persiste tras ajustar
  ss.back().race.sl_ref[0] = 6.10;   // ajustada 6,20 → −0,155
  TrainingResult r2 = analyse_training(ss, "", c);
  CHECK(r2.going.go2.state == "PERSISTE_TRAS_AJUSTE");
  CHECK_NEAR(r2.going.go2.diff_adj, -0.155, 1e-9);
  // sin caída: 6,40 en BUENO
  ss.back().race.sl_ref[0] = 6.40; ss.back().going = "BUENO";
  CHECK(analyse_training(ss, "", c).going.go2.state == "SIN_CAIDA");
}

// GO2 con el prior de Morrice-West en césped (5 comparables, un solo nivel → sin pendiente propia).
EQ_TEST(going, go2_prior_turf_and_no_model) {
  const double b[] = {6.40, 6.42, 6.38, 6.41, 6.39};
  std::vector<SessionSummary> ss;
  for (int i = 0; i < 5; i++) ss.push_back(mk(i, b[i], "BUENO", "CESPED"));
  ss.push_back(mk(5, 6.30, "PESADO", "CESPED"));
  TrainingConfig c;
  TrainingResult r = analyse_training(ss, "", c);
  const GoingGo2& g = r.going.go2;
  CHECK(g.model == "PRIOR_CESPED" && g.n == 5 && g.levels == 1);
  CHECK_NEAR(g.baseline, 6.40, 1e-12);
  CHECK_NEAR(g.diff, -0.10, 1e-9);                       // caída bruta justo en el umbral de A7
  CHECK_NEAR(g.prior_shift_m, -0.09979524, 1e-7);        // 200/31,745 − 6,40
  CHECK_NEAR(g.baseline_adj, 6.40, 1e-12);
  CHECK_NEAR(g.diff_adj, -0.10 + 0.09979524, 1e-7);
  CHECK(g.state == "EXPLICADA_POR_GOING");
  // sin el prior o fuera del césped: sin modelo, no se ajusta
  TrainingConfig off = c; off.going.prior_turf = false;
  TrainingResult r2 = analyse_training(ss, "", off);
  CHECK(r2.going.go2.model == "SIN_MODELO" && r2.going.go2.state == "SIN_MODELO" && std::isnan(r2.going.go2.diff_adj));
  for (auto& s : ss) s.surface = "ARENA";
  TrainingResult r3 = analyse_training(ss, "", c);
  CHECK(r3.going.go2.model == "SIN_MODELO" && r3.going.go2.text.find("solo es de césped") != std::string::npos);
  // pocas comparables (4 < 5): sin línea base
  std::vector<SessionSummary> few(ss.begin() + 1, ss.end());
  CHECK(analyse_training(few, "", c).going.go2.state == "SIN_DATOS");
  // la última sin going: sin dato
  ss.back().going.clear();
  CHECK(analyse_training(ss, "", c).going.go2.text.find("no trae going") != std::string::npos);
}

// GO2 con la penetración medida como covariable (≥ 8 comparables con ella y la última también).
EQ_TEST(going, go2_penetration_covariate) {
  std::vector<SessionSummary> ss = pool_arena();
  for (size_t i = 0; i < ss.size(); i++) ss[i].penetration = ss[i].going == "BUENO" ? 4.0 : 8.0;   // −0,10 m / 4 = −0,025 m por unidad
  SessionSummary last = mk(8, 6.22, "PESADO"); last.penetration = 10; last.going_source = "MEDIDO";
  ss.push_back(last);
  TrainingResult r = analyse_training(ss, "", TrainingConfig());
  const GoingGo2& g = r.going.go2;
  CHECK(g.covariate == "PENETRACION" && g.model == "PROPIO");
  CHECK_NEAR(g.slope, -0.025, 1e-9);
  CHECK_NEAR(g.x_ref, 6.0, 1e-12);
  CHECK_NEAR(g.prior_shift_m, -0.10, 1e-9);              // −0,025 · (10 − 6)
  CHECK(g.state == "EXPLICADA_POR_GOING");
  CHECK(!r.going.go3.warn);                              // medido: sin aviso de GO3
}

// GO3: going oficial sin medida → aviso; por opción deja de contar como estrato de GO1.
EQ_TEST(going, go3_official_going) {
  std::vector<SessionSummary> ss = pool_arena();
  ss[0].going_source = "OFICIAL"; ss[3].going_source = "OFICIAL";
  SessionSummary last = mk(8, 6.40, "BUENO"); last.going_source = "OFICIAL";
  ss.push_back(last);
  TrainingConfig c;
  TrainingResult r = analyse_training(ss, "", c);
  CHECK(r.going.go3.warn && r.going.go3.source == "OFICIAL" && r.going.go3.text.find("51 %") != std::string::npos);
  CHECK(r.going.go3.pool == 8 && r.going.go3.official == 2);
  CHECK(training_condition_info(last, c).going_stratum == "BUENO");
  TrainingConfig off = c; off.going.official_in_comparables = false;
  CHECK(training_condition_info(last, off).going_stratum.empty());
  SessionSummary measured = last; measured.penetration = 5;
  CHECK(training_condition_info(measured, off).going_stratum == "BUENO");   // con medida sí cuenta
  json::Value v; std::string err;
  CHECK(json::parse(training_going_json(r.going, c), &v, &err));
  CHECK(v["go3"]["aviso"].boolean(false) && v["go3"]["nivel"].str() == "INFO");
  CHECK_NEAR(v["go3"]["oficiales_pct"].n, 25.0, 1e-9);
  // ficha de campo: fuente y penetración
  SessionSummary f;
  json::Value x; CHECK(json::parse("{\"pista\":{\"going\":\"blando\",\"going_fuente\":\"jinete\",\"penetracion\":7.5}}", &x, &err));
  training_read_field_sheet(x, &f);
  CHECK(f.going == "BLANDO" && f.going_source == "JINETE" && f.penetration == 7.5);
  SessionSummary f2;
  CHECK(json::parse("{\"pista\":{\"going_fuente\":\"TV\",\"penetracion\":40}}", &x, &err));
  training_read_field_sheet(x, &f2);
  CHECK(f2.going_source.empty() && std::isnan(f2.penetration) && f2.warnings.size() == 2);
}

// GO4: mejora de los últimos 600 m en firme frente a los trabajos en going bueno o más blando.
EQ_TEST(going, go4_firm_improvement) {
  std::vector<SessionSummary> ss;
  const double v[] = {15.80, 15.85, 15.78, 15.82};   // mediana 15,81
  for (int i = 0; i < 4; i++) ss.push_back(fast(i, v[i], i == 3 ? "BLANDO" : "BUENO", 600));
  ss.push_back(fast(4, 15.70, "BUENO_FIRME", 500));    // firme anterior: no entra en la línea base no firme
  ss.push_back(fast(5, 16.10, "FIRME", 800));          // +0,29 m/s
  TrainingConfig c;
  TrainingResult r = analyse_training(ss, "", c);
  const GoingGo4& g = r.going.go4;
  CHECK(g.state == "MEJORA_EN_FIRME" && g.n == 4);
  CHECK_NEAR(g.baseline, 15.81, 1e-9);
  CHECK_NEAR(g.gain, 0.29, 1e-9);
  CHECK(g.fast_30d == 6 && g.fast_firm_30d == 2);       // días 20500 … 20515, todos en 30 d
  CHECK_NEAR(g.firm_m_30d, 1300, 1e-9);
  CHECK_NEAR(g.firm_fraction, 2.0 / 6.0, 1e-12);
  CHECK(g.text.find("no es una predicción de lesiones") != std::string::npos && g.text.find("2 de 6") != std::string::npos);
  // mejora pequeña: sin mejora
  ss.back().race.v_last_600 = 15.95;
  CHECK(analyse_training(ss, "", c).going.go4.state == "SIN_MEJORA");
  // último en bueno: no firme
  ss.back().going = "BUENO";
  CHECK(analyse_training(ss, "", c).going.go4.state == "NO_FIRME");
  // pocos comparables
  std::vector<SessionSummary> few = {ss[0], ss[1], fast(6, 16.10, "FIRME")};
  TrainingResult r3 = analyse_training(few, "", c);
  CHECK(r3.going.go4.state == "SIN_COMPARABLES" && r3.going.go4.n == 2);
}

// Sin datos, desactivado, JSON con null y opciones.
EQ_TEST(going, no_data_disabled_json_and_options) {
  TrainingConfig c;
  TrainingResult r0 = analyse_training({}, "", c);
  CHECK(r0.going.session_day < 0 && r0.going.session_id.empty());
  std::vector<SessionSummary> ss = {mk(0, NAN, "")};
  ss[0].race.present = false;
  TrainingResult r = analyse_training(ss, "", c);
  CHECK(r.going.session_id.empty() && r.going.go2.state == "SIN_DATOS" && r.going.go4.state == "SIN_DATOS");
  std::string js = training_to_json(r, c);
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  const json::Value& g = v["estado"]["going"];
  CHECK(g["nivel"].str() == "INFO" && !g["validado"].boolean(true) && !g["cambia_estado"].boolean(true));
  CHECK(g["sesion"].type == json::Value::NUL && g["go2"]["pendiente_m"].type == json::Value::NUL);
  CHECK(g["go4"]["mejora_m_s"].type == json::Value::NUL && g["go4"]["nivel"].type == json::Value::NUL);
  CHECK(g["parametros"]["prior_zancadas_200m"]["PESADO"].n == 0.495);
  CHECK(g["parametros"]["etiquetas"]["oficial_51_pct"].str() == "E");
  // desactivado
  TrainingConfig off; off.going.enabled = false;
  TrainingResult r2 = analyse_training(pool_arena(), "", off);
  CHECK(!r2.going.enabled && r2.going.session_id.empty());
  // opciones
  TrainingConfig o;
  CHECK(json::parse("{\"going\":{\"min_propias\":6,\"prior_cesped\":false,\"oficial_en_comparables\":false,"
                    "\"prior_zancadas_200m\":{\"BLANDO\":0.3},\"superficies_prior\":[\"cesped\",\"PLAYA\"]}}", &v, &err));
  CHECK(training_config_from_json(v, &o, &err));
  CHECK(o.going.min_own == 6 && !o.going.prior_turf && !o.going.official_in_comparables);
  CHECK(o.going.prior_strides_200m[4] == 0.3 && o.going.prior_strides_200m[5] == 0.495);
  CHECK(o.going.prior_surfaces.size() == 2 && o.going.prior_surfaces[0] == "CESPED");
  TrainingConfig bad;
  CHECK(json::parse("{\"going\":{\"min_niveles\":1}}", &v, &err));
  CHECK(!training_config_from_json(v, &bad, &err));
  CHECK(json::parse("{\"going\":3}", &v, &err));
  CHECK(!training_config_from_json(v, &bad, &err));
  CHECK(json::parse("{\"going\":false}", &v, &err));
  TrainingConfig f; CHECK(training_config_from_json(v, &f, &err) && !f.going.enabled);
}
