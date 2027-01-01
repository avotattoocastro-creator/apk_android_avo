// FF2 (TRAINING 1.37.0, KB 1.66.0): τ propias de forma y fatiga por rejilla con validación cruzada dejando una fuera,
// y validación cruzada del pico previsto de FF1. Referencias: reajuste a mano dejando cada V200 fuera, y datos sintéticos
// que cumplen el modelo con τ conocidas.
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

SessionResult sr(int i, long day, double ext, double v200 = NAN) {
  SessionResult r;
  r.s.id = "G" + std::to_string(i); r.s.horse = "LUNA"; r.s.day = D0 + day; r.s.date_utc = training_day_text(D0 + day) + "T09:00:00Z";
  r.load.external = ext;
  if (std::isfinite(v200)) { r.s.cardio.present = true; r.s.cardio.quality = "BUENA"; r.s.cardio.v200 = v200; }
  return r;
}

// Historia que cumple V200 = p0 + k1·F − k2·G con τ1, τ2 dadas (V200 cada 5 días), más un ruido determinista opcional.
std::vector<SessionResult> synth(double p0, double k1, double k2, int days, double t1, double t2, double noise = 0) {
  std::vector<SessionResult> v;
  std::vector<std::pair<long, double>> W;
  int m = 0;
  for (int d = 0; d < days; d++) {
    int wk = d / 7;
    double w = (d % 7 == 6) ? 0 : (wk % 3 == 0 ? 60 : wk % 3 == 1 ? 120 : 30) + (d % 7 == 2 ? 80 : 0);
    double F = 0, G = 0;
    for (const auto& x : W) { F += x.second * std::exp(-(d - x.first) / t1); G += x.second * std::exp(-(d - x.first) / t2); }
    double y = NAN;
    if (d % 5 == 4) { y = p0 + k1 * F - k2 * G + noise * std::sin(1.7 * (++m)); }
    if (w > 0 || std::isfinite(y)) v.push_back(sr(d, d, w, y));
    if (w > 0) W.push_back({d, w});
  }
  return v;
}

}  // namespace

// La fórmula cerrada del PRESS coincide con reajustar el modelo dejando fuera cada V200 (la carga de esa sesión sigue).
EQ_TEST(fitness_fatigue_ff2, loo_closed_form_matches_refit) {
  TrainingConfig c; c.ff.own_tau = false;
  std::vector<SessionResult> v = synth(9.0, 0.002, 0.006, 120, 42, 7, 0.03);
  long at = D0 + 119;
  FitnessFatigueStatus t = training_fitness_fatigue(v, at, c);
  CHECK(t.state == "AJUSTADO" && t.points == 24);
  CHECK(t.own.state == "DESACTIVADO");
  double press = 0; int n = 0;
  TrainingConfig c2 = c; c2.ff.min_points = 4;
  for (size_t i = 0; i < v.size(); i++) {
    if (!v[i].s.cardio.present) continue;
    std::vector<SessionResult> w = v;
    double y = w[i].s.cardio.v200;
    w[i].s.cardio.present = false;   // la V200 fuera, la carga dentro
    FitnessFatigueStatus u = training_fitness_fatigue(w, at, c2);
    CHECK(u.points == 23);
    // F y G del punto dejado fuera (idénticos en el ajuste completo)
    double F = NAN, G = NAN;
    for (const auto& p : t.series) if (p.id == v[i].s.id) { F = p.fitness; G = p.fatigue; }
    double e = y - (u.p0 + u.k1 * F - u.k2 * G);
    press += e * e; n++;
  }
  CHECK(n == 24);
  CHECK_NEAR(t.loo_rmse, std::sqrt(press / n), 1e-9);
  // media propia dejando una fuera = √(Syy/n)·n/(n − 1)
  double my = 0; for (const auto& p : t.series) my += p.v200; my /= n;
  double syy = 0; for (const auto& p : t.series) syy += (p.v200 - my) * (p.v200 - my);
  CHECK_NEAR(t.loo_rmse_mean, std::sqrt(syy / n) * n / (n - 1.0), 1e-12);
  CHECK_NEAR(t.cv_improvement_pct, 100.0 * (t.loo_rmse_mean - t.loo_rmse) / t.loo_rmse_mean, 1e-9);
  CHECK(t.peak_validated == (t.cv_improvement_pct >= 5.0));
  REPORT("FF2 LOO: rmse_loo %.5f media %.5f mejora %.2f %%\n", t.loo_rmse, t.loo_rmse_mean, t.cv_improvement_pct);
}

