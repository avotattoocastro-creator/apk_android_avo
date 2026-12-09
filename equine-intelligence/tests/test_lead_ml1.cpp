// ML1: mano de galope por sentido de la curva, recta, tiempo y sentido de la pista (racing) y su tendencia propia en la
// historia (TRAINING 1.18.0, KB 1.45.0). Valores de referencia calculados a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/racing.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

void add(std::vector<Stride>* v, int n, int lead, double yaw, bool curve) {
  for (int i = 0; i < n; i++) {
    Stride s; s.t0 = (double)v->size() * 0.5; s.t1 = s.t0 + 0.5; s.duration_s = 0.5; s.lead = lead; s.yaw_deg_s = yaw; s.in_curve = curve;
    v->push_back(s);
  }
}
// curva izquierda 10 (8 izq., 2 der. = fuera 20 %); curva derecha 5 (3 der., 2 izq. = fuera 40 %);
// recta 6 (4 izq., 2 der.); 3 indeterminadas que no cuentan.
std::vector<Stride> strides_ref() {
  std::vector<Stride> v;
  add(&v, 8, 1, 10, true); add(&v, 2, -1, 10, true);
  add(&v, 3, -1, -10, true); add(&v, 2, 1, -10, true);
  add(&v, 4, 1, 0.5, false); add(&v, 2, -1, -0.5, false);
  add(&v, 3, 0, 10, true);
  return v;
}

SessionSummary sess(int d, int cl_n, int cl_out, int cr_n, int cr_out, const std::string& cal = "OPCION", const std::string& dir = "ANTIHORARIO",
                    double sign = 1) {
  SessionSummary s; s.id = "M" + std::to_string(d); s.horse = "LUNA"; s.date_utc = training_day_text(20500 + 3 * d);
  s.gait[2].duration_s = 300; s.moving_s = 1800; s.surface = "ARENA";
  RaceSummary& R = s.race;
  R.present = true; R.breed = "PSI"; R.lead_calibration = cal; R.lead_sign = sign;
  R.ml1_present = true; R.ml1_cl_n = cl_n; R.ml1_cl_out = cl_out; R.ml1_cr_n = cr_n; R.ml1_cr_out = cr_out;
  R.ml1_st_left = 30; R.ml1_st_right = 10; R.ml1_time_left_pct = 70; R.ml1_dir = dir; R.ml1_dir_source = dir.empty() ? "" : "DEDUCIDO";
  return s;
}

}  // namespace

