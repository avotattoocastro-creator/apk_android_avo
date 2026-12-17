// RI1 (KB 1.53.0, relleno_imu 1.0.0): relleno de huecos cortos de la velocidad GNSS con la cadencia de la cincha.
// Valores de referencia calculados a mano sobre trayectorias y ventanas sintéticas (simulación, no validación física).
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/engine.h"
#include "avo_eq/imu_gap_fill.h"
#include "avo_eq/json.h"
#include "eq_test.h"
#include "synth.h"

using namespace avoeq;

namespace {

// Recta a 10 Hz con velocidad v(t) a trozos (v0 hasta t_gap0, v1 desde t_gap1); épocas en (t_gap0, t_gap1) NO utilizables.
// La distancia acumulada no puentea el hueco (igual que gnss.cpp).
GnssResult track(double secs, double v0, double v1, double t_gap0, double t_gap1) {
  GnssResult g;
  auto pos = [&](double t) {
    if (t <= t_gap0) return v0 * t;
    if (t <= t_gap1) return v0 * t_gap0 + 0.5 * (v0 + v1) * (t - t_gap0);
    return v0 * t_gap0 + 0.5 * (v0 + v1) * (t_gap1 - t_gap0) + v1 * (t - t_gap1);
  };
  double d = 0, xprev = 0; bool prev_ok = false;
  for (int i = 0; i <= (int)std::lround(secs * 10); i++) {
    const double t = i * 0.1, x = pos(t);
    const bool ok = !(t > t_gap0 + 1e-9 && t < t_gap1 - 1e-9);
    const double v = t <= t_gap0 + 1e-9 ? v0 : v1;
    if (ok && prev_ok) d += x - xprev;
    g.t.push_back(t); g.speed.push_back(ok ? v : NAN); g.usable.push_back(ok ? 1 : 0);
    g.x_e.push_back(ok ? x : NAN); g.y_n.push_back(ok ? 0.0 : NAN); g.dist.push_back(d);
    if (ok) { xprev = x; prev_ok = true; } else prev_ok = false;
  }
  return g;
}

FusedWindow win(double t, double f, Gait gait, const char* status = "OK") {
  FusedWindow w; w.t_gnss = t; w.status = status; w.cadence_hz = f; w.cadence_sigma = 0.02; w.gait = gait;
  return w;
}

// Ventanas en t = t0, t0 + 2, … ≤ t1 con cadencia f(t) y aire gait(t).
FusionResult windows(double t0, double t1, double (*f)(double), Gait (*gait)(double)) {
  FusionResult F;
  for (double t = t0; t <= t1 + 1e-9; t += 2.0) F.windows.push_back(win(t, f(t), gait(t)));
  return F;
}
double f2(double) { return 2.0; }
double f15(double) { return 1.5; }
double f_bump(double t) { return std::fabs(t - 21.0) < 1e-9 ? 2.2 : 2.1; }
double f_step(double t) { return t < 20 ? 2.0 : t > 22 ? 2.4 : 2.2; }
Gait gallop(double) { return Gait::CANTER_GALLOP; }
Gait trot(double) { return Gait::TROT; }
Gait mixed(double t) { return t < 21 ? Gait::TROT : Gait::CANTER_GALLOP; }

}  // namespace

