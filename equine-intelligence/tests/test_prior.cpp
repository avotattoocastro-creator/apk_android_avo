// Prior poblacional ES1 y ES3 (TRAINING 1.13.0, KB 1.40.0). Valores de referencia calculados a mano con
// μ* = (n·x̄/σ² + μ/τ²)/(n/σ² + 1/τ²), z = (x̄ − μ)/√(τ² + σ²/n) y percentil = 100·Φ(z).
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long D0 = 20500;   // 2026-02-16

SessionSummary ses(const std::string& id, long day, double v200, double temp, double hr_peak = NAN, bool fast = false) {
  SessionSummary s;
  s.id = id; s.horse = "TRUENO"; s.date_utc = training_day_text(day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480;
  s.moving_s = 1980; s.distance_m = 8000; s.surface = "ARENA";
  s.temperature_c = temp;
  s.race.present = true; s.race.breed = "PSI"; s.race.fast_efforts = fast ? 1 : 0;
  s.cardio.present = true; s.cardio.quality = "BUENA";
  if (std::isfinite(v200)) { s.cardio.v200_method = "CRUCE_200_10S"; s.cardio.v200 = v200; }
  s.cardio.hr_peak = hr_peak;
  return s;
}
TrainingConfig age(int y) { TrainingConfig c; c.planner.age_years = y; return c; }

}  // namespace

EQ_TEST(prior, es1_strata_by_breed_and_age_not_sex) {
  CHECK(training_prior_stratum("PSI", 2) == "PSI_2");
  CHECK(training_prior_stratum("PSI", 1) == "PSI_2");
  CHECK(training_prior_stratum("PSI", 3) == "PSI_3");
  CHECK(training_prior_stratum("PSI", 4) == "PSI_4_MAS" && training_prior_stratum("PSI", 9) == "PSI_4_MAS");
  CHECK(training_prior_stratum("ARABE", 2) == "ARABE_3" && training_prior_stratum("ARABE", 3) == "ARABE_3");
  CHECK(training_prior_stratum("ARABE", 4) == "ARABE_4" && training_prior_stratum("ARABE", 5) == "ARABE_5_MAS");
  CHECK(training_prior_stratum("GENERICO", 3).empty() && training_prior_stratum("PSI", -1).empty() && training_prior_stratum("", 3).empty());
}

// PSI de 2 años, bloque de 3 V200 (11,5 · 11,6 · 11,4; TE propio < 1 % → 1 %): σ = 0,01·11,5 = 0,115;
// τ² = 0,995²·2 = 1,98005 → μ* = 11,49878, peso propio 0,99778, n½ = 0,00668, z = 0,39043, percentil 65,19 → DENTRO.
EQ_TEST(prior, es1_psi2_default_prior_hand_values) {
  TrainingConfig c = age(2);
  std::vector<SessionSummary> h = {ses("S0", D0, 11.5, 15), ses("S1", D0 + 3, 11.6, 16), ses("S2", D0 + 6, 11.4, 15)};
  TrainingResult r = analyse_training(h, training_day_text(D0 + 6), c);
  const PriorStatus& p = r.prior;
  CHECK(p.breed == "PSI" && p.breed_origin == "SESIONES" && p.age_years == 2 && p.age_origin == "EDAD_ANOS");
  CHECK(p.stratum == "PSI_2" && p.young);
  const PriorV200& v = p.v200;
  CHECK(v.available && v.has_prior && v.n == 3 && v.method == "CRUCE_200_10S" && v.last_id == "S2");
  CHECK_NEAR(v.own_mean, 11.5, 1e-12);
  CHECK_NEAR(v.own_sd, 0.1, 1e-9);
  CHECK(v.sigma_origin == "PROPIO");
  CHECK_NEAR(v.sigma, 0.115, 1e-9);
  CHECK_NEAR(v.mu_pop, 10.95, 1e-12);
  CHECK_NEAR(v.tau, 0.995 * std::sqrt(2.0), 1e-9);
  CHECK_NEAR(v.shrunk, 11.498778214, 1e-8);
  CHECK_NEAR(v.own_weight, 0.997778571, 1e-8);
  CHECK_NEAR(v.n_half, 0.006679124, 1e-8);
  CHECK_NEAR(v.z, 0.390428666, 1e-8);
  CHECK_NEAR(v.percentile, 65.18902, 1e-4);
  CHECK(v.position == "DENTRO" && !v.same_method && v.prior_source == "KOBAYASHI_2000_V200");
  bool method_note = false;
  for (const auto& n : p.notes) if (n.find("otro método") != std::string::npos) method_note = true;
  CHECK(method_note);
  // nunca cambia el estado: el nivel del caballo es el mismo sin el módulo
  TrainingConfig off = age(2); off.prior.enabled = false;
  TrainingResult ro = analyse_training(h, training_day_text(D0 + 6), off);
  CHECK(ro.level == r.level && ro.reasons.size() == r.reasons.size());
  CHECK(!ro.prior.enabled && !ro.prior.v200.available);
}

