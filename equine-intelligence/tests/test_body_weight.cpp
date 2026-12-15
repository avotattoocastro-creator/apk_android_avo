// Peso corporal (TRAINING 1.8.0, KB 1.35.0): PE1–PE3 y SO1. Valores de referencia calculados a mano.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long D0 = 20500;   // 2026-02-16

SessionSummary sess(const std::string& id, long day) {
  SessionSummary s;
  s.id = id; s.horse = "LUNA"; s.date_utc = training_day_text(day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480;
  s.moving_s = 1980; s.distance_m = 8000;
  return s;
}
std::vector<SessionSummary> history() {
  std::vector<SessionSummary> h;
  for (int i = 0; i <= 7; i++) h.push_back(sess("S" + std::to_string(i), D0 + i));
  return h;
}
// Pesajes matinales de los días 0–7: 500, 502, 498, 500, 501 y luego los tres últimos.
TrainingConfig with_weights(double a, double b, double c3) {
  TrainingConfig c;
  const double kg[8] = {500, 502, 498, 500, 501, a, b, c3};
  for (int i = 0; i < 8; i++) { TrainingConfig::Weighing w; w.day = D0 + i; w.kg = kg[i]; c.bw.weighings.push_back(w); }
  return c;
}
std::string at7() { return training_day_text(D0 + 7); }

}  // namespace

// PE2: día 5 → mediana de {500, 502, 498, 500, 501} = 500 y 490 kg = −2,0 %; día 6 → mediana de los 6 anteriores
// {490, 498, 500, 500, 501, 502} = 500 y 489 = −2,2 %; día 7 → mediana de 7 = 500 y 488 = −2,4 %: 3 mañanas → AVISO.
EQ_TEST(peso, pe2_persistent_loss_is_aviso_and_never_changes_state) {
  TrainingConfig c = with_weights(490, 489, 488);
  TrainingResult r = analyse_training(history(), at7(), c);
  const BodyWeightStatus& w = r.weight;
  CHECK(w.available);
  CHECK(w.grade == "AVISO" && w.direction == "BAJA" && w.run == 3);
  CHECK(w.run_from == D0 + 5);
  CHECK_NEAR(w.last_dev_pct, -2.4, 1e-9);
  CHECK_NEAR(w.series[5].dev_pct, -2.0, 1e-9);
  CHECK_NEAR(w.series[6].ref_kg, 500, 1e-9);
  CHECK_NEAR(w.series[6].dev_pct, -2.2, 1e-9);
  CHECK(w.valid == 8 && w.excluded == 0);
  // referencia actual: 7 días anteriores al día 8 = días 1–7 → {502, 498, 500, 501, 490, 489, 488}, mediana 498
  CHECK_NEAR(w.ref_kg, 498, 1e-9);
  bool pe2 = false; for (const auto& m : w.marks) if (m.rule == "PE2" && m.level == "AVISO") pe2 = true;
  CHECK(pe2);
  // nunca cambia el estado del caballo
  TrainingConfig off = c; off.bw.enabled = false;
  TrainingResult r0 = analyse_training(history(), at7(), off);
  CHECK(r.level == r0.level && r.reasons.size() == r0.reasons.size());
  CHECK(r0.weight.reason == "desactivado por opción");
  std::string j = training_to_json(r, c);
  json::Value v; std::string err;
  CHECK(json::parse(j, &v, &err));
  const json::Value& p = v["estado"]["peso"];
  CHECK(p["grado"].str() == "AVISO" && p["validado"].type == json::Value::BOOL && !p["validado"].b);
  CHECK(p["persistencia"]["mananas"].num(0) == 3 && p["parametros"]["etiquetas"]["aviso_pct"].str() == "I");
  CHECK(p["serie"].a.size() == 8);
}