// Galope a 15 m/s y 2,0 Hz (L = 7,5 m), hueco de 2 s (20 → 22 s): d = 2 · 2 · 7,5 = 30 m, 4 zancadas;
// incertidumbre √(0,01² + 0 + (0,02/2)²) = 0,014142 → 0,4243 m. Distancia GNSS 40 · 15 − 30 = 570 m; con relleno 600 m (+5,263 %).
EQ_TEST(relleno_imu, ri1_reference_values_constant_gallop) {
  GnssResult g = track(40, 15.0, 15.0, 20.0, 22.0);
  FusionResult F = windows(0, 40, f2, gallop);
  ImuGapFillResult r = analyse_imu_gap_fill(g, F, ImuGapFillConfig());
  CHECK(r.present && r.detected == 1 && r.filled == 1);
  if (r.gaps.size() == 1) {
    const auto& h = r.gaps[0];
    CHECK(h.filled && h.state == "RELLENADO" && h.reason.empty() && h.gait == "GALOPE");
    CHECK_NEAR(h.duration_s, 2.0, 1e-9);
    CHECK_NEAR(h.l0, 7.5, 1e-9); CHECK_NEAR(h.l1, 7.5, 1e-9);
    CHECK_NEAR(h.distance_imu_m, 30.0, 1e-6);
    CHECK_NEAR(h.distance_linear_m, 30.0, 1e-9);
    CHECK_NEAR(h.chord_m, 30.0, 1e-6);
    CHECK_NEAR(h.strides, 4.0, 1e-9);
    CHECK_NEAR(h.speed_imu_m_s, 15.0, 1e-6);
    CHECK_NEAR(h.imu_vs_linear_pct, 0.0, 1e-6);
    CHECK_NEAR(h.rel_uncertainty, 0.0141421, 1e-6);
    CHECK_NEAR(h.uncertainty_m, 0.424264, 1e-5);
  }
  CHECK_NEAR(r.gnss_distance_m, 570.0, 1e-6);
  CHECK_NEAR(r.filled_distance_m, 30.0, 1e-6);
  CHECK_NEAR(r.distance_with_fill_m, 600.0, 1e-6);
  CHECK_NEAR(r.added_pct, 30.0 / 570.0 * 100.0, 1e-6);
  CHECK_NEAR(r.filled_time_s, 2.0, 1e-9);
  json::Value v; std::string err;
  CHECK(json::parse(imu_gap_fill_json(r, ImuGapFillConfig()), &v, &err));
  CHECK(v["presente"].boolean(false) && v["regla"].str() == "RI1" && v["version"].str() == IMU_GAP_FILL_VERSION);
  CHECK(v["huecos"].num() == 1 && v["rellenados"].num() == 1 && !v["aplicado"].boolean(true) && v["nivel"].str() == "INFO");
  CHECK(v["parametros"]["etiqueta"].str() == "I" && v["parametros"]["rango_plausible_etiqueta"].str() == "E" && !v["parametros"]["calibrado"].boolean(true));
  CHECK(v["tramos"].a.size() == 1 && v["tramos"].a[0]["estado"].str() == "RELLENADO" && v["tramos"].a[0]["motivo"].is_null());
  CHECK_NEAR(v["distancia_con_relleno_m"].num(), 600.0, 1e-9);
}

// Cadencia que sube dentro del hueco (ventanas cada 2 s en impares: 2,1 Hz salvo 2,2 Hz en t = 21): f = 2,15 Hz en los dos
// bordes → L = 15 / 2,15; ∫f = 2 · 2,175 = 4,35 zancadas; d = 4,35 · 15 / 2,15 = 30,349 m frente a 30 m lineales (+1,163 %).
EQ_TEST(relleno_imu, ri1_changing_cadence_inside_gap) {
  GnssResult g = track(40, 15.0, 15.0, 20.0, 22.0);
  FusionResult F = windows(1, 39, f_bump, gallop);
  ImuGapFillConfig c; c.edge_window_s = 0;   // solo la época del borde
  ImuGapFillResult r = analyse_imu_gap_fill(g, F, c);
  CHECK(r.filled == 1);
  if (r.gaps.size() == 1) {
    const auto& h = r.gaps[0];
    CHECK_NEAR(h.f0, 2.15, 1e-9); CHECK_NEAR(h.f1, 2.15, 1e-9);
    CHECK_NEAR(h.l0, 15.0 / 2.15, 1e-9);
    CHECK_NEAR(h.strides, 4.35, 1e-9);
    CHECK_NEAR(h.distance_imu_m, 4.35 * 15.0 / 2.15, 1e-6);
    CHECK_NEAR(h.imu_vs_linear_pct, (4.35 * 15.0 / 2.15 - 30.0) / 30.0 * 100.0, 1e-6);
  }
}

