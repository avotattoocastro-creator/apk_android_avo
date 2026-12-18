// PA2 (TRAINING 1.25.0, KB 1.54.0): tendencia propia del perfil aceleración–velocidad (PA1). Referencias a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long D0 = 20500;
SessionSummary sess(int i, long day, double p, double a0, double vmax) {
  SessionSummary s;
  s.id = "P" + std::to_string(i); s.horse = "LUNA"; s.date_utc = training_day_text(D0 + day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[2].duration_s = 300;
  s.moving_s = 1500; s.distance_m = 7000; s.surface = "ARENA"; s.has_imu = true;
  s.pa_power = p; s.pa_a0 = a0; s.pa_s0 = std::isfinite(a0) ? a0 / 0.4 : NAN; s.pa_vmax = vmax;
  return s;
}

}  // namespace

// Base 20, 21 y 19 W/kg (mediana 20) y A0 6,0 / 6,2 / 5,8 (mediana 6,0), v máx 14 m/s; última 18,5 W/kg y A0 5,7 a 14,5 m/s:
// −7,5 % y −5 %. CMD95 = 1,96·√2·6 = 16,631 % → DENTRO_DEL_RUIDO; con TE 2 %: 5,544 % → MENOR.
// No comparables: v máx 10 m/s (|Δ| 4,5 > 15 % de 14,5 = 2,175), otra superficie; sin perfil válido no entra en la serie.
EQ_TEST(accel_trend, pa2_reference_by_hand) {
  std::vector<SessionSummary> h = {sess(0, 0, 20, 6.0, 14), sess(1, 5, 21, 6.2, 14), sess(2, 10, 19, 5.8, 14),
                                   sess(3, 12, 30, 7.0, 10), sess(4, 14, 25, 6.5, 14), sess(5, 16, NAN, NAN, NAN), sess(6, 20, 18.5, 5.7, 14.5)};
  h[4].surface = "HIERBA";
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  const AccelTrendStatus& t = r.pa;
  CHECK(t.available && t.last_id == "P6" && t.comparables == 3);
  CHECK_NEAR(t.base_power, 20.0, 1e-12);
  CHECK_NEAR(t.base_a0, 6.0, 1e-12);
  CHECK_NEAR(t.change_power_pct, -7.5, 1e-9);
  CHECK_NEAR(t.change_a0_pct, -5.0, 1e-9);
  CHECK_NEAR(t.mdc_pct, 1.96 * std::sqrt(2.0) * 6.0, 1e-9);
  CHECK(t.state == "DENTRO_DEL_RUIDO");
  CHECK(t.series.size() == 6);   // 5 anteriores con perfil + la última
  int comp = 0; for (const auto& p : t.series) comp += p.comparable ? 1 : 0;
  CHECK(comp == 4);
  TrainingConfig c; c.pa.te_default_pct = 2.0;
  TrainingResult r2 = analyse_training(h, "", c);
  CHECK(r2.pa.state == "MENOR");
  json::Value v; std::string err;
  CHECK(json::parse(training_accel_trend_json(r2.pa, c), &v, &err));
  CHECK(v["regla"].str() == "PA2" && v["estado"].str() == "MENOR" && v["nivel"].str() == "INFO" && !v["cambia_estado"].boolean(true));
  CHECK(!v["validado"].boolean(true) && !v["te_propio"].boolean(true) && !v["parametros"]["calibrado"].boolean(true));
  CHECK_NEAR(v["cambio_potencia_pct"].num(), -7.5, 1e-9);
  CHECK_NEAR(v["ultima"]["p_envolvente_w_kg"].num(), 18.5, 1e-9);
  CHECK(v["serie"].a.size() == 6);
  // el JSON de la historia lleva el bloque en «estado»
  json::Value w;
  CHECK(json::parse(training_to_json(r2, c), &w, &err));
  CHECK(w["estado"]["perfil_aceleracion"]["regla"].str() == "PA2");
}

