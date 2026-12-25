// CG1-FB (cardio 1.6.0, TRAINING 1.32.0, KB 1.61.0): FC basal en pista por sesión (60 s seguidos parado con la FC media
// más baja) y FC de reposo propia del TRIMP en la historia (mediana de ≥ 3 sesiones), en sombra salvo opción.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "avo_eq/cardio.h"
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

// 0–120 s parado a 60 lpm; 120–300 s trote a 4 m/s y 100 lpm; 300–400 s galope a 12 m/s y 180 lpm; desde 400 s paso
// lento (0,2 m/s) con la FC bajando de 150 hacia 75 lpm (τ 60 s): nunca baja de 75, así que la basal es la de antes.
double v_at(double t) { return t < 120 ? 0.0 : t < 300 ? 4.0 : t < 400 ? 12.0 : 0.2; }
double hr_at(double t) { return t < 120 ? 60.0 : t < 300 ? 100.0 : t < 400 ? 180.0 : 75.0 + 75.0 * std::exp(-(t - 400) / 60.0); }

CardioResult run(bool with_speed, double hr_shift_after = 0) {
  std::vector<double> gt, gv;
  if (with_speed) for (double x = 0; x <= 900; x += 0.1) { gt.push_back(x); gv.push_back(v_at(x)); }
  std::vector<EcgBeat> b; double t = 0;
  while (t < 900) { double h = hr_at(t) - (t >= 400 ? hr_shift_after : 0); t += 60.0 / h; EcgBeat e; e.t = t; b.push_back(e); }
  CardioConfig c; CardioResult r; analyse_rr(b, gt, gv, {}, 0, 900, c, &r);
  return r;
}

SessionSummary hist(int dom, double basal, const char* quality = "BUENA") {
  SessionSummary s; s.id = "B" + std::to_string(dom); s.horse = "H";
  char d[32]; snprintf(d, sizeof(d), "2026-11-%02d", dom); s.date_utc = d; s.surface = "arena";
  s.cardio.present = true; s.cardio.quality = quality; s.cardio.hr_basal = basal;
  s.moving_s = 1800; s.distance_m = 8000;
  return s;
}

}  // namespace

EQ_TEST(cg1_fb, session_basal_before_effort) {
  CardioResult r = run(true);
  CHECK_NEAR(r.basal.hr, 60.0, 0.5);
  CHECK(r.basal.phase == "ANTES");
  CHECK(std::isfinite(r.basal.t0) && r.basal.t0 < 120);
  // si tras el esfuerzo la FC baja hasta 75 − 30 = 45 lpm parado, la basal pasa a ser la de después
  CardioResult r2 = run(true, 30);
  CHECK(r2.basal.hr < 55 && r2.basal.phase == "DESPUES");
  // sin velocidad GNSS no se sabe si está parado: sin dato
  CardioResult r3 = run(false);
  CHECK(std::isnan(r3.basal.hr) && r3.basal.phase.empty());
  // JSON de la sesión (analyse_rr no marca «presente»: lo hace quien decodifica el ECG)
  r.present = true; r3.present = true;
  json::Value v; std::string je;
  CHECK(json::parse(cardio_json(r, CardioConfig(), false), &v, &je));
  const json::Value& fb = v["carga_interna"]["fc_basal"];
  CHECK(fb["regla"].str() == "CG1_FB" && !fb["validado"].boolean(true));
  CHECK(std::fabs(fb["lpm"].n - 60.0) < 0.6);
  CHECK(fb["fase"].str() == "ANTES" && fb["etiqueta"].str() == "I");
  json::Value v3; CHECK(json::parse(cardio_json(r3, CardioConfig(), false), &v3, &je));
  CHECK(v3["carga_interna"]["fc_basal"]["lpm"].type == json::Value::NUL);
}

