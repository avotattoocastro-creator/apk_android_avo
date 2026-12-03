// PD1 (KB 1.39.0, estudio noche 22/11 y 03/12): pendiente del recorrido desde la altitud RTK de la espalda.
//
// En cuesta la FC a igual velocidad es más alta (4–6 lpm por cada 1 % de pendiente desde el canter, JRA Haneda 2014 sobre
// la cinta de Hiraga 1995 [E, OFICIAL, n 5]; Hiraga 1995 [E-r]: la FC sube lineal con la velocidad y con la pendiente) y
// la zancada cambia (8–12 % frente a 0–2 %: frecuencia +0,07 zancadas/s a igual velocidad, Parsons 2008 [E]). Por eso
// las sesiones en cuesta no son comparables con las de llano en A7, A8 y A9. No se corrige numéricamente la V200.
//
// Altitud: hMSL de NAV-PVT solo en épocas utilizables con RTK FIXED (opción) y vAcc ≤ vacc_max_m. La exactitud vertical
// RTK del ZED-F9P es 0,01 m + 1 ppm R50 en condiciones de hoja de datos [E]; en movimiento será peor [NV], así que la
// pendiente sale de una REGRESIÓN altitud–distancia sobre el tramo (no de diferencias punto a punto).
//
// Perfil de un tramo de ≥ distancia_min_m con cobertura de altitud ≥ cobertura_min [todo I, sin calibrar]:
//   SUBIDA   pendiente neta ≥ +llano_pct (1 %)
//   BAJADA   pendiente neta ≤ −llano_pct
//   ONDULADO |pendiente| neta < llano_pct pero algún tramo de 100 m con |pendiente| ≥ ondulado_pct (2 %)
//   LLANO    el resto (Parsons 2008 llama «llano» a 0–2 %)
// FC orientativa solo en SUBIDA: +5 lpm por 1 % (rango 4–6) [E, OFICIAL]; nunca corrige la V200 ni cambia el estado.
// Probado solo con datos sintéticos; NO VERIFICADO con caballos reales.
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/gnss.h"
#include "avo_eq/racing.h"
#include "avo_eq/types.h"

namespace avoeq {

static const char* const SLOPE_VERSION = "1.0.0";

struct SlopeConfig {
  bool enabled = true;
  bool fixed_only = true;            // [I] solo épocas RTK FIXED (FLOAT tiene vAcc de decímetros)
  double vacc_max_m = 0.10;          // [I] vAcc máximo de la época (estimación del receptor)
  double flat_pct = 1.0;             // [I] |pendiente neta| < 1 % = sin subida/bajada (1 % ≈ +4–6 lpm, JRA [E])
  double rolling_pct = 2.0;          // [I] ONDULADO si un tramo de 100 m llega a |2 %| (Parsons 2008 [E]: llano = 0–2 %)
  double window_m = 100.0;           // [I] ventana de la pendiente sostenida
  double min_distance_m = 200.0;     // [I] distancia mínima del tramo para clasificarlo
  double min_coverage = 0.70;        // [I] fracción mínima de la distancia con altitud válida
  double gain_hysteresis_m = 0.5;    // [I] desnivel acumulado: solo cambios ≥ 0,5 m (filtra la oscilación del jinete)
  double smooth_m = 10.0;            // [I] media móvil ±10 m de la altitud para el desnivel acumulado
  double hr_bpm_per_pct = 5.0;       // [E, OFICIAL] centro de 4–6 lpm por 1 % (JRA, cinta n 5); solo orientativo
  double hr_bpm_per_pct_lo = 4.0, hr_bpm_per_pct_hi = 6.0;
  double moving_min_m_s = 4.0;       // [I] sin trabajo rápido: tramo de la sesión desde la primera a la última época ≥ 4 m/s
};

struct SlopeSegment {
  bool present = false;              // hay distancia; «perfil» solo si la cobertura y la distancia bastan
  double t0 = NAN, t1 = NAN, distance_m = NAN, coverage = NAN;
  double grade_pct = NAN;            // pendiente neta (regresión altitud–distancia) × 100
  double net_m = NAN;                // desnivel neto = pendiente × distancia
  double gain_m = NAN, loss_m = NAN; // desnivel positivo / negativo acumulado (con histéresis)
  double max_window_pct = NAN;       // pendiente (con signo) del tramo de window_m de mayor |pendiente|
  int points = 0;
  std::string profile;               // LLANO | SUBIDA | BAJADA | ONDULADO | "" (sin datos suficientes)
  std::string reason;                // por qué no hay perfil
};

struct SlopeWork { int id = 0; std::string type; SlopeSegment seg; };

struct SlopeResult {
  bool present = false;              // hay altitud RTK utilizable
  std::string reason;
  double valid_fraction = NAN;       // épocas utilizables con altitud válida / utilizables
  double alt_min_m = NAN, alt_max_m = NAN;
  SlopeSegment session;              // tramo en movimiento (≥ moving_min_m_s) de la sesión
  std::vector<SlopeWork> works;      // un elemento por trabajo de trabajo_pista
  int reference_work = -1;           // id del TRABAJO_RAPIDO de mayor v_max (el de A8/VF1), −1 sin él
  std::string profile, profile_origin;   // perfil de la sesión: del trabajo de referencia (TRABAJO) o del tramo (SESION)
  double grade_pct = NAN;
  double hr_extra_bpm = NAN, hr_extra_lo = NAN, hr_extra_hi = NAN;   // solo SUBIDA
  std::vector<double> split_grade_pct;   // un valor por parcial GNSS (NaN sin datos)
  std::string text;
};

// Altitud válida por época (NaN si no cumple RTK/vAcc o no es utilizable). Expuesto para las pruebas.
std::vector<double> slope_altitudes(const Session& s, const GnssResult& g, const SlopeConfig& c);
// Pendiente (fracción) por mínimos cuadrados de h frente a d con los puntos finitos; NaN con < 3 puntos o sin extensión.
double slope_fit(const std::vector<double>& d, const std::vector<double>& h, size_t i0, size_t i1);
// Clasificación de un perfil a partir de la pendiente neta y de la sostenida (en %).
std::string slope_profile(double grade_pct, double max_window_pct, const SlopeConfig& c);
SlopeSegment slope_segment(const GnssResult& g, const std::vector<double>& alt, double t0, double t1, const SlopeConfig& c);
SlopeResult analyse_slope(const Session& s, const GnssResult& g, const RacingResult& r, const SlopeConfig& c = SlopeConfig());
std::string slope_json(const SlopeResult& r, const SlopeConfig& c);

}  // namespace avoeq
