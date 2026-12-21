// ZF2 en la historia (TRAINING 1.27.0, KB 1.56.0, motor 2.0.0-dev68): factor PROPIO de cadencia del caballo para el
// índice de fatiga ósea, a partir de ZF1 (bloque «base_cientifica.fatiga_osea.zancada_medida» del análisis).
//  - Cada sesión válida de ZF1 da la razón de ciclos r = zancadas medidas por la cincha / zancadas del modelo de
//    Witte 2006 en el mismo tiempo (rango validado del hueso, ≥ 12,57 m/s).
//  - Factor propio = mediana de r de las max_sesiones sesiones válidas más recientes en dias_ventana (≥ min_sesiones).
//  - Dispersión = DE muestral de r × 100 (puntos %); si supera dispersion_max_pct: DISPERSO (la cincha, el terreno o la
//    fatiga cambian demasiado entre sesiones para fijar un factor).
//  - Estado: COMO_EL_MODELO si |factor − 1| · 100 < aviso_pct; si no, MAS_CICLOS / MENOS_CICLOS.
//  - Fatiga ósea de 7 d con zancada propia = Σ %SBFL oficial de los 7 d × factor (solo con factor utilizable).
// Contexto: DE entre caballos de la duración de zancada ≈ 2,8 % (Morrice-West, EVJ [E]); caída de la frecuencia de
// ≈ 5–6 % al final de 2400 m (Takahashi 2021 [E-r]). Todo INFO, EN SOMBRA y SIN CALIBRAR: nunca sustituye al índice
// oficial (A3/A5), nunca cambia el estado del caballo y nunca es una predicción de lesiones.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include "avo_eq/json.h"
#include "avo_eq/training.h"

