// PA1 (KB 1.54.0, perfil_aceleracion 1.0.0): perfil aceleración–velocidad in situ de la sesión.
// Valores de referencia calculados a mano sobre puntos sintéticos (simulación, no validación física).
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/accel_profile.h"
#include "avo_eq/json.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

struct Pt { double v, a, sigma; bool ok; };

GnssResult from_points(const std::vector<Pt>& pts) {
  GnssResult g;
  for (size_t i = 0; i < pts.size(); i++) {
    g.t.push_back(i * 1.0);   // 1 s entre puntos: nunca chocan con la separación mínima de 0,5 s
    g.speed.push_back(pts[i].v); g.accel.push_back(pts[i].a); g.accel_sigma.push_back(pts[i].sigma);
    g.usable.push_back(pts[i].ok ? 1 : 0);
  }
  return g;
}

// Envolvente a = 6 − 0,4·v: en cada banda de 0,5 m/s entre 3 y 12 m/s (centros 3,25 … 11,75) dos puntos sobre la recta y
// uno por debajo (a − 1) que no debe usarse.
std::vector<Pt> envelope(double a0 = 6.0, double b = -0.4) {
  std::vector<Pt> p;
  for (int k = 0; k < 18; k++) {
    const double v = 3.25 + 0.5 * k, a = a0 + b * v;
    p.push_back({v, a, 0.1, true}); p.push_back({v, a - 1.0, 0.1, true}); p.push_back({v, a, 0.1, true});
  }
  return p;
}

}  // namespace

// A0 = 6, pendiente −0,4, S0 = 15 m/s, R² = 1. a·v = 6v − 0,4v² es máximo en 7,25 y 7,75 (22,475 W/kg, cuatro puntos) → mediana
// de los 3 mayores 22,475. Meseta baja: a(3,25) = 4,7. Extrapolación (15 − 11,75)/11,75 = 27,66 % → aviso (> 25 %).
EQ_TEST(perfil_aceleracion, pa1_reference_linear_envelope) {
  AccelProfileResult r = analyse_accel_profile(from_points(envelope()), AccelProfileConfig());
  CHECK(r.present && r.valid && r.reason.empty());
  CHECK(r.candidates == 54 && r.bins == 18 && r.points.size() == 36 && r.removed == 0);
  CHECK_NEAR(r.a0, 6.0, 1e-9);
  CHECK_NEAR(r.slope, -0.4, 1e-9);
  CHECK_NEAR(r.s0, 15.0, 1e-9);
  CHECK_NEAR(r.r2, 1.0, 1e-9);
  CHECK_NEAR(r.v_min_obs, 3.25, 1e-12); CHECK_NEAR(r.v_max_obs, 11.75, 1e-12);
  CHECK_NEAR(r.a_max_obs, 4.7, 1e-9);
  CHECK_NEAR(r.low_speed_a_max, 4.7, 1e-9);
  CHECK_NEAR(r.power_env_w_kg, 22.475, 1e-9);
  CHECK(std::fabs(r.power_env_speed_m_s - 7.25) < 1e-9 || std::fabs(r.power_env_speed_m_s - 7.75) < 1e-9);
  CHECK(r.power_points == 28);   // 14 bandas con v ≥ 5 m/s (5,25 … 11,75) × 2
  CHECK_NEAR(r.s0_extrapolation_pct, 3.25 / 11.75 * 100.0, 1e-9);
  CHECK(r.warnings.size() == 1);
  for (const auto& p : r.points) CHECK(std::fabs(p.a - (6.0 - 0.4 * p.v)) < 1e-12);   // nunca el punto de abajo
  json::Value v; std::string err;
  CHECK(json::parse(accel_profile_json(r, AccelProfileConfig()), &v, &err));
  CHECK(v["presente"].boolean(false) && v["valido"].boolean(false) && v["regla"].str() == "PA1" && v["version"].str() == ACCEL_PROFILE_VERSION);
  CHECK(v["fuente"].str() == "TRAYECTORIA_GNSS" && v["nivel"].str() == "INFO" && v["motivo"].is_null());
  CHECK(v["parametros"]["etiqueta"].str() == "I" && v["parametros"]["v_min_etiqueta"].str() == "I-raza" && !v["parametros"]["calibrado"].boolean(true));
  CHECK_NEAR(v["lineal"]["a0_m_s2"].num(), 6.0, 1e-9);
  CHECK_NEAR(v["lineal"]["s0_m_s"].num(), 15.0, 1e-9);
  CHECK(v["lineal"]["etiqueta"].str() == "I-raza" && v["potencia"]["etiqueta"].str() == "I-raza");
  CHECK_NEAR(v["potencia"]["p_envolvente_w_kg"].num(), 22.475, 0.006);   // 2 decimales
  CHECK(v["envolvente"].a.size() == 36 && v["avisos"].a.size() == 1);
}