// Historia: FC basal 58, 50 y 54 lpm → mediana 54. Por defecto solo se informa (FC de reposo 33 «POR_DEFECTO»);
// con usar_fc_basal_propia el TRIMP usa 54 («PROPIA_BASAL_PISTA»); una FC de reposo manual manda; ECG POBRE no cuenta.
EQ_TEST(cg1_fb, history_own_basal_shadow_and_option) {
  std::vector<SessionSummary> h = {hist(1, 58), hist(3, 50), hist(5, 54), hist(6, 40, "POBRE")};
  TrainingConfig c;
  TrainingResult r = analyse_training(h, "2026-11-06", c);
  CHECK(r.cg.hr_basal_sessions == 3);
  CHECK_NEAR(r.cg.hr_basal, 54.0, 1e-9);
  CHECK_NEAR(r.cg.hr_basal_last, 54.0, 1e-9);
  CHECK(!r.cg.hr_basal_applied && r.cg.hr_rest_origin == "POR_DEFECTO");
  CHECK_NEAR(r.cg.hr_rest, 33.0, 1e-9);
  bool note = false;
  for (const auto& n : r.cg.notes) if (n.find("informada, no aplicada") != std::string::npos) note = true;
  CHECK(note);
  json::Value opt; std::string je;
  CHECK(json::parse("{\"carga_cg\":{\"usar_fc_basal_propia\":true}}", &opt, &je));
  TrainingConfig cu; CHECK(training_config_from_json(opt, &cu, &je));
  TrainingResult ru = analyse_training(h, "2026-11-06", cu);
  CHECK(ru.cg.hr_basal_applied && ru.cg.hr_rest_origin == "PROPIA_BASAL_PISTA");
  CHECK_NEAR(ru.cg.hr_rest, 54.0, 1e-9);
  json::Value v;
  CHECK(json::parse(training_to_json(ru, cu), &v, &je));
  const json::Value& fb = v["estado"]["carga_cg"]["fc_referencia"]["fc_basal_pista"];
  CHECK(fb["aplicada"].boolean(false) && fb["sesiones"].n == 3);
  CHECK(std::fabs(fb["mediana_lpm"].n - 54.0) < 1e-9);
  CHECK(v["estado"]["carga_cg"]["fc_referencia"]["fc_reposo_origen"].str() == "PROPIA_BASAL_PISTA");
  // FC de reposo manual: manda sobre la basal
  json::Value om; CHECK(json::parse("{\"carga_cg\":{\"usar_fc_basal_propia\":true,\"fc_reposo_lpm\":30}}", &om, &je));
  TrainingConfig cm; CHECK(training_config_from_json(om, &cm, &je));
  TrainingResult rm = analyse_training(h, "2026-11-06", cm);
  CHECK(!rm.cg.hr_basal_applied && rm.cg.hr_rest_origin == "CABALLO");
  CHECK_NEAR(rm.cg.hr_rest, 30.0, 1e-9);
  // dos sesiones: sin FC basal propia
  std::vector<SessionSummary> h2 = {hist(1, 58), hist(3, 50)};
  TrainingResult r2 = analyse_training(h2, "2026-11-06", cu);
  CHECK(std::isnan(r2.cg.hr_basal) && r2.cg.hr_basal_sessions == 2 && !r2.cg.hr_basal_applied);
  // opciones inválidas
  for (const char* bad : {"{\"carga_cg\":{\"usar_fc_basal_propia\":1}}", "{\"carga_cg\":{\"min_sesiones_fc_basal\":0}}",
                          "{\"carga_cg\":{\"dias_fc_basal\":3}}"}) {
    json::Value b; CHECK(json::parse(bad, &b, &je));
    TrainingConfig cb; CHECK(!training_config_from_json(b, &cb, &je));
  }
  // resumen ida y vuelta conserva la FC basal
  SessionSummary s = hist(1, 58);
  json::Value back; CHECK(json::parse(training_summary_to_json(s), &back, &je));
  SessionSummary s2; CHECK(training_summary_from_json(back, &s2, &je));
  CHECK_NEAR(s2.cardio.hr_basal, 58.0, 1e-9);
}
