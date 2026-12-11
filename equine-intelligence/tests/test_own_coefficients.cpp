// TC5 y PC4 (TRAINING 1.20.0, KB 1.47.0): coeficientes propios de temperatura y de peso del jinete. Referencias a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long D0 = 20500;   // 2026-02-16
SessionSummary sess(int i, long day, double temp) {
  SessionSummary s;
  s.id = "K" + std::to_string(i); s.horse = "LUNA"; s.date_utc = training_day_text(D0 + day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480;
  s.moving_s = 1980; s.distance_m = 8000; s.surface = "ARENA"; s.temperature_c = temp;
  return s;
}
void cardio(SessionSummary* s, double v200, double v_canter, double hr_canter) {
  s->cardio.present = true; s->cardio.quality = "BUENA"; s->cardio.v200 = v200; s->cardio.v200_method = "CRUCE_200_10S";
  s->cardio.cc_speed[1] = v_canter; s->cardio.cc_hr[1] = hr_canter;
}
void race(SessionSummary* s, const std::string& rider, double kg, double v600, double sl) {
  s->race.present = true; s->rider = rider; s->rider_kg = kg; s->race.v_last_600 = v600; s->race.sl_ref[0] = sl;
}

}  // namespace

// Ejemplo clásico: x 1..5, y {2,4,5,4,5} → b 0,6; SSE 2,4; s² 0,8; EE √(0,8/10) = 0,28284; R² 1 − 2,4/6 = 0,6.
// Con la fecha: y = 3 − 0,01·x + 0,0005·t exacto → b −0,01 y c 0,0005 con EE 0.
EQ_TEST(own_coef, ols_by_hand) {
  double b, se, r2, bt, rxt; int df;
  CHECK(training_ols({1, 2, 3, 4, 5}, {2, 4, 5, 4, 5}, {}, false, &b, &se, &df, &r2, &bt, &rxt));
  CHECK_NEAR(b, 0.6, 1e-12);
  CHECK_NEAR(se, std::sqrt(0.08), 1e-12);
  CHECK(df == 3);
  CHECK_NEAR(r2, 0.6, 1e-12);
  CHECK(std::isnan(bt) && std::isnan(rxt));
  std::vector<double> x = {5, 25, 7, 23, 9, 21}, t = {0, 10, 20, 30, 40, 50}, y;
  for (size_t i = 0; i < x.size(); i++) y.push_back(3 - 0.01 * x[i] + 0.0005 * t[i]);
  CHECK(training_ols(x, y, t, true, &b, &se, &df, &r2, &bt, &rxt));
  CHECK_NEAR(b, -0.01, 1e-10);
  CHECK_NEAR(bt, 0.0005, 1e-10);
  CHECK(df == 3 && se < 1e-8);
  CHECK(std::fabs(rxt) < 0.8);
  // sin variación de x, o sin grados de libertad
  CHECK(!training_ols({3, 3, 3}, {1, 2, 3}, {}, false, &b, &se, &df, &r2, &bt, &rxt));
  CHECK(!training_ols({1, 2, 3}, {1, 2, 3}, {0, 1, 2}, true, &b, &se, &df, &r2, &bt, &rxt));
  CHECK_NEAR(training_t975(3), 3.182, 1e-9);
  CHECK_NEAR(training_t975(4), 2.776, 1e-9);
  CHECK_NEAR(training_t975(1000), 1.96, 1e-9);
}

