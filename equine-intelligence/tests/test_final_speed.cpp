// Velocidad final relativa (TRAINING 1.9.0, KB 1.36.0): VF1–VF3. Valores de referencia calculados a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long D0 = 20500;   // 2026-02-16

SessionSummary work(const std::string& id, long day, double dist, double vmean, double v200, double v600) {
  SessionSummary s;
  s.id = id; s.horse = "LUNA"; s.date_utc = training_day_text(day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480;
  s.moving_s = 1980; s.distance_m = 8000; s.surface = "ARENA";
  s.race.present = true;
  s.race.vf_dist_m = dist; s.race.vf_v_mean = vmean; s.race.vf_v_last_200 = v200; s.race.vf_v_last_600 = v600;
  return s;
}
// 5 trabajos de 1200 m a 15 m/s de media con último 200 m de 15,0 · 15,3 · 15,6 · 15,15 · 15,45 m/s (FS 100, 102, 104,
// 101, 103 %) y últimos 600 m a 15 m/s (FS 100 %); el sexto afloja: 200 m a 14,25 (FS 95 %) y 600 m a 14,7 (FS 98 %).
std::vector<SessionSummary> history(double last_v200 = 14.25, double last_v600 = 14.7) {
  const double v2[5] = {15.0, 15.3, 15.6, 15.15, 15.45};
  std::vector<SessionSummary> h;
  for (int i = 0; i < 5; i++) h.push_back(work("S" + std::to_string(i), D0 + 3 * i, 1200, 15.0, v2[i], 15.0));
  h.push_back(work("S5", D0 + 15, 1200, 15.0, last_v200, last_v600));
  return h;
}
std::string at15() { return training_day_text(D0 + 15); }
const FsPar* par(const FinalSpeedStatus& f, const std::string& m) {
  for (const auto& p : f.pars) if (p.metric == m) return &p;
  return nullptr;
}

}  // namespace

EQ_TEST(velocidad_final, vf1_fs_pct_formula_and_minimum_distance) {
  CHECK_NEAR(training_fs_pct(15.6, 15.0, 1200, 600), 104.0, 1e-9);
  CHECK_NEAR(training_fs_pct(14.25, 15.0, 600, 600), 95.0, 1e-9);
  CHECK(std::isnan(training_fs_pct(15.0, 15.0, 599, 600)));   // trabajo demasiado corto
  CHECK(std::isnan(training_fs_pct(NAN, 15.0, 1200, 600)));
  CHECK(std::isnan(training_fs_pct(15.0, 0, 1200, 600)));
}

