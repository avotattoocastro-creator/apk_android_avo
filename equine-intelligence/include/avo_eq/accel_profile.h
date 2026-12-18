// PA1 (KB 1.54.0): perfil aceleración–velocidad «in situ» de la sesión, a partir de la trayectoria GNSS de la espalda.
//
// Idea: en cada sesión el caballo acelera muchas veces a distintas velocidades; la ENVOLVENTE SUPERIOR de los puntos
// (velocidad, aceleración longitudinal) describe su capacidad de aceleración sin una prueba específica.
//   1. puntos: épocas GNSS utilizables con v ≥ v_min (3 m/s [I-raza], Morin 2021 / Alonso-Callejo 2022: por debajo las
//      aceleraciones no son máximas), aceleración longitudinal a > 0 del mismo filtro Kalman + RTS que la velocidad, con
//      σ_a ≤ sigma_max (0,5 m/s² [I]) y a ≤ a_fisica_max (15 m/s², igual que la cinemática);
//   2. bandas de velocidad de ancho bin (0,5 m/s [I]; 0,2 m/s en personas [I-raza]) desde v_min; en cada banda los
//      k = 2 puntos de mayor aceleración [I-raza] (en épocas separadas al menos sep_min_s, 0,5 s [I], para no tomar dos
//      épocas consecutivas del mismo arranque);
//   3. modelo LINEAL (Morin 2021 [I-raza]): a = A0 + pendiente·v por mínimos cuadrados; se quitan los puntos con
//      |residuo| > 1,96·DE de los residuos (fuera del IC 95 %) y se reajusta una vez; S0 = −A0/pendiente (velocidad
//      teórica a aceleración cero, EXTRAPOLADA);
//   4. modelo de POTENCIA (Williams 2009, ponis de polo [I-raza]): por encima de ≈ 5 m/s la aceleración máxima del caballo
//      sigue un límite de potencia constante (a·v ≈ constante) y por debajo la limita el cabeceo (≈ 6 m/s² en ponis);
//      potencia específica longitudinal p = a·v (W/kg de la masa que se mueve, caballo + jinete; sin rozamiento del
//      aire ni pendiente) → p_env = mediana de los 3 mayores a·v de los puntos que quedan con v ≥ v_potencia, y
//      a_baja = máxima a de los puntos con v < v_potencia (meseta de cabeceo);
//   5. el perfil es VÁLIDO con ≥ bandas_min (6 [I]) bandas con puntos, un rango de velocidad ≥ rango_min (4 m/s [I])
//      y pendiente < 0; si R² < r2_aviso (0,5 [I]) se avisa de que la envolvente es poco lineal.
// Ejemplo (tests/test_accel_profile.cpp): envolvente a = 6 − 0,4·v entre 3 y 12 m/s → A0 = 6 m/s²,
// pendiente −0,4 s⁻¹, S0 = 15 m/s; p = a·v máximo en v = 7,5 (22,5 W/kg).
// INFO «sin calibrar»: es un DESCRIPTOR de la sesión; la aceleración GNSS está suavizada (los picos reales son mayores),
// la antena va en la espalda del jinete y una sesión sin arrancadas máximas da un perfil bajo que no significa pérdida
// de capacidad. Nunca cambia el estado del caballo ni es una predicción de lesiones. NO VERIFICADO con caballos reales.
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/gnss.h"

namespace avoeq {

static const char* const ACCEL_PROFILE_VERSION = "1.0.0";

struct AccelProfileConfig {
  bool enabled = true;
  double min_speed_m_s = 3.0;      // [I-raza] Morin 2021 / Alonso-Callejo 2022 (personas)
  double bin_m_s = 0.5;            // [I] ancho de banda (personas 0,2 m/s [I-raza])
  int per_bin = 2;                 // [I-raza] puntos máximos por banda (Morin 2021)
  double min_sep_s = 0.5;          // [I] separación mínima entre los puntos de una banda
  double sigma_max_m_s2 = 0.5;     // [I] σ máxima de la aceleración de la época
  double physical_max_m_s2 = 15.0; // [I] por encima, artefacto (igual que AccelConfig)
  double outlier_z = 1.96;         // [I-raza] IC 95 % de los residuos (Morin 2021)
  double power_min_speed_m_s = 5.0;// [I-raza] Williams 2009: por encima, límite de potencia
  int min_bins = 6;                // [I]
  double min_span_m_s = 4.0;       // [I]
  double r2_warn = 0.5;            // [I]
};

struct AccelProfilePoint { double t = NAN, v = NAN, a = NAN, a_sigma = NAN; bool used = true; };

struct AccelProfileResult {
  bool present = false;            // hay GNSS con velocidad y aceleración
  bool valid = false;              // perfil lineal válido
  std::string reason;              // motivo de «no válido» ("" si es válido)
  int candidates = 0;              // épocas que pasan el filtro del punto 1
  int bins = 0;                    // bandas con puntos
  std::vector<AccelProfilePoint> points;   // puntos de la envolvente (used = false: quitados por el IC 95 %)
  int removed = 0;
  double v_min_obs = NAN, v_max_obs = NAN, a_max_obs = NAN;
  double a0 = NAN, slope = NAN, s0 = NAN, r2 = NAN, resid_sd = NAN;
  double s0_extrapolation_pct = NAN;       // (S0 − v_max observada) / v_max observada · 100
  double power_env_w_kg = NAN;             // mediana de los 3 mayores a·v con v ≥ v_potencia
  double power_env_speed_m_s = NAN;        // velocidad del punto central de esos 3
  double low_speed_a_max = NAN;            // máxima a con v < v_potencia
  int power_points = 0;
  std::vector<std::string> warnings;
  std::string text;
};

// Ajuste lineal y = a0 + b·x por mínimos cuadrados (expuesto para las pruebas). Devuelve false con < 2 puntos o x constante.
bool accel_profile_linear_fit(const std::vector<double>& x, const std::vector<double>& y, double* a0, double* b, double* r2, double* sd);

AccelProfileResult analyse_accel_profile(const GnssResult& g, const AccelProfileConfig& c);

// Bloque "perfil_aceleracion" del JSON avo-equine-analysis.
std::string accel_profile_json(const AccelProfileResult& r, const AccelProfileConfig& c);

}  // namespace avoeq