// Datos con τ1 = 28 d y τ2 = 4 d (dentro de la rejilla): la rejilla las encuentra con PRESS 0 y mejora a 42/7. En sombra no
// cambian el ajuste; con «aplicar» el ajuste recupera p0, k1 y k2 exactos.
EQ_TEST(fitness_fatigue_ff2, own_tau_recovered_and_applied) {
  TrainingConfig c;
  std::vector<SessionResult> v = synth(9.0, 0.002, 0.006, 150, 28, 4);
  long at = D0 + 149;
  FitnessFatigueStatus t = training_fitness_fatigue(v, at, c);
  CHECK(t.points == 30);
  CHECK(t.own.state == "PROPIAS" && !t.own.on_edge);
  CHECK_NEAR(t.own.tau1, 28, 1e-9);
  CHECK_NEAR(t.own.tau2, 4, 1e-9);
  CHECK_NEAR(t.own.loo_rmse, 0, 1e-7);
  CHECK(t.own.loo_rmse_default > 0.001);
  CHECK(t.own.improvement_pct > 99.0);
  CHECK(t.own.combos == 12 + 19 + 9 * 20);   // τ2 < τ1: τ1 = 14 con τ2 2..13 (12), τ1 = 21 con 2..20 (19), τ1 28..84 (9) con 2..21 (20)
  CHECK_NEAR(t.own.k1, 0.002, 1e-8);
  CHECK_NEAR(t.own.k2, 0.006, 1e-8);
  CHECK_NEAR(t.own.tau1_lo, 28, 1e-9); CHECK_NEAR(t.own.tau1_hi, 28, 1e-9);
  CHECK(!t.own.applied && t.tau_source == "POR_DEFECTO");
  CHECK_NEAR(t.tau1_used, 42, 1e-12);
  CHECK(t.own.text.find("en sombra") != std::string::npos);
  REPORT("FF2 propias: %s\n", t.own.text.c_str());
  // aplicar
  c.ff.apply_own_tau = true;
  FitnessFatigueStatus a = training_fitness_fatigue(v, at, c);
  CHECK(a.own.applied && a.tau_source == "PROPIAS");
  CHECK_NEAR(a.tau1_used, 28, 1e-12); CHECK_NEAR(a.tau2_used, 4, 1e-12);
  CHECK(a.state == "AJUSTADO");
  CHECK_NEAR(a.p0, 9.0, 1e-6); CHECK_NEAR(a.k1, 0.002, 1e-8); CHECK_NEAR(a.k2, 0.006, 1e-8);
  CHECK(a.peak_validated);
  // la proyección usa las τ aplicadas
  double d3 = 9.0 + 0.002 * a.fitness_now * std::exp(-2 / 28.0) - 0.006 * a.fatigue_now * std::exp(-2 / 4.0);
  CHECK_NEAR(a.projection[2].v200, d3, 1e-9);
  json::Value j; std::string err;
  CHECK(json::parse(training_fitness_fatigue_json(a, c), &j, &err));
  CHECK(j["tau_usadas"]["origen"].str() == "PROPIAS" && j["tau_usadas"]["forma_d"].num(0) == 28);
  CHECK(j["tau_propias"]["regla"].str() == "FF2" && j["tau_propias"]["estado"].str() == "PROPIAS" && j["tau_propias"]["aplicadas"].boolean(false));
  CHECK(j["tau_propias"]["intervalo_fatiga_d"].a.size() == 2);
  CHECK(j["validacion_cruzada"]["pico_validado"].boolean(false));
  CHECK(j["validacion_cruzada"]["metodo"].str() == "DEJAR_UNA_FUERA");
  CHECK(j["tau_propias"]["parametros"]["etiquetas"]["caballos"].str() == "NV");
}

// Datos exactos con 42/7: la mejor pareja es 42/7 y no mejora a la de por defecto → SIN_MEJORA. Con τ reales fuera de la
// rejilla (τ1 42 d con la rejilla limitada a 14–35) el mínimo cae en el borde → EN_BORDE. Con < 20 V200 → POCOS_DATOS.
EQ_TEST(fitness_fatigue_ff2, no_gain_edge_and_few) {
  TrainingConfig c;
  std::vector<SessionResult> v = synth(9.0, 0.002, 0.006, 120, 42, 7);
  long at = D0 + 119;
  FitnessFatigueStatus t = training_fitness_fatigue(v, at, c);
  CHECK(t.own.state == "SIN_MEJORA");
  CHECK_NEAR(t.own.tau1, 42, 1e-9); CHECK_NEAR(t.own.tau2, 7, 1e-9);
  CHECK(std::isnan(t.own.improvement_pct));   // 0/0: sin mejora calculable
  CHECK(t.peak_validated);
  // borde
  TrainingConfig e; e.ff.tau1_max_d = 35;
  t = training_fitness_fatigue(v, at, e);
  CHECK(t.own.state == "EN_BORDE" && t.own.on_edge);
  CHECK_NEAR(t.own.tau1, 35, 1e-9);
  CHECK(!t.own.applied);
  e.ff.apply_own_tau = true;   // en el borde nunca se aplica
  t = training_fitness_fatigue(v, at, e);
  CHECK(t.tau_source == "POR_DEFECTO" && t.state == "AJUSTADO");
  // pocas V200 para la rejilla (16), FF1 ajusta igual
  std::vector<SessionResult> w = synth(9.0, 0.002, 0.006, 80, 42, 7);
  t = training_fitness_fatigue(w, D0 + 79, c);
  CHECK(t.points == 16 && t.state == "AJUSTADO" && t.own.state == "POCOS_DATOS");
  CHECK(t.own.text.find("hacen falta 20") != std::string::npos);
  json::Value j; std::string err;
  CHECK(json::parse(training_fitness_fatigue_json(t, c), &j, &err));
  CHECK(j["tau_propias"]["tau_forma_d"].type == json::Value::NUL && j["tau_propias"]["intervalo_forma_d"].type == json::Value::NUL);
  // sin datos y apagado
  t = training_fitness_fatigue({}, D0, c);
  CHECK(t.own.state == "SIN_DATOS" && std::isnan(t.loo_rmse));
  CHECK(json::parse(training_fitness_fatigue_json(t, c), &j, &err));
  CHECK(j["validacion_cruzada"]["rmse_loo_m_s"].type == json::Value::NUL && !j["validacion_cruzada"]["pico_validado"].boolean(true));
  TrainingConfig off; off.ff.own_tau = false;
  t = training_fitness_fatigue(v, at, off);
  CHECK(t.own.state == "DESACTIVADO" && t.state == "AJUSTADO");
  off.ff.enabled = false;
  t = training_fitness_fatigue(v, at, off);
  CHECK(t.own.state == "DESACTIVADO" && t.state == "DESACTIVADO");
}

