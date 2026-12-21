// KB 1.56.0 (motor 2.0.0-dev68): ZF1, fatiga ósea con las zancadas medidas por la cincha (en sombra), y ZF2, factor
// propio de cadencia en la historia (TRAINING 1.27.0). Referencias calculadas a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/knowledge.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

// 60 s a 15 m/s en épocas de 1 s (15 m cada una): todo en el rango validado (≥ 12,57 m/s)
KbSessionLoad load_60s_15() {
  KbSessionLoad L; SpeedBandConfig b; b.race_pace = 16.7; BoneModelConfig m;
  for (int i = 0; i < 60; i++) L.add(1.0, 15.0, 15.0, b, m);
  return L;
}
std::vector<KbStrideSample> strides(int n, double f_hz, double v) {
  std::vector<KbStrideSample> s(n);
  for (auto& x : s) { x.duration_s = 1.0 / f_hz; x.speed = v; }
  return s;
}

}  // namespace

// f_modelo(15) = 1,7052 + 0,0305·15 + 0,0004·225 = 2,2527 Hz. 100 zancadas medidas a 2,4 Hz (0,41667 s): cubren 41,667 s
// de 60 s validados (cobertura 0,69444); el modelo pondría 2,2527 · 41,667 = 93,8625 zancadas → razón 1,065388 (+6,54 %,
// MAS_CICLOS con aviso 5 %). SBFL modelo = 60 · 2,2527 · D = 135,162·D; con zancada medida = (135,162 − 93,8625 + 100)·D
// = 141,2995·D → +4,5409 %.
EQ_TEST(bone_cadence, zf1_reference_by_hand) {
  BoneModelConfig m; MeasuredStrideConfig c;
  KbSessionLoad L = load_60s_15();
  CHECK_NEAR(L.valid_s, 60.0, 1e-9);
  const double D = bone_stride_damage(15.0, m), f = model_stride_frequency_hz(15.0);
  CHECK_NEAR(f, 2.2527, 1e-12);
  CHECK_NEAR(L.bone_fl, 60 * f * D, 1e-15);
  MeasuredStrideLoad z = kb_measured_strides(strides(100, 2.4, 15.0), L, m, c);
  CHECK(z.valid && z.strides == 100);
  CHECK_NEAR(z.covered_s, 100 / 2.4, 1e-9);
  CHECK_NEAR(z.coverage, (100 / 2.4) / 60.0, 1e-9);
  CHECK_NEAR(z.model_strides, f * 100 / 2.4, 1e-9);
  CHECK_NEAR(z.ratio_cycles, 100 / (f * 100 / 2.4), 1e-9);
  CHECK_NEAR(z.ratio_cycles, 1.065388, 1e-6);
  CHECK_NEAR(z.ratio_damage, z.ratio_cycles, 1e-9);   // misma velocidad: mismo daño por zancada
  CHECK_NEAR(z.freq_median_hz, 2.4, 1e-9);
  CHECK_NEAR(z.model_freq_median_hz, f, 1e-12);
  CHECK_NEAR(z.bone_pct_model, 100 * 60 * f * D, 1e-12);
  CHECK_NEAR(z.bone_pct_measured, 100 * (60 * f + 100 - f * 100 / 2.4) * D, 1e-12);
  CHECK_NEAR(z.diff_pct, (100 - f * 100 / 2.4) / (60 * f) * 100, 1e-9);
  CHECK_NEAR(z.diff_pct, 4.5409, 1e-3);
  CHECK(z.state == "MAS_CICLOS");
  // cadencia igual a la del modelo → COMO_EL_MODELO y el índice no cambia
  MeasuredStrideLoad e = kb_measured_strides(strides(100, f, 15.0), L, m, c);
  CHECK(e.state == "COMO_EL_MODELO");
  CHECK_NEAR(e.ratio_cycles, 1.0, 1e-9);
  CHECK_NEAR(e.bone_pct_measured, e.bone_pct_model, 1e-12);
  // 2,0 Hz: razón 0,8878 → MENOS_CICLOS
  MeasuredStrideLoad lo = kb_measured_strides(strides(100, 2.0, 15.0), L, m, c);
  CHECK(lo.state == "MENOS_CICLOS");
  CHECK_NEAR(lo.ratio_cycles, 2.0 / f, 1e-9);
  // JSON
  json::Value v; std::string err;
  CHECK(json::parse(kb_measured_strides_json(z, c), &v, &err));
  CHECK(v["regla"].str() == "ZF1" && v["estado"].str() == "MAS_CICLOS" && v["valido"].boolean(false));
  CHECK(v["nivel"].str() == "INFO" && v["en_sombra"].boolean(false) && !v["cambia_estado"].boolean(true) && !v["validado"].boolean(true));
  CHECK(!v["parametros"]["calibrado"].boolean(true) && v["parametros"]["etiqueta"].str() == "I");
  CHECK_NEAR(v["razon_ciclos"].num(), 1.06539, 1e-5);
  CHECK(v["zancadas_medidas"].num() == 100);
}

