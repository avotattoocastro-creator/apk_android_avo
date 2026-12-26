// SAT2 (TRAINING 1.33.0, KB 1.62.0): saturación de la cincha (SAT1) en la historia. Referencias a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long D0 = 20600;
SessionSummary sess(int i, long day, double vmax, long n, long sat, int runs, int bad, double worst, int clipped, const std::string& surf = "ARENA") {
  SessionSummary s;
  s.id = "S" + std::to_string(i); s.horse = "LUNA"; s.date_utc = training_day_text(D0 + day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[2].duration_s = 300;
  s.moving_s = 1500; s.distance_m = 7000; s.surface = surf; s.has_imu = true;
  s.race.present = true; s.race.vmax = vmax;
  if (n > 0) {
    s.race.sat_eval = true; s.race.sat_gallop_n = n; s.race.sat_gallop_sat = sat; s.race.sat_runs = runs; s.race.sat_runs_bad = bad;
    s.race.sat_max_run_pct = worst; s.race.sat_clipped = clipped;
  }
  return s;
}

std::vector<SessionSummary> base() {
  return {sess(9, -50, 16.0, 9000, 90, 3, 2, 2.0, 30),          // fuera de la ventana de 60 d (desde el día −39)
          sess(0, 0, 16.0, 10000, 5, 4, 0, 0.08, 0),
          sess(1, 5, 15.0, 8000, 40, 3, 1, 0.9, 12),           // v_max = 15,0 justo en el corte: rápida
          sess(2, 10, 12.0, 5000, 0, 2, 0, 0.0, 0),            // resto
          sess(3, 15, 16.5, 12000, 3, 5, 0, 0.05, 0, "PLAYA"),
          sess(4, 20, 17.0, 0, 0, 0, 0, NAN, 0)};             // sin SAT1 evaluada: no cuenta
}

}  // namespace

// Rápidas S0, S1, S3: 1 de 3 con tramos no fiables (1/3 no supera 1/3) → OCASIONAL. % conjunto = 48/30 000 = 0,16 %.
// Wilson 95 % de 1/3: 0,792345. Resto: S2 (0 %). Por superficie: ARENA 2 (1 no fiable), PLAYA 1.
EQ_TEST(saturation_trend, sat2_reference_by_hand) {
  std::vector<SessionSummary> h = base();
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  const SaturationTrendStatus& t = r.sat2;
  CHECK(t.available && t.state == "OCASIONAL" && !t.suggest_16g);
  CHECK(t.fast.sessions == 3 && t.fast.with_bad == 1 && t.slow.sessions == 1);
  CHECK(t.fast.samples == 30000 && t.fast.saturated == 48);
  CHECK_NEAR(t.fast.pooled_pct, 0.16, 1e-12);
  CHECK_NEAR(t.fast.frac_bad, 1.0 / 3.0, 1e-12);
  CHECK_NEAR(t.fast.frac_bad_upper, 0.7923450448735121, 1e-9);
  CHECK_NEAR(t.fast.worst_run_pct, 0.9, 1e-12);
  CHECK(t.fast.clipped == 12 && t.fast.runs == 12 && t.fast.runs_bad == 1);
  CHECK_NEAR(t.slow.pooled_pct, 0.0, 1e-12);
  CHECK(t.surfaces.size() == 2 && t.surfaces[0].surface == "ARENA" && t.surfaces[0].sessions == 2 && t.surfaces[0].with_bad == 1);
  CHECK(t.surfaces[1].surface == "PLAYA" && t.surfaces[1].sessions == 1);
  CHECK(t.series.size() == 4 && t.series[1].id == "S1" && t.series[1].fast && !t.series[2].fast);
  CHECK_NEAR(t.series[1].pct, 0.5, 1e-12);

  json::Value v; std::string err;
  TrainingConfig c;
  CHECK(json::parse(training_saturation_trend_json(t, c), &v, &err));
  CHECK(v["regla"].str() == "SAT2" && v["estado"].str() == "OCASIONAL" && v["nivel"].str() == "INFO" && !v["cambia_estado"].boolean(true));
  CHECK(!v["validado"].boolean(true) && v["indicador_del_sensor"].boolean(false) && !v["sugerir_16g"].boolean(true));
  CHECK(v["rapidas"]["sesiones"].num() == 3 && v["rapidas"]["con_tramos_no_fiables"].num() == 1);
  CHECK_NEAR(v["rapidas"]["saturadas_pct"].num(), 0.16, 1e-9);
  CHECK(v["parametros"]["etiquetas"]["frac_frecuente"].str() == "I" && !v["parametros"]["calibrado"].boolean(true));
  CHECK(v["serie"].a.size() == 4 && v["por_superficie"].a.size() == 2);
  json::Value w;
  CHECK(json::parse(training_to_json(r, c), &w, &err));
  CHECK(w["estado"]["saturacion_cincha"]["regla"].str() == "SAT2");
}

