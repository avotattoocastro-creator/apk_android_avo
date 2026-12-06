// NV1 (persistencia de A7/A8) y SO1 con la señal de comportamiento (TRAINING 1.15.0, KB 1.42.0).
// Valores de referencia calculados a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

// 10 sesiones de línea base: ordenadas 6,37 6,38 6,39 6,40 6,40 6,41 6,41 6,42 6,42 6,43 → mediana 6,405; umbral 6,305.
const double kBase[] = {6.40, 6.42, 6.38, 6.41, 6.39, 6.43, 6.40, 6.37, 6.42, 6.41};

std::vector<double> with_tail(std::initializer_list<double> tail) {
  std::vector<double> x(kBase, kBase + 10);
  x.insert(x.end(), tail.begin(), tail.end());
  return x;
}

SessionSummary mk(int d, double sl, double v600, const std::string& state = "") {
  SessionSummary s; s.id = "P" + std::to_string(d); s.horse = "LUNA"; s.date_utc = training_day_text(20500 + 3 * d);
  s.gait[2].duration_s = 300; s.moving_s = 1800; s.surface = "ARENA"; s.state = state;
  s.race.present = true; s.race.breed = "PSI"; s.race.ref_speed[0] = 14; s.race.sl_ref[0] = sl; s.race.v_last_600 = v600;
  return s;
}
const KbFlag* flag(const KbStatus& st, const std::string& rule) {
  for (const auto& f : st.flags) if (f.rule == rule) return &f;
  return nullptr;
}

}  // namespace

EQ_TEST(persistence, nv1_run_by_hand) {
  // 3 de 3 seguidas bajo 6,305 → PERSISTENTE
  Nv1Run a = training_nv1_run(with_tail({6.22, 6.22, 6.22}), 0.10, 3, 5);
  CHECK(a.evaluable && a.baseline_n == 10 && a.window == 3);
  CHECK_NEAR(a.baseline, 6.405, 1e-12);
  CHECK_NEAR(a.threshold, 6.305, 1e-12);
  CHECK_NEAR(a.drop, 0.185, 1e-12);
  CHECK(a.hits == 3 && a.streak == 3 && a.persistent && a.state == "PERSISTENTE");
  // 2 de 3, las dos últimas: racha 2 → PARCIAL
  Nv1Run b = training_nv1_run(with_tail({6.40, 6.22, 6.22}), 0.10, 3, 5);
  CHECK(b.hits == 2 && b.streak == 2 && !b.persistent && b.state == "PARCIAL");
  // 2 de 3 no seguidas: racha 1
  Nv1Run c = training_nv1_run(with_tail({6.22, 6.40, 6.22}), 0.10, 3, 5);
  CHECK(c.hits == 2 && c.streak == 1 && !c.persistent);
  // justo en el umbral cuenta (6,305 ≤ 6,305)
  Nv1Run d = training_nv1_run(with_tail({6.305, 6.305, 6.305}), 0.10, 3, 5);
  CHECK(d.persistent && d.streak == 3);
  // sin caída
  Nv1Run e = training_nv1_run(with_tail({6.40, 6.41, 6.40}), 0.10, 3, 5);
  CHECK(e.hits == 0 && e.streak == 0 && e.state == "SIN_CAIDA");
  // ventana de 4: la base son las 9 primeras + ninguna de las 4 últimas; 6,40 6,22 6,22 6,22 → racha 3 < 4
  std::vector<double> x4(kBase, kBase + 9); x4.insert(x4.end(), {6.40, 6.22, 6.22, 6.22});
  Nv1Run f = training_nv1_run(x4, 0.10, 4, 5);
  CHECK(f.baseline_n == 9 && f.streak == 3 && !f.persistent);
  CHECK_NEAR(f.baseline, 6.40, 1e-12);   // ordenadas 6,37 6,38 6,39 6,40 6,40 6,41 6,42 6,42 6,43
  // pocas sesiones, NaN y vacío
  CHECK(training_nv1_run({6.40, 6.41, 6.39, 6.40, 6.22, 6.22, 6.22}, 0.10, 3, 5).state == "SIN_LINEA_BASE");
  CHECK(training_nv1_run({}, 0.10, 3, 5).state == "SIN_DATO");
  Nv1Run g = training_nv1_run(with_tail({NAN, 6.22, 6.22, 6.22}), 0.10, 3, 5);
  CHECK(g.n == 13 && g.persistent);
}