EQ_TEST(bone_cadence, zf1_limits_and_no_data) {
  BoneModelConfig m; MeasuredStrideConfig c;
  KbSessionLoad L = load_60s_15();
  // sin zancadas
  MeasuredStrideLoad a = kb_measured_strides({}, L, m, c);
  CHECK(!a.valid && a.state == "SIN_ZANCADAS" && std::isnan(a.ratio_cycles) && std::isnan(a.bone_pct_measured));
  // zancadas lentas (< 12,57 m/s), NaN o de duración 0: no cuentan
  std::vector<KbStrideSample> s = strides(50, 2.2, 11.0);
  s.push_back({NAN, 15.0}); s.push_back({0.4, NAN}); s.push_back({0.0, 15.0});
  MeasuredStrideLoad b = kb_measured_strides(s, L, m, c);
  CHECK(b.state == "SIN_ZANCADAS" && b.strides == 0);
  // pocas zancadas (19 < 20)
  MeasuredStrideLoad p = kb_measured_strides(strides(19, 2.4, 15.0), L, m, c);
  CHECK(p.state == "POCAS_ZANCADAS" && !p.valid && std::isnan(p.bone_pct_measured));
  CHECK(std::isfinite(p.ratio_cycles));   // la razón se informa aunque no valga
  // cobertura baja: 30 zancadas a 2,4 Hz = 12,5 s de 60 (0,208 < 0,30)
  MeasuredStrideLoad cv = kb_measured_strides(strides(30, 2.4, 15.0), L, m, c);
  CHECK(cv.state == "COBERTURA_BAJA" && !cv.valid);
  MeasuredStrideConfig c2; c2.min_coverage = 0.2;
  CHECK(kb_measured_strides(strides(30, 2.4, 15.0), L, m, c2).valid);
  // sin tiempo validado (sesión lenta) → cobertura NaN → COBERTURA_BAJA
  KbSessionLoad slow; SpeedBandConfig bb; bb.race_pace = 16.7;
  for (int i = 0; i < 60; i++) slow.add(1.0, 10.0, 10.0, bb, m);
  CHECK(slow.valid_s == 0);
  CHECK(kb_measured_strides(strides(100, 2.4, 15.0), slow, m, c).state == "COBERTURA_BAJA");
  // desactivado
  MeasuredStrideConfig off; off.enabled = false;
  MeasuredStrideLoad d = kb_measured_strides(strides(100, 2.4, 15.0), L, m, off);
  CHECK(d.state == "DESACTIVADO" && !d.valid);
  json::Value v; std::string err;
  CHECK(json::parse(kb_measured_strides_json(d, off), &v, &err));
  CHECK(!v["activa"].boolean(true) && v["razon_ciclos"].type == json::Value::NUL);
}