// Una sola V200 sin temperatura: TE2 no estandarizada 4,5 % → σ = 0,405; μ* = 9,14918, peso 0,92350, z = −1,33173,
// percentil 9,15 → BAJA. Sin edad: sin estrato y sin prior (solo la media propia).
EQ_TEST(prior, es1_single_session_te2_low_position_and_no_age) {
  std::vector<SessionSummary> h = {ses("S0", D0, 9.0, NAN)};
  TrainingResult r = analyse_training(h, "", age(2));
  const PriorV200& v = r.prior.v200;
  CHECK(v.available && v.has_prior && v.n == 1 && std::isnan(v.own_sd));
  CHECK(v.sigma_origin == "POR_DEFECTO_TE2_NO_ESTANDAR");
  CHECK_NEAR(v.sigma, 0.405, 1e-9);
  CHECK_NEAR(v.shrunk, 9.149177967, 1e-8);
  CHECK_NEAR(v.own_weight, 0.923498478, 1e-8);
  CHECK_NEAR(v.z, -1.331725221, 1e-8);
  CHECK_NEAR(v.percentile, 9.147525, 1e-4);
  CHECK(v.position == "BAJA");
  TrainingResult rn = analyse_training(h, "", TrainingConfig());
  CHECK(rn.prior.stratum.empty() && rn.prior.v200.available && !rn.prior.v200.has_prior);
  CHECK(std::isnan(rn.prior.v200.shrunk) && rn.prior.v200.reason.find("sin estrato") != std::string::npos);
  // ventana de 60 d: una V200 de hace 90 d no cuenta; otro método tampoco (MV1)
  std::vector<SessionSummary> g = {ses("A", D0, 8.0, NAN), ses("B", D0 + 85, 9.2, NAN), ses("C", D0 + 90, 9.0, NAN)};
  g[1].cardio.v200_method = "REGRESION_FC_VELOCIDAD";
  TrainingResult rg = analyse_training(g, "", age(2));
  CHECK(rg.prior.v200.n == 1);
  CHECK_NEAR(rg.prior.v200.own_mean, 9.0, 1e-12);
  // ECG POBRE: no cuenta
  g[2].cardio.quality = "POBRE";
  CHECK(analyse_training(g, "", age(2)).prior.v200.last_id == "B");
}

