// AVO Race Profile 1.0.0 (motor 2.0.0-dev42) — perfil de CARRERAS de un caballo y nota de 1 a 10 por carrera.
//
// Entrada: las carreras del caballo transcritas del PDF «Statistiques Tracking» (France Galop / McLloyd) con todos los
// participantes y sus parciales cada 200 m, el estado de la pista que escribe el usuario y, si hay, los entrenamientos
// del caballo antes de cada carrera. Nada se inventa: lo que no viene en los datos sale como SIN_DATO.
//
// Por carrera:
//  - NOTA 1–10 = 1 + 9 · (0,40 · puesto + 0,35 · margen + 0,25 · final), cada parte entre 0 y 1:
//      puesto  = 1 − (puesto − 1) / (participantes − 1)
//      margen  = exp(−segundos al ganador / 2 s)                       (2 s ≈ 10 cuerpos)
//      final   = 0,5 + (mediana del campo en los últimos 600 m − los suyos) / mediana / 0,06, entre 0 y 1
//    Sin una parte, los pesos de las demás se reparten. Sin puesto, no hay nota.
//  - RITMO de la carrera (cabeza del grupo): v últimos 600 m / v hasta los 600 m finales. ≥ 1,04 LENTO (final rápido,
//    carrera táctica); ≤ 0,98 RAPIDO (ritmo fuerte desde la salida); en medio NORMAL. Umbrales SIN VALIDAR.
//  - COLOCACIÓN del caballo en la primera mitad (posición media relativa): EN_PUNTA ≤ 0,15, CERCA ≤ 0,40,
//    MEDIO ≤ 0,70, ATRAS; y REMONTADA = posiciones ganadas en los últimos 600 m.
//  - Terreno, distancia, cuerda, tamaño del campo, descanso desde la carrera anterior y preparación (días desde el
//    último trabajo rápido, km en los 14 días anteriores, mejor 200 m en los 30 días anteriores).
// Perfil: por cada factor, nota media por grupo, la preferencia cuando la diferencia entre el mejor grupo y el resto
// llega a `diferencia_nota` y su confianza (BAJA con 1 carrera en un grupo, MEDIA con 2–3, ALTA con 4 o más).
// Orientativo: NO VERIFICADO con caballos reales; no sustituye al criterio del entrenador.
#pragma once
#include <string>
#include "avo_eq/json.h"

namespace avoeq {

static const char* const RACE_PROFILE_VERSION = "1.0.0";

struct RaceProfileConfig {
  double w_place = 0.40, w_margin = 0.35, w_finish = 0.25;
  double margin_tau_s = 2.0;          // segundos al ganador que bajan la parte «margen» a 1/e
  double finish_span = 0.06;          // ±3 % frente a la mediana del campo en los últimos 600 m = 0…1
  double pace_slow = 1.04;            // v final / v inicial de la cabeza: por encima, carrera LENTA (táctica)
  double pace_fast = 0.98;            // por debajo, carrera RÁPIDA
  double style_lead = 0.15, style_near = 0.40, style_mid = 0.70;
  double fast_work_kmh = 43.2;        // trabajo rápido (12 m/s, perfil PSI de Track Work)
  double grade_gap = 1.0;             // diferencia de nota media para hablar de preferencia
};

// Lee las opciones (`pesos`: {puesto, margen, final}, `margen_tau_s`, `final_rango`, `ritmo_lento`, `ritmo_rapido`,
// `umbral_rapido_kmh`, `diferencia_nota`). Valores fuera de rango se ignoran.
void race_profile_options(const json::Value& opt, RaceProfileConfig* c);

// input: {"caballo", "carreras": [...], "entrenamientos": [...]} (formato en avo_eq_c.h). Devuelve el JSON
// "avo-race-profile" o false con *err.
bool race_profile(const json::Value& input, const RaceProfileConfig& c, std::string* out_json, std::string* err);

}  // namespace avoeq
