// EX9 (TRAINING 1.33.0, KB 1.62.0): desviación de la última sesión frente a su línea base de A7/A8 en el porqué de los
// rápidos propuestos. Valores a mano en los comentarios.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long E0 = 20500;   // 2026-02-16 (lunes)

SessionSummary pday(long day, double gallop_m, double canter_m) {
  SessionSummary s;
  s.id = "X" + std::to_string(day); s.horse = "BRISA"; s.day = day; s.date_utc = training_day_text(day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480; s.moving_s = 1980; s.distance_m = 8000;
  s.gait[0].speed_mean = 1.6; s.gait[1].speed_mean = 3.6; s.gait[2].speed_mean = 9.0;
  s.race.present = true; s.race.breed = "PSI";
  s.race.kb_band_m[0] = canter_m; s.race.kb_band_m[1] = 0; s.race.kb_band_m[2] = gallop_m;
  s.race.kb_canter_m = canter_m; s.race.kb_gallop_m = gallop_m; s.race.kb_bone_pct = 0.2;
  return s;
}
// 41 días, rápido cada 4 días; zancada a la 1.ª v de referencia 6,50 m todos los días y v de los últimos 600 m 16,0 m/s.
std::vector<SessionSummary> history() {
  std::vector<SessionSummary> h;
  for (int d = 0; d <= 40; d++) {
    SessionSummary s = pday(E0 + d, d % 4 == 0 ? 600 : 0, 1000);
    s.race.sl_ref[0] = 6.50;
    s.race.v_last_600 = 16.0;
    h.push_back(s);
  }
  return h;
}
TrainingConfig cfg(const std::string& opts) {
  TrainingConfig c; json::Value v; std::string err;
  if (!opts.empty()) { CHECK(json::parse(opts, &v, &err)); CHECK(training_config_from_json(v, &c, &err)); }
  c.planner.calendar_week = false;
  return c;
}
bool has_note(const WeekPlan& w, const char* rule) {
  for (const auto& n : w.notes) if (n.rule == rule) return true;
  return false;
}
const PlanBaselineDev* dev(const PlanExplanation& e, const char* metric) {
  for (const auto& m : e.dev) if (m.metric == metric) return &m;
  return nullptr;
}
const PlanDay* first_fast(const WeekPlan& w) {
  for (const auto& x : w.days) if (!x.done && x.type == "RAPIDO") return &x;
  return nullptr;
}

}  // namespace

// Última sesión (E0+40): zancada 6,35 m frente a la mediana 6,50 m de las comparables anteriores a las 3 últimas →
// cambio −0,15 m ≤ −0,10 (A7) → BAJO_UMBRAL; solo 1 de las 3 últimas por debajo (A7 pide 2) y serie constante (CUSUM sin
// DE) → A7 no salta. Últimos 600 m 16,10 frente a 16,00 → +0,10 < 0,20 → DENTRO. El porqué de cada rápido lo dice y hay
// pauta PLANIFICADOR_EX9.
EQ_TEST(plan_ex9, below_threshold_in_fast_day_text) {
  std::vector<SessionSummary> h = history();
  h.back().race.sl_ref[0] = 6.35; h.back().race.v_last_600 = 16.10;
  TrainingResult r = analyse_training(h, training_day_text(E0 + 40), cfg(""));
  const WeekPlan& w = r.week;
  const PlanExplanation& e = w.ex;
  CHECK(w.available && e.available && e.dev_state == "DISPONIBLE" && e.dev_session_id == "X" + std::to_string(E0 + 40));
  const PlanBaselineDev* a7 = dev(e, "zancada_v1_m");
  const PlanBaselineDev* a8 = dev(e, "v_ultimos_600m");
  CHECK(a7 && a8 && !dev(e, "zancada_v2_m"));
  CHECK(a7->rule == "A7" && a7->state == "BAJO_UMBRAL" && a7->hits == 1 && a7->baseline_n >= 5);
  CHECK_NEAR(a7->baseline, 6.50, 1e-12); CHECK_NEAR(a7->change, -0.15, 1e-9); CHECK_NEAR(a7->threshold, 0.10, 1e-12);
  CHECK(a8->rule == "A8" && a8->state == "DENTRO");
  CHECK_NEAR(a8->change, 0.10, 1e-9); CHECK_NEAR(a8->threshold, 0.20, 1e-12);
  const PlanDay* f = first_fast(w);
  CHECK(f && f->why.find("zancada a la 1.ª v de referencia −0.15 m frente a su línea base (A7, umbral 0.10; por debajo del umbral)") != std::string::npos);
  CHECK(f->why.find("revisar al caballo antes de este rápido") != std::string::npos);
  CHECK(has_note(w, "PLANIFICADOR_EX9"));
  for (const auto& k : r.kb.flags) CHECK(k.rule != "A7_CAIDA_ZANCADA");   // A7 no salta con 1 de 3
  json::Value v; std::string err;
  CHECK(json::parse(training_plan_explain_json(e, cfg("")), &v, &err));
  const json::Value& d = v["desviacion_linea_base"];
  CHECK(d["regla"].str() == "EX9" && d["estado"].str() == "DISPONIBLE" && !d["validado"].boolean(true));
  CHECK(d["metricas"].a.size() == 2 && d["metricas"][0]["estado"].str() == "BAJO_UMBRAL");
  CHECK_NEAR(d["metricas"][0]["cambio"].num(), -0.15, 1e-9);
  CHECK(d["dias_max"].num() == 14);
}