namespace {
const long D0 = 20500;
SessionSummary sess(int i, long day, double ratio, double bone_pct) {
  SessionSummary s;
  s.id = "Z" + std::to_string(i); s.horse = "LUNA"; s.date_utc = training_day_text(D0 + day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[2].duration_s = 300;
  s.moving_s = 1500; s.distance_m = 7000; s.surface = "ARENA"; s.has_imu = true;
  s.race.present = true; s.race.breed = "PSI"; s.race.kb_race_pace = 16.7;
  for (int k = 0; k < KB_BANDS; k++) s.race.kb_band_m[k] = 500;
  s.race.kb_canter_m = 2000; s.race.kb_gallop_m = 600; s.race.kb_bone_pct = bone_pct; s.race.kb_bone_low_pct = 0.1; s.race.kb_strides = 300;
  s.race.kb_zf_ratio = ratio;
  if (std::isfinite(ratio)) { s.race.kb_zf_coverage = 0.6; s.race.kb_zf_bone_pct = bone_pct * ratio; s.race.kb_zf_strides = 250; }
  return s;
}
}  // namespace

// Razones 1,04 / 1,08 / 1,06 / 1,07 (día 0, 10, 20, 30): mediana (1,06 + 1,07)/2 = 1,065 → +6,5 % MAS_CICLOS.
// Media 1,0625; DE muestral = √((0,0225² + 0,0175² + 0,0025² + 0,0075²)/3)·100 = √(0,000875/3)·100 = 1,7078 puntos.
// Índice de 7 d (días 24–30): sesiones del día 25 (sin cincha, 0,5 %) y 30 (0,4 %) → 0,9 %; con factor 0,9585 %.
EQ_TEST(bone_cadence, zf2_reference_by_hand) {
  std::vector<SessionSummary> h = {sess(0, 0, 1.04, 0.4), sess(1, 10, 1.08, 0.4), sess(2, 20, 1.06, 0.4), sess(3, 25, NAN, 0.5), sess(4, 30, 1.07, 0.4)};
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  const BoneCadenceStatus& t = r.zf;
  CHECK(t.available && t.sessions == 4);
  CHECK_NEAR(t.factor, 1.065, 1e-12);
  CHECK_NEAR(t.deviation_pct, 6.5, 1e-9);
  CHECK_NEAR(t.sd_pct, std::sqrt(0.000875 / 3) * 100, 1e-9);
  CHECK(t.state == "MAS_CICLOS");
  CHECK_NEAR(t.bone_7d_pct, 0.9, 1e-12);
  CHECK_NEAR(t.bone_7d_own_pct, 0.9 * 1.065, 1e-12);
  CHECK(t.series.size() == 4 && t.series.front().id == "Z0" && t.series.back().id == "Z4");
  // aviso al 7 %: COMO_EL_MODELO; con max_sesiones 2 solo cuentan 1,07 y 1,06
  TrainingConfig c; c.zf.note_pct = 7.0;
  CHECK(analyse_training(h, "", c).zf.state == "COMO_EL_MODELO");
  TrainingConfig c2; c2.zf.max_sessions = 2; c2.zf.min_sessions = 2;
  BoneCadenceStatus t2 = analyse_training(h, "", c2).zf;
  CHECK_NEAR(t2.factor, 1.065, 1e-12);
  CHECK(t2.sessions == 2 && !t2.series.front().used && t2.series.back().used);
  // JSON de la historia
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(r, TrainingConfig()), &v, &err));
  const json::Value& z = v["estado"]["cadencia_osea"];
  CHECK(z["regla"].str() == "ZF2" && z["estado"].str() == "MAS_CICLOS" && z["nivel"].str() == "INFO");
  CHECK(!z["en_sombra"].boolean(true) && z["activado"].boolean(false) && !z["cambia_estado"].boolean(true) && !z["parametros"]["calibrado"].boolean(true));
  CHECK_NEAR(z["factor_propio"].num(), 1.065, 1e-9);
  CHECK(z["serie"].a.size() == 4);
}

