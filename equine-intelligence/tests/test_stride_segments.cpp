// ZT1 (KB 1.50.0, zancada_tramos 1.0.0): longitud de zancada por tramos de ≥ 200 m (completa GN1). Valores de referencia
// calculados a mano sobre trayectorias y ventanas sintéticas (simulación, no validación física).
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/avo_eq_c.h"
#include "avo_eq/engine.h"
#include "avo_eq/json.h"
#include "avo_eq/stride_segments.h"
#include "eq_test.h"
#include "synth.h"

using namespace avoeq;

namespace {

// Recta a v constante, 10 Hz, distancia acumulada exacta; curva de R = 100 m (κ = 0,01, σκ = 0,001) desde t_curve.
GnssResult line(double secs, double v, double t_curve = 1e9) {
  GnssResult g;
  for (int i = 0; i <= (int)std::lround(secs * 10); i++) {
    const double t = i * 0.1;
    g.t.push_back(t); g.speed.push_back(v); g.dist.push_back(v * t);
    g.curvature.push_back(t >= t_curve ? 0.01 : 0.0); g.curvature_sigma.push_back(0.001); g.accel.push_back(0.0);
  }
  return g;
}

FusedWindow win(double t, double f, double v, Gait gait = Gait::CANTER_GALLOP, uint8_t imu = 0) {
  FusedWindow w; w.imu_id = imu; w.t_gnss = t; w.status = "OK"; w.speed = v; w.cadence_hz = f; w.cadence_sigma = 0.02;
  w.stride_length_m = v / f; w.gait = gait;
  return w;
}

// Ventanas cada 2 s en [t0, t1] con cadencia f(t).
void add(FusionResult& F, double t0, double t1, double (*f)(double), double v, Gait gait = Gait::CANTER_GALLOP, uint8_t imu = 0) {
  for (double t = t0; t <= t1 + 1e-9; t += 2.0) F.windows.push_back(win(t, f(t), v, gait, imu));
}
double f2(double) { return 2.0; }
double f15(double) { return 1.5; }
double f_trot(double) { return 1.45; }
double f_ramp(double t) { return 1.9 + 0.2 * (t - 2.0) / 56.0; }   // 1,9 → 2,1 Hz entre t = 2 y t = 58

}  // namespace

// 60 s a 15 m/s, cadencia 2,0 Hz, ventanas en t = 2, 4, …, 58. Cortes a ≥ 200 m: d(16) − d(2) = 210 m → tramos
// [2,16], [16,30], [30,44], [44,58] de 14 s y 210 m; zancadas 2,0 × 14 = 28; L = 210 / 28 = 7,5 m.
// Incertidumbre: e_f = (0,02 / 2,0) / √(14 / 6) = 0,006547; √(0,01² + e_f²) = 0,011952 → ± 0,0896 m.
EQ_TEST(zancada_tramos, zt1_reference_values_straight_gallop) {
  GnssResult g = line(60, 15.0);
  FusionResult F; add(F, 2, 58, f2, 15.0);
  StrideSegmentConfig c; SpeedQualityConfig q;
  StrideSegmentsResult r = analyse_stride_segments(g, F, c, q, 6.0);
  CHECK(r.present && r.runs == 1 && r.discarded_short == 0);
  CHECK(r.segments.size() == 4);
  for (const auto& s : r.segments) {
    CHECK_NEAR(s.duration_s, 14.0, 1e-9);
    CHECK_NEAR(s.distance_m, 210.0, 1e-6);
    CHECK_NEAR(s.strides, 28.0, 1e-9);
    CHECK_NEAR(s.stride_length_m, 7.5, 1e-9);
    CHECK_NEAR(s.cadence_hz, 2.0, 1e-9);
    CHECK_NEAR(s.speed_m_s, 15.0, 1e-9);
    CHECK_NEAR(s.rel_uncertainty, 0.011952, 1e-5);
    CHECK_NEAR(s.uncertainty_m, 0.08964, 1e-4);
    CHECK_NEAR(s.difference_pct, 0.0, 1e-9);
    CHECK(s.geometry.geometry == "RECTA" && s.geometry.confidence == "ALTA");
    CHECK(s.plausibility == "DENTRO" && s.used && s.reason.empty() && s.windows == 8);
  }
  CHECK(r.by_gait.size() == 1 && r.by_gait[0].gait == "GALOPE");
  CHECK(r.by_gait[0].used == 4);
  CHECK_NEAR(r.by_gait[0].distance_m, 840.0, 1e-6);
  CHECK_NEAR(r.by_gait[0].stride_length_median_m, 7.5, 1e-9);
  CHECK(r.text.find("7.50") != std::string::npos || r.text.find("7,50") != std::string::npos);
}