// VF2: par FS200 = mediana {100, 101, 102, 103, 104} = 102 %, DE = √(10/4) = 1,5811; 95 % → −7 puntos = −4,43 DE.
// FS600: par 100 %, DE 0 → DE mínima 1,0; 98 % → −2 DE. VF3: par 15,30 m/s, DE = √(0,225/4) = 0,23717; 14,25 → −1,05 m/s.
EQ_TEST(velocidad_final, vf2_vf3_own_par_and_marks_never_change_state) {
  TrainingConfig c;
  TrainingResult r = analyse_training(history(), at15(), c);
  const FinalSpeedStatus& f = r.fs;
  CHECK(f.available);
  CHECK(f.last_id == "S5" && f.comparables == 5 && f.type == "TRABAJO");
  CHECK_NEAR(f.fs200, 95.0, 1e-9);
  CHECK_NEAR(f.fs600, 98.0, 1e-9);
  const FsPar* a = par(f, "FS_200_PCT");
  CHECK(a && a->n == 5);
  CHECK_NEAR(a->par, 102.0, 1e-9);
  CHECK_NEAR(a->sd, std::sqrt(2.5), 1e-9);
  CHECK_NEAR(a->diff, -7.0, 1e-9);
  CHECK_NEAR(a->diff_sd, -7.0 / std::sqrt(2.5), 1e-9);
  CHECK(a->cls == "POR_DEBAJO");
  const FsPar* b = par(f, "FS_600_PCT");
  CHECK(b && b->n == 5);
  CHECK_NEAR(b->par, 100.0, 1e-9);
  CHECK_NEAR(b->sd, 0.0, 1e-9);
  CHECK_NEAR(b->sd_used, 1.0, 1e-12);
  CHECK_NEAR(b->diff_sd, -2.0, 1e-9);
  const FsPar* v = par(f, "V_ULTIMOS_200M");
  CHECK(v && v->n == 5);
  CHECK_NEAR(v->par, 15.3, 1e-9);
  CHECK_NEAR(v->sd, std::sqrt(0.225 / 4), 1e-9);
  CHECK_NEAR(v->diff, -1.05, 1e-9);
  CHECK(v->cls == "POR_DEBAJO");
  int vf2 = 0, vf3 = 0;
  for (const auto& m : f.marks) { if (m.rule == "VF2") vf2++; if (m.rule == "VF3") vf3++; }
  CHECK(vf2 == 2 && vf3 == 1);
  CHECK(f.series.size() == 6);
  // nunca cambia el estado del caballo
  TrainingConfig off = c; off.fs.enabled = false;
  TrainingResult r0 = analyse_training(history(), at15(), off);
  CHECK(r.level == r0.level && r.reasons.size() == r0.reasons.size());
  CHECK(!r0.fs.available && r0.fs.reason == "desactivada por opción");
  // JSON
  json::Value j; std::string err;
  CHECK(json::parse(training_to_json(r, c), &j, &err));
  const json::Value& o = j["estado"]["velocidad_final"];
  CHECK(o["algoritmo"].str() == "AVO_FINAL_SPEED_V1" && o["validado"].type == json::Value::BOOL && !o["validado"].b);
  CHECK(!o["cambia_estado"].b && o["nivel"].str() == "INFO");
  CHECK(o["ultima"]["fs_200_pct"].num(0) == 95 && o["ultima"]["comparables"].num(0) == 5);
  CHECK(o["ultima"]["par"].a.size() == 3 && o["ultima"]["par"][0]["clase"].str() == "POR_DEBAJO");
  CHECK_NEAR(o["ultima"]["par"][2]["par"].num(0), 15.3, 1e-9);
  CHECK(o["parametros"]["etiquetas"]["par_propio"].str() == "I" && o["parametros"]["etiquetas"]["formula_fs_pct"].str() == "E");
  CHECK(o["marcas"].a.size() == 3 && o["marcas"][0]["nivel"].str() == "INFO");
}

// Dentro del rango: último 200 m a 15,3 (FS 102 %) → diferencia 0, sin marcas.
EQ_TEST(velocidad_final, inside_range_has_no_marks) {
  TrainingConfig c;
  TrainingResult r = analyse_training(history(15.3, 15.0), at15(), c);
  const FsPar* a = par(r.fs, "FS_200_PCT");
  CHECK(a && a->cls == "DENTRO_DEL_RANGO");
  CHECK_NEAR(a->diff, 0.0, 1e-9);
  CHECK(r.fs.marks.empty());
  // marcas solo de los últimos 14 días: 30 días después de la sesión, sin marcas pero con el par
  TrainingResult late = analyse_training(history(), training_day_text(D0 + 45), c);
  CHECK(late.fs.available && late.fs.marks.empty() && par(late.fs, "FS_200_PCT")->cls == "POR_DEBAJO");
}

// Comparables: la distancia ±25 % (2000 m queda fuera), el tipo (carrera frente a trabajo) y la superficie separan el par.
EQ_TEST(velocidad_final, comparables_by_distance_type_and_surface) {
  TrainingConfig c;
  std::vector<SessionSummary> h = history();
  h[0].race.vf_dist_m = 2000;            // fuera: |2000 − 1200| > 300
  h[1].session_type = "CARRERA";         // otro tipo
  h[2].surface = "CESPED";               // otra superficie
  TrainingResult r = analyse_training(h, at15(), c);
  CHECK(r.fs.comparables == 2);
  const FsPar* a = par(r.fs, "FS_200_PCT");
  CHECK(a && a->n == 2 && a->cls == "SIN_PAR" && std::isnan(a->par));
  CHECK(r.fs.marks.empty());
  CHECK(!r.fs.notes.empty() && r.fs.notes[0].find("faltan 2 trabajos comparables") == 0);
  json::Value j; std::string err;
  CHECK(json::parse(training_to_json(r, c), &j, &err));
  CHECK(j["estado"]["velocidad_final"]["ultima"]["par"][0]["par"].is_null());
  // con min_sesiones 2 ya hay par: mediana {101, 103} = 102
  TrainingConfig c2; c2.fs.min_sessions = 2;
  TrainingResult r2 = analyse_training(h, at15(), c2);
  CHECK_NEAR(par(r2.fs, "FS_200_PCT")->par, 102.0, 1e-9);
}