EQ_TEST(bone_cadence, zf2_no_data_spread_and_options) {
  // sin ZF1
  std::vector<SessionSummary> h0 = {sess(0, 0, NAN, 0.4), sess(1, 5, NAN, 0.4)};
  BoneCadenceStatus a = analyse_training(h0, "", TrainingConfig()).zf;
  CHECK(!a.available && a.state == "SIN_DATOS" && std::isnan(a.factor) && std::isnan(a.bone_7d_own_pct));
  // dos sesiones: SIN_LINEA_BASE
  std::vector<SessionSummary> h1 = {sess(0, 0, 1.02, 0.4), sess(1, 5, 1.03, 0.4)};
  BoneCadenceStatus b = analyse_training(h1, "", TrainingConfig()).zf;
  CHECK(b.available && b.state == "SIN_LINEA_BASE" && std::isnan(b.factor));
  // dispersas: 0,90 / 1,10 / 1,00 → DE 10 puntos > 6 → DISPERSO, sin factor aplicado
  std::vector<SessionSummary> h2 = {sess(0, 0, 0.90, 0.4), sess(1, 5, 1.10, 0.4), sess(2, 10, 1.00, 0.4)};
  BoneCadenceStatus d = analyse_training(h2, "", TrainingConfig()).zf;
  CHECK(d.state == "DISPERSO");
  CHECK_NEAR(d.sd_pct, 10.0, 1e-9);
  CHECK(std::isnan(d.bone_7d_own_pct));
  // fuera de la ventana de 120 d no cuenta
  std::vector<SessionSummary> h3 = {sess(0, 0, 1.2, 0.4), sess(1, 200, 1.0, 0.4), sess(2, 205, 1.01, 0.4), sess(3, 210, 0.99, 0.4)};
  BoneCadenceStatus w = analyse_training(h3, "", TrainingConfig()).zf;
  CHECK(w.sessions == 3 && w.state == "COMO_EL_MODELO");
  CHECK_NEAR(w.factor, 1.0, 1e-12);
  // opciones
  TrainingConfig c; std::string err; json::Value o;
  CHECK(json::parse("{\"cadencia_osea\":{\"aviso_pct\":8,\"min_sesiones\":4,\"dias_ventana\":60}}", &o, &err));
  CHECK(training_config_from_json(o, &c, &err));
  CHECK(c.zf.note_pct == 8 && c.zf.min_sessions == 4 && c.zf.window_days == 60);
  TrainingConfig c2;
  CHECK(json::parse("{\"cadencia_osea\":{\"aviso_pct\":0}}", &o, &err));
  CHECK(!training_config_from_json(o, &c2, &err));
  CHECK(json::parse("{\"cadencia_osea\":false}", &o, &err));
  TrainingConfig c3; CHECK(training_config_from_json(o, &c3, &err) && !c3.zf.enabled);
  CHECK(analyse_training(h1, "", c3).zf.state == "SIN_DATOS");
}

// El resumen de sesión conserva ZF1 en la ida y vuelta por JSON (formato compacto [razón, cobertura, %, zancadas]).
EQ_TEST(bone_cadence, zf1_summary_round_trip) {
  SessionSummary s = sess(0, 0, 1.05, 0.4);
  s.day = D0;
  json::Value v; std::string err;
  CHECK(json::parse(training_summary_to_json(s), &v, &err));
  SessionSummary back;
  CHECK(training_summary_from_json(v, &back, &err));
  CHECK_NEAR(back.race.kb_zf_ratio, 1.05, 1e-9);
  CHECK_NEAR(back.race.kb_zf_coverage, 0.6, 1e-9);
  CHECK_NEAR(back.race.kb_zf_bone_pct, 0.42, 1e-9);
  CHECK(back.race.kb_zf_strides == 250);
  SessionSummary n = sess(1, 0, NAN, 0.4);
  CHECK(json::parse(training_summary_to_json(n), &v, &err));
  CHECK(training_summary_from_json(v, &back, &err));
  CHECK(std::isnan(back.race.kb_zf_ratio));
}
