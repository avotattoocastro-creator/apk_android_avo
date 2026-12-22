// KB 1.58.0 (motor 2.0.0-dev71, TRAINING 1.29.0): PL3B, pendiente zancada~velocidad con las zancadas de la cincha
// (intra-sesión), y PL4B, pico vertical de la cincha a una velocidad común por franja de playa. Referencias calculadas a
// mano en los comentarios. Todo SIN CALIBRAR: marca INFO, nunca cambia el estado.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long P0 = 20500;   // 2026-02-16

SessionSummary pl_day(const std::string& id, long day, const char* band, double v_mean, double p_mean) {
  SessionSummary s;
  s.id = id; s.horse = "LUNA"; s.date_utc = training_day_text(day);
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480; s.moving_s = 1980;
  s.has_imu = true;
  s.surface = "PLAYA"; s.beach_band = band;
  s.race.present = true; s.race.breed = "PSI"; s.race.fast_efforts = 1; s.race.dist_work_m = 2000;
  // pares de referencia: v_mean ± 1 m/s con l = 6,98 / 6,38 m de media y pendiente 0,38 m por m/s
  double l0 = std::string(band) == "ORILLA_FIRME" ? 6.98 : 6.38;
  s.race.ref_speed[0] = v_mean; s.race.sl_ref[0] = l0 - 0.38; s.race.sf_ref[0] = 2.10;
  s.race.ref_speed[1] = v_mean + 2; s.race.sl_ref[1] = l0 + 0.38; s.race.sf_ref[1] = 2.14;
  // PL3B: 40 zancadas con DE de v = 1 m/s (Sxx = 40), pendiente 0,38 m y 0,02 Hz por m/s
  s.zpairs.n = 40; s.zpairs.v_mean = v_mean + 1; s.zpairs.l_mean = l0; s.zpairs.f_mean = 2.12;
  s.zpairs.sxx = 40; s.zpairs.sxl = 0.38 * 40; s.zpairs.sxf = 0.02 * 40;
  // PL4B: 40 picos con pendiente 0,05 g por m/s
  s.zpeak.n = 40; s.zpeak.v_mean = v_mean; s.zpeak.p_mean = p_mean; s.zpeak.sxx = 40; s.zpeak.sxp = 0.05 * 40;
  return s;
}

// 5 sesiones en orilla firme (v 14 m/s) y después 5 en húmeda profunda (v 13 m/s); la última con el pico alto
std::vector<SessionSummary> pl_history() {
  std::vector<SessionSummary> h;
  const double po[5] = {2.00, 2.10, 2.05, 1.95, 2.00};
  const double ph[5] = {1.60, 1.70, 1.65, 1.70, 2.10};
  for (int i = 0; i < 5; i++) h.push_back(pl_day("O" + std::to_string(i), P0 + 3 * i, "ORILLA_FIRME", 14, po[i]));
  for (int i = 0; i < 5; i++) h.push_back(pl_day("H" + std::to_string(i), P0 + 15 + 3 * i, "HUMEDA_PROFUNDA", 13, ph[i]));
  return h;
}
const BeachBandBaseline* band(const BeachBaseline& b, const char* n) {
  for (const auto& f : b.bands) if (f.band == n) return &f;
  return nullptr;
}
bool mark(const BeachBaseline& b, const char* rule) {
  for (const auto& m : b.marks) if (m.rule == rule) return true;
  return false;
}

}  // namespace