// PE2 ALTO: 480, 479, 478 → −4,0 %, −4,2 %, −4,4 % (mediana 500 en los tres) → ALTO. Dos mañanas: aún no persistente.
EQ_TEST(peso, pe2_high_grade_and_two_mornings_not_persistent) {
  TrainingConfig c = with_weights(480, 479, 478);
  TrainingResult r = analyse_training(history(), at7(), c);
  CHECK(r.weight.grade == "ALTO" && r.weight.run == 3);
  CHECK_NEAR(r.weight.last_dev_pct, -4.4, 1e-9);
  TrainingConfig c2 = with_weights(500, 489, 488);   // día 5 normal → solo 2 mañanas
  TrainingResult r2 = analyse_training(history(), at7(), c2);
  CHECK(r2.weight.grade == "NORMAL" && r2.weight.run == 2 && r2.weight.direction.empty());
  bool info = false; for (const auto& m : r2.weight.marks) if (m.rule == "PE2" && m.level == "INFO") info = true;
  CHECK(info);
  // subida persistente: 510, 511, 512 → +2,0 %, +2,2 %, +2,4 % → AVISO en dirección SUBE (marca INFO)
  TrainingResult r3 = analyse_training(history(), at7(), with_weights(510, 511, 512));
  CHECK(r3.weight.grade == "AVISO" && r3.weight.direction == "SUBE");
}

// PE1: trabajo rápido el día 5 a las 19:00 UTC; el pesaje del día 6 (06:00 UTC supuesto) queda a 11 h → TRAS_RAPIDO.
// La racha se rompe (solo días 5 y 7) y no hay aviso. A las 18:00 UTC (12 h) el pesaje sí vale.
EQ_TEST(peso, pe1_weighing_too_soon_after_fast_work_is_excluded) {
  TrainingConfig c = with_weights(490, 489, 488);
  auto h = history();
  h[5].date_utc = training_day_text(D0 + 5) + "T19:00:00Z";
  h[5].race.present = true; h[5].race.breed = "PSI"; h[5].race.kb_gallop_m = 600;
  TrainingResult r = analyse_training(h, at7(), c);
  CHECK(r.weight.series[6].status == "TRAS_RAPIDO");
  CHECK(r.weight.excluded == 1 && r.weight.run == 2 && r.weight.grade == "NORMAL");
  bool pe1 = false; for (const auto& m : r.weight.marks) if (m.rule == "PE1") pe1 = true;
  CHECK(pe1);
  h[5].date_utc = training_day_text(D0 + 5) + "T18:00:00Z";
  TrainingResult r2 = analyse_training(h, at7(), c);
  CHECK(r2.weight.series[6].status == "VALIDO" && r2.weight.grade == "AVISO");
  // una carrera cuenta como trabajo rápido aunque no traiga el bloque de carga
  auto h3 = history();
  h3[5].date_utc = training_day_text(D0 + 5) + "T20:30:00Z"; h3[5].session_type = "CARRERA";
  CHECK(analyse_training(h3, at7(), c).weight.series[6].status == "TRAS_RAPIDO");
}

// PE3: transporte de 6 h el día 4 → pesajes de los días 5–7 en gracia; pérdida esperada 6 × 0,5 = 3,0 % = 15 kg sobre
// la mediana de 500 kg; observada en el primer pesaje (490): −2,0 %.
EQ_TEST(peso, pe3_transport_grace_and_expected_loss) {
  TrainingConfig c = with_weights(490, 489, 488);
  json::Value opt; std::string err;
  CHECK(json::parse("{\"transportes\":[{\"fecha\":\"" + training_day_text(D0 + 4) + "\",\"horas\":6}]}", &opt, &err));
  CHECK(training_config_from_json(opt, &c, &err));
  TrainingResult r = analyse_training(history(), at7(), c);
  const BodyWeightStatus& w = r.weight;
  CHECK(w.series[5].status == "GRACIA_TRANSPORTE" && w.series[7].status == "GRACIA_TRANSPORTE");
  CHECK(w.grade == "NORMAL" && w.direction.empty());
  CHECK(w.transports.size() == 1);
  CHECK_NEAR(w.transports[0].expected_pct, 3.0, 1e-9);
  CHECK_NEAR(w.transports[0].expected_kg, 15.0, 1e-9);
  CHECK_NEAR(w.transports[0].first_dev_pct, -2.0, 1e-9);
  CHECK(w.transports[0].first_day == D0 + 5);
  // también desde la ficha de campo de la sesión (transporte.horas)
  TrainingConfig c2 = with_weights(490, 489, 488);
  auto h = history();
  json::Value x; CHECK(json::parse("{\"transporte\":{\"horas\":6}}", &x, &err));
  training_read_field_sheet(x, &h[4]);
  CHECK_NEAR(h[4].transport_h, 6, 1e-12);
  CHECK(analyse_training(h, at7(), c2).weight.series[6].status == "GRACIA_TRANSPORTE");
}