EQ_TEST(lead_ml1, session_split_by_hand) {
  RacingConfig c;
  TurnStats t; t.left_deg = 900; t.right_deg = 100;   // 90 % a la izquierda → ANTIHORARIO deducido
  LeadMl1 m = racing_lead_ml1(strides_ref(), t, "OPCION", c);
  CHECK(m.curve_left_known == 10 && m.curve_left_outside == 2 && m.curve_right_known == 5 && m.curve_right_outside == 2);
  CHECK_NEAR(m.curve_left_outside_pct, 20.0, 1e-9);
  CHECK_NEAR(m.curve_right_outside_pct, 40.0, 1e-9);
  CHECK_NEAR(m.curve_outside_pct, 100.0 * 4 / 15, 1e-9);   // 26,67 %
  CHECK_NEAR(m.outside_asym_pp, -20.0, 1e-9);
  CHECK(m.straight_left == 4 && m.straight_right == 2);
  CHECK_NEAR(m.straight_left_pct, 100.0 * 4 / 6, 1e-9);
  // tiempo: izquierda (8 + 2 + 4)·0,5 = 7 s; derecha (2 + 3 + 2)·0,5 = 3,5 s → 66,67 %
  CHECK_NEAR(m.time_left_s, 7.0, 1e-9);
  CHECK_NEAR(m.time_right_s, 3.5, 1e-9);
  CHECK_NEAR(m.time_left_pct, 100.0 * 7 / 10.5, 1e-9);
  CHECK(m.track_direction == "ANTIHORARIO" && m.track_direction_source == "DEDUCIDO");
  CHECK_NEAR(m.turn_share_left, 0.9, 1e-12);
  CHECK_NEAR(m.straight_counter_pct, 100.0 * 2 / 6, 1e-9);   // en antihoraria la contraria en recta es la derecha
  CHECK(m.trend_ok);
  // la opción manda: HORARIO → la contraria en recta es la izquierda (4/6)
  RacingConfig co; co.track_direction = "HORARIO";
  LeadMl1 m2 = racing_lead_ml1(strides_ref(), t, "CURVAS", co);
  CHECK(m2.track_direction == "HORARIO" && m2.track_direction_source == "OPCION" && !m2.trend_ok);
  CHECK_NEAR(m2.straight_counter_pct, 100.0 * 4 / 6, 1e-9);
  // menos de 180° girados o reparto 60/40: sentido desconocido
  TurnStats few; few.left_deg = 150; few.right_deg = 10;
  CHECK(racing_lead_ml1(strides_ref(), few, "OPCION", c).track_direction.empty());
  TurnStats mixed; mixed.left_deg = 600; mixed.right_deg = 400;
  LeadMl1 m3 = racing_lead_ml1(strides_ref(), mixed, "OPCION", c);
  CHECK(m3.track_direction.empty() && std::isnan(m3.straight_counter_pct));
  // sin zancadas: todo nulo
  LeadMl1 e = racing_lead_ml1({}, TurnStats{}, "SIN_CALIBRAR", c);
  CHECK(std::isnan(e.curve_outside_pct) && std::isnan(e.time_left_pct) && std::isnan(e.turn_share_left) && e.track_direction.empty());
  // JSON
  json::Value v; std::string err;
  CHECK(json::parse(racing_lead_ml1_json(m, c), &v, &err));
  CHECK(v["regla"].str() == "ML1" && v["experimental"].boolean(false) && !v["validado"].boolean(true));
  CHECK(v["curva_izquierda"]["mano_de_fuera_pct"].n == 20 && v["curva_derecha"]["mano_de_fuera_pct"].n == 40);
  CHECK(v["curva_mano_de_fuera_pct"].n == 26.7 && v["asimetria_curvas_pp"].n == -20 && v["recta"]["mano_contraria_pct"].n == 33.3);
  CHECK(v["sentido_pista"].str() == "ANTIHORARIO" && v["apto_tendencia"].boolean(false));
  CHECK(json::parse(racing_lead_ml1_json(e, c), &v, &err));
  CHECK(v["curva_mano_de_fuera_pct"].type == json::Value::NUL && v["sentido_pista"].type == json::Value::NUL);
}