// Un pico aislado (a = 9 m/s² a 10,25 m/s, artefacto) entra en la envolvente de su banda, queda fuera del IC 95 % y se quita:
// el reajuste vuelve a A0 = 6 y pendiente −0,4 exactos.
EQ_TEST(perfil_aceleracion, pa1_outlier_removed_by_ci95) {
  auto p = envelope();
  p.push_back({10.25, 9.0, 0.1, true});
  AccelProfileResult r = analyse_accel_profile(from_points(p), AccelProfileConfig());
  CHECK(r.valid && r.removed == 1);
  CHECK_NEAR(r.a0, 6.0, 1e-9);
  CHECK_NEAR(r.slope, -0.4, 1e-9);
  int unused = 0; for (const auto& q : r.points) if (!q.used) { unused++; CHECK_NEAR(q.a, 9.0, 1e-12); }
  CHECK(unused == 1);
  CHECK_NEAR(r.a_max_obs, 4.7, 1e-9);   // el pico quitado no cuenta como máximo observado
}

// Filtros del punto 1: σ alta, época no utilizable, a ≤ 0, v < 3 y a > 15 m/s² no son candidatos.
EQ_TEST(perfil_aceleracion, pa1_candidate_filters) {
  auto p = envelope();
  p.push_back({8.25, 5.0, 0.8, true});    // σ > 0,5
  p.push_back({8.25, 5.0, 0.1, false});   // no utilizable
  p.push_back({8.25, -1.0, 0.1, true});   // frenada
  p.push_back({2.5, 5.0, 0.1, true});     // por debajo de 3 m/s
  p.push_back({8.25, 20.0, 0.1, true});   // por encima del límite físico
  AccelProfileResult r = analyse_accel_profile(from_points(p), AccelProfileConfig());
  CHECK(r.valid && r.candidates == 54 && r.removed == 0);
  CHECK_NEAR(r.a0, 6.0, 1e-9);
}

// Sin rango suficiente: solo 4 bandas (3–5 m/s) → no válido; perfil que sube con la velocidad → no válido; sin GNSS → no presente.
EQ_TEST(perfil_aceleracion, pa1_invalid_and_no_data) {
  std::vector<Pt> few;
  for (int k = 0; k < 4; k++) { const double v = 3.25 + 0.5 * k; few.push_back({v, 6 - 0.4 * v, 0.1, true}); few.push_back({v, 6 - 0.4 * v, 0.1, true}); }
  AccelProfileResult r1 = analyse_accel_profile(from_points(few), AccelProfileConfig());
  CHECK(r1.present && !r1.valid && r1.reason.find("bandas") != std::string::npos && !std::isfinite(r1.s0));
  AccelProfileResult r2 = analyse_accel_profile(from_points(envelope(1.0, 0.1)), AccelProfileConfig());
  CHECK(r2.present && !r2.valid && r2.reason.find("no baja") != std::string::npos);
  json::Value v; std::string err;
  CHECK(json::parse(accel_profile_json(r2, AccelProfileConfig()), &v, &err));
  CHECK(!v["valido"].boolean(true) && v["lineal"]["a0_m_s2"].is_null() && v["lineal"]["s0_m_s"].is_null() && !v["motivo"].is_null());
  AccelProfileResult r3 = analyse_accel_profile(GnssResult(), AccelProfileConfig());
  CHECK(!r3.present && !r3.valid);
  CHECK(json::parse(accel_profile_json(r3, AccelProfileConfig()), &v, &err));
  CHECK(!v["presente"].boolean(true) && v["texto"].is_null() && !v["motivo"].is_null());
  // rango mínimo: con rango_min 10 m/s el perfil de 3,25–11,75 (8,5 m/s) no es válido
  AccelProfileConfig c; c.min_span_m_s = 10;
  CHECK(!analyse_accel_profile(from_points(envelope()), c).valid);
  // desactivado
  AccelProfileConfig off; off.enabled = false;
  AccelProfileResult r4 = analyse_accel_profile(from_points(envelope()), off);
  CHECK(!r4.present && r4.reason == "desactivado");
}

// Ajuste lineal: casos límite.
EQ_TEST(perfil_aceleracion, pa1_linear_fit_edges) {
  double a0, b, r2, sd;
  CHECK(!accel_profile_linear_fit({1.0}, {2.0}, &a0, &b, &r2, &sd));
  CHECK(!accel_profile_linear_fit({1.0, 1.0}, {2.0, 3.0}, &a0, &b, &r2, &sd));
  CHECK(accel_profile_linear_fit({0, 1, 2, 3}, {1, 3, 5, 7}, &a0, &b, &r2, &sd));
  CHECK_NEAR(a0, 1.0, 1e-12); CHECK_NEAR(b, 2.0, 1e-12); CHECK_NEAR(r2, 1.0, 1e-12); CHECK_NEAR(sd, 0.0, 1e-12);
  // y = {0, 2, 1, 3} sobre x = 0..3: b = 0,8, a0 = 0,3; SSres = 1,8, SStot = 5 → R² = 0,64; DE = √(1,8/2)
  CHECK(accel_profile_linear_fit({0, 1, 2, 3}, {0, 2, 1, 3}, &a0, &b, &r2, &sd));
  CHECK_NEAR(b, 0.8, 1e-12); CHECK_NEAR(a0, 0.3, 1e-12); CHECK_NEAR(r2, 0.64, 1e-12); CHECK_NEAR(sd, std::sqrt(0.9), 1e-12);
}