namespace avoeq {
namespace {

std::string num(double v, int dec = 4) {
  if (!std::isfinite(v)) return "null";
  char b[40]; snprintf(b, sizeof(b), "%.*f", dec, v);
  std::string s = b;
  if (s.find('.') != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
  if (s == "-0") s = "0";
  return s;
}
std::string q(const std::string& s) { return s.empty() ? "null" : "\"" + json::escape(s) + "\""; }
std::string es(double v, int dec) { std::string s = num(v, dec); for (auto& ch : s) if (ch == '.') ch = ','; return s == "null" ? "—" : s; }
std::string sgn(double v, int dec) { return (v < 0 ? "−" : "+") + es(std::fabs(v), dec); }

double median(std::vector<double> v) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  const size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

bool has_zf(const SessionSummary& s) { return s.race.present && std::isfinite(s.race.kb_zf_ratio) && s.race.kb_zf_ratio > 0; }

const char* const EV_ZF2 = "ZF1/ZF2: ciclos del hueso con la zancada medida por la cincha frente al modelo de frecuencia de Witte 2006 "
                           "(J Exp Biol 209:4389, fig. 5, 9 PSI, 9–17 m/s [E]); DE entre caballos de la duración de zancada ≈ 2,8 % "
                           "(Morrice-West, Equine Vet J, doi 10.1111/evj.13370 [E]); caída ≈ 5–6 % al final de 2400 m (Takahashi 2021, "
                           "J Equine Vet Sci 101:103447 [E-r]). Cortes [I], sin calibrar; en sombra";

}  // namespace

BoneCadenceStatus training_bone_cadence(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  const auto& P = c.zf;
  BoneCadenceStatus r; r.enabled = P.enabled;
  if (!P.enabled) { r.text = "Desactivado por opción."; return r; }
  // sesiones válidas de ZF1 en la ventana, de la más reciente a la más antigua
  std::vector<double> ratios;
  for (long i = (long)ok.size() - 1; i >= 0; i--) {
    const SessionSummary& s = ok[i];
    if (s.day > at || at - s.day >= P.window_days || !has_zf(s)) continue;
    ZfPoint p; p.day = s.day; p.id = s.id; p.ratio = s.race.kb_zf_ratio; p.coverage = s.race.kb_zf_coverage;
    p.bone_pct = s.race.kb_bone_pct; p.bone_pct_measured = s.race.kb_zf_bone_pct; p.strides = s.race.kb_zf_strides;
    p.used = (int)ratios.size() < P.max_sessions;
    if (p.used) ratios.push_back(p.ratio);
    r.series.push_back(p);
  }
  std::reverse(r.series.begin(), r.series.end());
  // fatiga ósea oficial de los 7 d (todas las sesiones con índice, con o sin cincha)
  double b7 = 0; bool any7 = false;
  for (const auto& s : ok)
    if (s.day <= at && s.day > at - 7 && s.race.present && std::isfinite(s.race.kb_bone_pct)) { b7 += s.race.kb_bone_pct; any7 = true; }
  if (any7) r.bone_7d_pct = b7;
  r.sessions = (int)ratios.size();
  if (r.sessions == 0) { r.text = "Sin sesiones con zancada medida válida (ZF1) en la ventana."; return r; }
  r.available = true;
  if (r.sessions < P.min_sessions) {
    r.state = "SIN_LINEA_BASE";
    char t[200]; snprintf(t, sizeof(t), "Cadencia del hueso: %d sesiones con zancada medida (mínimo %d); sin factor propio todavía.", r.sessions, P.min_sessions);
    r.text = t; return r;
  }
  r.factor = median(ratios);
  double m = 0; for (double x : ratios) m += x; m /= ratios.size();
  double ss = 0; for (double x : ratios) ss += (x - m) * (x - m);
  r.sd_pct = std::sqrt(ss / (ratios.size() - 1)) * 100.0;
  r.deviation_pct = (r.factor - 1.0) * 100.0;
  if (r.sd_pct > P.max_spread_pct) {
    r.state = "DISPERSO";
    r.text = "Cadencia del hueso dispersa entre sesiones (DE " + es(r.sd_pct, 1) + " puntos, máximo " + es(P.max_spread_pct, 1) +
             "): no se fija factor propio. Revisa la colocación de la cincha o el terreno.";
    return r;
  }
  r.state = std::fabs(r.deviation_pct) < P.note_pct ? "COMO_EL_MODELO" : r.deviation_pct > 0 ? "MAS_CICLOS" : "MENOS_CICLOS";
  if (std::isfinite(r.bone_7d_pct)) r.bone_7d_own_pct = r.bone_7d_pct * r.factor;
  r.text = "Factor propio de cadencia " + es(r.factor, 3) + " (" + sgn(r.deviation_pct, 1) + " % de ciclos frente al modelo en " +
           std::to_string(r.sessions) + " sesiones; " +
           (r.state == "COMO_EL_MODELO" ? std::string("como el modelo") : r.state == "MAS_CICLOS" ? std::string("más ciclos") : std::string("menos ciclos")) +
           "). " + (std::isfinite(r.bone_7d_own_pct) ? "Índice óseo de 7 d " + es(r.bone_7d_pct, 2) + " % oficial, " + es(r.bone_7d_own_pct, 2) +
                                                         " % con la zancada propia. " : std::string()) +
           "En sombra y sin calibrar: no cambia el índice oficial.";
  return r;
}

std::string training_bone_cadence_json(const BoneCadenceStatus& t, const TrainingConfig& c) {
  const auto& P = c.zf;
  std::ostringstream o;
  o << "{\"regla\":\"ZF2\",\"activo\":" << (t.enabled ? "true" : "false") << ",\"disponible\":" << (t.available ? "true" : "false")
    << ",\"estado\":" << q(t.state) << ",\"nivel\":\"INFO\",\"en_sombra\":" << (c.zf.apply_official ? "false" : "true")
    << ",\"cambia_estado\":false,\"activado\":" << (c.zf.apply_official ? "true" : "false") << ",\"aplicado_indice_oficial\":" << (t.applied ? "true" : "false") << ",\"validado\":false"
    << ",\"sesiones\":" << t.sessions << ",\"factor_propio\":" << num(t.factor) << ",\"desviacion_pct\":" << num(t.deviation_pct, 2)
    << ",\"dispersion_pct\":" << num(t.sd_pct, 2) << ",\"fatiga_osea_7d_pct\":" << num(t.bone_7d_pct) << ",\"fatiga_osea_7d_zancada_propia_pct\":" << num(t.bone_7d_own_pct)
    << ",\"serie\":[";
  for (size_t i = 0; i < t.series.size(); i++) {
    const auto& p = t.series[i];
    o << (i ? "," : "") << "{\"id\":" << q(p.id) << ",\"dia\":" << p.day << ",\"razon_ciclos\":" << num(p.ratio) << ",\"cobertura\":" << num(p.coverage, 3)
      << ",\"zancadas_medidas\":" << p.strides << ",\"pct_modelo\":" << num(p.bone_pct) << ",\"pct_zancada_medida\":" << num(p.bone_pct_measured)
      << ",\"usada\":" << (p.used ? "true" : "false") << "}";
  }
  o << "],\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"min_sesiones\":" << P.min_sessions << ",\"max_sesiones\":" << P.max_sessions
    << ",\"aviso_pct\":" << num(P.note_pct, 2) << ",\"dispersion_max_pct\":" << num(P.max_spread_pct, 2) << ",\"etiqueta\":\"I\",\"calibrado\":false}"
    << ",\"evidencia\":" << q(EV_ZF2) << ",\"texto\":" << q(t.text)
    << ",\"nota\":\"en sombra: el indice oficial sigue con la frecuencia del modelo; no es una probabilidad de lesion\"}";
  return o.str();
}

}  // namespace avoeq