// Línea base: 20, 25 y 30 % (mediana 25); la HORARIO (90 %) y la CURVAS (5 %) no son comparables.
// Última: 40 % → +15 pp ≥ 10 → MAS_MANO_DE_FUERA. Asimetría: base 0, 0, 0 → última 40 − 40 = 0.
EQ_TEST(lead_ml1, history_trend_by_hand) {
  std::vector<SessionSummary> ss = {sess(0, 10, 2, 10, 2), sess(1, 10, 9, 10, 9, "OPCION", "HORARIO"), sess(2, 10, 2, 10, 3),
                                    sess(3, 10, 1, 10, 0, "CURVAS"), sess(4, 10, 3, 10, 3), sess(5, 10, 4, 10, 4)};
  TrainingConfig c;
  TrainingResult r = analyse_training(ss, "", c);
  const LeadTrendStatus& L = r.lead;
  CHECK(L.has_last && L.last.id == "M5" && L.last.trend_ok);
  CHECK(L.comparables == 3);
  CHECK_NEAR(L.baseline_outside_pct, 25.0, 1e-9);
  CHECK_NEAR(L.change_pp, 15.0, 1e-9);
  CHECK(L.state == "MAS_MANO_DE_FUERA");
  // asimetría: M0 0, M2 20−30 = −10, M4 0 → mediana 0; última 0 → cambio 0
  CHECK_NEAR(L.baseline_asym_pp, 0.0, 1e-9);
  CHECK_NEAR(L.change_asym_pp, 0.0, 1e-9);
  CHECK_NEAR(L.last.straight_counter_pct, 25.0, 1e-9);   // 10 de 40 en recta en la derecha (antihoraria)
  // nunca cambia el estado del caballo
  for (const auto& sr : r.sessions) for (const auto& why : sr.reasons) CHECK(why.find("ML1") == std::string::npos);
  std::string js = training_to_json(r, c);
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  const json::Value& m = v["estado"]["mano_galope"];
  CHECK(m["regla"].str() == "ML1" && m["nivel"].str() == "INFO" && !m["validado"].boolean(true));
  CHECK(m["estado"].str() == "MAS_MANO_DE_FUERA" && m["cambio_pp"].n == 15 && m["linea_base_mano_de_fuera_curva_pct"].n == 25);
  CHECK(m["ultima"]["mano_de_fuera_curva_pct"].n == 40 && m["referencia"]["curva_mano_de_fuera_pct"].n == 17.3);
  CHECK(m["etiquetas"]["cambio_pp"].str() == "[I] sin calibrar");
  // con un cambio de 9 pp (34 %): SIN_CAMBIO; con 10 % → −15 pp: MENOS_MANO_DE_FUERA
  ss.back() = sess(5, 50, 17, 50, 17);
  CHECK(analyse_training(ss, "", c).lead.state == "SIN_CAMBIO");
  ss.back() = sess(5, 10, 1, 10, 1);
  CHECK(analyse_training(ss, "", c).lead.state == "MENOS_MANO_DE_FUERA");
  // la ficha manda: la última anotada HORARIO ya no tiene comparables (solo M1)
  ss.back().track_direction = "HORARIO";
  TrainingResult rh = analyse_training(ss, "", c);
  CHECK(rh.lead.last.direction == "HORARIO" && rh.lead.last.direction_source == "FICHA");
  CHECK(rh.lead.comparables == 1 && rh.lead.state == "SIN_LINEA_BASE");
}

EQ_TEST(lead_ml1, autocalibrated_not_trend_and_sign_hint) {
  std::vector<SessionSummary> ss = {sess(0, 10, 2, 10, 2, "CURVAS", "ANTIHORARIO", 1), sess(1, 10, 2, 10, 2, "CURVAS", "ANTIHORARIO", 1),
                                    sess(2, 10, 2, 10, 2, "CURVAS", "ANTIHORARIO", 1), sess(3, 10, 2, 10, 2, "CURVAS", "ANTIHORARIO", -1),
                                    sess(4, 10, 2, 10, 2, "CURVAS", "ANTIHORARIO", 1)};
  TrainingConfig c;
  TrainingResult r = analyse_training(ss, "", c);
  CHECK(r.lead.state == "NO_APTA" && !r.lead.last.trend_ok);
  CHECK(r.lead.sign_sessions == 5);
  CHECK_NEAR(r.lead.sign_consistency, 0.8, 1e-12);
  CHECK(r.lead.suggested_sign == 1);
  CHECK(r.lead.text.find("+1") != std::string::npos);
  // 3 de 4 (75 %) < 80 %: sin sugerencia
  ss.pop_back();
  CHECK(analyse_training(ss, "", c).lead.suggested_sign == 0);
  // pocas zancadas en curva con signo fijado: NO_APTA
  std::vector<SessionSummary> few = {sess(0, 5, 1, 5, 1)};
  TrainingResult rf = analyse_training(few, "", c);
  CHECK(rf.lead.state == "NO_APTA" && rf.lead.last.curve_n == 10);
  // con solo_signo_fijo = false las autocalibradas sí cuentan
  TrainingConfig loose; loose.lead.only_fixed_sign = false;
  std::vector<SessionSummary> s2 = {sess(0, 10, 2, 10, 2, "CURVAS"), sess(1, 10, 2, 10, 2, "CURVAS"), sess(2, 10, 2, 10, 2, "CURVAS"),
                                    sess(3, 10, 2, 10, 2, "CURVAS")};
  TrainingResult rl = analyse_training(s2, "", loose);
  CHECK(rl.lead.comparables == 3 && rl.lead.state == "SIN_CAMBIO");
}

