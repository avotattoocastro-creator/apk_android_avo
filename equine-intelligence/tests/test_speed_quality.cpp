// GN1 (KB 1.38.0, calidad de la velocidad GNSS 1.0.0): clasificación por época, geometría de tramos, mesetas de la V200
// y comparables del último 200 m. Valores de referencia calculados a mano sobre trayectorias sintéticas (simulación, no
// validación física).
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/cardio.h"
#include "avo_eq/engine.h"
#include "avo_eq/json.h"
#include "avo_eq/speed_quality.h"
#include "avo_eq/training.h"
#include "eq_test.h"
#include "synth.h"

using namespace avoeq;

namespace {

// 20 s a 10 Hz y 10 m/s: recta los 10 primeros segundos y curva de R = 100 m (κ = 0,01 1/m, σκ = 0,001) los 10 últimos.
// Distancia 1 m por época; dos parciales de 100 m: [0, 10] recto y [10, 20] en curva.
GnssResult half_curve(double accel_after = 0.0) {
  GnssResult g;
  for (int i = 0; i <= 200; i++) {
    double t = i * 0.1;
    g.t.push_back(t); g.speed.push_back(10.0); g.dist.push_back(10.0 * t);
    bool curve = i >= 100;
    g.curvature.push_back(curve ? 0.01 : 0.0); g.curvature_sigma.push_back(0.001);
    g.accel.push_back(t >= 15.0 ? accel_after : 0.0);
  }
  g.splits.push_back({0, 100, 0.0, 10.0, 10.0});
  g.splits.push_back({100, 200, 10.0, 20.0, 10.0});
  return g;
}

}  // namespace

EQ_TEST(calidad_velocidad, gn1_epoch_flags_thresholds) {
  SpeedQualityConfig c;
  CHECK(speed_quality_flags(15, 1.0 / 150, 0.001, 0, c) == SQ_CURVE);         // R 150 m < 200 y κ ≥ 2σ
  CHECK(speed_quality_flags(15, -1.0 / 150, 0.001, 0, c) == SQ_CURVE);        // el signo (izquierda) no importa
  CHECK(speed_quality_flags(15, 1.0 / 250, 0.0001, 0, c) == 0);               // R 250 m: recta
  CHECK(speed_quality_flags(15, 1.0 / 200, 0.0, 0, c) == SQ_CURVE);           // justo en el umbral (≥)
  CHECK(speed_quality_flags(15, 0.006, 0.004, 0, c) == 0);                    // κ < 2σκ: giro no significativo
  CHECK(speed_quality_flags(15, NAN, NAN, 0.5, c) == SQ_ACCEL);               // |a| = 0,5 m/s² (≥)
  CHECK(speed_quality_flags(15, NAN, NAN, -0.8, c) == SQ_ACCEL);              // frenada
  CHECK(speed_quality_flags(15, NAN, NAN, 0.49, c) == 0);
  CHECK(speed_quality_flags(15, 0.01, 0.001, 1.0, c) == (SQ_CURVE | SQ_ACCEL));
  CHECK(speed_quality_flags(NAN, 0.01, 0.001, 1.0, c) == 0);                  // sin velocidad: sin clasificar
  SpeedQualityConfig c2; c2.radius_max_m = 120; c2.accel_max_m_s2 = 1.0;     // umbrales configurables
  CHECK(speed_quality_flags(15, 1.0 / 150, 0.001, 0.8, c2) == 0);
}

// [0, 20]: 100 m rectos + 100 m en curva → fracción en curva 0,5 → MIXTA y confianza REDUCIDA; radio mínimo 100 m.
EQ_TEST(calidad_velocidad, gn1_segment_geometry_by_distance) {
  GnssResult g = half_curve();
  SegmentGeometry all = segment_geometry(g, 0, 20);
  CHECK(all.present);
  CHECK_NEAR(all.distance_m, 200.0, 1e-6);
  CHECK_NEAR(all.curve_fraction, 0.5, 1e-9);
  CHECK(all.geometry == "MIXTA" && all.confidence == "REDUCIDA");
  CHECK_NEAR(all.radius_min_m, 100.0, 1e-9);
  SegmentGeometry a = segment_geometry(g, 0, 10);
  CHECK(a.geometry == "RECTA" && a.confidence == "ALTA");
  CHECK_NEAR(a.curve_fraction, 0.0, 1e-12);
  CHECK(std::isnan(a.radius_min_m));
  SegmentGeometry b = segment_geometry(g, 12, 20);
  CHECK(b.geometry == "CURVA");
  CHECK_NEAR(b.curve_fraction, 1.0, 1e-12);
  // 15 % del tramo en curva (< 20 %): sigue siendo RECTA; 85 % (≥ 80 %): CURVA
  SegmentGeometry c = segment_geometry(g, 0, 11.765);   // 100 m rectos + 17,65 m de curva → 0,15
  CHECK(c.geometry == "RECTA");
  CHECK_NEAR(c.curve_fraction, 17.65 / 117.65, 1e-3);
  // sin épocas o tramo vacío
  CHECK(!segment_geometry(g, 30, 40).present);
  CHECK(!segment_geometry(g, 5, 5).present);
  CHECK(!segment_geometry(GnssResult(), 0, 10).present);
}