EQ_TEST(relleno_imu, ri1_not_filled_cases) {
  FusionResult G = windows(0, 40, f2, gallop);
  // hueco de 5 s > 3 s
  ImuGapFillResult r1 = analyse_imu_gap_fill(track(40, 15.0, 15.0, 20.0, 25.0), G, ImuGapFillConfig());
  CHECK(r1.detected == 1 && r1.filled == 0 && r1.too_long == 1 && !r1.gaps[0].reason.empty() && r1.gaps[0].state == "NO_RELLENADO");
  CHECK_NEAR(r1.distance_with_fill_m, r1.gnss_distance_m, 1e-9);
  CHECK_NEAR(r1.gaps[0].chord_m, 75.0, 1e-6);   // la cuerda se informa aunque no se rellene
  // con la opción de 6 s sí se rellena: 5 · 15 = 75 m
  ImuGapFillConfig c6; c6.max_gap_s = 6;
  ImuGapFillResult r1b = analyse_imu_gap_fill(track(40, 15.0, 15.0, 20.0, 25.0), G, c6);
  CHECK(r1b.filled == 1); CHECK_NEAR(r1b.filled_distance_m, 75.0, 1e-6);
  // salto de velocidad 14 → 15,5 m/s (Δv 1,5 > 1 m/s)
  ImuGapFillResult r2 = analyse_imu_gap_fill(track(40, 14.0, 15.5, 20.0, 22.0), G, ImuGapFillConfig());
  CHECK(r2.filled == 0 && r2.unstable == 1);
  // 14 → 14,6 m/s: Δv 0,6 ≤ min(1; 1,43), a = 0,3 m/s², ΔL/L = 4,2 % ≤ 5 % → se rellena; d = 2 · 2 · (7,0 + 7,3)/2 = 28,6 m
  ImuGapFillConfig c0; c0.edge_window_s = 0;
  ImuGapFillResult r2b = analyse_imu_gap_fill(track(40, 14.0, 14.6, 20.0, 22.0), G, c0);
  CHECK(r2b.filled == 1); CHECK_NEAR(r2b.filled_distance_m, 28.6, 1e-6);
  if (r2b.filled == 1) CHECK_NEAR(r2b.gaps[0].rel_uncertainty, std::sqrt(0.01 * 0.01 + std::pow(0.3 / (2 * 7.15), 2) + 0.01 * 0.01), 1e-6);
  // parado (2 m/s < 3 m/s)
  ImuGapFillResult r3 = analyse_imu_gap_fill(track(40, 2.0, 2.0, 20.0, 22.0), windows(0, 40, f15, trot), ImuGapFillConfig());
  CHECK(r3.filled == 0 && r3.not_moving == 1);
  // sin cincha
  ImuGapFillResult r4 = analyse_imu_gap_fill(track(40, 15.0, 15.0, 20.0, 22.0), FusionResult(), ImuGapFillConfig());
  CHECK(r4.present && r4.filled == 0 && r4.no_cadence == 1);
  // ventanas sin sincronía: no cuentan como cadencia
  FusionResult N = G; for (auto& w : N.windows) w.status = "SIN_SINCRONIA";
  CHECK(analyse_imu_gap_fill(track(40, 15.0, 15.0, 20.0, 22.0), N, ImuGapFillConfig()).no_cadence == 1);
  // aire distinto en los bordes (trote antes, galope después)
  ImuGapFillResult r5 = analyse_imu_gap_fill(track(40, 4.0, 4.0, 20.0, 22.0), windows(0, 40, f15, mixed), ImuGapFillConfig());
  CHECK(r5.filled == 0 && r5.unstable == 1 && r5.gaps[0].gait.empty());
  // longitud que cambia > 5 % entre bordes (2,1 → 2,3 Hz a 15 m/s: 9,1 %)
  ImuGapFillResult r6 = analyse_imu_gap_fill(track(40, 15.0, 15.0, 20.0, 22.0), windows(1, 39, f_step, gallop), c0);
  CHECK(r6.filled == 0 && r6.unstable == 1);
  // galope rápido con L = 10 m (> 9,2 m, Morrice-West 2020 [E]): revisar la sincronía
  ImuGapFillResult r7 = analyse_imu_gap_fill(track(40, 15.0, 15.0, 20.0, 22.0), windows(0, 40, f15, gallop), ImuGapFillConfig());
  CHECK(r7.filled == 0 && r7.unstable == 1 && r7.gaps[0].reason.find("plausible") != std::string::npos);
  // trote a 4 m/s y 1,5 Hz: se rellena igual (L = 2,667 m) → 8 m
  ImuGapFillResult r8 = analyse_imu_gap_fill(track(40, 4.0, 4.0, 20.0, 22.0), windows(0, 40, f15, trot), ImuGapFillConfig());
  CHECK(r8.filled == 1 && r8.gaps[0].gait == "TROTE"); CHECK_NEAR(r8.filled_distance_m, 8.0, 1e-6);
}

