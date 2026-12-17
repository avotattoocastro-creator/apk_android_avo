// RI1 (KB 1.53.0, completa GN1 del estudio 20/11 17:09: «velocidad solo-IMU únicamente como relleno de cortes cortos»).
//
// La distancia GNSS del motor NO puentea los huecos (gnss.cpp: entre épocas no utilizables no se suma nada), así que cada
// corte de la señal en movimiento (árboles, tribuna, pérdida de fix) acorta la distancia de la sesión. Este módulo estima
// la velocidad dentro de los huecos CORTOS con la cadencia de la cincha y la longitud de zancada anclada en los bordes:
//   1. huecos = pares de épocas utilizables consecutivas a y b con t_b − t_a > hueco_min_s (por defecto 0,5 s [I]);
//   2. bordes: velocidad GNSS en a y en b (≥ v_min, trote o galope el mismo aire en los dos bordes); longitud de zancada
//      de cada borde L = v / f, con f la cadencia de la cincha interpolada (ventanas con cadencia VÁLIDA, aunque su estado
//      sea HUECO_GNSS: la cadencia no depende del GNSS);
//   3. se rellena solo si Δt ≤ hueco_max_s (3 s [I]: 4–7 zancadas), |Δv| ≤ min(dv_max, dv_rel·v̄) (1 m/s y 10 % [I]),
//      |Δv|/Δt ≤ a_max (1 m/s² [I]), |ΔL|/L̄ ≤ dL_rel (5 % [I]) y, a galope rápido (v ≥ 12,57 m/s), L dentro de 5,3–9,2 m
//      (filtro de Morrice-West 2020 [E]); la cadencia debe cubrir todo el hueco (ventanas a ≤ cadencia_hueco_max_s);
//   4. dentro del hueco L(t) es lineal entre L_a y L_b, v(t) = f(t)·L(t) e integrando (paso 0,05 s, trapecio)
//      d_IMU = ∫ v dt y zancadas = ∫ f dt. Se da también la interpolación lineal de la velocidad, d_lin = (v_a + v_b)/2·Δt,
//      y la cuerda entre las posiciones de los bordes (cota inferior de la distancia recorrida);
//   5. incertidumbre relativa √(e_v² + (ΔL/2L̄)² + e_f²) [I] (e_v 1 % de la velocidad RTK, e_f = σf/f mediano).
// Por qué anclar la longitud y no usar solo la cadencia: la cadencia sola predice mal la velocidad (RMSE 0,8 m/s, Darbandi
// 2021 [I-raza]) y al galope del PSI la velocidad sube sobre todo por longitud (Heglund & Taylor 1988 [I-raza], Witte 2006,
// Parkes 2019 [E]); en un hueco de pocas zancadas la longitud cambia poco y se ancla en los dos bordes.
// INFO «sin calibrar»: NUNCA cambia la distancia, la velocidad máxima, ZT1 ni ningún otro número del análisis; solo
// informa de la distancia perdida y de la distancia estimada con el relleno. NO VERIFICADO con caballos reales.
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/fusion.h"
#include "avo_eq/gnss.h"

namespace avoeq {

static const char* const IMU_GAP_FILL_VERSION = "1.0.0";

struct ImuGapFillConfig {
  bool enabled = true;
  double min_gap_s = 0.5;            // [I] hueco mínimo entre épocas utilizables (≥ 2–5 épocas perdidas a 5–10 Hz)
  double max_gap_s = 3.0;            // [I] hueco máximo a rellenar (≈ 4–7 zancadas a 1,5–2,4 Hz)
  double min_speed_m_s = 3.0;        // [I] los dos bordes a trote o galope de trabajo
  double max_dv_m_s = 1.0;           // [I] cambio máximo de velocidad entre bordes (absoluto) …
  double max_dv_rel = 0.10;          // [I] … y relativo a la media de los bordes (se usa el menor)
  double max_accel_m_s2 = 1.0;       // [I] |Δv|/Δt máximo (sin arranques ni frenadas)
  double max_dl_rel = 0.05;          // [I] cambio máximo de la longitud de zancada entre bordes
  double edge_window_s = 1.0;        // [I] épocas utilizables a cada lado para la longitud del borde (mediana)
  double cadence_max_gap_s = 3.0;    // [I] separación máxima entre centros de ventana de cadencia para interpolar
  double speed_rel_error = 0.01;     // [I] error relativo de la velocidad RTK (igual que ZT1)
  double plaus_min_m = 5.3;          // [E] Morrice-West 2020 (filtro de plausibilidad a galope rápido)
  double plaus_max_m = 9.2;          // [E]
  double plaus_min_speed_m_s = 12.57;// [E]
};

struct ImuGap {
  double t0 = NAN, t1 = NAN, duration_s = NAN;
  std::string gait;                      // TROTE | GALOPE | "" (desconocido)
  double v0 = NAN, v1 = NAN;             // velocidad GNSS en los bordes
  double f0 = NAN, f1 = NAN;             // cadencia de la cincha en los bordes
  double l0 = NAN, l1 = NAN;             // longitud de zancada de cada borde (mediana v/f en edge_window_s)
  double chord_m = NAN;                  // distancia en línea recta entre los bordes (cota inferior)
  double distance_imu_m = NAN;           // ∫ f·L dt (relleno)
  double distance_linear_m = NAN;        // (v0 + v1)/2 · Δt
  double strides = NAN;                  // ∫ f dt
  double speed_imu_m_s = NAN;            // d_IMU / Δt
  double imu_vs_linear_pct = NAN;        // (d_IMU − d_lin) / d_lin · 100
  double rel_uncertainty = NAN, uncertainty_m = NAN;
  bool filled = false;
  std::string state;                     // RELLENADO | NO_RELLENADO
  std::string reason;                    // motivo de no rellenar ("" si se rellena)
};

struct ImuGapFillResult {
  bool present = false;                  // hay GNSS (aunque no haya huecos)
  std::string reason;
  std::vector<ImuGap> gaps;
  int detected = 0, filled = 0, too_long = 0, not_moving = 0, no_cadence = 0, unstable = 0;
  double gap_time_s = 0, filled_time_s = 0;
  double gnss_distance_m = NAN;          // distancia GNSS de la sesión (sin puentear huecos)
  double filled_distance_m = 0;          // Σ d_IMU de los huecos rellenados
  double filled_chord_m = 0;             // Σ cuerdas de los huecos rellenados
  double distance_with_fill_m = NAN;     // distancia GNSS + Σ d_IMU (informativa; el análisis no la usa)
  double added_pct = NAN;                // Σ d_IMU / distancia GNSS · 100
  std::string text;
};

// Cadencia de la cincha interpolada en t (NaN si no hay ventanas válidas a ≤ max_gap_s a ambos lados o a ≤ max_gap_s/2
// de una sola). Expuesta para las pruebas.
double cadence_at(const std::vector<const FusedWindow*>& w, double t, double max_gap_s);

ImuGapFillResult analyse_imu_gap_fill(const GnssResult& g, const FusionResult& f, const ImuGapFillConfig& c);

// Bloque "relleno_imu" del JSON avo-equine-analysis.
std::string imu_gap_fill_json(const ImuGapFillResult& r, const ImuGapFillConfig& c);

}  // namespace avoeq