EQ_TEST(playa_pl4b, stride_stats_by_hand) {
  std::vector<StrideSample> z;
  auto add = [&](double v, double l, double f, double p, bool clip = false) { StrideSample x; x.v = v; x.l = l; x.f = f; x.peak_g = p; x.clipped = clip; z.push_back(x); };
  // pares: v 10, 11, 12 con l 5,0 / 5,4 / 5,8 y f 2,00 / 2,00 / 2,06 → v̄ 11, Sxx 2, Sxl 0,8, Sxf 0,06
  add(10, 5.0, 2.00, NAN); add(11, 5.4, 2.00, NAN); add(12, 5.8, 2.06, NAN);
  add(8, 4.0, 1.9, 1.5);          // por debajo de v_trabajo (9 m/s): fuera de todo
  add(11, NAN, 2.0, NAN);         // sin longitud: fuera de los pares
  StridePairStats a; StridePeakStats b;
  training_stride_stats(z, 9.0, 6.0, &a, &b);
  CHECK(a.n == 3);
  CHECK_NEAR(a.v_mean, 11.0, 1e-12);
  CHECK_NEAR(a.l_mean, 5.4, 1e-12);
  CHECK_NEAR(a.sxx, 2.0, 1e-12);
  CHECK_NEAR(a.sxl, 0.8, 1e-12);
  CHECK_NEAR(a.sxf, 0.06, 1e-12);
  CHECK(b.n == 0 && b.excluded == 0);
  // picos: 10 a 10 m/s con 1,9 g y 10 a 12 m/s con 2,1 g → mediana 2,0, MAD 0,1, corte 2 + 6·1,4826·0,1 = 2,89 g
  z.clear();
  for (int i = 0; i < 10; i++) { add(10, NAN, NAN, 1.9); add(12, NAN, NAN, 2.1); }
  add(11, NAN, NAN, 9.0);         // atípico: fuera y contado
  add(11, NAN, NAN, 2.0, true);   // recortado (SAT1): fuera sin contar
  training_stride_stats(z, 9.0, 6.0, &a, &b);
  CHECK(a.n == 0);
  CHECK(b.n == 20 && b.excluded == 1);
  CHECK_NEAR(b.v_mean, 11.0, 1e-12);
  CHECK_NEAR(b.p_mean, 2.0, 1e-12);
  CHECK_NEAR(b.sxx, 20.0, 1e-12);
  CHECK_NEAR(b.sxp / b.sxx, 0.1, 1e-12);   // 0,1 g por m/s
}

