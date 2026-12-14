// ZT1 (KB 1.50.0, completa GN1 del estudio 20/11 17:09): longitud de zancada por tramos de ≥ 100–200 m.
//
// La longitud de zancada de cada ventana (velocidad GNSS / cadencia de la cincha) arrastra un error de ≈ 1–1,5 % [I]
// (≈ 1 % de la velocidad y 2–3 ms de la duración; estudio 20/11 17:09), del orden de la unidad de 10 cm de Wong 2023,
// así que solo se compara PROMEDIADA por tramos de ≥ 100–200 m, nunca zancada a zancada. Este módulo:
//   1. toma las ventanas fusionadas OK (cadencia VÁLIDA, mismo aire TROTE o GALOPE, v ≥ v_min) sin huecos > hueco_max_s;
//   2. corta cada racha en tramos consecutivos de al menos distancia_min_m (por defecto 200 m [I]); el resto final más
//      corto se une al tramo anterior (o se descarta si no hay anterior);
//   3. en cada tramo: distancia GNSS d (acumulada RTK), zancadas n = ∫ f(t) dt (cadencia interpolada entre centros de
//      ventana, regla del trapecio) y L = d / n; cadencia media n / T y velocidad media d / T;
//   4. incertidumbre relativa √(e_v² + e_f²): e_v = error relativo de la velocidad/distancia (1 % [I]) y
//      e_f = (σf medio / f medio) / √(T / ventana) (ventanas de cadencia independientes);
//   5. geometría y confianza del tramo con GN1 (segment_geometry): en el resumen solo entran los tramos de confianza ALTA
//      (opción incluir_reducida);
//   6. plausibilidad a galope rápido (v ≥ 12,57 m/s): 5,3–9,2 m (filtro de plausibilidad de Morrice-West 2020 [E], 2.678 PSI);
//      fuera del rango el tramo se marca FUERA_DE_RANGO («revisar sincronía o cadencia») y no entra en el resumen.
//   7. contraste con las zancadas marcadas por la IMU en los trabajos (STRIDE_V2, trabajo_pista): si las marcas cubren
//      ≥ cobertura_marcas del tramo, n_marcas = Σ zancadas solapadas (por fracción de su duración) y L_marcas = d / n_marcas;
//      la diferencia con L indica si los dos contadores (cadencia integrada y marcas) coinciden [I].
// Todo INFO «sin calibrar»: nunca cambia el estado del caballo. Probado con datos sintéticos; NO VERIFICADO con caballos.
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/fusion.h"
#include "avo_eq/gnss.h"
#include "avo_eq/racing.h"
#include "avo_eq/speed_quality.h"

namespace avoeq {

static const char* const STRIDE_SEGMENTS_VERSION = "1.0.0";

struct StrideSegmentConfig {
  bool enabled = true;
  double min_distance_m = 200.0;      // [I] GN1: promediar por tramos de ≥ 100–200 m (opción 100–1000)
  double max_gap_s = 3.0;             // [I] hueco máximo entre centros de ventanas de cadencia OK (1,5 × paso de 2 s)
  double min_speed_m_s = 3.0;         // [I] solo trote y galope con velocidad de trabajo
  double speed_rel_error = 0.01;      // [I] ≈ 1 % de error de la velocidad/distancia GNSS (estudio 20/11 17:09)
  double plaus_min_m = 5.3;           // [E] Morrice-West 2020: filtro 5,3–9,2 m (12,57–21 m/s, 0,37–0,49 s)
  double plaus_max_m = 9.2;           // [E]
  double plaus_min_speed_m_s = 12.57; // [E] corte inferior de velocidad del mismo filtro (Morrice-West 2020, texto completo)
  bool include_reduced = false;       // [I] tramos de confianza GNSS REDUCIDA en el resumen
  double marks_min_coverage = 0.9;    // [I] fracción del tramo cubierta por zancadas marcadas para el contraste STRIDE_V2
};

struct StrideSegment {
  std::string gait;                   // TROTE | GALOPE
  double t0 = NAN, t1 = NAN, duration_s = NAN, distance_m = NAN;
  double strides = NAN, stride_length_m = NAN, cadence_hz = NAN, speed_m_s = NAN;
  double rel_uncertainty = NAN, uncertainty_m = NAN;
  double window_length_median_m = NAN;   // mediana de velocidad/cadencia por ventana en el mismo tramo
  double difference_pct = NAN;           // (L tramo − mediana por ventana) / mediana · 100
  double marks_coverage = NAN;           // fracción del tramo cubierta por zancadas marcadas (STRIDE_V2)
  double marks_strides = NAN, marks_length_m = NAN, marks_difference_pct = NAN;   // NaN sin cobertura suficiente
  int windows = 0;
  SegmentGeometry geometry;              // GN1
  std::string plausibility;              // DENTRO | FUERA_DE_RANGO | "" (no aplica)
  bool used = false;                     // entra en el resumen
  std::string reason;                    // por qué no entra ("" si entra)
};

struct StrideGaitSummary {
  std::string gait;
  int segments = 0, used = 0;
  double distance_m = 0;                 // suma de los tramos usados
  double stride_length_median_m = NAN, stride_length_min_m = NAN, stride_length_max_m = NAN;
  double speed_median_m_s = NAN, cadence_median_hz = NAN, rel_uncertainty_median = NAN;
  double window_length_median_m = NAN, difference_pct = NAN;
  int marks_segments = 0; double marks_difference_pct_median = NAN;   // contraste STRIDE_V2 (tramos usados con marcas)
};

struct StrideSegmentsResult {
  bool present = false;
  std::string reason;                    // sin datos: por qué
  std::vector<StrideSegment> segments;
  std::vector<StrideGaitSummary> by_gait;   // TROTE, GALOPE (solo los aires con tramos)
  int runs = 0, discarded_short = 0, out_of_range = 0, reduced = 0;
  std::string text;
};

// Distancia acumulada interpolada en t (NaN fuera del rango o sin dato). Expuesta para las pruebas.
double distance_at(const GnssResult& g, double t);

StrideSegmentsResult analyse_stride_segments(const GnssResult& g, const FusionResult& f, const StrideSegmentConfig& c,
                                             const SpeedQualityConfig& q, double cadence_window_s,
                                             const std::vector<Stride>* marks = nullptr);

// Bloque "zancada_tramos" del JSON avo-equine-analysis.
std::string stride_segments_json(const StrideSegmentsResult& r, const StrideSegmentConfig& c);

}  // namespace avoeq