// Seis sesiones a 5, 25, 7, 23, 9 y 21 °C (tercios: ≤ 11,67 y ≥ 18,33 °C → 3 y 3; rango 20 °C ≥ 8).
// V200 = 11·e^(−0,008·(T − 15)) → b −0,008 = −0,7968 % por °C; la última (21 °C) llevada a 15 °C = 11,000 m/s.
// FC del canter a 8 m/s = 150 + 0,8·(T − 15); la del día 30 se corrió a 8,4 m/s con 2,4 lpm más (6 lpm por m/s).
// Peso del jinete: ANA 54, 55, 56 kg y BEA 58, 59, 60 kg; v600 = 16 − 0,05·(kg − 54) → b −0,05 m/s por kg.
// ANA − BEA = 15,95 − 15,75 = 0,2 m/s; EE √(2·0,0025/3) = 0,040825; gl de Welch 4 (t 2,776) → IC 0,0867–0,3133.
EQ_TEST(own_coef, history_by_hand_and_never_changes_level) {
  const double T[] = {5, 25, 7, 23, 9, 21};
  const char* R[] = {"BEA", "BEA", "BEA", "ANA", "ANA", "ANA"};
  const double KG[] = {58, 59, 60, 54, 55, 56};
  std::vector<SessionSummary> h;
  for (int i = 0; i < 6; i++) {
    SessionSummary s = sess(i, 10 * i, T[i]);
    cardio(&s, 11.0 * std::exp(-0.008 * (T[i] - 15)), 8.0, 150 + 0.8 * (T[i] - 15));
    race(&s, R[i], KG[i], 16 - 0.05 * (KG[i] - 54), 6.5);
    h.push_back(s);
  }
  h[3].cardio.cc_speed[1] = 8.4; h[3].cardio.cc_hr[1] += 2.4;
  // no entran: otra superficie, ECG no utilizable y canter a más del 10 % de la velocidad de referencia
  SessionSummary x = sess(20, 15, 30), y = sess(21, 25, 2), z = sess(22, 35, 30);
  cardio(&x, 9.0, 8.0, 190); x.surface = "HIERBA";
  cardio(&y, 14.0, 8.0, 120); y.cardio.quality = "NO_UTILIZABLE";
  cardio(&z, NAN, 9.5, 120);
  h.push_back(x); h.push_back(y); h.push_back(z);
  TrainingConfig c, off; off.coef.enabled = false;
  TrainingResult r = analyse_training(h, "", c), r0 = analyse_training(h, "", off);
  const OwnCoefStatus& k = r.coef;
  CHECK(k.available && k.state == "ESTIMADO" && k.fits.size() == 4);
  const OwnFit& v = k.fits[0];
  CHECK(v.metric == "V200" && v.state == "ESTIMADO" && v.n == 6 && v.n_low == 3 && v.n_high == 3);
  CHECK_NEAR(v.slope, -0.008, 1e-9);
  CHECK_NEAR(v.slope_pct, 100.0 * (std::exp(-0.008) - 1), 1e-7);
  CHECK_NEAR(v.slope_time, 0.0, 1e-9);
  CHECK(v.clear && v.coherent == 1 && !v.collinear);
  CHECK(v.last_id == "K5");
  CHECK_NEAR(v.last_at_ref, 11.0, 1e-9);
  const OwnFit& f = k.fits[1];
  CHECK(f.metric == "FC_CANTER" && f.state == "ESTIMADO" && f.n == 6);
  CHECK_NEAR(f.ref, 8.0, 1e-12);
  CHECK_NEAR(f.slope, 0.8, 1e-9);
  CHECK(f.coherent == 1);
  const OwnFit& w = k.fits[2];
  CHECK(w.metric == "V_ULTIMOS_600" && w.state == "ESTIMADO" && w.n == 6);
  CHECK_NEAR(w.slope, -0.05, 1e-9);
  CHECK(w.coherent == 1);
  const OwnFit& sl = k.fits[3];
  CHECK(sl.metric == "ZANCADA_V_REF_1" && sl.state == "ESTIMADO");
  CHECK_NEAR(sl.slope, 0.0, 1e-9);
  CHECK(!sl.clear && sl.coherent == -1);
  CHECK(sl.text.find("no se distingue de cero") != std::string::npos);
  CHECK(k.riders.size() == 2);
  const RiderDiff& d = k.riders[0];
  CHECK(d.metric == "V_ULTIMOS_600" && d.rider_a == "ANA" && d.rider_b == "BEA" && d.n_a == 3 && d.n_b == 3);
  CHECK_NEAR(d.diff, 0.2, 1e-9);
  CHECK_NEAR(d.df, 4.0, 1e-9);
  CHECK_NEAR(d.lo, 0.2 - 2.776 * std::sqrt(2 * 0.0025 / 3), 1e-9);
  CHECK(d.clear);
  CHECK(r0.coef.state == "DESACTIVADO" && !r0.coef.available);
  CHECK(r.level == r0.level && r.reasons == r0.reasons);
  json::Value o; std::string err;
  CHECK(json::parse(training_to_json(r, c), &o, &err));
  const json::Value& j = o["estado"]["coeficientes_propios"];
  CHECK(j["nivel"].str() == "INFO" && !j["aplicado"].boolean(true) && !j["cambia_estado"].boolean(true) && !j["validado"].boolean(true));
  CHECK(j["coeficientes"].a.size() == 4 && j["coeficientes"][0]["regla"].str() == "TC5" && j["coeficientes"][2]["regla"].str() == "PC4");
  CHECK_NEAR(j["coeficientes"][0]["pendiente_pct"].num(0), -0.797, 0.001);
  CHECK_NEAR(j["coeficientes"][0]["ultima"]["v200_a_temperatura_ref"].num(0), 11.0, 1e-6);
  CHECK(j["coeficientes"][0]["efecto_claro"].boolean(false) && j["coeficientes"][0]["signo_coherente"].boolean(false));
  CHECK(j["coeficientes"][3]["signo_coherente"].type == json::Value::NUL);
  CHECK_NEAR(j["jinetes"][0]["diferencia"].num(0), 0.2, 1e-6);
  CHECK(j["coeficientes"][0]["texto"].str().find("no corrige A7, A8 ni A9") != std::string::npos);
}