EQ_TEST(playa_pl4b, pl3b_pl4b_baseline_by_hand) {
  std::vector<SessionSummary> h = pl_history();
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  const BeachBaseline& B = r.beach;
  CHECK(B.available && B.beach_sessions == 10);
  // PL3B: ΣSxl / ΣSxx = 0,38 m por m/s con 400 zancadas en 10 sesiones; DE intra = √(400 / 390)
  CHECK(B.slope_origin == "PROPIA_ZANCADAS");
  CHECK(B.stride_n == 400 && B.stride_sessions == 10);
  CHECK_NEAR(B.slope_sl, 0.38, 1e-9);
  CHECK_NEAR(B.slope_sf, 0.02, 1e-9);
  CHECK_NEAR(B.stride_speed_sd, std::sqrt(400.0 / 390.0), 1e-9);
  // PL3 con esa pendiente: v común = mediana de {14, 16}×5 y {13, 15}×5 = 14,5
  // orilla: 6,98 + 0,38·(14,5 − 15) = 6,79; húmeda: 6,38 + 0,38·(14,5 − 14) = 6,57 → efecto −0,22 m
  const BeachBandBaseline* o = band(B, "ORILLA_FIRME");
  const BeachBandBaseline* w = band(B, "HUMEDA_PROFUNDA");
  CHECK(o && w);
  if (!o || !w) return;
  CHECK_NEAR(o->sl_adj, 6.79, 1e-9);
  CHECK_NEAR(w->sl_effect_m, -0.22, 1e-9);
  CHECK(o->stride_n == 200 && w->stride_n == 200);
  // PL4B: pendiente propia 0,05 g por m/s; v común = mediana de {14×5, 13×5} = 13,5
  CHECK(B.peak_slope_origin == "PROPIA_ZANCADAS");
  CHECK_NEAR(B.peak_slope, 0.05, 1e-12);
  CHECK_NEAR(B.peak_v_common, 13.5, 1e-12);
  CHECK(B.peak_sessions == 10 && B.peak_n == 400);
  // orilla − 0,025 g → 1,975 2,075 2,025 1,925 1,975 → mediana 1,975
  // húmeda + 0,025 g → 1,625 1,725 1,675 1,725 2,125 → mediana 1,725; efecto −0,25 g
  CHECK_NEAR(o->peak_g.median, 1.975, 1e-9);
  CHECK_NEAR(w->peak_g.median, 1.725, 1e-9);
  CHECK(B.peak_ref_band == "ORILLA_FIRME");
  CHECK_NEAR(w->peak_g_effect, -0.25, 1e-9);
  CHECK_NEAR(o->peak_g_effect, 0.0, 1e-12);
  // última (H4): 2,125 g frente a su franja sin ella: mediana 1,70 y MAD 0,025 → +25 %, z = 0,425 / (1,4826·0,025)
  CHECK(B.last_id == "H4" && B.last_peak_status == "COMPARADA");
  CHECK_NEAR(B.last_peak_g, 2.125, 1e-9);
  CHECK_NEAR(B.last_peak_change_pct, 25.0, 1e-9);
  CHECK_NEAR(B.last_peak_z, 0.425 / (1.4826 * 0.025), 1e-9);
  CHECK(mark(B, "PL4B_PICO_VERTICAL_FRANJA"));
  // nunca cambia el estado ni los motivos
  TrainingConfig off; off.beach.impact_g = false; off.beach.stride_slope = false;
  TrainingResult r0 = analyse_training(h, "", off);
  CHECK(r.level == r0.level && r.reasons == r0.reasons);
  CHECK(!mark(r0.beach, "PL4B_PICO_VERTICAL_FRANJA") && r0.beach.peak_slope_origin.empty());
  CHECK(r0.beach.slope_origin != "PROPIA_ZANCADAS");
  // JSON
  std::string js = training_to_json(r, TrainingConfig());
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  const json::Value& p = v["estado"]["playa"];
  CHECK(p["pl3"]["origen_pendiente"].str() == "PROPIA_ZANCADAS");
  CHECK(p["pl3"]["zancadas"]["usada"].boolean(false) && (int)p["pl3"]["zancadas"]["zancadas"].num(0) == 400);
  CHECK(p["pl4b"]["validado"].type == json::Value::BOOL && !p["pl4b"]["validado"].b);
  CHECK(p["pl4b"]["nivel"].str() == "INFO");
  CHECK_NEAR(p["pl4b"]["pendiente_g_por_m_s"].num(0), 0.05, 1e-9);
  CHECK(p["pl4b"]["franja_referencia"].str() == "ORILLA_FIRME");
  CHECK_NEAR(p["franjas"][1]["efecto_pico_vertical_g"].num(0), -0.25, 1e-6);
  CHECK_NEAR(p["ultima_sesion"]["pico_vertical"]["cambio_pct"].num(0), 25.0, 1e-6);
  CHECK(p["parametros"]["etiquetas"]["pico_pendiente"].str() == "NV (solo propia)");
}

