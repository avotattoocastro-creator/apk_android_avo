// Error típico propio (TRAINING 1.10.0, KB 1.37.0): RB1, TE2 y MV1. Valores de referencia calculados a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long D0 = 20500;   // 2026-02-16

std::vector<TePoint> pts(const std::vector<long>& d, const std::vector<double>& v, const std::vector<double>& t) {
  std::vector<TePoint> p;
  for (size_t i = 0; i < d.size(); i++) { TePoint x; x.day = D0 + d[i]; x.value = v[i]; x.temp_c = t[i]; p.push_back(x); }
  return p;
}
// TE % de referencia por la fórmula de Hopkins en escala log (bloques dados a mano)
double te_log(const std::vector<std::vector<double>>& blocks) {
  double ss = 0; int df = 0;
  for (const auto& b : blocks) {
    double m = 0; for (double x : b) m += std::log(x); m /= (double)b.size();
    for (double x : b) ss += (std::log(x) - m) * (std::log(x) - m);
    df += (int)b.size() - 1;
  }
  return 100.0 * (std::exp(std::sqrt(ss / df)) - 1.0);
}

SessionSummary ecg(const std::string& id, long day, double v200, double temp) {
  SessionSummary s;
  s.id = id; s.horse = "LUNA"; s.date_utc = training_day_text(day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480;
  s.moving_s = 1980; s.distance_m = 8000; s.surface = "ARENA";
  s.temperature_c = temp;
  s.cardio.present = true; s.cardio.quality = "BUENA"; s.cardio.v200_method = "CRUCE_200_10S"; s.cardio.v200 = v200;
  return s;
}
const TeMetric* metric(const TypicalErrorStatus& t, const std::string& id) {
  for (const auto& m : t.metrics) if (m.metric == id) return &m;
  return nullptr;
}
const KbFlag* flag(const TrainingResult& r, const std::string& rule) {
  for (const auto& f : r.sessions.back().kb.flags) if (f.rule == rule) return &f;
  return nullptr;
}

}  // namespace

// Un bloque (0, 3, 6 d): 9,00 · 9,18 · 9,09 → media 9,09, desvíos −0,09 / +0,09 / 0 → Σ = 0,0162, gl 2, TE = 0,09 m/s;
// en log: TE ≈ 0,995 %.
EQ_TEST(error_tipico, rb1_single_block_hand_values) {
  TrainingConfig c;
  TeEstimate e = training_te_blocks(pts({0, 3, 6}, {9.0, 9.18, 9.09}, {15, 16, 15}), true, c);
  CHECK(e.own && e.blocks == 1 && e.sessions == 3 && e.df == 2 && e.no_temp == 0);
  CHECK_NEAR(e.te_abs, 0.09, 1e-9);
  CHECK_NEAR(e.te_pct, te_log({{9.0, 9.18, 9.09}}), 1e-9);
  CHECK_NEAR(e.te_pct, 0.995, 1e-3);
  CHECK(e.detail.size() == 1 && e.detail[0].n == 3);
  CHECK_NEAR(e.detail[0].mean, 9.09, 1e-9);
}

// Dos bloques (hueco de 14 d > 7): {9,00 9,18 9,09} y {9,2 9,0 9,1 9,3} (Σ 0,05) → gl 5, TE = √(0,0662/5) = 0,11507 m/s.
EQ_TEST(error_tipico, rb1_two_blocks_pooled) {
  TrainingConfig c;
  TeEstimate e = training_te_blocks(pts({0, 3, 6, 20, 24, 27, 30}, {9.0, 9.18, 9.09, 9.2, 9.0, 9.1, 9.3}, {15, 15, 15, 15, 15, 15, 15}), true, c);
  CHECK(e.own && e.blocks == 2 && e.sessions == 7 && e.df == 5);
  CHECK_NEAR(e.te_abs, std::sqrt(0.0662 / 5), 1e-9);
  CHECK_NEAR(e.te_pct, te_log({{9.0, 9.18, 9.09}, {9.2, 9.0, 9.1, 9.3}}), 1e-9);
  CHECK_NEAR(e.te_pct, 1.268, 1e-3);
}

// RB1: las métricas de FC exigen temperatura; |ΔT| > 5 °C y bloques de más de 21 d cortan el bloque; < 3 sesiones no vale.
EQ_TEST(error_tipico, rb1_temperature_span_and_minimum) {
  TrainingConfig c;
  TeEstimate a = training_te_blocks(pts({0, 3, 6}, {9.0, 9.18, 9.09}, {NAN, NAN, NAN}), true, c);
  CHECK(!a.own && a.no_temp == 3 && a.blocks == 0 && std::isnan(a.te_pct));
  TeEstimate b = training_te_blocks(pts({0, 3, 6}, {9.0, 9.18, 9.09}, {NAN, NAN, NAN}), false, c);   // mecánica: sin exigir temperatura
  CHECK(b.own && b.df == 2);
  TeEstimate t = training_te_blocks(pts({0, 3, 6}, {9.0, 9.18, 9.09}, {15, 16, 22}), true, c);      // 22 °C: +7 °C → bloque de 2
  CHECK(!t.own && t.blocks == 0);
  TeEstimate s = training_te_blocks(pts({0, 6, 12, 18, 24}, {9.0, 9.1, 9.0, 9.1, 9.0}, {15, 15, 15, 15, 15}), true, c);   // 24 − 0 > 21
  CHECK(s.blocks == 1 && s.sessions == 4 && s.df == 3);
  TeEstimate z = training_te_blocks({}, true, c);
  CHECK(!z.own && z.blocks == 0 && z.sessions == 0);
  TrainingConfig c2; c2.te.require_temperature = false;
  CHECK(training_te_blocks(pts({0, 3, 6}, {9.0, 9.18, 9.09}, {NAN, NAN, NAN}), true, c2).own);
}

