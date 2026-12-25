// RB1-CF (TRAINING 1.32.0, KB 1.61.0): error típico propio de τ, THR100 y FC del tramo fijo con los bloques de RB1,
// cambio mínimo detectable al 95 % (1,96·√2·TE, Hopkins 2000) y clase de ruido de las marcas CF2/RC1/FW1.
// Valores calculados a mano en los comentarios.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

SessionSummary mk(int dom, double tau, double thr, double fw, double temp = 15) {
  SessionSummary s; s.id = "T" + std::to_string(dom); s.horse = "H";
  char d[32]; snprintf(d, sizeof(d), "2026-10-%02d", dom); s.date_utc = d; s.surface = "arena";
  s.temperature_c = temp;
  s.cardio.present = true; s.cardio.cooldown_class = "PASO"; s.cardio.warmup_m = 2000;
  s.cardio.tau_s = tau; s.cardio.thr100_s = thr; s.cardio.fw_hr = fw; s.cardio.fw_speed = 4.0;
  s.moving_s = 1800; s.distance_m = 8000;
  return s;
}

// Bloque de base (días 1, 3 y 5; ≤ 7 d entre sesiones, 15 °C): τ 90/100/110, THR100 150/160/140, FW1 100/102/98.
std::vector<SessionSummary> base(double temp = 15) {
  return {mk(1, 90, 150, 100, temp), mk(3, 100, 160, 102, temp), mk(5, 110, 140, 98, temp)};
}

const HrKinMetric* find(const HrKinetics& k, const char* rule) {
  for (const auto& m : k.metrics) if (m.rule == rule) return &m;
  return nullptr;
}

}  // namespace

// τ: ln(90), ln(100), ln(110) → s = 0,10038 → TE = 100·(e^s − 1) = 10,559 %; CMD95 = 2,77186 · 10,559 = 29,27 %.
// Última τ 125 (+25 % sobre la mediana 100): marca CF2 (≥ 25 %) pero DENTRO_DEL_RUIDO.
// THR100: TE 6,906 % → CMD95 19,14 %; última 190 (+26,7 %): marca RC1 FUERA_DEL_RUIDO.
// FW1: DE intra-bloque = √(8/2) = 2 lpm → CMD95 = 5,544 lpm; última 105 (+5 lpm): sin marca, DENTRO_DEL_RUIDO.
EQ_TEST(rb1_cf, own_typical_error_and_noise_class) {
  std::vector<SessionSummary> h = base();
  h.push_back(mk(8, 125, 190, 105));
  TrainingConfig c;
  TrainingResult r = analyse_training(h, "2026-10-08", c);
  const HrKinMetric* tau = find(r.hrkin, "CF2");
  const HrKinMetric* thr = find(r.hrkin, "RC1");
  const HrKinMetric* fw = find(r.hrkin, "FW1");
  CHECK(tau && thr && fw);
  if (!tau || !thr || !fw) return;
  CHECK(tau->n == 3 && tau->te_origin == "PROPIO" && tau->te_blocks == 1 && tau->te_sessions == 3);
  CHECK_NEAR(tau->te_pct, 10.5588, 1e-3);
  CHECK_NEAR(tau->mdc, 29.2675, 1e-3);
  CHECK_NEAR(tau->change, 25.0, 1e-9);
  CHECK(tau->marked && tau->noise == "DENTRO_DEL_RUIDO" && !tau->suppressed);
  CHECK_NEAR(thr->te_pct, 6.9058, 1e-3);
  CHECK_NEAR(thr->mdc, 19.1420, 1e-3);
  CHECK(thr->marked && thr->noise == "FUERA_DEL_RUIDO");
  CHECK_NEAR(fw->te_abs, 2.0, 1e-9);
  CHECK_NEAR(fw->mdc, 5.5437, 1e-3);
  CHECK_NEAR(fw->change, 5.0, 1e-9);
  CHECK(!fw->marked && fw->noise == "DENTRO_DEL_RUIDO");
  // el texto de la marca CF2 dice que está dentro del ruido propio; la de RC1 no
  int cf2 = 0, rc1 = 0;
  for (const auto& m : r.hrkin.marks) {
    if (m.rule == "CF2") { cf2++; CHECK(m.text.find("dentro del ruido propio") != std::string::npos); }
    if (m.rule == "RC1") { rc1++; CHECK(m.text.find("dentro del ruido") == std::string::npos); }
  }
  CHECK(cf2 == 1 && rc1 == 1);
  CHECK(r.level == "NORMAL");   // nunca sube el estado
  // τ +35 % (135): fuera del ruido
  std::vector<SessionSummary> h2 = base(); h2.push_back(mk(8, 135, 150, 100));
  TrainingResult r2 = analyse_training(h2, "2026-10-08", c);
  CHECK(find(r2.hrkin, "CF2")->noise == "FUERA_DEL_RUIDO");
  // las tres métricas entran en la tabla de error típico (RB1) con su TE propio
  int found = 0;
  for (const auto& m : r.te.metrics)
    if (m.metric == "TAU_RECUPERACION" || m.metric == "THR100" || m.metric == "FC_TRAMO_FIJO") { found++; CHECK(m.origin == "PROPIO"); }
  CHECK(found == 3);
}