// A7 con 2 de 3 (las dos últimas) dispara por umbral, pero sin persistencia sale INFO; desactivando NV1 vuelve a VIGILAR.
EQ_TEST(persistence, nv1_gates_a7_a8_in_training) {
  const double v6[] = {15.80, 15.85, 15.78, 15.82, 15.79, 15.84, 15.81, 15.77, 15.83, 15.80};
  std::vector<SessionSummary> ss;
  for (int i = 0; i < 10; i++) ss.push_back(mk(i, kBase[i], v6[i]));
  ss.push_back(mk(10, 6.40, 15.80));
  ss.push_back(mk(11, 6.22, 15.50));
  ss.push_back(mk(12, 6.22, 15.50));
  TrainingConfig c;
  TrainingResult r = analyse_training(ss, "", c);
  const KbFlag* a7 = flag(r.sessions.back().kb, "A7_CAIDA_ZANCADA");
  CHECK(a7 && a7->level == "INFO");
  CHECK(a7->text.find("NV1: racha de 2 de 3") != std::string::npos);
  const KbFlag* a8 = flag(r.sessions.back().kb, "A8_CAIDA_VELOCIDAD_FINAL");
  CHECK(a8 == nullptr || a8->level == "INFO");
  CHECK(r.sessions.back().level == "NORMAL");
  // bloque estado.persistencia
  const PersistenceStatus& p = r.persist;
  CHECK(p.session_id == "P12" && p.metrics.size() == 2);
  CHECK(p.metrics[0].rule == "A7" && p.metrics[0].metric == "zancada_v1_m");
  CHECK(p.metrics[0].run.streak == 2 && p.metrics[0].run.state == "PARCIAL");
  CHECK(p.metrics[1].rule == "A8" && p.metrics[1].run.streak == 2);
  CHECK_NEAR(p.metrics[1].run.baseline, 15.805, 1e-9);   // mediana de 15,77 … 15,85 (15,80 y 15,81)
  // sin NV1: comportamiento anterior (A7 VIGILAR)
  TrainingConfig off = c; off.persist.enabled = false;
  TrainingResult r2 = analyse_training(ss, "", off);
  const KbFlag* a7b = flag(r2.sessions.back().kb, "A7_CAIDA_ZANCADA");
  CHECK(a7b && a7b->level == "VIGILAR" && a7b->text.find("NV1") == std::string::npos);
  CHECK(r2.level != "NORMAL");
  // tercera sesión seguida: persistente → VIGILAR
  ss.push_back(mk(13, 6.22, 15.50));
  TrainingResult r3 = analyse_training(ss, "", c);
  const KbFlag* a7c = flag(r3.sessions.back().kb, "A7_CAIDA_ZANCADA");
  CHECK(a7c && a7c->level == "VIGILAR" && a7c->text.find("persistente en las 3") != std::string::npos);
  CHECK(r3.persist.metrics[0].run.persistent && r3.persist.metrics[0].run.state == "PERSISTENTE");
  // JSON
  std::string js = training_to_json(r3, c);
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  const json::Value& pj = v["estado"]["persistencia"];
  CHECK(pj["nivel"].str() == "INFO" && !pj["validado"].boolean(true) && pj["limita_a7_a8"].boolean(false));
  CHECK(pj["metricas"].a.size() == 2 && pj["metricas"].a[0]["racha"].n == 3 && pj["metricas"].a[0]["persistente"].boolean(false));
  CHECK(pj["metricas"].a[0]["faltan"].n == 0);
  CHECK(pj["parametros"]["etiquetas"]["sesiones_minimas"].str() == "E-r/I");
  CHECK(pj["so1"]["senales"].n == 0 && pj["so1"]["nivel"].type == json::Value::NUL);
}