// Sin datos suficientes: 5 sesiones → SIN_DATOS; rango de 10–15 °C → RANGO_INSUFICIENTE; sin temperatura ni peso → notas
// y campos null. Opciones: covariable WBGT, valores fuera de rango.
EQ_TEST(own_coef, insufficient_and_options) {
  std::vector<SessionSummary> h;
  for (int i = 0; i < 5; i++) { SessionSummary s = sess(i, 7 * i, 5 + 5 * i); cardio(&s, 11, 8, 150); h.push_back(s); }
  TrainingConfig c;
  TrainingResult r = analyse_training(h, "", c);
  CHECK(r.coef.state == "SIN_DATOS" && r.coef.fits[0].state == "SIN_DATOS" && r.coef.fits[0].n == 5);
  CHECK(r.coef.fits[0].text.find("hacen falta 6") != std::string::npos);
  CHECK(r.coef.fits[2].state == "SIN_DATOS" && r.coef.riders.empty());
  std::vector<SessionSummary> g;
  for (int i = 0; i < 8; i++) { SessionSummary s = sess(i, 5 * i, 10 + (i % 6)); cardio(&s, 11, 8, 150); g.push_back(s); }
  r = analyse_training(g, "", c);
  CHECK(r.coef.fits[0].state == "RANGO_INSUFICIENTE" && r.coef.fits[0].reason.find("hace falta ≥ 8") != std::string::npos);
  for (auto& s : g) s.temperature_c = NAN;
  r = analyse_training(g, "", c);
  bool nt = false, nw = false;
  for (const auto& n : r.coef.notes) { if (n.find("TC5") != std::string::npos) nt = true; if (n.find("PC4") != std::string::npos) nw = true; }
  CHECK(nt && nw);
  json::Value o; std::string err;
  CHECK(json::parse(training_to_json(r, c), &o, &err));
  const json::Value& j = o["estado"]["coeficientes_propios"]["coeficientes"][0];
  CHECK(j["pendiente"].type == json::Value::NUL && j["ic95"].type == json::Value::NUL && j["efecto_claro"].type == json::Value::NUL);
  // opciones
  TrainingConfig k;
  CHECK(json::parse("{\"coeficientes_propios\":{\"covariable\":\"WBGT\",\"min_sesiones\":8,\"tendencia_temporal\":false}}", &o, &err));
  CHECK(training_config_from_json(o, &k, &err));
  CHECK(k.coef.wbgt && k.coef.min_sessions == 8 && !k.coef.time_trend);
  CHECK(json::parse("{\"coeficientes_propios\":{\"covariable\":\"HUMEDAD\"}}", &o, &err));
  CHECK(!training_config_from_json(o, &k, &err));
  CHECK(json::parse("{\"coeficientes_propios\":{\"min_sesiones\":2}}", &o, &err));
  CHECK(!training_config_from_json(o, &k, &err) && err.find("min_sesiones") != std::string::npos);
  CHECK(json::parse("{\"coeficientes_propios\":false}", &o, &err));
  TrainingConfig k2;
  CHECK(training_config_from_json(o, &k2, &err) && !k2.coef.enabled);
}