// Sin temperatura no hay bloques (RB1 la exige en métricas de FC): τ usa el TE de referencia del 13,5 % (personas,
// Bonato 2018) → CMD95 = 37,42 %, y el +25 % queda DENTRO_DEL_RUIDO; THR100 y FW1 sin TE ([NV]) y sin clase.
EQ_TEST(rb1_cf, reference_te_without_temperature) {
  std::vector<SessionSummary> h = base(NAN);
  h.push_back(mk(8, 125, 190, 105, NAN));
  TrainingConfig c;
  TrainingResult r = analyse_training(h, "2026-10-08", c);
  const HrKinMetric* tau = find(r.hrkin, "CF2");
  CHECK(tau && tau->te_origin == "REFERENCIA_HUMANA");
  CHECK_NEAR(tau->mdc, 37.4201, 1e-3);
  CHECK(tau->noise == "DENTRO_DEL_RUIDO" && tau->marked);
  CHECK(find(r.hrkin, "RC1")->te_origin == "SIN_TE" && find(r.hrkin, "RC1")->noise.empty());
  CHECK(find(r.hrkin, "FW1")->te_origin == "SIN_TE" && std::isnan(find(r.hrkin, "FW1")->mdc));
  bool txt = false;
  for (const auto& m : r.hrkin.marks) if (m.rule == "CF2") txt = m.text.find("TE de personas, no validado en caballos") != std::string::npos;
  CHECK(txt);
  // sin TE de referencia (0): τ también SIN_TE
  json::Value opt; std::string je;
  CHECK(json::parse("{\"cinetica_fc\":{\"te_tau_referencia_pct\":0}}", &opt, &je));
  TrainingConfig c0; CHECK(training_config_from_json(opt, &c0, &je));
  TrainingResult r0 = analyse_training(h, "2026-10-08", c0);
  CHECK(find(r0.hrkin, "CF2")->te_origin == "SIN_TE" && find(r0.hrkin, "CF2")->noise.empty());
}

// Opción suprimir_marcas_en_ruido: la marca CF2 dentro del ruido desaparece y se cuenta; la RC1 fuera del ruido se queda.
// error_tipico = false: sin TE ni clase. JSON y opciones inválidas.
EQ_TEST(rb1_cf, suppress_option_json_and_invalid) {
  std::vector<SessionSummary> h = base();
  h.push_back(mk(8, 125, 190, 105));
  json::Value opt; std::string je;
  CHECK(json::parse("{\"cinetica_fc\":{\"suprimir_marcas_en_ruido\":true}}", &opt, &je));
  TrainingConfig cs; CHECK(training_config_from_json(opt, &cs, &je));
  CHECK(cs.hrkin.suppress_marks_in_noise);
  TrainingResult rs = analyse_training(h, "2026-10-08", cs);
  CHECK(!find(rs.hrkin, "CF2")->marked && find(rs.hrkin, "CF2")->suppressed);
  CHECK(rs.hrkin.marks_suppressed == 1);
  int cf2 = 0, rc1 = 0;
  for (const auto& m : rs.hrkin.marks) { if (m.rule == "CF2") cf2++; if (m.rule == "RC1") rc1++; }
  CHECK(cf2 == 0 && rc1 == 1);
  // JSON
  json::Value v;
  CHECK(json::parse(training_to_json(rs, cs), &v, &je));
  const json::Value& k = v["estado"]["cinetica_fc"];
  CHECK(k["parametros"]["suprimir_marcas_en_ruido"].boolean(false));
  CHECK(k["parametros"]["etiquetas"]["te_tau_referencia"].str() == "I-especie");
  CHECK(k["marcas_suprimidas_ruido"].n == 1);
  const json::Value& et = k["ultima"]["metricas"][0]["error_tipico"];
  CHECK(et["origen"].str() == "PROPIO" && et["ruido"].str() == "DENTRO_DEL_RUIDO" && et["marca_suprimida"].boolean(false));
  CHECK(std::fabs(et["cambio_minimo_detectable"].n - 29.3) < 1e-9);
  CHECK(!et["validado"].boolean(true));
  // error_tipico apagado
  json::Value off; CHECK(json::parse("{\"cinetica_fc\":{\"error_tipico\":false}}", &off, &je));
  TrainingConfig co; CHECK(training_config_from_json(off, &co, &je));
  TrainingResult ro = analyse_training(h, "2026-10-08", co);
  CHECK(find(ro.hrkin, "CF2")->te_origin.empty() && find(ro.hrkin, "CF2")->marked);
  json::Value vo; CHECK(json::parse(training_to_json(ro, co), &vo, &je));
  CHECK(vo["estado"]["cinetica_fc"]["ultima"]["metricas"][0]["error_tipico"]["origen"].type == json::Value::NUL);
  // inválidas
  for (const char* bad : {"{\"cinetica_fc\":{\"te_tau_referencia_pct\":60}}", "{\"cinetica_fc\":{\"suprimir_marcas_en_ruido\":1}}",
                          "{\"cinetica_fc\":{\"error_tipico\":\"si\"}}"}) {
    json::Value b; CHECK(json::parse(bad, &b, &je));
    TrainingConfig cb; CHECK(!training_config_from_json(b, &cb, &je));
  }
  // sin ECG: nada que estimar
  std::vector<SessionSummary> none = h; for (auto& s : none) s.cardio = CardioSummary();
  TrainingResult rn = analyse_training(none, "2026-10-08", TrainingConfig());
  CHECK(!rn.hrkin.available && rn.hrkin.metrics.empty());
}