EQ_TEST(accel_trend, pa2_no_data_and_no_baseline) {
  std::vector<SessionSummary> none = {sess(0, 0, NAN, NAN, NAN)};
  TrainingResult r = analyse_training(none, "", TrainingConfig());
  CHECK(!r.pa.available && r.pa.state == "SIN_DATOS");
  json::Value v; std::string err;
  CHECK(json::parse(training_accel_trend_json(r.pa, TrainingConfig()), &v, &err));
  CHECK(v["ultima"].is_null() && v["cambio_potencia_pct"].is_null());
  std::vector<SessionSummary> two = {sess(0, 0, 20, 6, 14), sess(1, 5, 21, 6, 14), sess(2, 10, 22, 6, 14)};
  TrainingResult r2 = analyse_training(two, "", TrainingConfig());
  CHECK(r2.pa.available && r2.pa.state == "SIN_LINEA_BASE" && r2.pa.comparables == 2 && std::isnan(r2.pa.change_power_pct));
  TrainingConfig off; off.pa.enabled = false;
  CHECK(!analyse_training(two, "", off).pa.available);
}

// Lectura del bloque perfil_aceleracion del análisis (solo válido), ida y vuelta del resumen y opciones.
EQ_TEST(accel_trend, pa2_summary_roundtrip_and_options) {
  const std::string a = "{\"formato\":\"avo-equine-analysis\",\"perfil_aceleracion\":{\"presente\":true,\"valido\":true,\"v_max_observada_m_s\":15.2,"
                        "\"lineal\":{\"a0_m_s2\":5.8,\"s0_m_s\":17.1},\"potencia\":{\"p_envolvente_w_kg\":21.4}}}";
  json::Value v; std::string err;
  CHECK(json::parse(a, &v, &err));
  SessionSummary s;
  CHECK(training_summary_from_analysis(v, TrainingConfig(), &s, &err));
  CHECK_NEAR(s.pa_power, 21.4, 1e-12); CHECK_NEAR(s.pa_a0, 5.8, 1e-12); CHECK_NEAR(s.pa_s0, 17.1, 1e-12); CHECK_NEAR(s.pa_vmax, 15.2, 1e-12);
  json::Value w; SessionSummary s2;
  CHECK(json::parse(training_summary_to_json(s), &w, &err));
  CHECK(training_summary_from_json(w, &s2, &err));
  CHECK_NEAR(s2.pa_power, 21.4, 1e-12); CHECK_NEAR(s2.pa_vmax, 15.2, 1e-12);
  // perfil no válido: no se lee ni se escribe
  const std::string b = "{\"formato\":\"avo-equine-analysis\",\"perfil_aceleracion\":{\"presente\":true,\"valido\":false,\"lineal\":{\"a0_m_s2\":5.8}}}";
  CHECK(json::parse(b, &v, &err));
  SessionSummary s3;
  CHECK(training_summary_from_analysis(v, TrainingConfig(), &s3, &err));
  CHECK(std::isnan(s3.pa_a0) && training_summary_to_json(s3).find("perfil_aceleracion") == std::string::npos);
  TrainingConfig o;
  CHECK(json::parse("{\"perfil_aceleracion_tendencia\":{\"te_defecto_pct\":4,\"dif_vmax_pct\":10,\"min_comparables\":4}}", &v, &err));
  CHECK(training_config_from_json(v, &o, &err));
  CHECK_NEAR(o.pa.te_default_pct, 4.0, 1e-12); CHECK_NEAR(o.pa.vmax_match_pct, 10.0, 1e-12); CHECK(o.pa.min_baseline == 4);
  CHECK(json::parse("{\"perfil_aceleracion_tendencia\":{\"te_defecto_pct\":0}}", &v, &err));
  CHECK(!training_config_from_json(v, &o, &err) && err.find("perfil_aceleracion_tendencia.te_defecto_pct") != std::string::npos);
  CHECK(json::parse("{\"perfil_aceleracion_tendencia\":{\"min_comparables\":9,\"max_comparables\":5}}", &v, &err));
  CHECK(!training_config_from_json(v, &o, &err));
  CHECK(json::parse("{\"perfil_aceleracion_tendencia\":false}", &v, &err));
  TrainingConfig o2; CHECK(training_config_from_json(v, &o2, &err) && !o2.pa.enabled);
}