EQ_TEST(playa_pl4b, without_slope_or_data) {
  std::vector<SessionSummary> h = pl_history();
  // sin pendiente propia (mínimo inalcanzable): b = 0 y solo sesiones a ≤ 1 m/s de 13,5 (todas, a 0,5 m/s)
  TrainingConfig c; c.beach.min_strides_peak_slope = 100000;
  TrainingResult r = analyse_training(h, "", c);
  CHECK(r.beach.peak_slope_origin == "SIN_PENDIENTE");
  const BeachBandBaseline* w = band(r.beach, "HUMEDA_PROFUNDA");
  CHECK(w && w->peak_g.n == 5);
  if (w) CHECK_NEAR(w->peak_g.median, 1.70, 1e-9);   // 1,60 1,65 1,70 1,70 2,10 sin ajustar
  CHECK_NEAR(r.beach.last_peak_change_pct, 100.0 * (2.10 / 1.675 - 1.0), 1e-9);   // base 1,60 1,65 1,70 1,70 → 1,675
  // ventana de velocidad más estrecha que la distancia a la v común: nada comparable
  c.beach.peak_max_dv_no_slope = 0.4;
  TrainingResult r2 = analyse_training(h, "", c);
  CHECK(r2.beach.last_peak_status == "VELOCIDAD_DISTINTA");
  CHECK(std::isnan(r2.beach.last_peak_g) && !mark(r2.beach, "PL4B_PICO_VERTICAL_FRANJA"));
  // pocas zancadas por sesión: sin picos y con la pendiente PL3 de los pares (no de las zancadas)
  for (auto& s : h) { s.zpeak.n = 10; s.zpairs.n = 5; }
  TrainingResult r3 = analyse_training(h, "", TrainingConfig());
  CHECK(r3.beach.last_peak_status == "SIN_PICOS" && r3.beach.peak_sessions == 0 && r3.beach.peak_slope_origin.empty());
  CHECK(r3.beach.slope_origin == "PROPIA");   // 50 zancadas < 60
  // sin estadísticos (análisis anteriores): todo null y sin cambios
  for (auto& s : h) { s.zpeak = StridePeakStats(); s.zpairs = StridePairStats(); }
  TrainingResult r4 = analyse_training(h, "", TrainingConfig());
  CHECK(r4.beach.stride_n == 0 && std::isnan(r4.beach.peak_slope) && r4.beach.last_peak_status == "SIN_PICOS");
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(r4, TrainingConfig()), &v, &err));
  CHECK(v["estado"]["playa"]["pl4b"]["pendiente_g_por_m_s"].type == json::Value::NUL);
  CHECK(v["estado"]["playa"]["ultima_sesion"]["pico_vertical"]["g"].type == json::Value::NUL);
}

EQ_TEST(playa_pl4b, summary_roundtrip_and_options) {
  SessionSummary s = pl_day("X", P0, "ORILLA_FIRME", 14, 2.0);
  s.zpeak.excluded = 2;
  json::Value v; std::string err;
  CHECK(json::parse(training_summary_to_json(s), &v, &err));
  SessionSummary b;
  CHECK(training_summary_from_json(v, &b, &err));
  CHECK(b.zpairs.n == 40 && b.zpeak.n == 40 && b.zpeak.excluded == 2);
  CHECK_NEAR(b.zpairs.sxl, 15.2, 1e-9);
  CHECK_NEAR(b.zpeak.p_mean, 2.0, 1e-12);
  SessionSummary e = pl_day("Y", P0, "ORILLA_FIRME", 14, 2.0);
  e.zpairs = StridePairStats(); e.zpeak = StridePeakStats();
  CHECK(json::parse(training_summary_to_json(e), &v, &err));
  CHECK(!v.has("zancadas_pares") && !v.has("zancadas_pico"));
  // opciones
  TrainingConfig c;
  CHECK(json::parse(R"({"playa":{"pl3_zancadas":false,"pl4_pico_g":false,"pico_cambio_pct":20,"min_zancadas_pico_sesion":30}})", &v, &err));
  CHECK(training_config_from_json(v, &c, &err));
  CHECK(!c.beach.stride_slope && !c.beach.impact_g && c.beach.impact_g_change_pct == 20 && c.beach.min_strides_session_peak == 30);
  TrainingConfig d;
  CHECK(json::parse(R"({"playa":{"pl4_pico_g":1}})", &v, &err));
  CHECK(!training_config_from_json(v, &d, &err));
  CHECK(json::parse(R"({"playa":{"pico_cambio_pct":0}})", &v, &err));
  CHECK(!training_config_from_json(v, &d, &err));
}