// Sesión: 20 s en movimiento, 10 s en curva y 5 s con |a| = 0,6 m/s² dentro de la curva → baja confianza 10 s (0,5).
EQ_TEST(calidad_velocidad, gn1_session_summary_and_splits) {
  GnssResult g = half_curve(0.6);
  SpeedQualityResult r = analyse_speed_quality(g);
  CHECK(r.present);
  CHECK_NEAR(r.moving_s, 20.1, 1e-6);        // 201 épocas × 0,1 s
  CHECK_NEAR(r.curve_s, 10.1, 1e-6);
  CHECK_NEAR(r.accel_s, 5.1, 1e-6);
  CHECK_NEAR(r.low_s, 10.1, 1e-6);
  CHECK_NEAR(r.low_fraction, 10.1 / 20.1, 1e-9);
  CHECK_NEAR(r.v_fast_m_s, 7.0, 1e-9);       // 70 % de 10 m/s
  CHECK_NEAR(r.fast_low_fraction, 10.1 / 20.1, 1e-9);
  CHECK(r.splits.size() == 2 && r.splits_straight == 1 && r.splits_curve == 1 && r.splits_mixed == 0);
  CHECK(r.low.size() == g.t.size() && r.low[50] == 0 && r.low[150] == 1);
  CHECK(r.flags[170] == (SQ_CURVE | SQ_ACCEL));
  CHECK_NEAR(low_confidence_fraction(g.t, r.low, 0, 9.95), 0.0, 1e-12);
  CHECK_NEAR(low_confidence_fraction(g.t, r.low, 10, 20), 1.0, 1e-12);
  CHECK(std::isnan(low_confidence_fraction(g.t, r.low, 50, 60)));
  // JSON: bloque INFO sin calibrar, con etiquetas
  std::string js = speed_quality_json(r, SpeedQualityConfig());
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  CHECK(v["regla"].str() == "GN1" && v["nivel"].str() == "INFO");
  CHECK(v["parametros"]["calibrado"].boolean(true) == false);
  CHECK(v["parametros"]["aceleracion_max_etiqueta"].str() == "I");
  CHECK(v["parciales"]["lista"].a.size() == 2);
  CHECK(v["parciales"]["lista"][1]["geometria"].str() == "CURVA");
  CHECK(v["v200"]["cruce_baja_confianza"].is_null());
}

EQ_TEST(calidad_velocidad, gn1_no_data_cases) {
  CHECK(!analyse_speed_quality(GnssResult()).present);
  GnssResult slow = half_curve();
  for (auto& v : slow.speed) v = 1.0;                                        // parado o al paso
  SpeedQualityResult r = analyse_speed_quality(slow);
  CHECK(!r.present);
  std::string js = speed_quality_json(r, SpeedQualityConfig());
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err) && v["presente"].boolean(true) == false && v["motivo"].str() != "");
  SpeedQualityConfig off; off.enabled = false;
  CHECK(!analyse_speed_quality(half_curve(), off).present);
}

// Mesetas de 4, 8, 11 y 16 m/s (CF1 desactivada): 4 mesetas; la de 11 m/s (160–220 s) cae en curva. Por defecto solo se
// marca (misma V200); con excluir_mesetas_v200 queda fuera (3 puntos).
EQ_TEST(calidad_velocidad, gn1_v200_plateaus_marked_or_excluded) {
  std::vector<double> gt, gv;
  auto v_at = [](double x) { return x < 100 ? 4.0 : x < 160 ? 8.0 : x < 220 ? 11.0 : x < 260 ? 16.0 : 1.5; };
  for (double x = 0; x <= 600; x += 0.1) { gt.push_back(x); gv.push_back(v_at(x)); }
  std::vector<uint8_t> low(gt.size(), 0);
  for (size_t i = 0; i < gt.size(); i++) if (gt[i] >= 160 && gt[i] < 220) low[i] = 1;
  std::vector<EcgBeat> b; double t = 0;
  while (t < 600) { t += 60.0 / (60.0 + 9.0 * v_at(t)); EcgBeat e; e.t = t; b.push_back(e); }
  CardioConfig c; c.cf1_enabled = false;
  CardioResult r0; analyse_rr(b, gt, gv, {}, 0, 600, c, &r0);
  CardioResult r1; analyse_rr(b, gt, gv, {}, 0, 600, c, &r1, &low, 0.5, false);
  CardioResult r2; analyse_rr(b, gt, gv, {}, 0, 600, c, &r2, &low, 0.5, true);
  CHECK(r0.v200_regression.points == 4);
  CHECK(r0.gn1_plateaus == 4 && r0.gn1_plateaus_low == 0 && r0.gn1_cross_low == -1);   // sin máscara
  CHECK(r1.v200_regression.points == 4 && r1.gn1_plateaus_low == 1 && r1.gn1_plateaus_excluded == 0);
  CHECK(r2.v200_regression.points == 3 && r2.gn1_plateaus_low == 1 && r2.gn1_plateaus_excluded == 1);
  if (std::isfinite(r0.v200_regression.slope)) CHECK_NEAR(r1.v200_regression.slope, r0.v200_regression.slope, 1e-12);
  // máscara de otro tamaño: se ignora
  std::vector<uint8_t> bad(10, 1);
  CardioResult r3; analyse_rr(b, gt, gv, {}, 0, 600, c, &r3, &bad, 0.5, true);
  CHECK(r3.v200_regression.points == 4 && r3.gn1_plateaus_low == 0);
}