// Estado: V200 con TE propio y CMD95 = 1,96·√2·TE; sin temperatura → TE2 no estandarizada (4,5 %); estandarizada → 3 %.
EQ_TEST(error_tipico, state_v200_own_and_te2_defaults) {
  TrainingConfig c;
  std::vector<SessionSummary> h = {ecg("S0", D0, 9.0, 15), ecg("S1", D0 + 3, 9.18, 16), ecg("S2", D0 + 6, 9.09, 15)};
  TrainingResult r = analyse_training(h, training_day_text(D0 + 6), c);
  const TeMetric* m = metric(r.te, "V200");
  CHECK(r.te.available && m);
  CHECK(m->origin == "PROPIO" && m->method == "CRUCE_200_10S" && m->comparables == 3);
  CHECK_NEAR(m->te_pct_used, std::max(1.0, te_log({{9.0, 9.18, 9.09}})), 1e-9);   // 0,995 % → TE mínimo 1 %
  CHECK_NEAR(m->est.te_abs, 0.09, 1e-9);
  CHECK_NEAR(m->te_abs_used, 0.0909, 1e-9);                      // TE mínimo 1 % de 9,09 m/s > 0,09
  CHECK_NEAR(m->mdc_pct, 1.96 * std::sqrt(2.0) * 1.0, 1e-9);
  CHECK_NEAR(m->mdc_abs, 1.96 * std::sqrt(2.0) * 0.0909, 1e-9);
  for (auto& s : h) s.temperature_c = NAN;
  TrainingResult rn = analyse_training(h, "", c);
  const TeMetric* n = metric(rn.te, "V200");
  CHECK(n && n->origin == "POR_DEFECTO_TE2_NO_ESTANDAR");
  CHECK_NEAR(n->te_pct_used, 4.5, 1e-12);
  CHECK_NEAR(n->te_abs_used, 0.045 * 9.09, 1e-9);
  // estandarizada: superficie, jinete, temperatura y meseta tras calentamiento suficiente, pero sesiones a 10 d (sin bloque)
  std::vector<SessionSummary> g = {ecg("T0", D0, 9.0, 15), ecg("T1", D0 + 10, 9.1, 15), ecg("T2", D0 + 20, 9.05, 15)};
  for (auto& s : g) { s.rider = "ANA"; s.cardio.v200_warmup_ok = true; }
  TrainingResult rg = analyse_training(g, "", c);
  const TeMetric* e = metric(rg.te, "V200");
  CHECK(e && e->origin == "POR_DEFECTO_TE2_ESTANDAR" && e->est.blocks == 0);
  CHECK_NEAR(e->te_pct_used, 3.0, 1e-12);
  // MV1: otro método no entra en los comparables
  g[0].cardio.v200_method = "REGRESION_FC_VELOCIDAD";
  TrainingResult rm = analyse_training(g, "", c);
  const TeMetric* mm = metric(rm.te, "V200");
  CHECK(mm && mm->comparables == 2);
}

// A9 con el TE propio de la línea base: 9 sesiones muy regulares (TE < 1 % → 1 %) y caída del 4,5 % en las 3 últimas.
// Umbral con TE propio = 2·1 %·9,0·√(1 + 1/9) ≈ 0,19 m/s → avisa; con el 3 % fijo (usar_en_a9 = false) ≈ 0,57 m/s → no.
EQ_TEST(error_tipico, a9_uses_own_te_from_baseline_blocks) {
  std::vector<SessionSummary> h;
  const double base[9] = {9.0, 9.02, 8.98, 9.0, 9.01, 8.99, 9.0, 9.02, 8.98};
  for (int i = 0; i < 9; i++) h.push_back(ecg("B" + std::to_string(i), D0 + 3 * i, base[i], 15));
  for (int i = 0; i < 3; i++) h.push_back(ecg("C" + std::to_string(i), D0 + 27 + 3 * i, 8.595, 15));
  TrainingConfig c;
  TrainingResult r = analyse_training(h, "", c);
  const KbFlag* f = flag(r, "A9_PERDIDA_FORMA");
  CHECK(f != nullptr);
  CHECK(f && f->text.find("TE propio") != std::string::npos && f->text.find("de las 3 últimas") != std::string::npos);
  TrainingConfig off; off.te.use_in_a9 = false;
  TrainingResult ro = analyse_training(h, "", off);
  const KbFlag* fo = flag(ro, "A9_PERDIDA_FORMA");   // el CUSUM puede avisar, pero no el umbral (sin «de las 3 últimas»)
  CHECK(fo == nullptr || (fo->text.find("de las 3 últimas") == std::string::npos && fo->text.find("TE por defecto del 3.0") != std::string::npos));
  // sin temperatura: TE2 no estandarizada 4,5 % → umbral ≈ 0,87 m/s → no avisa
  for (auto& s : h) s.temperature_c = NAN;
  TrainingResult rt = analyse_training(h, "", c);
  const KbFlag* ft = flag(rt, "A9_PERDIDA_FORMA");
  CHECK(ft == nullptr || (ft->text.find("de las 3 últimas") == std::string::npos && ft->text.find("no estandarizada") != std::string::npos));
}

