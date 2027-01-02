// VD1 (KB 1.67.0, motor 2.0.0-dev80): curva de VELOCIDAD MEDIA MÁXIMA por duración de la sesión, a partir de la
// trayectoria GNSS de la espalda (distancia acumulada entre épocas utilizables).
//
// Para cada duración D de la lista (10, 20, 30, 45, 60, 90, 120, 180, 240 y 300 s por defecto [I]):
//   v_max(D) = máx sobre t0 de [d(t0 + D) − d(t0)] / D
// con d(t) interpolada linealmente entre épocas, t0 en una época utilizable y la ventana entera dentro de un tramo de
// épocas utilizables sin huecos mayores que hueco_max_s (2 s [I]). Las ventanas con v > v_fisica_max (21 m/s [I]; el
// percentil 98 de la velocidad máxima de 44 803 salidas de PSI es 19,05 m/s, Spence 2012 [E]) se descartan como
// artefacto. Es lo mismo que el «mejor tiempo» por distancia de los trabajos (best splits), pero por duración y sobre
// toda la sesión, que es lo que pide el modelo velocidad–duración (VD2, en la historia).
// Ejemplo (tests/test_speed_duration.cpp): 60 s a 10 m/s, 30 s a 16 m/s y 60 s a 10 m/s, a 1 Hz → v_max(10 s) = 16,
// v_max(30 s) = 16, v_max(60 s) = (30·16 + 30·10)/60 = 13 m/s.
// INFO «sin calibrar»: es un DESCRIPTOR de la sesión; depende de lo que pidió el jinete (un trabajo «en mano» no es el
// máximo del caballo). Nunca cambia el estado del caballo ni es una predicción de lesiones. NO VERIFICADO con caballos reales.
// VD4 (KB 1.69.0, motor 2.0.0-dev82, velocidad_duracion 1.1.0): BALANCE DE D′ DENTRO DE LA SESIÓN con la CS y D′
// aparentes del propio caballo (estado.velocidad_critica de la historia, VD2 VALIDO), que la app pasa por opción
// (velocidad_duracion.cs_m_s y velocidad_duracion.d_prima_m). Modelo diferencial de Skiba aplicado a la velocidad
// (Skiba 2015; forma usada en carrera sobre el suelo por Vassallo 2019 [E-r, personas]):
//   por encima de la CS:  D′bal ← D′bal − (v − CS)·Δt                       (gasto lineal)
//   por debajo:           D′ − D′bal ← (D′ − D′bal)·exp(−(CS − v)·Δt / D′)   (recuperación, solución exacta del paso)
// con v = Δd/Δt entre épocas utilizables consecutivas (sin huecos > hueco_max_s; los huecos no cambian el balance).
// Resultado: mínimo del balance (m y %), en qué segundo, D′ usada máx = 100 − mínimo %, balance al final, tiempo y
// distancia por encima de la CS, tramos por encima de la CS de ≥ tramo_min_s (3 s [I]) y clase con los cortes de VD3
// (SUAVE < 25 % ≤ MODERADO < 60 % ≤ FUERTE < 90 % ≤ CERCA_DEL_MAXIMO [I]); si el balance baja de 0, SUPERADO: la CS/D′
// aparentes se quedan cortas para esta sesión (el caballo rindió por encima de su modelo), no es un agotamiento.
// Ejemplo (tests/test_speed_duration.cpp): CS 14 m/s, D′ 300 m; 60 s a 10, 20 s a 17 y 60 s a 10 m/s → mínimo 240 m
// (80 %, D′ usada 20 %, SUAVE) en t = 80 s; al final D′ − bal = 60·e^(−4·60/300) = 26,96 m → 273,04 m (91,0 %).
// INFO «sin calibrar»: las constantes del modelo vienen de personas; en caballos no hay validación [I-raza]. Nunca cambia
// el estado del caballo ni es una predicción de lesiones. NO VERIFICADO con caballos reales.
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/gnss.h"

namespace avoeq {

static const char* const SPEED_DURATION_VERSION = "1.1.0";

struct SpeedDurationConfig {
  bool enabled = true;
  std::vector<double> durations_s = {10, 20, 30, 45, 60, 90, 120, 180, 240, 300};   // [I]
  double max_gap_s = 2.0;            // [I] hueco máximo entre épocas utilizables dentro de una ventana
  double physical_max_m_s = 21.0;    // [I] (Spence 2012: p98 de la v máxima en PSI 19,05 m/s [E])
  // VD4 (KB 1.69.0): balance de D′ dentro de la sesión
  bool balance_enabled = true;
  double cs_m_s = NAN;               // CS aparente propia (VD2 de la historia); sin ella no hay balance
  double d_prime_m = NAN;            // D′ aparente propia (VD2 de la historia)
  double min_excursion_s = 3.0;      // [I] tramo mínimo por encima de la CS para contarlo
  double cut_moderate_pct = 25.0;    // [I] mismos cortes que VD3
  double cut_strong_pct = 60.0;      // [I]
  double cut_max_pct = 90.0;         // [I]
};

struct DPrimeBalance {
  bool present = false;              // había CS, D′ y GNSS utilizable
  std::string reason;
  double cs_m_s = NAN, d_prime_m = NAN;
  double min_m = NAN, min_pct = NAN, t_min_s = NAN;   // mínimo del balance
  double used_max_pct = NAN;         // 100 − min_pct
  double end_m = NAN, end_pct = NAN;
  double time_above_s = 0, dist_above_m = 0;
  int excursions = 0;                // tramos por encima de la CS de ≥ min_excursion_s
  double longest_excursion_s = 0;
  double gap_s = 0;                  // tiempo en huecos (sin cambiar el balance)
  int intervals_rejected = 0;        // intervalos con v > v_fisica_max (artefacto)
  bool exceeded = false;             // el balance bajó de 0
  std::string cls;                   // SUAVE | MODERADO | FUERTE | CERCA_DEL_MAXIMO | SUPERADO
};

struct SpeedDurationPoint {
  double duration_s = NAN;
  double v_m_s = NAN;                // velocidad media máxima (NaN: ningún tramo tan largo)
  double distance_m = NAN;           // v · D
  double t0_s = NAN;                 // inicio de la mejor ventana (s GNSS de la sesión)
};

struct SpeedDurationResult {
  bool present = false;              // hay GNSS con al menos dos épocas utilizables y la regla está activa
  std::string reason;
  double longest_segment_s = 0;      // tramo continuo más largo
  int windows_rejected = 0;          // ventanas descartadas por v > v_fisica_max
  std::vector<SpeedDurationPoint> curve;
  DPrimeBalance balance;             // VD4
};

// VD4: balance de D′ sobre una serie (t, d) ya filtrada (épocas utilizables, t creciente). Pública para las pruebas.
DPrimeBalance speed_duration_balance(const std::vector<double>& t, const std::vector<double>& d, const SpeedDurationConfig& c);

SpeedDurationResult analyse_speed_duration(const GnssResult& g, const SpeedDurationConfig& c);

// Bloque "velocidad_duracion" del JSON avo-equine-analysis.
std::string speed_duration_json(const SpeedDurationResult& r, const SpeedDurationConfig& c);

}  // namespace avoeq
