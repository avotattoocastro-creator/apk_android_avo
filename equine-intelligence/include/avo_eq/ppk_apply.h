// AVO PPK aplicado 1.1.0 (motor 2.0.0-dev61, 13/12/2026; 1.0.0 en la dev60): las posiciones PPK sustituyen a las del receptor en el análisis.
//
// El PPK (avo-ppk, 1 Hz) se calcula con las observaciones RXM-RAWX y la base del IGN; el análisis usa las épocas
// NAV-PVT de 8 Hz del receptor. Para no perder la dinámica de 8 Hz, no se interpolan las posiciones PPK: se calcula la
// corrección PPK − receptor en cada época PPK que coincide con una época NAV-PVT (anclas) y esa corrección se
// interpola linealmente a las épocas de 8 Hz que quedan entre dos anclas cercanas. Así la trayectoria fina sigue siendo
// la del receptor y su posición absoluta pasa a ser la del PPK.
// 1.1.0 (13/12/2026): con 1.0.0 la sesión real del 13/12 (PPK 11 % FIX, 73 % FLOAT) pasó de 7,67 a 8,41 km: la
// corrección FLOAT cambia de un segundo a otro y, aplicada tal cual, dibuja un zigzag que alarga la distancia. Ahora
// la corrección es la media ponderada (núcleo de coseno de ± smooth_s, peso 1/σ² con σ ≥ 5 cm: las FIX mandan sin saltos) de las anclas del
// mismo tramo, y en los bordes de cada tramo se empalma de forma gradual (taper_s) con la solución en tiempo real.
//   - Solo cuentan las épocas PPK FIX (q = 1) y FLOAT (q = 2); las SINGLE se ignoran.
//   - Una época de 8 Hz se corrige solo entre dos anclas separadas como mucho `max_gap_s` (2,05 s: tolera una época PPK
//     perdida); fuera de ahí conserva la solución en tiempo real, nunca se extrapola.
//   - Tipo de solución resultante: FIX si las dos anclas que la rodean son FIX y está fuera del empalme, si no FLOAT.
//     hAcc = la mayor de las dos σ horizontales.
//   - La velocidad sigue siendo la Doppler del receptor (más precisa que derivar posiciones).
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "avo_eq/ppk.h"
#include "avo_eq/types.h"

namespace avoeq {

struct PpkApplyConfig {
  std::vector<PpkEpoch> epochs;   // del avo-ppk (todas; el filtro de calidad se hace al aplicar)
  std::string hash;               // huella del fichero (entra en el hash de parámetros: invalida la caché)
  std::string base;               // nombre de la estación base
  double baseline_km = 0;
  double max_gap_s = 2.05;        // separación máxima entre las dos anclas que rodean una época
  double match_tol_s = 0.06;      // época PPK ↔ época NAV-PVT
  double smooth_s = 5.0;          // 1.1.0: ventana (±) del suavizado de la corrección (núcleo de coseno, peso 1/σ², σ ≥ 5 cm)
  double taper_s = 3.0;           // 1.1.0: empalme gradual con la solución en tiempo real en los bordes de cada tramo
  double max_corr_m = 50.0;       // 1.1.0: corrección horizontal mayor = PPK incoherente con el receptor, ancla descartada
  bool any() const { return !epochs.empty(); }
};

struct PpkApplyStats {
  bool present = false;           // se pidió aplicar un PPK
  std::string base, hash;
  double baseline_km = 0;
  uint32_t ppk_epochs = 0, ppk_fix = 0, ppk_float = 0;   // del fichero PPK
  uint32_t anchors = 0;                                  // épocas PPK FIX/FLOAT emparejadas con NAV-PVT
  uint32_t rejected = 0;                                 // anclas descartadas (corrección > max_corr_m)
  double smooth_s = 0;
  uint32_t gnss_epochs = 0;                              // épocas NAV-PVT de la sesión
  uint32_t applied = 0, applied_fix = 0, applied_float = 0;
  // solución en tiempo real del receptor (antes de aplicar), épocas
  uint32_t rt_fix = 0, rt_float = 0, rt_dgnss = 0, rt_autonomous = 0, rt_none = 0;
};

// Lee un resultado "avo-ppk" (con épocas). false si no es un avo-ppk o no trae épocas.
bool ppk_parse_result(const std::string& json_text, PpkApplyConfig* out, std::string* error);

// Aplica la corrección PPK a las épocas GNSS de la sesión (in situ) y devuelve el resumen.
PpkApplyStats ppk_apply(Session* s, const PpkApplyConfig& c);

// Bloque JSON "ppk" del análisis.
std::string ppk_apply_json(const PpkApplyStats& st);

}  // namespace avoeq