// Cadencia en rampa lineal 1,9 → 2,1 Hz: el trapecio es exacto. Tramo [2,16]: f media (1,9 + 1,95) / 2 = 1,925 Hz,
// n = 1,925 × 14 = 26,95 zancadas, L = 210 / 26,95 = 7,7922 m. La mediana por ventanas (v/f de 8 ventanas, f de 1,9 a
// 1,95) da 15 / 1,925 = 7,7922 m con f mediana 1,925 → diferencia ≈ 0.
EQ_TEST(zancada_tramos, zt1_trapezoid_with_changing_cadence) {
  GnssResult g = line(60, 15.0);
  FusionResult F; add(F, 2, 58, f_ramp, 15.0);
  StrideSegmentsResult r = analyse_stride_segments(g, F, StrideSegmentConfig(), SpeedQualityConfig(), 6.0);
  CHECK(r.segments.size() == 4);
  CHECK_NEAR(r.segments[0].strides, 26.95, 1e-9);
  CHECK_NEAR(r.segments[0].stride_length_m, 210.0 / 26.95, 1e-9);
  CHECK(std::fabs(r.segments[0].difference_pct) < 0.1);
  CHECK(r.segments[3].stride_length_m < r.segments[0].stride_length_m);   // más cadencia a igual velocidad: zancada más corta
}

// Racha de 2 a 50 s (720 m): tramos [2,16], [16,30] y el resto [30,44] + [44,50] (90 m) se une → [30,50] de 300 m.
EQ_TEST(zancada_tramos, zt1_short_remainder_merged_into_last) {
  GnssResult g = line(60, 15.0);
  FusionResult F; add(F, 2, 50, f2, 15.0);
  StrideSegmentsResult r = analyse_stride_segments(g, F, StrideSegmentConfig(), SpeedQualityConfig(), 6.0);
  CHECK(r.segments.size() == 3);
  CHECK_NEAR(r.segments[2].t0, 30.0, 1e-9);
  CHECK_NEAR(r.segments[2].t1, 50.0, 1e-9);
  CHECK_NEAR(r.segments[2].distance_m, 300.0, 1e-6);
  CHECK_NEAR(r.segments[2].stride_length_m, 7.5, 1e-9);
  // distancia mínima configurable: con 100 m y ventanas cada 2 s los cortes caen cada 8 s (120 m)
  StrideSegmentConfig c100; c100.min_distance_m = 100;
  StrideSegmentsResult r2 = analyse_stride_segments(g, F, c100, SpeedQualityConfig(), 6.0);
  CHECK(r2.segments.size() == 6);   // 48 s / 8 s = 6 tramos de 120 m
  CHECK_NEAR(r2.segments[0].distance_m, 120.0, 1e-6);
}

// Sin datos: sin ventanas, racha corta (< 200 m), desactivado, paso o ventanas no OK.
EQ_TEST(zancada_tramos, zt1_no_data_cases) {
  GnssResult g = line(60, 15.0);
  FusionResult empty;
  StrideSegmentsResult r0 = analyse_stride_segments(g, empty, StrideSegmentConfig(), SpeedQualityConfig(), 6.0);
  CHECK(!r0.present && !r0.reason.empty());
  FusionResult F; add(F, 2, 14, f2, 15.0);   // 180 m
  StrideSegmentsResult r1 = analyse_stride_segments(g, F, StrideSegmentConfig(), SpeedQualityConfig(), 6.0);
  CHECK(!r1.present && r1.discarded_short == 1 && r1.segments.empty());
  StrideSegmentConfig off; off.enabled = false;
  CHECK(!analyse_stride_segments(g, F, off, SpeedQualityConfig(), 6.0).present);
  FusionResult W; add(W, 2, 58, f2, 1.5, Gait::WALK);
  CHECK(!analyse_stride_segments(g, W, StrideSegmentConfig(), SpeedQualityConfig(), 6.0).present);
  FusionResult N; add(N, 2, 58, f2, 15.0); for (auto& w : N.windows) w.status = "SIN_SINCRONIA";
  CHECK(!analyse_stride_segments(g, N, StrideSegmentConfig(), SpeedQualityConfig(), 6.0).present);
  std::string js = stride_segments_json(r1, StrideSegmentConfig());
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  CHECK(!v["presente"].boolean(true) && v["regla"].str() == "ZT1" && !v["motivo"].str().empty());
  CHECK(v["parametros"]["rango_plausible_etiqueta"].str() == "E" && v["parametros"]["distancia_min_etiqueta"].str() == "I");
  CHECK(!v["parametros"]["calibrado"].boolean(true));
}