// Trabajo de 800 m: FS200 sí (≥ 600 m), FS600 no (< 1000 m); trabajo de 500 m o sin datos: no disponible.
EQ_TEST(velocidad_final, short_efforts_and_no_data) {
  TrainingConfig c;
  std::vector<SessionSummary> h = { work("A", D0, 800, 15.0, 15.0, 14.9) };
  TrainingResult r = analyse_training(h, training_day_text(D0), c);
  CHECK(r.fs.available && std::isfinite(r.fs.fs200) && std::isnan(r.fs.fs600));
  bool note = false; for (const auto& n : r.fs.notes) if (n.find("necesita al menos 1000 m") != std::string::npos) note = true;
  CHECK(note);
  std::vector<SessionSummary> h2 = { work("B", D0, 500, 15.0, 15.0, NAN) };
  TrainingResult r2 = analyse_training(h2, training_day_text(D0), c);
  CHECK(!r2.fs.available && r2.fs.reason.find("ninguna sesión") == 0);
  SessionSummary plain = work("C", D0, NAN, NAN, NAN, NAN); plain.race.present = false;
  TrainingResult r3 = analyse_training({plain}, training_day_text(D0), c);
  CHECK(!r3.fs.available);
  json::Value j; std::string err;
  CHECK(json::parse(training_to_json(r3, c), &j, &err));
  CHECK(j["estado"]["velocidad_final"]["ultima"].is_null() && j["estado"]["velocidad_final"]["serie"].a.empty());
}

// Resumen: los campos nuevos viajan en el JSON del resumen y faltan (NaN) en resúmenes anteriores.
EQ_TEST(velocidad_final, summary_round_trip_and_options) {
  SessionSummary s = work("R", D0, 1200, 15.0, 15.6, 15.1);
  s.race.vf_v_last_400 = 15.4;
  json::Value v; std::string err;
  CHECK(json::parse(training_summary_to_json(s), &v, &err));
  SessionSummary b;
  CHECK(training_summary_from_json(v, &b, &err));
  CHECK_NEAR(b.race.vf_dist_m, 1200, 1e-9);
  CHECK_NEAR(b.race.vf_v_mean, 15.0, 1e-9);
  CHECK_NEAR(b.race.vf_v_last_200, 15.6, 1e-9);
  CHECK_NEAR(b.race.vf_v_last_400, 15.4, 1e-9);
  CHECK_NEAR(b.race.vf_v_last_600, 15.1, 1e-9);
  SessionSummary old = work("O", D0, NAN, NAN, NAN, NAN);
  CHECK(json::parse(training_summary_to_json(old), &v, &err));
  CHECK(!v["trabajo_pista"].has("velocidad_final"));
  CHECK(training_summary_from_json(v, &b, &err));
  CHECK(std::isnan(b.race.vf_v_mean));
  // opciones
  TrainingConfig c; json::Value o;
  CHECK(json::parse("{\"velocidad_final\":{\"min_sesiones\":3,\"marca_de\":2,\"distancia_comparable_pct\":10}}", &o, &err));
  CHECK(training_config_from_json(o, &c, &err));
  CHECK(c.fs.min_sessions == 3 && c.fs.mark_sd == 2 && c.fs.distance_match_pct == 10);
  CHECK(json::parse("{\"velocidad_final\":{\"min_sesiones\":20,\"max_sesiones\":5}}", &o, &err));
  CHECK(!training_config_from_json(o, &c, &err));
  CHECK(json::parse("{\"velocidad_final\":{\"marca_de\":9}}", &o, &err));
  CHECK(!training_config_from_json(o, &c, &err) && err.find("velocidad_final.marca_de") != std::string::npos);
  CHECK(json::parse("{\"velocidad_final\":false}", &o, &err));
  TrainingConfig c3; CHECK(training_config_from_json(o, &c3, &err) && !c3.fs.enabled);
}