// Ficha de campo: pesos sin momento no cuentan (nota); MATINAL_AYUNAS sí. Sin pesajes: no disponible y JSON con null.
EQ_TEST(peso, field_sheet_moment_and_no_data) {
  auto h = history();
  TrainingConfig c;
  TrainingResult r0 = analyse_training(h, at7(), c);
  CHECK(!r0.weight.available && r0.weight.grade == "SIN_DATOS");
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(r0, c), &v, &err));
  CHECK(v["estado"]["peso"]["ultimo"].is_null() && v["estado"]["peso"]["referencia_kg"].is_null());
  const double kg[8] = {500, 502, 498, 500, 501, 490, 489, 488};
  for (int i = 0; i < 8; i++) h[i].horse_kg = kg[i];
  TrainingResult r1 = analyse_training(h, at7(), c);
  CHECK(r1.weight.available && r1.weight.valid == 0 && r1.weight.excluded == 8 && r1.weight.grade == "SIN_DATOS");
  bool note = false; for (const auto& n : r1.weight.notes) if (n.find("sin momento") != std::string::npos) note = true;
  CHECK(note);
  json::Value x; CHECK(json::parse("{\"pesos\":{\"caballo_momento\":\"MATINAL_AYUNAS\"}}", &x, &err));
  for (auto& s : h) training_read_field_sheet(x, &s);
  TrainingResult r2 = analyse_training(h, at7(), c);
  CHECK(r2.weight.grade == "AVISO" && r2.weight.series[0].origin == "FICHA" && r2.weight.series[0].session_id == "S0");
  // la opción «pesajes» manda sobre la ficha del mismo día
  CHECK(json::parse("{\"pesajes\":[{\"fecha\":\"" + training_day_text(D0 + 7) + "\",\"kg\":500,\"hora_utc\":\"05:30\"}]}", &x, &err));
  TrainingConfig c3; CHECK(training_config_from_json(x, &c3, &err));
  TrainingResult r3 = analyse_training(h, at7(), c3);
  CHECK(r3.weight.series[7].origin == "PESAJE" && r3.weight.series[7].minute_utc == 330 && r3.weight.grade == "NORMAL");
  // resumen JSON de la sesión: ida y vuelta del momento y del transporte
  SessionSummary s = h[0]; s.transport_h = 2.5;
  json::Value sj; CHECK(json::parse(training_summary_to_json(s), &sj, &err));
  SessionSummary back; CHECK(training_summary_from_json(sj, &back, &err));
  CHECK(back.horse_kg_moment == "MATINAL_AYUNAS" && std::fabs(back.transport_h - 2.5) < 1e-9);
}

// SO1: A9 activa + bajada persistente → coincidencia (AVISO informativo); sin A9 o con subida, no.
EQ_TEST(peso, so1_coincidence_with_a9) {
  TrainingConfig c = with_weights(490, 489, 488);
  auto h = history();
  BodyWeightStatus w = training_body_weight(h, D0 + 7, true, c);
  CHECK(w.so1);
  bool so1 = false; for (const auto& m : w.marks) if (m.rule == "SO1" && m.level == "AVISO") so1 = true;
  CHECK(so1);
  CHECK(!training_body_weight(h, D0 + 7, false, c).so1);
  CHECK(!training_body_weight(h, D0 + 7, true, with_weights(510, 511, 512)).so1);
}

