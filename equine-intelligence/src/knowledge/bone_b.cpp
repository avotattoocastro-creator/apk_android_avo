// OB1 y el integrador del modelo óseo B. Ver include/avo_eq/bone_b.h y docs/algoritmos/14_BASE_CIENTIFICA.md.
#include "avo_eq/bone_b.h"
#include <algorithm>
#include <cstdio>
#include <sstream>
#include "avo_eq/knowledge.h"

namespace avoeq {
namespace {
std::string num(double v) {
  if (!std::isfinite(v)) return "null";
  char b[40]; snprintf(b, sizeof(b), "%.6g", v); return b;
}
double hill(double x, double lo, double hi, double k, double g, bool rising) {
  const double kg = std::pow(k, g), xg = std::pow(x, g);
  return lo + (hi - lo) * (rising ? xg : kg) / (kg + xg);
}
// Velocidad cuya tensión del modelo es sigma: solo para dar una velocidad de deformación al reposo.
double speed_for_stress(double sigma, double sigma_max) {
  const double F = 24.13 * sigma / sigma_max;
  const double disc = 2.1376 * 2.1376 - 4 * 0.0535 * (F - 2.778);
  if (F <= 2.778 || disc <= 0) return 1.0;
  return std::max(1.0, (2.1376 - std::sqrt(disc)) / (2 * 0.0535));
}
}  // namespace

double bone_b_stress_mpa(double v, double sigma_max) { return sigma_max * bone_vertical_force_n_kg(v) / 24.13; }
double bone_b_strain_rate(double v) { return 0.01548 * v + 0.0004955 * v * v; }
double bone_b_stride_damage0(double v, double sigma_max) {
  if (!(v > 0)) return 0;
  return std::pow(10.0, (bone_b_stress_mpa(v, sigma_max) - BONE_B_SIGMA0_MPA) / BONE_B_SIGMA1_MPA);
}
double bone_b_distance_damage0(double v, double d, double sigma_max) {
  if (!(v > 0) || !(d > 0)) return 0;
  return bone_b_stride_damage0(v, sigma_max) * d * model_stride_frequency_hz(v) / v;
}

BoneBFlow bone_b_advance_day(BoneBState* s, const BoneBDay& d, const BoneBConfig& c) {
  double sigma = c.sigma_rest_mpa, rate = bone_b_strain_rate(speed_for_stress(c.sigma_rest_mpa, c.sigma_max_mpa));
  if (std::isfinite(d.v_stim) && d.v_stim > 0) {
    sigma = std::max(sigma, bone_b_stress_mpa(d.v_stim, c.sigma_max_mpa));
    rate = std::max(rate, bone_b_strain_rate(d.v_stim));
  }
  const double base = std::max(0.0, d.damage0) * std::pow(10.0, (BONE_B_SIGMA0_MPA - c.sigma0_mpa) / BONE_B_SIGMA1_MPA);
  const double erate = c.e0_mpa * std::pow(rate, c.gamma_e);
  const int n = std::max(1, c.steps_per_day);
  const double h = 1.0 / n;
  BoneBFlow w;
  for (int i = 0; i < n; i++) {
    const double E = erate * s->f * s->f * s->f, psi = sigma * sigma / (2 * E);
    const double obl = hill(psi, c.obl_min, c.obl_max, c.delta_b, c.gamma_b, true);
    const double ocl = hill(psi, c.ocl_min, c.ocl_max, c.delta_c, c.gamma_c, false);
    const double sv = c.a_mm1 * std::sqrt(1 - s->f) * (1 - c.b * (1 - s->f));
    const double formed = h * base * c.e_nom_mpa / E;
    const double repaired = std::min(s->damage + formed, h * (obl + (c.f_s - 1) * ocl) * c.alpha * sv * s->damage / s->f);
    s->f = std::min(0.999, std::max(0.05, s->f + h * (obl - ocl) * c.alpha * sv));
    s->damage += formed - repaired;
    w.formed += formed; w.repaired += repaired;
  }
  return w;
}

void BoneBSession::add(double dt_s, double dd_m, double v, double sigma_max) {
  damage0 += model_stride_frequency_hz(v) * dt_s * bone_b_stride_damage0(v, sigma_max);
  const double dd = std::isfinite(dd_m) ? std::max(0.0, dd_m) : 0.0;
  hist_m[std::min(BONE_B_BINS - 1, std::max(0, (int)(v / BONE_B_BIN_M_S)))] += dd;
  distance_m += dd;
}

double bone_b_stimulus_speed(const BoneBSession& s, double min_m) {
  double acc = 0;
  for (int k = BONE_B_BINS - 1; k >= 0; k--) {
    const double m = s.hist_m[k];
    if (m > 0 && acc + m >= min_m) return BONE_B_BIN_M_S * (k + 1 - (min_m - acc) / m);
    acc += m;
  }
  return NAN;
}

std::string bone_b_session_json(const BoneBSession& s, double sigma_max, const BoneBSessionConfig& c, bool psi) {
  const double v = c.enabled ? bone_b_stimulus_speed(s, c.stim_min_m) : NAN;
  const bool ok = c.enabled && s.observed_s > 0;
  std::ostringstream o;
  o << "{\"regla\":\"OB1\",\"algoritmo\":\"" << BONE_B_ALGORITHM << "\",\"activo\":" << (c.enabled ? "true" : "false")
    << ",\"nivel\":\"INFO\",\"en_sombra\":true,\"cambia_estado\":false,\"validado\":false"
    << ",\"dano_base\":" << num(ok ? s.damage0 : NAN) << ",\"v_estimulo_m_s\":" << num(v)
    << ",\"tension_estimulo_mpa\":" << num(std::isfinite(v) ? bone_b_stress_mpa(v, sigma_max) : NAN)
    << ",\"distancia_m\":" << num(ok ? s.distance_m : NAN)
    << ",\"parametros\":{\"sigma0_mpa\":" << num(BONE_B_SIGMA0_MPA) << ",\"sigma1_mpa\":" << num(BONE_B_SIGMA1_MPA) << ",\"sigma_max_mpa\":" << num(sigma_max)
    << ",\"etiqueta_constantes\":\"" << (psi ? "E" : "I-raza") << "\",\"metros_estimulo\":" << num(c.stim_min_m) << ",\"etiqueta_metros\":\"I\",\"calibrado\":false}"
    << ",\"nota\":\"entrada de la sesion para el modelo oseo con reparacion de la historia; sin calibrar; no es una prediccion de lesiones\"}";
  return o.str();
}

}  // namespace avoeq