// PSI de 3 años: sin prior publicado (motivo) → con «estratos» de la cuadra (11,2 ± 0,8, sin factor de jóvenes):
// μ* = 11,49795, peso 0,99316, z = 0,37372, percentil 64,57.
EQ_TEST(prior, es1_stable_strata_option_and_errors) {
  std::vector<SessionSummary> h = {ses("S0", D0, 11.5, 15), ses("S1", D0 + 3, 11.6, 16), ses("S2", D0 + 6, 11.4, 15)};
  TrainingResult r3 = analyse_training(h, "", age(3));
  CHECK(r3.prior.stratum == "PSI_3" && !r3.prior.young && !r3.prior.v200.has_prior);
  CHECK(r3.prior.v200.reason.find("sin prior de V200 para PSI_3") != std::string::npos);
  json::Value o; std::string err;
  CHECK(json::parse("{\"edad_anos\":3,\"prior_poblacional\":{\"estratos\":[{\"estrato\":\"PSI_3\",\"media\":11.2,\"de\":0.8,"
                    "\"metodo\":\"CRUCE_200_10S\"}],\"factor_tau2_jovenes\":1.5}}", &o, &err));
  TrainingConfig c; CHECK(training_config_from_json(o, &c, &err));
  CHECK(c.prior.strata.size() == 2 && c.prior.young_tau2_factor == 1.5);
  TrainingResult r = analyse_training(h, "", c);
  const PriorV200& v = r.prior.v200;
  CHECK(v.has_prior && v.same_method && v.prior_source == "CUADRA" && v.prior_label == "I");
  CHECK_NEAR(v.tau, 0.8, 1e-12);
  CHECK_NEAR(v.shrunk, 11.49794773, 1e-7);
  CHECK_NEAR(v.own_weight, 0.993159099, 1e-8);
  CHECK_NEAR(v.z, 0.37371513, 1e-7);
  CHECK_NEAR(v.percentile, 64.5691866, 1e-4);
  // la raza de la opción manda; ARABE de 3 años = ARABE_3 (joven) sin prior por defecto
  json::Value a; CHECK(json::parse("{\"edad_anos\":3,\"prior_poblacional\":{\"raza\":\"ARABE\"}}", &a, &err));
  TrainingConfig ca; CHECK(training_config_from_json(a, &ca, &err));
  TrainingResult ra = analyse_training(h, "", ca);
  CHECK(ra.prior.breed == "ARABE" && ra.prior.breed_origin == "OPCION" && ra.prior.stratum == "ARABE_3" && ra.prior.young && !ra.prior.v200.has_prior);
  // sustituir el estrato por defecto
  json::Value s; CHECK(json::parse("{\"prior_poblacional\":{\"estratos\":[{\"estrato\":\"PSI_2\",\"media\":11,\"de\":1}]}}", &s, &err));
  TrainingConfig cs; CHECK(training_config_from_json(s, &cs, &err));
  CHECK(cs.prior.strata.size() == 1 && cs.prior.strata[0].mean == 11 && cs.prior.strata[0].source == "CUADRA");
  // errores
  const char* bad[] = {"{\"prior_poblacional\":3}", "{\"prior_poblacional\":{\"fcmax_de\":0}}",
                       "{\"prior_poblacional\":{\"estratos\":[{\"estrato\":\"PSI_9\",\"media\":11,\"de\":1}]}}",
                       "{\"prior_poblacional\":{\"estratos\":[{\"estrato\":\"PSI_3\",\"media\":30,\"de\":1}]}}",
                       "{\"prior_poblacional\":{\"estratos\":[{\"estrato\":\"PSI_3\",\"media\":11,\"de\":0}]}}",
                       "{\"prior_poblacional\":{\"estratos\":[{\"estrato\":\"PSI_3\",\"metrica\":\"VHRMAX\",\"media\":11,\"de\":1}]}}",
                       "{\"prior_poblacional\":{\"raza\":\"TROTON\"}}", "{\"prior_poblacional\":{\"dias_ventana\":3}}"};
  for (const char* t : bad) {
    json::Value b; CHECK(json::parse(t, &b, &err));
    TrainingConfig k; CHECK(!training_config_from_json(b, &k, &err));
  }
  json::Value f; CHECK(json::parse("{\"prior_poblacional\":false}", &f, &err));
  TrainingConfig cf; CHECK(training_config_from_json(f, &cf, &err) && !cf.prior.enabled);
}