// 2 de 3 rápidas no fiables → FRECUENTE y sugerencia de ±16 g (Wilson de 2/3 = 0,938510). Sin tramos no fiables y
// 8/30 000 = 0,0267 % < 0,1 % → DESPRECIABLE. Con frac_frecuente 0,3 el caso base pasa a FRECUENTE.
EQ_TEST(saturation_trend, sat2_states) {
  std::vector<SessionSummary> h = base();
  h[4].race.sat_runs_bad = 1;
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  CHECK(r.sat2.state == "FRECUENTE" && r.sat2.suggest_16g);
  CHECK_NEAR(r.sat2.fast.frac_bad_upper, 0.9385096847238393, 1e-9);
  CHECK(r.sat2.text.find("±16 g") != std::string::npos && r.sat2.text.find("no del caballo") != std::string::npos);

  std::vector<SessionSummary> g = base();
  g[2].race.sat_runs_bad = 0; g[2].race.sat_gallop_sat = 0;
  TrainingResult r2 = analyse_training(g, "", TrainingConfig());
  CHECK(r2.sat2.state == "DESPRECIABLE" && !r2.sat2.suggest_16g);
  CHECK_NEAR(r2.sat2.fast.pooled_pct, 100.0 * 8 / 30000, 1e-12);
  CHECK_NEAR(r2.sat2.fast.frac_bad_upper, 0.5615060804490177, 1e-9);

  TrainingConfig c; c.sat2.frequent_frac = 0.3;
  CHECK(analyse_training(base(), "", c).sat2.state == "FRECUENTE");
  // la sesión de 15,0 m/s pasa a «resto» con v_rapida 15,5 → 2 rápidas < 3 → POCOS_DATOS
  TrainingConfig c2; c2.sat2.v_fast_m_s = 15.5;
  TrainingResult r3 = analyse_training(base(), "", c2);
  CHECK(r3.sat2.state == "POCOS_DATOS" && r3.sat2.fast.sessions == 2 && r3.sat2.slow.sessions == 2 && r3.sat2.available);
}

EQ_TEST(saturation_trend, sat2_no_data_and_disabled) {
  std::vector<SessionSummary> h = {sess(0, 0, 16.0, 0, 0, 0, 0, NAN, 0), sess(1, 3, 16.0, 0, 0, 0, 0, NAN, 0)};
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  CHECK(!r.sat2.available && r.sat2.state == "SIN_DATOS" && r.sat2.series.empty());
  json::Value v; std::string err;
  CHECK(json::parse(training_saturation_trend_json(r.sat2, TrainingConfig()), &v, &err));
  CHECK(v["rapidas"]["saturadas_pct"].type == json::Value::NUL && v["rapidas"]["fraccion_no_fiable"].type == json::Value::NUL);
  TrainingConfig off; off.sat2.enabled = false;
  TrainingResult r2 = analyse_training(base(), "", off);
  CHECK(!r2.sat2.available && !r2.sat2.enabled);
  CHECK(std::isnan(training_wilson_upper(0, 0)) && std::isnan(training_wilson_upper(3, 2)));
  CHECK_NEAR(training_wilson_upper(0, 4), 0.48990002040399916, 1e-9);
}

// Lectura del bloque SAT1 del análisis (solo «evaluada»), ida y vuelta del resumen y opciones.
EQ_TEST(saturation_trend, sat2_summary_roundtrip_and_options) {
  const std::string a = "{\"formato\":\"avo-equine-analysis\",\"trabajo_pista\":{\"trabajos\":{\"v_max\":15.8},\"cincha\":{\"saturacion_galope\":"
                        "{\"regla\":\"SAT1\",\"evaluada\":true,\"muestras_galope\":10750,\"saturadas_galope\":3,\"peor_tramo_pct\":0.028,"
                        "\"tramos_galope\":2,\"tramos_no_fiables\":0,\"zancadas_pico_no_fiable\":0}}}}";
  json::Value v; std::string err;
  CHECK(json::parse(a, &v, &err));
  SessionSummary s;
  CHECK(training_summary_from_analysis(v, TrainingConfig(), &s, &err));
  CHECK(s.race.sat_eval && s.race.sat_gallop_n == 10750 && s.race.sat_gallop_sat == 3 && s.race.sat_runs == 2 && s.race.sat_runs_bad == 0);
  CHECK_NEAR(s.race.sat_max_run_pct, 0.028, 1e-12);
  json::Value w; SessionSummary s2;
  CHECK(json::parse(training_summary_to_json(s), &w, &err));
  CHECK(training_summary_from_json(w, &s2, &err));
  CHECK(s2.race.sat_eval && s2.race.sat_gallop_n == 10750 && s2.race.sat_gallop_sat == 3 && s2.race.sat_runs == 2);
  CHECK_NEAR(s2.race.sat_max_run_pct, 0.028, 1e-12);
  // no evaluada: no se lee ni se escribe
  const std::string b = "{\"formato\":\"avo-equine-analysis\",\"trabajo_pista\":{\"cincha\":{\"saturacion_galope\":{\"evaluada\":false,\"muestras_galope\":0}}}}";
  CHECK(json::parse(b, &v, &err));
  SessionSummary s3;
  CHECK(training_summary_from_analysis(v, TrainingConfig(), &s3, &err));
  CHECK(!s3.race.sat_eval && training_summary_to_json(s3).find("saturacion_galope") == std::string::npos);
  TrainingConfig o;
  CHECK(json::parse("{\"saturacion_cincha\":{\"v_rapida_m_s\":14,\"frac_frecuente\":0.5,\"min_rapidas\":5,\"dias_ventana\":90}}", &v, &err));
  CHECK(training_config_from_json(v, &o, &err));
  CHECK_NEAR(o.sat2.v_fast_m_s, 14.0, 1e-12); CHECK_NEAR(o.sat2.frequent_frac, 0.5, 1e-12);
  CHECK(o.sat2.min_fast == 5 && o.sat2.window_days == 90);
  CHECK(json::parse("{\"saturacion_cincha\":{\"v_rapida_m_s\":30}}", &v, &err));
  CHECK(!training_config_from_json(v, &o, &err));
  CHECK(json::parse("{\"saturacion_cincha\":false}", &v, &err));
  TrainingConfig o2;
  CHECK(training_config_from_json(v, &o2, &err) && !o2.sat2.enabled);
}