// A7: zancada 6,50 · 6,60 · 6,55 m (TE 0,05 m; TE usado con el mínimo del 1 % = 0,0655 m → CMD95 0,182 m); el umbral
// fijo se compara con el CMD95 propio sin mínimo, 2,772·0,05 = 0,139 m > 10 cm → umbral fijo DENTRO_DEL_RUIDO.
EQ_TEST(error_tipico, a7_fixed_threshold_within_own_noise_and_json) {
  std::vector<SessionSummary> h;
  const double sl[3] = {6.50, 6.60, 6.55};
  for (int i = 0; i < 3; i++) {
    SessionSummary s = ecg("Z" + std::to_string(i), D0 + 2 * i, NAN, NAN);
    s.cardio.present = false; s.race.present = true; s.race.sl_ref[0] = sl[i];
    h.push_back(s);
  }
  TrainingConfig c;
  TrainingResult r = analyse_training(h, "", c);
  const TeMetric* m = metric(r.te, "ZANCADA_V_REF_1");
  CHECK(m && m->origin == "PROPIO" && m->group == "MECANICA" && m->kind == "TRABAJO");
  CHECK_NEAR(m->est.te_abs, 0.05, 1e-9);
  CHECK_NEAR(m->te_abs_used, 0.0655, 1e-9);                     // TE mínimo 1 % de 6,55 m > 0,05
  CHECK_NEAR(m->mdc_abs, 1.96 * std::sqrt(2.0) * 0.0655, 1e-9);
  CHECK(m->fixed_rule == "A7" && m->fixed_class == "DENTRO_DEL_RUIDO");   // CMD95 propio sin mínimo: 2,772·0,05 = 0,139 m > 0,10
  std::vector<SessionSummary> h2 = h;
  for (int i = 0; i < 3; i++) h2[i].race.sl_ref[0] = 6.50 + 0.01 * i;   // TE 0,01 m → CMD95 0,028 m < 0,10
  TrainingResult r2 = analyse_training(h2, "", c);
  const TeMetric* m2 = metric(r2.te, "ZANCADA_V_REF_1");
  CHECK(m2 && m2->fixed_class == "POR_ENCIMA_DEL_RUIDO");
  CHECK(metric(r.te, "V200") == nullptr);
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(r, c), &v, &err));
  const json::Value& t = v["estado"]["error_tipico"];
  CHECK(t["disponible"].boolean(false) && !t["cambia_estado"].boolean(true));
  CHECK(t["metricas"].type == json::Value::ARR && t["metricas"].a.size() == 1);
  CHECK(t["metricas"][0]["umbral_fijo"]["clase"].str() == "DENTRO_DEL_RUIDO");
  CHECK(t["metricas"][0]["te_pct"].type == json::Value::NUM);
  bool note = false; for (const auto& n : t["notas"].a) if (n.str().find("A7") != std::string::npos) note = true;
  CHECK(note);
}

// Sin datos y opciones JSON.
EQ_TEST(error_tipico, no_data_and_options) {
  TrainingConfig c;
  SessionSummary s = ecg("X", D0, NAN, 15); s.cardio.present = false;
  TrainingResult r = analyse_training({s}, "", c);
  CHECK(!r.te.available && r.te.metrics.empty() && !r.te.reason.empty());
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(r, c), &v, &err));
  CHECK(v["estado"]["error_tipico"]["metricas"].a.empty());
  json::Value o; CHECK(json::parse("{\"error_tipico\":{\"min_sesiones_bloque\":4,\"exigir_temperatura\":false,\"te2_no_estandar_pct\":5}}", &o, &err));
  TrainingConfig k; CHECK(training_config_from_json(o, &k, &err));
  CHECK(k.te.block_min_sessions == 4 && !k.te.require_temperature);
  CHECK_NEAR(k.te.nonstd_pct, 5.0, 1e-12);
  json::Value bad; CHECK(json::parse("{\"error_tipico\":{\"min_sesiones_bloque\":1}}", &bad, &err));
  TrainingConfig k2; CHECK(!training_config_from_json(bad, &k2, &err));
  json::Value offv; CHECK(json::parse("{\"error_tipico\":false}", &offv, &err));
  TrainingConfig k3; CHECK(training_config_from_json(offv, &k3, &err) && !k3.te.enabled);
}
