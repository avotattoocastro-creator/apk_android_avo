// GN1 (KB 1.38.0, estudio 20/11 17:09): calidad de la velocidad GNSS de la espalda por época y por tramo.
//
// La velocidad GNSS pierde exactitud en curva y con aceleración longitudinal alta: el GPS a 10 Hz infraestima la
// velocidad en curvas cerradas (Parkes 2019 [E]), Witte 2006 [E] descarta las zancadas con aceleraciones y frenadas
// rápidas, y en otras especies el error de distancia pasa del 1,3–3,1 % en recta al 1,8–6,9 % con giros (Portas 2010
// [I-raza]). No hay ninguna cifra publicada de RTK a galope [NV], así que todos los umbrales son de diseño [I]:
//   · CURVA: |κ| ≥ 1/R_max con R_max = 200 m (Parkes 2020 [E] trata > 200 m como recta; usarlo aquí es [I]) y
//     |κ| ≥ k·σκ (k = 2, el mismo criterio de significación que el motor de curvas);
//   · ACELERACIÓN: |a longitudinal| ≥ 0,5 m/s² [I, sin calibrar];
//   · baja confianza = CURVA o ACELERACIÓN en una época en movimiento (v ≥ 2 m/s).
// Uso: (1) resumen de la sesión y geometría de cada parcial (RECTA | CURVA | MIXTA); (2) marca de las mesetas de la V200
// que caen en tramos de baja confianza (por defecto SOLO se marcan; excluirlas es una opción); (3) geometría del último
// 200 m de cada trabajo, para que VF3/A8 comparen solo parciales de la misma geometría. Todo INFO «sin calibrar»: nunca
// cambia el estado del caballo. Probado solo con datos sintéticos; NO VERIFICADO con caballos reales.
#pragma once
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>
#include "avo_eq/gnss.h"

namespace avoeq {

static const char* const SPEED_QUALITY_VERSION = "1.0.0";
static const uint8_t SQ_CURVE = 1, SQ_ACCEL = 2;

struct SpeedQualityConfig {
  bool enabled = true;
  double radius_max_m = 200.0;        // [E] definición de recta de Parkes 2020; como umbral de confianza [I]
  double kappa_k_sigma = 2.0;         // [I] |κ| debe superar k·σκ (curvatura significativa)
  double accel_max_m_s2 = 0.5;        // [I] sin calibrar (Witte 2006 [E] no da cifra)
  double min_speed_m_s = 2.0;         // [I] por debajo el rumbo es ruidoso: no se clasifica
  double fast_fraction = 0.70;        // [I] tramo rápido = v ≥ 70 % de la v máxima de la sesión (como CF1)
  double straight_max_fraction = 0.20;// [I] parcial RECTA si < 20 % de su distancia está en curva
  double curve_min_fraction = 0.80;   // [I] parcial CURVA si ≥ 80 %; entre ambos, MIXTA
  double plateau_low_fraction = 0.50; // [I] meseta de la V200 marcada si ≥ 50 % de sus épocas son de baja confianza
  bool exclude_v200_plateaus = false; // [I] sin calibrar: por defecto solo se marcan
};

// Geometría y confianza de un tramo [t0, t1] de la trayectoria.
struct SegmentGeometry {
  bool present = false;
  double t0 = NAN, t1 = NAN, distance_m = NAN;
  double curve_fraction = NAN;        // fracción de la distancia en curva (R < R_max)
  double accel_fraction = NAN;        // fracción de la distancia con |a| ≥ a_max
  double low_fraction = NAN;          // fracción de la distancia de baja confianza (curva o aceleración)
  double radius_min_m = NAN;          // radio mínimo (mediana móvil no: valor mínimo de las épocas en curva)
  double accel_abs_max = NAN;         // m/s²
  std::string geometry;               // RECTA | CURVA | MIXTA ("" sin datos)
  std::string confidence;             // ALTA | REDUCIDA ("" sin datos)
};

struct SpeedQualityResult {
  bool present = false;
  std::vector<uint8_t> flags;         // por época GNSS: SQ_CURVE | SQ_ACCEL (0 = recta estable o parado)
  std::vector<uint8_t> low;           // 1 = época en movimiento de baja confianza
  double moving_s = 0, curve_s = 0, accel_s = 0, low_s = 0;    // tiempos en movimiento (v ≥ v_min)
  double fast_s = 0, fast_low_s = 0, v_fast_m_s = NAN;         // tramo rápido (≥ fast_fraction·vmax)
  double low_fraction = NAN, fast_low_fraction = NAN;
  std::vector<SegmentGeometry> splits;                         // un elemento por parcial GNSS
  int splits_straight = 0, splits_curve = 0, splits_mixed = 0;
  // V200 (los rellena el análisis cardiaco)
  int v200_plateaus = 0, v200_plateaus_low = 0, v200_plateaus_excluded = 0;
  int v200_cross_low = -1;            // −1 sin cruce; 0/1 si el cruce de 200 lpm cae en un tramo de baja confianza
  std::string text;
};

// Clasifica una época (sin la condición de velocidad mínima). Expuesto para las pruebas.
uint8_t speed_quality_flags(double speed, double curvature, double curvature_sigma, double accel, const SpeedQualityConfig& c);

SpeedQualityResult analyse_speed_quality(const GnssResult& g, const SpeedQualityConfig& c = SpeedQualityConfig());

// Geometría del tramo [t0, t1] (pesada por distancia). present = false sin épocas utilizables.
SegmentGeometry segment_geometry(const GnssResult& g, double t0, double t1, const SpeedQualityConfig& c = SpeedQualityConfig());

// Fracción de épocas de baja confianza en [t0, t1] (NaN sin épocas). low = SpeedQualityResult::low.
double low_confidence_fraction(const std::vector<double>& t, const std::vector<uint8_t>& low, double t0, double t1);

// Bloque "calidad_velocidad" del JSON avo-equine-analysis.
std::string speed_quality_json(const SpeedQualityResult& r, const SpeedQualityConfig& c);

}  // namespace avoeq