// ES3: FC máxima común 220 ± 8 lpm. 250 lpm > 244 → posible artefacto; 225 → DENTRO (z 0,625, percentil 73,40);
// 195 lpm en 3 trabajos rápidos < 200 → POR_DEBAJO; con 1 solo rápido → BAJA_POCOS_RAPIDOS.
EQ_TEST(prior, es3_common_hr_max_positions) {
  std::vector<SessionSummary> h = {ses("A", D0, NAN, 15, 210, true), ses("B", D0 + 3, NAN, 15, 250, true), ses("C", D0 + 6, NAN, 15, 225, true)};
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  const PriorHrMax& m = r.prior.hrmax;
  CHECK(m.available && m.sessions == 3 && m.fast_sessions == 3 && m.own_id == "B");
  CHECK_NEAR(m.own_max, 250, 1e-12);
  CHECK_NEAR(m.z, 3.75, 1e-12);
  CHECK_NEAR(m.low, 200, 1e-12);
  CHECK_NEAR(m.high, 244, 1e-12);
  CHECK(m.position == "POR_ENCIMA_DE_LO_PLAUSIBLE");
  CHECK(!r.prior.v200.available && r.prior.v200.reason == "ninguna V200 con ECG utilizable");
  h[1].cardio.hr_peak = 220;
  TrainingResult rd = analyse_training(h, "", TrainingConfig());
  CHECK(rd.prior.hrmax.position == "DENTRO" && rd.prior.hrmax.own_id == "C");
  CHECK_NEAR(rd.prior.hrmax.z, 0.625, 1e-12);
  CHECK_NEAR(rd.prior.hrmax.percentile, 73.4014471, 1e-5);
  for (auto& s : h) s.cardio.hr_peak = 195;
  CHECK(analyse_training(h, "", TrainingConfig()).prior.hrmax.position == "POR_DEBAJO");
  h[0].race.fast_efforts = 0; h[1].race.fast_efforts = 0;
  CHECK(analyse_training(h, "", TrainingConfig()).prior.hrmax.position == "BAJA_POCOS_RAPIDOS");
  // sin ECG
  for (auto& s : h) s.cardio.present = false;
  TrainingResult rn = analyse_training(h, "", TrainingConfig());
  CHECK(!rn.prior.hrmax.available && rn.prior.hrmax.position == "SIN_DATOS" && std::isnan(rn.prior.hrmax.own_max));
}

EQ_TEST(prior, json_block_nulls_and_labels) {
  std::vector<SessionSummary> h = {ses("S0", D0, 9.0, NAN, 230, true)};
  TrainingResult r = analyse_training(h, "", age(2));
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(r, age(2)), &v, &err));
  const json::Value& p = v["estado"]["prior_poblacional"];
  CHECK(p["algoritmo"].str() == "AVO_POPULATION_PRIOR_V1" && p["nivel"].str() == "INFO");
  CHECK(p["validado"].type == json::Value::BOOL && !p["validado"].b && !p["cambia_estado"].b && !p["usa_sexo"].b);
  CHECK(p["estrato"].str() == "PSI_2" && p["joven"].b && p["edad_anos"].n == 2);
  CHECK(p["v200"]["prior"]["fuente"].str() == "KOBAYASHI_2000_V200" && p["v200"]["prior"]["etiqueta"].str() == "E-r");
  CHECK(p["v200"]["de_propia"].type == json::Value::NUL);
  CHECK(p["v200"]["posicion"].str() == "BAJA");
  CHECK(p["fcmax"]["poblacion"]["no_propia"].b && p["fcmax"]["posicion"].str() == "DENTRO");
  CHECK(p["parametros"]["etiquetas"]["factor_tau2_jovenes"].str() == "I");
  CHECK(p["evidencia"].type == json::Value::ARR && p["evidencia"].a.size() == 2);
  // sin datos: todo null, sin inventar
  std::vector<SessionSummary> g = {ses("X", D0, NAN, NAN)};
  g[0].cardio.present = false; g[0].race.breed = "";
  TrainingResult rn = analyse_training(g, "", TrainingConfig());
  json::Value w; CHECK(json::parse(training_to_json(rn, TrainingConfig()), &w, &err));
  const json::Value& n = w["estado"]["prior_poblacional"];
  CHECK(n["estrato"].type == json::Value::NUL && n["edad_anos"].type == json::Value::NUL && n["raza"].type == json::Value::NUL);
  CHECK(n["v200"]["prior"].type == json::Value::NUL && n["v200"]["media_propia"].type == json::Value::NUL);
  CHECK(n["fcmax"]["pico_propio"].type == json::Value::NUL && n["fcmax"]["posicion"].str() == "SIN_DATOS");
}