// V200 que no dependen de la carga (ruido alrededor de 9 m/s): si el ajuste sale, el pico no pasa la validación cruzada.
EQ_TEST(fitness_fatigue_ff2, peak_not_validated_with_noise) {
  TrainingConfig c; c.ff.own_tau = false;
  std::vector<SessionResult> v = synth(9.0, 0, 0, 120, 42, 7, 0.05);
  FitnessFatigueStatus t = training_fitness_fatigue(v, D0 + 119, c);
  CHECK(std::isfinite(t.loo_rmse) && std::isfinite(t.loo_rmse_mean));
  CHECK(t.cv_improvement_pct < 5.0);
  CHECK(!t.peak_validated);
  if (t.state == "AJUSTADO") CHECK(t.text.find("no pasa la validación cruzada") != std::string::npos);
  REPORT("FF2 ruido: estado %s mejora %.2f %%\n", t.state.c_str(), t.cv_improvement_pct);
}

EQ_TEST(fitness_fatigue_ff2, options) {
  TrainingConfig c; json::Value v; std::string err;
  CHECK(json::parse("{\"respuesta_carga\":{\"tau_propias\":{\"aplicar\":true,\"min_v200\":30,\"tau_forma_min_d\":21,\"tau_forma_max_d\":63,"
                    "\"paso_forma_d\":3,\"tau_fatiga_max_d\":14,\"mejora_minima_pct\":10,\"zona_pct\":2}}}", &v, &err));
  CHECK(training_config_from_json(v, &c, &err));
  CHECK(c.ff.apply_own_tau && c.ff.own_tau && c.ff.own_min_points == 30);
  CHECK_NEAR(c.ff.tau1_min_d, 21, 1e-12); CHECK_NEAR(c.ff.tau1_max_d, 63, 1e-12); CHECK_NEAR(c.ff.tau1_step_d, 3, 1e-12);
  CHECK_NEAR(c.ff.tau2_max_d, 14, 1e-12); CHECK_NEAR(c.ff.min_improvement_pct, 10, 1e-12); CHECK_NEAR(c.ff.near_pct, 2, 1e-12);
  TrainingConfig d;
  CHECK(json::parse("{\"respuesta_carga\":{\"tau_propias\":false}}", &v, &err)); CHECK(training_config_from_json(v, &d, &err)); CHECK(!d.ff.own_tau);
  TrainingConfig e;
  CHECK(json::parse("{\"respuesta_carga\":{\"tau_propias\":{\"tau_forma_min_d\":60,\"tau_forma_max_d\":30}}}", &v, &err)); CHECK(!training_config_from_json(v, &e, &err));
  CHECK(json::parse("{\"respuesta_carga\":{\"tau_propias\":{\"min_v200\":5}}}", &v, &err)); CHECK(!training_config_from_json(v, &e, &err));
  TrainingConfig g;
  CHECK(json::parse("{\"respuesta_carga\":{\"tau_propias\":{\"paso_forma_d\":0.5,\"paso_fatiga_d\":0.25}}}", &v, &err)); CHECK(!training_config_from_json(v, &g, &err));
  CHECK(err.find("2000") != std::string::npos);
  CHECK(json::parse("{\"respuesta_carga\":{\"tau_propias\":\"si\"}}", &v, &err)); CHECK(!training_config_from_json(v, &e, &err));
}

// En la historia completa aparecen tau_usadas, validacion_cruzada y tau_propias.
EQ_TEST(fitness_fatigue_ff2, in_history_json) {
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
  CHECK(k["tau_usadas"]["origen"].str() == "POR_DEFECTO");
  CHECK(k["tau_propias"]["estado"].str() == "POCOS_DATOS");   // 12 V200 < 20
  CHECK(k["validacion_cruzada"].type == json::Value::OBJ);
}