// Opciones: rangos y valores no válidos.
EQ_TEST(peso, options_validation) {
  auto bad = [](const std::string& s) {
    json::Value v; std::string err; TrainingConfig c;
    if (!json::parse(s, &v, &err)) return false;
    return !training_config_from_json(v, &c, &err);
  };
  CHECK(bad("{\"pesajes\":[{\"fecha\":\"2026-11-29\",\"kg\":90}]}"));
  CHECK(bad("{\"pesajes\":[{\"fecha\":\"2026-11-29\",\"kg\":480,\"momento\":\"TARDE\"}]}"));
  CHECK(bad("{\"pesajes\":[{\"fecha\":\"2026-11-29\",\"kg\":480,\"hora_utc\":\"25:00\"}]}"));
  CHECK(bad("{\"pesajes\":{}}"));
  CHECK(bad("{\"transportes\":[{\"fecha\":\"x\"}]}"));
  CHECK(bad("{\"peso_corporal\":{\"aviso_pct\":5,\"alto_pct\":3}}"));
  CHECK(bad("{\"peso_corporal\":{\"dias_referencia\":2}}"));
  json::Value v; std::string err; TrainingConfig c;
  CHECK(json::parse("{\"peso_corporal\":{\"aviso_pct\":1.5,\"mananas_persistencia\":2},\"pesajes\":[{\"fecha\":\"2026-11-29\",\"kg\":480,\"momento\":\"OTRO\"}]}", &v, &err));
  CHECK(training_config_from_json(v, &c, &err));
  CHECK(c.bw.warn_pct == 1.5 && c.bw.persist_mornings == 2 && c.bw.weighings.size() == 1 && !c.bw.weighings[0].morning);
}

// PE4 (TRAINING 1.23.0, KB 1.51.0): error típico propio del peso. Pesajes 500, 502, 498, 500, 501, 500, 499, 501 →
// 7 pares de 1 d con diferencias {+2, −4, +2, +1, −1, −1, +2}: media 1/7, DE = √(30,857143/6) = 2,267787 kg,
// TE = 2,267787/√2 = 1,603567 kg; media de los pares 500,071429 kg → TE 0,320668 %; CMD = 1,96·√2·0,320668 = 0,888845 %
// < 2 % → el aviso de PE2 no está dentro del ruido.
EQ_TEST(peso, pe4_typical_error_hand_values) {
  TrainingConfig c = with_weights(500, 499, 501);
  TrainingResult r = analyse_training(history(), at7(), c);
  const WeightTypicalError& T = r.weight.te;
  CHECK(T.evaluated && T.pairs == 7);
  CHECK(T.from == D0 && T.to == D0 + 7);
  CHECK_NEAR(T.mean_diff_kg, 1.0 / 7, 1e-12);
  CHECK_NEAR(T.sd_diff_kg, 2.2677868380553634, 1e-9);
  CHECK_NEAR(T.te_kg, 1.6035674514745462, 1e-9);
  CHECK_NEAR(T.mean_kg, 500.07142857142856, 1e-9);
  CHECK_NEAR(T.te_pct, 0.32066768062624834, 1e-9);
  CHECK_NEAR(T.mdc_pct, 0.8888454625944746, 1e-9);
  CHECK(T.warn_in_noise == 0);
  for (const auto& m : r.weight.marks) CHECK(m.rule != "PE4");
  std::string js = training_to_json(r, c);
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  const json::Value& e = v["estado"]["peso"]["error_tipico"];
  CHECK(e["regla"].str() == "PE4" && e["evaluado"].boolean(false) && e["pares"].num() == 7);
  CHECK_NEAR(e["te_kg"].num(), 1.6, 1e-9);
  CHECK_NEAR(e["te_pct"].num(), 0.321, 1e-9);
  CHECK_NEAR(e["cambio_minimo_detectable_pct"].num(), 0.89, 1e-9);
  CHECK(!e["aviso_dentro_del_ruido"].boolean(true) && !e["cambia_estado"].boolean(true));
  CHECK(e["etiquetas"]["metodo_te"].str() == "E" && e["etiquetas"]["min_pares"].str() == "I");
}

