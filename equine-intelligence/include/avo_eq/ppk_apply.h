// AVO PPK aplicado 1.0.0 (motor 2.0.0-dev60, 13/12/2026): las posiciones PPK sustituyen a las del receptor en el análisis.
//
// El PPK (avo-ppk, 1 Hz) se calcula con las observaciones RXM-RAWX y la base del IGN; el análisis usa las épocas
// NAV-PVT de 8 Hz del receptor. Para no perder la dinámica de 8 Hz, no se interpolan las posiciones PPK: se calcula la
// corrección PPK − receptor en cada época PPK que coincide con una época NAV-PVT (anclas) y esa corrección se
// interpola linealmente a las épocas de 8 Hz que quedan entre dos anclas cercanas. Así la trayectoria fina sigue siendo
// la del receptor y su posición absoluta pasa a ser la del PPK.
//   - Solo cuentan las épocas PPK FIX (q = 1) y FLOAT (q = 2); las SINGLE se ignoran.
//   - Una época de 8 Hz se corrige solo entre dos anclas separadas como mucho `max_gap_s` (2,05 s: tolera una época PPK
//     perdida); fuera de ahí conserva la solución en tiempo real, nunca se extrapola.
//   - Tipo de solución resultante: FIX si las dos anclas son FIX, si no FLOAT. hAcc = la mayor de las dos σ horizontales.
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
  bool any() const { return !epochs.empty(); }
};

struct PpkApplyStats {
  bool present = false;           // se pidió aplicar un PPK
  std::string base, hash;
  double baseline_km = 0;
  uint32_t ppk_epochs = 0, ppk_fix = 0, ppk_float = 0;   // del fichero PPK
  uint32_t anchors = 0;                                  // épocas PPK FIX/FLOAT emparejadas con NAV-PVT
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