// Curva desde t = 30 s: los tramos [30,44] y [44,58] quedan CURVA/REDUCIDA y no entran en el resumen salvo con la opción.
EQ_TEST(zancada_tramos, zt1_reduced_confidence_in_curve) {
  GnssResult g = line(60, 15.0, 30.0);
  FusionResult F; add(F, 2, 58, f2, 15.0);
  StrideSegmentsResult r = analyse_stride_segments(g, F, StrideSegmentConfig(), SpeedQualityConfig(), 6.0);
  CHECK(r.segments.size() == 4 && r.reduced == 2);
  CHECK(r.segments[0].used && r.segments[1].used && !r.segments[2].used && !r.segments[3].used);
  CHECK(r.segments[3].geometry.geometry == "CURVA");
  CHECK(r.by_gait[0].segments == 4 && r.by_gait[0].used == 2);
  CHECK_NEAR(r.by_gait[0].distance_m, 420.0, 1e-6);
  StrideSegmentConfig inc; inc.include_reduced = true;
  StrideSegmentsResult r2 = analyse_stride_segments(g, F, inc, SpeedQualityConfig(), 6.0);
  CHECK(r2.by_gait[0].used == 4 && r2.reduced == 0);
}

// Plausibilidad [E]: a 15 m/s con 1,5 Hz → L = 10 m > 9,2 m → FUERA_DE_RANGO y fuera del resumen. Al trote (3,5 m/s,
// 1,45 Hz → 2,414 m) el rango no se aplica (null).
EQ_TEST(zancada_tramos, zt1_plausibility_range) {
  GnssResult g = line(60, 15.0);
  FusionResult F; add(F, 2, 30, f15, 15.0);
  StrideSegmentsResult r = analyse_stride_segments(g, F, StrideSegmentConfig(), SpeedQualityConfig(), 6.0);
  CHECK(r.segments.size() == 2 && r.out_of_range == 2);
  CHECK(r.segments[0].plausibility == "FUERA_DE_RANGO" && !r.segments[0].used);
  CHECK(r.by_gait[0].used == 0 && std::isnan(r.by_gait[0].stride_length_median_m));
  GnssResult gt = line(200, 3.5);
  FusionResult T; add(T, 2, 180, f_trot, 3.5, Gait::TROT);
  StrideSegmentsResult rt = analyse_stride_segments(gt, T, StrideSegmentConfig(), SpeedQualityConfig(), 6.0);
  CHECK(rt.present && rt.by_gait.size() == 1 && rt.by_gait[0].gait == "TROTE");
  CHECK(rt.segments[0].plausibility.empty() && rt.segments[0].used);
  CHECK_NEAR(rt.by_gait[0].stride_length_median_m, 3.5 / 1.45, 1e-9);
}

// Las rachas se cortan por hueco > 3 s y por cambio de aire; con dos IMU se usa la que tiene más ventanas.
EQ_TEST(zancada_tramos, zt1_runs_split_by_gap_gait_and_imu_choice) {
  GnssResult g = line(120, 15.0);
  FusionResult F; add(F, 2, 30, f2, 15.0); add(F, 36, 64, f2, 15.0);   // hueco de 6 s
  StrideSegmentsResult r = analyse_stride_segments(g, F, StrideSegmentConfig(), SpeedQualityConfig(), 6.0);
  CHECK(r.runs == 2 && r.segments.size() == 4);
  CHECK_NEAR(r.segments[2].t0, 36.0, 1e-9);
  FusionResult G; add(G, 2, 30, f2, 15.0); add(G, 32, 60, f2, 15.0, Gait::TROT);
  StrideSegmentsResult rg = analyse_stride_segments(g, G, StrideSegmentConfig(), SpeedQualityConfig(), 6.0);
  CHECK(rg.runs == 2 && rg.by_gait.size() == 2);
  FusionResult M; add(M, 2, 30, f15, 15.0, Gait::CANTER_GALLOP, 1); add(M, 2, 58, f2, 15.0, Gait::CANTER_GALLOP, 0);
  StrideSegmentsResult rm = analyse_stride_segments(g, M, StrideSegmentConfig(), SpeedQualityConfig(), 6.0);
  CHECK(rm.segments.size() == 4 && rm.out_of_range == 0);
}