// Las 3 últimas a 6,35 m → 3 de 3 por debajo y caída de 0,15 m → A7 salta → ALERTA_ACTIVA. Una subida de 0,15 m →
// POR_ENCIMA, sin pauta.
EQ_TEST(plan_ex9, alert_active_and_above) {
  std::vector<SessionSummary> h = history();
  for (size_t i = h.size() - 3; i < h.size(); i++) h[i].race.sl_ref[0] = 6.35;
  TrainingResult r = analyse_training(h, training_day_text(E0 + 40), cfg(""));
  const PlanBaselineDev* a7 = dev(r.week.ex, "zancada_v1_m");
  CHECK(a7 && a7->state == "ALERTA_ACTIVA" && a7->hits == 3);
  CHECK(has_note(r.week, "PLANIFICADOR_EX9"));

  std::vector<SessionSummary> g = history();
  g.back().race.sl_ref[0] = 6.65;
  TrainingResult r2 = analyse_training(g, training_day_text(E0 + 40), cfg(""));
  const PlanBaselineDev* b7 = dev(r2.week.ex, "zancada_v1_m");
  CHECK(b7 && b7->state == "POR_ENCIMA");
  CHECK_NEAR(b7->change, 0.15, 1e-9);
  CHECK(!has_note(r2.week, "PLANIFICADOR_EX9"));
  const PlanDay* f = first_fast(r2.week);
  CHECK(f && f->why.find("+0.15 m") != std::string::npos && f->why.find("revisar") == std::string::npos);
}

// Sin métricas de pista, sesión antigua, pocas comparables y apagado por opción.
EQ_TEST(plan_ex9, no_data_old_and_disabled) {
  std::vector<SessionSummary> h = history();
  for (auto& s : h) { s.race.sl_ref[0] = NAN; s.race.v_last_600 = NAN; }
  TrainingResult r = analyse_training(h, training_day_text(E0 + 40), cfg(""));
  CHECK(r.week.ex.dev_state == "SIN_DATOS" && r.week.ex.dev.empty() && r.week.ex.dev_reason.find("no trae") != std::string::npos);
  const PlanDay* f = first_fast(r.week);
  CHECK(f && f->why.find("última sesión") == std::string::npos);

  // solo 4 días de historia: sin línea base
  std::vector<SessionSummary> hh = history();
  std::vector<SessionSummary> s4(hh.end() - 4, hh.end());
  TrainingResult r4 = analyse_training(s4, training_day_text(E0 + 40), cfg(""));
  if (r4.week.ex.available) {
    const PlanBaselineDev* a7 = dev(r4.week.ex, "zancada_v1_m");
    CHECK(a7 && a7->state == "SIN_LINEA_BASE" && std::isnan(a7->change));
  }

  TrainingResult r3 = analyse_training(history(), training_day_text(E0 + 40), cfg("{\"planificador\":{\"explicacion\":{\"desviacion_dias\":0}}}"));
  CHECK(r3.week.ex.dev_state == "DESACTIVADO" && r3.week.ex.dev.empty());
  json::Value v; std::string err;
  CHECK(json::parse("{\"planificador\":{\"explicacion\":{\"desviacion_dias\":61}}}", &v, &err));
  TrainingConfig o;
  CHECK(!training_config_from_json(v, &o, &err));

  // la última sesión con datos de pista tiene más de 14 días respecto a la referencia
  std::vector<SessionSummary> old = history();
  for (int d = 41; d <= 56; d++) { SessionSummary s = pday(E0 + d, 0, 1000); s.race.present = false; old.push_back(s); }
  TrainingResult r5 = analyse_training(old, training_day_text(E0 + 56), cfg(""));
  if (r5.week.ex.available) CHECK(r5.week.ex.dev_state == "SIN_DATOS" && r5.week.ex.dev_reason.find("más de 14") != std::string::npos);
}