// Báscula o rutina ruidosas: 500, 512, 490, 510, 492, 508, 491, 509 → diferencias {12, −22, 20, −18, 16, −17, 18}:
// DE 19,189531 kg, TE 13,569047 kg = 2,708007 % de 501,071429 kg, CMD 7,506211 % > 2 % → INFO PE4 «dentro del ruido».
// El grado de PE2 y el estado del caballo no cambian.
EQ_TEST(peso, pe4_noisy_routine_is_info_only) {
  TrainingConfig c;
  const double kg[8] = {500, 512, 490, 510, 492, 508, 491, 509};
  for (int i = 0; i < 8; i++) { TrainingConfig::Weighing w; w.day = D0 + i; w.kg = kg[i]; c.bw.weighings.push_back(w); }
  TrainingResult r = analyse_training(history(), at7(), c);
  const WeightTypicalError& T = r.weight.te;
  CHECK(T.evaluated);
  CHECK_NEAR(T.te_kg, 13.569047410155495, 1e-9);
  CHECK_NEAR(T.te_pct, 2.7080066107224083, 1e-9);
  CHECK_NEAR(T.mdc_pct, 7.506211364724072, 1e-9);
  CHECK(T.warn_in_noise == 1);
  bool info = false; for (const auto& m : r.weight.marks) if (m.rule == "PE4") info = m.level == "INFO";
  CHECK(info);
  TrainingConfig off = c; off.bw.te_enabled = false;
  TrainingResult r0 = analyse_training(history(), at7(), off);
  CHECK(!r0.weight.te.evaluated && r0.weight.te.reason == "PE4 desactivado por opción");
  CHECK(r.level == r0.level && r.weight.grade == r0.weight.grade);
}

// Pocos pares: pesajes cada 3 días → ningún par ≤ 2 d; sin pesajes → sin error típico y campos null.
EQ_TEST(peso, pe4_not_enough_pairs_and_options) {
  TrainingConfig c;
  for (int i = 0; i < 8; i++) { TrainingConfig::Weighing w; w.day = D0 - 21 + 3 * i; w.kg = 500 + i; c.bw.weighings.push_back(w); }
  TrainingResult r = analyse_training(history(), at7(), c);
  CHECK(!r.weight.te.evaluated && r.weight.te.pairs == 0 && r.weight.te.warn_in_noise == -1);
  CHECK(r.weight.te.reason.find("pocos pares") != std::string::npos);
  std::string js = training_to_json(r, c);
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  CHECK(v["estado"]["peso"]["error_tipico"]["te_kg"].is_null() && v["estado"]["peso"]["error_tipico"]["aviso_dentro_del_ruido"].is_null());
  // con 3 d como par máximo, los 7 pares cuentan (mínimo 6)
  TrainingConfig c3 = c; c3.bw.te_max_pair_gap_days = 3;
  TrainingResult r3 = analyse_training(history(), at7(), c3);
  CHECK(r3.weight.te.evaluated && r3.weight.te.pairs == 7);
  CHECK_NEAR(r3.weight.te.sd_diff_kg, 0.0, 1e-12);
  // opciones
  json::Value o; TrainingConfig k;
  CHECK(json::parse("{\"peso_corporal\":{\"error_tipico\":false,\"te_min_pares\":4,\"te_max_dias_par\":3,\"te_dias_ventana\":90}}", &o, &err));
  CHECK(training_config_from_json(o, &k, &err));
  CHECK(!k.bw.te_enabled && k.bw.te_min_pairs == 4 && k.bw.te_max_pair_gap_days == 3 && k.bw.te_window_days == 90);
  json::Value b1; TrainingConfig kb;
  CHECK(json::parse("{\"peso_corporal\":{\"te_min_pares\":2}}", &b1, &err) && !training_config_from_json(b1, &kb, &err));
  CHECK(json::parse("{\"peso_corporal\":{\"error_tipico\":1}}", &b1, &err) && !training_config_from_json(b1, &kb, &err));
}