// Contraste STRIDE_V2: zancadas marcadas de 0,5 s (2,0 Hz) que cubren todo el tramo [2,16] → 28 zancadas, L = 7,5 m,
// diferencia 0 %. Si las marcas fueran de 0,52 s (1,923 Hz) → n = 14 / 0,52 = 26,92, L_marcas = 7,8 m → −3,85 %.
// Con marcas solo en la primera mitad (cobertura 0,5 < 0,9) no hay contraste.
EQ_TEST(zancada_tramos, zt1_contrast_with_imu_marks) {
  GnssResult g = line(60, 15.0);
  FusionResult F; add(F, 2, 58, f2, 15.0);
  auto marks = [](double t0, double t1, double dur) {
    std::vector<Stride> m;
    for (double t = t0; t + dur <= t1 + 1e-9; t += dur) { Stride s; s.t0 = t; s.t1 = t + dur; s.duration_s = dur; m.push_back(s); }
    return m;
  };
  std::vector<Stride> m1 = marks(0, 60, 0.5);
  StrideSegmentsResult r = analyse_stride_segments(g, F, StrideSegmentConfig(), SpeedQualityConfig(), 6.0, &m1);
  CHECK_NEAR(r.segments[0].marks_coverage, 1.0, 1e-9);
  CHECK_NEAR(r.segments[0].marks_strides, 28.0, 1e-9);
  CHECK_NEAR(r.segments[0].marks_length_m, 7.5, 1e-9);
  CHECK_NEAR(r.segments[0].marks_difference_pct, 0.0, 1e-9);
  CHECK(r.by_gait[0].marks_segments == 4);
  std::vector<Stride> m2 = marks(0, 60, 0.52);
  StrideSegmentsResult r2 = analyse_stride_segments(g, F, StrideSegmentConfig(), SpeedQualityConfig(), 6.0, &m2);
  CHECK_NEAR(r2.segments[0].marks_strides, 14.0 / 0.52, 1e-6);
  CHECK_NEAR(r2.segments[0].marks_difference_pct, (7.5 - 210.0 / (14.0 / 0.52)) / (210.0 / (14.0 / 0.52)) * 100.0, 1e-6);
  CHECK(r2.segments[0].marks_difference_pct < -3.8 && r2.segments[0].marks_difference_pct > -3.9);
  std::vector<Stride> m3 = marks(2, 9, 0.5);
  StrideSegmentsResult r3 = analyse_stride_segments(g, F, StrideSegmentConfig(), SpeedQualityConfig(), 6.0, &m3);
  CHECK_NEAR(r3.segments[0].marks_coverage, 0.5, 1e-9);
  CHECK(std::isnan(r3.segments[0].marks_length_m) && r3.by_gait[0].marks_segments == 0);
  CHECK(std::isnan(r.segments[0].marks_coverage) == false);
  StrideSegmentsResult r0 = analyse_stride_segments(g, F, StrideSegmentConfig(), SpeedQualityConfig(), 6.0);
  CHECK(std::isnan(r0.segments[0].marks_coverage));
  json::Value v; std::string err;
  CHECK(json::parse(stride_segments_json(r2, StrideSegmentConfig()), &v, &err));
  CHECK(v["tramos"].a.size() == 4 && v["tramos"].a[0]["marcas"]["cobertura"].num(0) > 0.99);
  CHECK(v["por_aire"].a[0]["contraste_marcas"]["tramos"].num(0) == 4);
}

EQ_TEST(zancada_tramos, zt1_distance_interpolation) {
  GnssResult g = line(10, 10.0);
  CHECK_NEAR(distance_at(g, 2.0), 20.0, 1e-9);
  CHECK_NEAR(distance_at(g, 2.05), 20.5, 1e-9);
  CHECK(std::isnan(distance_at(g, -1.0)) && std::isnan(distance_at(g, 11.0)));
  g.dist[21] = NAN;   // época sin distancia: se interpola entre vecinas
  CHECK_NEAR(distance_at(g, 2.1), 21.0, 1e-9);
}

// Motor completo: 120 s al trote a 3,5 m/s con cadencia 1,45 Hz → tramos de ≥ 200 m con L ≈ 2,414 m (± 2 %).
namespace {
double f_trot_all(double) { return 1.45; }
}  // namespace
EQ_TEST(zancada_tramos, zt1_engine_block_and_options) {
  Session s;
  s.gnss = synth::track({{130, 3.5, 0}}, 8, nullptr);
  synth::ImuSpec sp;
  s.imu = synth::imu(125, f_trot_all, sp);
  EngineConfig c;
  Analysis a = analyse(s, c);
  REPORT("ZT1 motor: presente=%d tramos=%zu motivo=%s\n", a.stride_segments.present ? 1 : 0, a.stride_segments.segments.size(), a.stride_segments.reason.c_str());
  CHECK(a.stride_segments.present);
  if (a.stride_segments.present) {
    CHECK(!a.stride_segments.by_gait.empty() && a.stride_segments.by_gait[0].gait == "TROTE");
    const double L = a.stride_segments.by_gait[0].stride_length_median_m;
    REPORT("ZT1 motor: L = %.4f m (verdad 2,4138 m)\n", L);
    CHECK(std::fabs(L - 3.5 / 1.45) / (3.5 / 1.45) < 0.02);
  }
  json::Value v; std::string err;
  CHECK(json::parse(to_json(a, s, c), &v, &err));
  CHECK(v["zancada_tramos"]["version"].str() == STRIDE_SEGMENTS_VERSION);
  EngineConfig c2; c2.stride_segments.min_distance_m = 150;
  CHECK(params_hash(c) != params_hash(c2));
}
