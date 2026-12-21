// OB1–OB3 (KB 1.57.0, motor 2.0.0-dev69): modelo óseo B con ADAPTACIÓN y REPARACIÓN (Pan 2025; Anwar 2026), EN SOMBRA.
// El modelo A (SBFL, Morrice-West 2022) solo suma fatiga; este añade que el hueso se adapta y se repara, y que ambas
// cosas cambian con el trabajo y con el descanso. Dos estados por caballo, con el tiempo en días:
//   f  = fracción de volumen óseo (f_BM)          D = índice de daño del modelo (D*; 1 = fallo local DEL MODELO)
//   df/dt = (A_OBL − A_OCL)·α·S_v
//   dD/dt = formado − reparado
//     formado  = (E_nom/E)·Σ_v 10^((σ(v) − σ0)/σ1)·ciclos/día(v)
//     reparado = [A_OBL + (F_s − 1)·A_OCL]·α·S_v·D/f
//   E = E0·ε̇^γE·f³ ;  ψ = σ²/(2E) ;  S_v = a·√(1 − f)·[1 − b·(1 − f)]
//   A_OBL = mín + (máx − mín)·ψ^γB/(δB^γB + ψ^γB) ;  A_OCL = mín + (máx − mín)·δC^γC/(δC^γC + ψ^γC)
// Ecuaciones y constantes: Anwar 2026 (preprint arXiv 2603.22680v1), apéndice A y tabla 9 [E]; b = −0,02 (Hitchens 2018
// [E]); σ0 = 139 MPa es la calibración in vivo de Pan 2025 [E]; reposo ≈ 30 MPa (Pan 2025 [E]).
// El paso de integración no está publicado: aquí es Euler explícito con 10 pasos/día, y el resultado converge (1 paso
// frente a 50 pasos por día: < 1 % en D), así que no condiciona las cifras.
// INFO y SIN CALIBRAR con caballos propios: nunca sustituye al índice oficial, no cambia A3/A5, el planificador ni el
// estado del caballo, y NUNCA es una predicción de lesiones.
#pragma once
#include <cmath>
#include <string>
#include <vector>

namespace avoeq {

static const char* const BONE_B_ALGORITHM = "OSEO_B_PAN_2025";
static const double BONE_B_SIGMA0_MPA = 139.0;   // [E] Pan 2025 / Anwar 2026, tabla 9: el daño base de la sesión se guarda con este valor
static const double BONE_B_SIGMA1_MPA = 14.1;    // [E] Martig 2013

struct BoneBConfig {
  double e_nom_mpa = 1714.1, e0_mpa = 2500.0, gamma_e = 0.06;   // [E]
  double alpha = 0.19, f_s = 5.0;                               // [E]
  double a_mm1 = 11.42, b = -0.02;                              // [E] Hitchens 2018
  double obl_min = 0.001094, obl_max = 0.00603, delta_b = 7.0, gamma_b = 1.0;   // [E]
  double ocl_min = 0.001, ocl_max = 0.00358, delta_c = 1.0, gamma_c = 2.0;      // [E]
  double sigma0_mpa = BONE_B_SIGMA0_MPA;                        // [E]
  double sigma_max_mpa = 90.0;                                  // [E]
  double sigma_rest_mpa = 30.0;                                 // [E] Pan 2025: 30 MPa como aproximación del reposo
  int steps_per_day = 10;                                       // [I] convergencia comprobada
};
struct BoneBState { double f = 0.61, damage = 0.0; };           // [E] Pan 2025: sin entrenar y sin daño
// Entrada de un día: daño base (con E = E_nom y σ0 = 139) y velocidad que fija el estímulo (NaN = reposo).
struct BoneBDay { double damage0 = 0.0, v_stim = NAN; };
struct BoneBFlow { double formed = 0.0, repaired = 0.0; };

double bone_b_stress_mpa(double v, double sigma_max_mpa);       // σ(v) = σ_max·F(v)/24,13
double bone_b_strain_rate(double v);                            // ε̇ = 0,01548·v + 0,0004955·v² (1/s) [E]
double bone_b_stride_damage0(double v, double sigma_max_mpa);   // 10^((σ − 139)/14,1) por zancada, sin el factor E_nom/E
double bone_b_distance_damage0(double v, double distance_m, double sigma_max_mpa);   // ciclos = d·f(v)/v [E]
BoneBFlow bone_b_advance_day(BoneBState* s, const BoneBDay& d, const BoneBConfig& c);

// OB1: entrada de una sesión. Histograma de metros por velocidad (0,5 m/s) y daño base acumulado.
static const int BONE_B_BINS = 50;
static const double BONE_B_BIN_M_S = 0.5;
struct BoneBSessionConfig {
  bool enabled = true;           // opción «modelo_oseo_b» del análisis
  double stim_min_m = 100.0;     // [I] metros más rápidos que fijan la velocidad de estímulo (un pico GNSS no cuenta)
};
struct BoneBSession {
  double hist_m[BONE_B_BINS] = {0};
  double damage0 = 0.0, distance_m = 0.0;   // solo 4–25 m/s
  double observed_s = 0.0;                  // con velocidad GNSS, a cualquier velocidad: distingue «0» de «sin dato»
  void add(double dt_s, double dd_m, double v, double sigma_max_mpa);   // 4–25 m/s ya filtrado por el llamador
};
// Velocidad por encima de la cual se recorrieron exactamente min_m metros (interpolada en la clase); NaN si no llega.
double bone_b_stimulus_speed(const BoneBSession& s, double min_m);
std::string bone_b_session_json(const BoneBSession& s, double sigma_max_mpa, const BoneBSessionConfig& c, bool psi);

}  // namespace avoeq