// VF2/VF3 con GN1: el último 200 m de S5 es RECTA; S0 lo hizo en CURVA → fuera del par del 200 m (n 4); los resúmenes
// sin geometría siguen contando. Par V_ULTIMOS_200M = mediana {15,3, 15,6, 15,15, 15,45} = 15,375; FS600 sigue con n 5.
EQ_TEST(calidad_velocidad, gn1_final_speed_same_geometry) {
  const long D0 = 20500;
  std::vector<SessionSummary> h;
  const double v2[5] = {15.0, 15.3, 15.6, 15.15, 15.45};
  for (int i = 0; i < 6; i++) {
    SessionSummary s;
    s.id = "S" + std::to_string(i); s.horse = "LUNA"; s.date_utc = training_day_text(D0 + 3 * i) + "T09:00:00Z";
    s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480;
    s.moving_s = 1980; s.distance_m = 8000; s.surface = "ARENA";
    s.race.present = true; s.race.vf_dist_m = 1200; s.race.vf_v_mean = 15.0;
    s.race.vf_v_last_200 = i < 5 ? v2[i] : 14.25; s.race.vf_v_last_600 = 15.0;
    h.push_back(s);
  }
  h[0].race.vf_geom_200 = "CURVA"; h[5].race.vf_geom_200 = "RECTA"; h[2].race.vf_geom_200 = "RECTA";
  TrainingConfig c;
  TrainingResult r = analyse_training(h, training_day_text(D0 + 15), c);
  const FinalSpeedStatus& f = r.fs;
  CHECK(f.available && f.geom200 == "RECTA" && f.geom_excluded == 1);
  const FsPar* v = nullptr; const FsPar* p600 = nullptr;
  for (const auto& p : f.pars) { if (p.metric == "V_ULTIMOS_200M") v = &p; if (p.metric == "FS_600_PCT") p600 = &p; }
  CHECK(v && v->n == 4);
  if (v) CHECK_NEAR(v->par, 15.375, 1e-9);
  CHECK(p600 && p600->n == 5);
  bool note = false; for (const auto& n : f.notes) if (n.find("GN1") != std::string::npos) note = true;
  CHECK(note);
  // la opción misma_geometria_200m = false vuelve al comportamiento anterior (n 5)
  TrainingConfig c2; c2.fs.same_geometry_200 = false;
  TrainingResult r2 = analyse_training(h, training_day_text(D0 + 15), c2);
  for (const auto& p : r2.fs.pars) if (p.metric == "V_ULTIMOS_200M") CHECK(p.n == 5);
  CHECK(r2.fs.geom_excluded == 0);
  std::string js = training_final_speed_json(f, c);
  json::Value jv; std::string err;
  CHECK(json::parse(js, &jv, &err));
  CHECK(jv["ultima"]["geometria_ultimos_200m"].str() == "RECTA" && jv["ultima"]["excluidas_por_geometria"].num(-1) == 1);
  CHECK(jv["parametros"]["misma_geometria_200m"].boolean(false));
}

// Sesión completa del motor: recta y curva cerrada (R 20 m a 4 m/s) → bloque calidad_velocidad presente con tiempo en
// curva y geometría de los parciales; parámetros en el hash.
namespace {
double v4(double) { return 4.0; }
double w_course(double t) { return t < 30 ? 0.0 : t < 30 + synth::PI * 20 / 4 ? 4.0 / 20 : 0.0; }
}  // namespace
EQ_TEST(calidad_velocidad, gn1_engine_block) {
  Session s; s.gnss = synth::track_fn(70, 10, v4, w_course, 0.02);
  EngineConfig c;
  Analysis a = analyse(s, c);
  CHECK(a.speed_quality.present);
  CHECK(a.speed_quality.curve_s > 10 && a.speed_quality.curve_s < 22);     // media vuelta de R 20 m a 4 m/s = 15,7 s
  CHECK(!a.speed_quality.splits.empty() &&
        a.speed_quality.splits_straight + a.speed_quality.splits_curve + a.speed_quality.splits_mixed == (int)a.speed_quality.splits.size());
  std::string js = to_json(a, s, c);
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  CHECK(v["calidad_velocidad"]["presente"].boolean(false));
  CHECK(v["calidad_velocidad"]["en_curva_s"].num(0) > 10);
  EngineConfig c2; c2.racing.speed_quality.accel_max_m_s2 = 0.8;
  CHECK(params_hash(c) != params_hash(c2));
}