// SO1: señales coincidentes A9, peso y comportamiento (≥ 2 anotaciones en 14 d); nunca cambia el estado.
EQ_TEST(persistence, so1_signals) {
  long d0 = 20500;
  std::vector<SessionSummary> ss;
  const char* st[] = {"BIEN", "CANSADO", "", "raro", "No_Completa"};
  for (int i = 0; i < 5; i++) { SessionSummary s = mk(i, 6.40, 15.8, st[i]); s.date_utc = training_day_text(d0 + 4 * i); s.day = d0 + 4 * i; ss.push_back(s); }
  // at = d0+16: ventana de 14 d = días d0+3 … d0+16 → CANSADO (d0+4), RARO (d0+12), MAL (d0+16) = 3
  TrainingConfig c;
  BodyWeightStatus w; w.available = true; w.direction = "BAJA";
  PersistenceStatus p = training_persistence(ss, d0 + 16, 0, true, w, c);
  CHECK(p.behaviour_sessions == 3 && p.behaviour && p.a9 && p.weight_down && p.signals == 3);
  CHECK(p.so1_text.find("3 señales coinciden") != std::string::npos);
  CHECK(p.behaviour_marks.size() == 3 && p.behaviour_marks[1].find("RARO") != std::string::npos);
  CHECK(p.behaviour_marks[2].find("NO_COMPLETA") != std::string::npos);
  // ventana de 7 d: d0+10 … d0+16 → RARO y MAL = 2 (≥ 2); sin A9 → 2 señales (peso + comportamiento)
  c.persist.behaviour_days = 7;
  PersistenceStatus p2 = training_persistence(ss, d0 + 16, 0, false, w, c);
  CHECK(p2.behaviour_sessions == 2 && p2.signals == 2 && p2.so1_text.find("2 señales") == 0);
  // mínimo 3 → comportamiento ausente; solo peso → 1 señal, sin texto
  c.persist.behaviour_min = 3;
  PersistenceStatus p3 = training_persistence(ss, d0 + 16, 0, false, w, c);
  CHECK(!p3.behaviour && p3.signals == 1 && p3.so1_text.empty());
  // comportamiento desactivado: null en el JSON
  c.persist.so1_behaviour = false;
  PersistenceStatus p4 = training_persistence(ss, d0 + 16, 0, true, w, c);
  CHECK(p4.behaviour_sessions == 0 && p4.signals == 2);
  json::Value v; std::string err;
  CHECK(json::parse(training_persistence_json(p4, c), &v, &err));
  CHECK(v["so1"]["comportamiento"].type == json::Value::NUL && v["so1"]["coinciden"].boolean(false));
  CHECK(v["so1"]["nivel"].str() == "AVISO");
  // sin sesión reciente: NV1 no se evalúa
  PersistenceStatus p5 = training_persistence(ss, d0 + 60, 44, false, BodyWeightStatus(), TrainingConfig());
  CHECK(p5.metrics.empty() && p5.session_day < 0 && !p5.notes.empty() && p5.signals == 0);
  // nunca cambia el estado por SO1: misma historia con y sin el bloque de comportamiento
  TrainingConfig a, b; b.persist.so1_behaviour = false;
  CHECK(analyse_training(ss, "", a).level == analyse_training(ss, "", b).level);
}

EQ_TEST(persistence, options) {
  json::Value o; std::string err; TrainingConfig c;
  CHECK(json::parse("{\"persistencia\":{\"sesiones_minimas\":4,\"dias_comportamiento\":10,\"min_comportamiento\":3,\"so1_comportamiento\":false}}", &o, &err));
  CHECK(training_config_from_json(o, &c, &err));
  CHECK(c.persist.enabled && c.persist.min_sessions == 4 && c.persist.behaviour_days == 10 && c.persist.behaviour_min == 3 && !c.persist.so1_behaviour);
  json::Value o2; CHECK(json::parse("{\"persistencia\":false}", &o2, &err));
  TrainingConfig c2; CHECK(training_config_from_json(o2, &c2, &err) && !c2.persist.enabled);
  json::Value o3; CHECK(json::parse("{\"persistencia\":{\"sesiones_minimas\":7}}", &o3, &err));
  TrainingConfig c3; CHECK(!training_config_from_json(o3, &c3, &err) && err.find("sesiones_minimas") != std::string::npos);
  json::Value o4; CHECK(json::parse("{\"persistencia\":3}", &o4, &err));
  TrainingConfig c4; CHECK(!training_config_from_json(o4, &c4, &err));
}
