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
#pragma once
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/gnss.h"

namespace avoeq {

static const char* const SPEED_DURATION_VERSION = "1.0.0";

struct SpeedDurationConfig {
  bool enabled = true;
  std::vector<double> durations_s = {10, 20, 30, 45, 60, 90, 120, 180, 240, 300};   // [I]
  double max_gap_s = 2.0;            // [I] hueco máximo entre épocas utilizables dentro de una ventana
  double physical_max_m_s = 21.0;    // [I] (Spence 2012: p98 de la v máxima en PSI 19,05 m/s [E])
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
};

SpeedDurationResult analyse_speed_duration(const GnssResult& g, const SpeedDurationConfig& c);

// Bloque "velocidad_duracion" del JSON avo-equine-analysis.
std::string speed_duration_json(const SpeedDurationResult& r, const SpeedDurationConfig& c);

}  // namespace avoeq