EQ_TEST(relleno_imu, ri1_no_data_and_no_gaps) {
  ImuGapFillResult r0 = analyse_imu_gap_fill(GnssResult(), FusionResult(), ImuGapFillConfig());
  CHECK(!r0.present && !r0.reason.empty());
  ImuGapFillConfig off; off.enabled = false;
  ImuGapFillResult r1 = analyse_imu_gap_fill(track(40, 15, 15, 20, 22), FusionResult(), off);
  CHECK(!r1.present && r1.reason == "desactivado");
  json::Value v; std::string err;
  CHECK(json::parse(imu_gap_fill_json(r1, off), &v, &err));
  CHECK(!v["presente"].boolean(true) && v["motivo"].str() == "desactivado");
  // sin huecos (0,1 s entre épocas): presente, 0 huecos, distancia con relleno = GNSS
  ImuGapFillResult r2 = analyse_imu_gap_fill(track(40, 15, 15, 100, 100), windows(0, 40, f2, gallop), ImuGapFillConfig());
  CHECK(r2.present && r2.detected == 0 && r2.filled == 0);
  CHECK_NEAR(r2.gnss_distance_m, 600.0, 1e-6); CHECK_NEAR(r2.distance_with_fill_m, 600.0, 1e-6); CHECK_NEAR(r2.added_pct, 0.0, 1e-12);
}

EQ_TEST(relleno_imu, ri1_cadence_interpolation) {
  FusionResult F = windows(0, 10, f2, gallop);
  F.windows[2].cadence_hz = 2.4;   // t = 4
  std::vector<const FusedWindow*> W; for (const auto& w : F.windows) W.push_back(&w);
  CHECK_NEAR(cadence_at(W, 3.0, 3.0), 2.2, 1e-12);
  CHECK_NEAR(cadence_at(W, 4.0, 3.0), 2.4, 1e-12);
  CHECK_NEAR(cadence_at(W, 11.0, 3.0), 2.0, 1e-12);          // 1 s tras la última: un solo lado, ≤ 1,5 s
  CHECK(std::isnan(cadence_at(W, 12.0, 3.0)));                // 2 s tras la última
  CHECK(std::isnan(cadence_at(W, 3.0, 1.5)));                 // ventanas a 2 s > separación máxima y a 1 s > 0,75 s
}

// Motor completo: 130 s al trote a 3,5 m/s y 1,45 Hz con 2 s sin GNSS (60 → 62 s): se rellena ≈ 7 m (± 5 %),
// la distancia del análisis no cambia y el bloque sale en el JSON.
namespace {
double f_trot_all(double) { return 1.45; }
}  // namespace
EQ_TEST(relleno_imu, ri1_engine_block) {
  Session s;
  s.gnss = synth::track({{130, 3.5, 0}}, 8, nullptr);
  const uint32_t i0 = s.gnss.front().itow_ms;
  std::vector<GnssEpoch> kept;
  for (const auto& e : s.gnss) { const double t = (e.itow_ms - i0) / 1000.0; if (!(t > 60.0 && t < 62.0)) kept.push_back(e); }
  s.gnss = kept;
  synth::ImuSpec sp;
  s.imu = synth::imu(125, f_trot_all, sp);
  EngineConfig c;
  Analysis a = analyse(s, c);
  const auto& r = a.imu_gap_fill;
  REPORT("RI1 motor: huecos=%d rellenados=%d d=%.3f m cuerda=%.3f m texto=%s\n", r.detected, r.filled, r.filled_distance_m, r.filled_chord_m, r.text.c_str());
  CHECK(r.present && r.detected >= 1);
  CHECK(r.filled == 1);
  if (r.filled == 1) CHECK(std::fabs(r.filled_distance_m - 7.0) / 7.0 < 0.05);
  json::Value v; std::string err;
  CHECK(json::parse(to_json(a, s, c), &v, &err));
  CHECK(v["relleno_imu"]["version"].str() == IMU_GAP_FILL_VERSION && v["relleno_imu"]["regla"].str() == "RI1");
  EngineConfig c2; c2.imu_gap_fill.max_gap_s = 5;
  CHECK(params_hash(c) != params_hash(c2));
  EngineConfig coff; coff.imu_gap_fill.enabled = false;
  Analysis b = analyse(s, coff);
  CHECK_NEAR(b.gnss.dist.back(), a.gnss.dist.back(), 1e-9);   // el relleno nunca cambia la distancia del análisis
}