EQ_TEST(lead_ml1, no_data_disabled_options_and_summary_roundtrip) {
  TrainingConfig c;
  TrainingResult r0 = analyse_training({}, "", c);
  CHECK(r0.lead.state == "SIN_DATOS" && !r0.lead.has_last);
  std::vector<SessionSummary> old = {sess(0, 10, 2, 10, 2)};
  old[0].race.ml1_present = false;   // análisis anterior a dev54
  TrainingResult ro = analyse_training(old, "", c);
  CHECK(ro.lead.state == "SIN_DATOS");
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(ro, c), &v, &err));
  CHECK(v["estado"]["mano_galope"]["ultima"].type == json::Value::NUL && v["estado"]["mano_galope"]["cambio_pp"].type == json::Value::NUL);
  TrainingConfig off; off.lead.enabled = false;
  CHECK(analyse_training({sess(0, 10, 2, 10, 2)}, "", off).lead.state == "DESACTIVADO");
  // resumen: ida y vuelta del bloque ml1, el signo y el sentido de la ficha
  SessionSummary s = sess(0, 12, 3, 8, 1);
  s.track_direction = "ANTIHORARIO";
  CHECK(json::parse(training_summary_to_json(s), &v, &err));
  SessionSummary b;
  CHECK(training_summary_from_json(v, &b, &err));
  CHECK(b.race.ml1_present && b.race.ml1_cl_n == 12 && b.race.ml1_cl_out == 3 && b.race.ml1_cr_n == 8 && b.race.ml1_cr_out == 1);
  CHECK(b.race.ml1_st_left == 30 && b.race.ml1_st_right == 10 && b.race.ml1_time_left_pct == 70 && b.race.ml1_dir == "ANTIHORARIO");
  CHECK(b.race.lead_sign == 1 && b.track_direction == "ANTIHORARIO");
  // ficha de campo: pista.sentido válido e inválido
  SessionSummary f;
  CHECK(json::parse("{\"pista\":{\"sentido\":\"horario\"}}", &v, &err));
  training_read_field_sheet(v, &f);
  CHECK(f.track_direction == "HORARIO");
  SessionSummary g;
  CHECK(json::parse("{\"pista\":{\"sentido\":\"OVAL\"}}", &v, &err));
  training_read_field_sheet(v, &g);
  CHECK(g.track_direction.empty() && !g.warnings.empty());
  // opciones
  TrainingConfig o;
  CHECK(json::parse("{\"mano_galope\":{\"cambio_pp\":15,\"comparables_min\":4,\"solo_signo_fijo\":false}}", &v, &err));
  CHECK(training_config_from_json(v, &o, &err));
  CHECK(o.lead.delta_pp == 15 && o.lead.min_comparables == 4 && !o.lead.only_fixed_sign);
  TrainingConfig bad;
  CHECK(json::parse("{\"mano_galope\":{\"cambio_pp\":0}}", &v, &err));
  CHECK(!training_config_from_json(v, &bad, &err));
  CHECK(json::parse("{\"mano_galope\":\"si\"}", &v, &err));
  CHECK(!training_config_from_json(v, &bad, &err));
  CHECK(json::parse("{\"mano_galope\":false}", &v, &err));
  TrainingConfig f2; CHECK(training_config_from_json(v, &f2, &err) && !f2.lead.enabled);
}
