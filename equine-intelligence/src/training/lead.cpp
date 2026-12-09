// ML1 en la historia (TRAINING 1.18.0, KB 1.45.0, motor 2.0.0-dev54): mano de galope EXPERIMENTAL.
//  - Por sesión (bloque «mano.ml1» del análisis, LEAD_V1 de la cincha): % de zancadas en mano de fuera en curva, por
//    sentido de la curva (izquierda / derecha), su asimetría, % en recta en la mano contraria a la de dentro de la pista
//    y % del tiempo en cada mano. El sentido de la pista de la ficha (pista.sentido) manda sobre el deducido.
//  - Tendencia: la última sesión apta frente a la mediana de sus comparables anteriores (mismo sentido de pista, signo
//    de la mano fijado con «signo_mano» y ≥ 12 zancadas en curva con mano conocida). Con la autocalibración en curvas
//    (CURVAS) el % de mano de fuera queda acotado por construcción (el signo se elige para que coincida con la mano de
//    dentro en ≥ 65 %), así que esas sesiones NO sirven para la tendencia; con ellas se sugiere el signo a fijar.
//  - Contexto (no umbral): Parkes, Pfau, Weller & Witte 2020 (PLoS One 15:e0244105) [E]: 7 PSI en pista antihoraria,
//    1.931 zancadas a 6,0–13,7 m/s; mano de fuera en 195 de 1.130 zancadas en curva (17,3 %) y 164 de 801 en recta
//    (20,5 %); con la mano de fuera, el miembro interior pierde su mayor fracción de apoyo.
// Todo [I] y SIN VALIDAR (falta vídeo ≥ 120 fps): INFO, nunca cambia el estado, no es un riesgo de lesión.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include "avo_eq/json.h"
#include "avo_eq/training.h"

namespace avoeq {
namespace {

std::string num(double v, int dec = 3) {
  if (!std::isfinite(v)) return "null";
  char b[40]; snprintf(b, sizeof(b), "%.*f", dec, v);
  std::string s = b;
  if (s.find('.') != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
  if (s == "-0") s = "0";
  return s;
}
std::string q(const std::string& s) { return s.empty() ? "null" : "\"" + json::escape(s) + "\""; }
double pct(int a, int n) { return n > 0 ? 100.0 * a / n : NAN; }
double median(std::vector<double> v) {
  v.erase(std::remove_if(v.begin(), v.end(), [](double x) { return !std::isfinite(x); }), v.end());
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  size_t m = v.size();
  return m % 2 ? v[m / 2] : 0.5 * (v[m / 2 - 1] + v[m / 2]);
}
std::string f1(double v) {
  if (!std::isfinite(v)) return "—";
  char b[32]; snprintf(b, sizeof(b), "%.1f", v);
  std::string s = b; for (auto& ch : s) if (ch == '.') ch = ',';
  return s;
}

const char* const EV_ML1 = "ML1 [I] (estudio 20/11 17:09 y 09/12): mano de LEAD_V1 con un solo sensor en la cincha, sin exactitud "
                           "publicada [NV] ni validación con vídeo ≥ 120 fps; contexto Parkes 2020 [E] (7 PSI, pista antihoraria): "
                           "mano de fuera en el 17,3 % de las zancadas en curva y el 20,5 % en recta; no es un riesgo de lesión";

LeadSessionStat stat_of(const SessionSummary& s, const TrainingConfig& c) {
  const RaceSummary& R = s.race;
  LeadSessionStat x;
  x.id = s.id; x.date = training_day_text(s.day); x.calibration = R.lead_calibration;
  x.direction = training_lead_direction(s, &x.direction_source);
  x.curve_left_n = R.ml1_cl_n; x.curve_right_n = R.ml1_cr_n; x.curve_n = R.ml1_cl_n + R.ml1_cr_n;
  x.outside_pct = pct(R.ml1_cl_out + R.ml1_cr_out, x.curve_n);
  x.outside_left_pct = pct(R.ml1_cl_out, R.ml1_cl_n);
  x.outside_right_pct = pct(R.ml1_cr_out, R.ml1_cr_n);
  if (std::isfinite(x.outside_left_pct) && std::isfinite(x.outside_right_pct)) x.asym_pp = x.outside_left_pct - x.outside_right_pct;
  int ns = R.ml1_st_left + R.ml1_st_right;
  if (x.direction == "ANTIHORARIO") x.straight_counter_pct = pct(R.ml1_st_right, ns);
  else if (x.direction == "HORARIO") x.straight_counter_pct = pct(R.ml1_st_left, ns);
  x.time_left_pct = R.ml1_time_left_pct;
  x.trend_ok = (!c.lead.only_fixed_sign || x.calibration == "OPCION") && x.curve_n >= c.lead.min_curve_strides;
  return x;
}

std::string stat_json(const LeadSessionStat& x) {
  std::ostringstream o;
  o << "{\"sesion\":" << q(x.id) << ",\"fecha\":" << q(x.date) << ",\"sentido_pista\":" << q(x.direction) << ",\"sentido_fuente\":" << q(x.direction_source)
    << ",\"calibracion\":" << q(x.calibration) << ",\"zancadas_curva\":" << x.curve_n << ",\"zancadas_curva_izquierda\":" << x.curve_left_n
    << ",\"zancadas_curva_derecha\":" << x.curve_right_n << ",\"mano_de_fuera_curva_pct\":" << num(x.outside_pct, 1)
    << ",\"mano_de_fuera_curva_izquierda_pct\":" << num(x.outside_left_pct, 1) << ",\"mano_de_fuera_curva_derecha_pct\":" << num(x.outside_right_pct, 1)
    << ",\"asimetria_curvas_pp\":" << num(x.asym_pp, 1) << ",\"recta_mano_contraria_pct\":" << num(x.straight_counter_pct, 1)
    << ",\"tiempo_izquierda_pct\":" << num(x.time_left_pct, 1) << ",\"apta_tendencia\":" << (x.trend_ok ? "true" : "false") << "}";
  return o.str();
}

}  // namespace

std::string training_lead_direction(const SessionSummary& s, std::string* source) {
  if (!s.track_direction.empty()) { if (source) *source = "FICHA"; return s.track_direction; }
  if (s.race.present && !s.race.ml1_dir.empty()) { if (source) *source = s.race.ml1_dir_source.empty() ? "ANALISIS" : s.race.ml1_dir_source; return s.race.ml1_dir; }
  if (source) source->clear();
  return "";
}

LeadTrendStatus training_lead_trend(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  LeadTrendStatus L;
  const auto& P = c.lead;
  L.enabled = P.enabled;
  if (!P.enabled) { L.state = "DESACTIVADO"; return L; }
  std::vector<const SessionSummary*> win;
  for (const auto& s : ok)
    if (s.day <= at && s.day > at - P.window_days && s.race.present && s.race.ml1_present) win.push_back(&s);
  std::stable_sort(win.begin(), win.end(), [](const SessionSummary* a, const SessionSummary* b) { return a->day < b->day; });
  // signo sugerido: sesiones autocalibradas en curvas con signo
  int pos = 0, neg = 0;
  for (auto* s : win)
    if (s->race.lead_calibration == "CURVAS" && s->race.lead_sign != 0) (s->race.lead_sign > 0 ? pos : neg)++;
  L.sign_sessions = pos + neg;
  if (L.sign_sessions > 0) {
    L.sign_consistency = (double)std::max(pos, neg) / L.sign_sessions;
    if (L.sign_sessions >= P.sign_min_sessions && L.sign_consistency >= P.sign_min_consistency) L.suggested_sign = pos >= neg ? 1 : -1;
  }
  if (win.empty()) {
    L.text = "Sin sesiones con la mano de galope por curva (cincha y análisis 2.0.0-dev54 o posterior) en la ventana.";
    return L;
  }
  L.has_last = true;
  L.last = stat_of(*win.back(), c);
  const auto& x = L.last;
  std::string sign_hint;
  if (L.suggested_sign != 0)
    sign_hint = " Signo sugerido para fijar («signo_mano»): " + std::string(L.suggested_sign > 0 ? "+1" : "−1") + " (" + f1(100.0 * L.sign_consistency) +
                " % de " + std::to_string(L.sign_sessions) + " sesiones autocalibradas); conviene confirmarlo con vídeo.";
  if (!x.trend_ok) {
    L.state = "NO_APTA";
    if (x.curve_n < P.min_curve_strides)
      L.text = "Última sesión con solo " + std::to_string(x.curve_n) + " zancadas en curva con mano conocida (mínimo " + std::to_string(P.min_curve_strides) + "): no se compara.";
    else
      L.text = "La última sesión usa la autocalibración en curvas (" + (x.calibration.empty() ? std::string("sin calibrar") : x.calibration) +
               "): su % de mano de fuera queda acotado por construcción y no sirve para la tendencia. Fija el signo de la mano.";
    L.text += sign_hint;
    return L;
  }
  std::vector<double> base, base_asym;
  for (size_t i = 0; i + 1 < win.size(); i++) {
    LeadSessionStat y = stat_of(*win[i], c);
    if (!y.trend_ok || y.direction != x.direction) continue;
    base.push_back(y.outside_pct);
    if (std::isfinite(y.asym_pp)) base_asym.push_back(y.asym_pp);
  }
  L.comparables = (int)base.size();
  if (x.direction.empty()) L.notes.push_back("sentido de la pista desconocido: solo se compara con sesiones de sentido también desconocido; anota pista.sentido");
  if (L.comparables < P.min_comparables) {
    L.state = "SIN_LINEA_BASE";
    L.text = "Mano de fuera en curva " + f1(x.outside_pct) + " % en la última sesión; faltan comparables (" + std::to_string(L.comparables) + " de " +
             std::to_string(P.min_comparables) + ") con el mismo sentido de pista y el signo fijado. Experimental, sin validar con vídeo.";
    return L;
  }
  L.baseline_outside_pct = median(base);
  L.change_pp = x.outside_pct - L.baseline_outside_pct;
  if (std::isfinite(x.asym_pp) && (int)base_asym.size() >= P.min_comparables) {
    L.baseline_asym_pp = median(base_asym);
    L.change_asym_pp = x.asym_pp - L.baseline_asym_pp;
  }
  const double eps = 1e-9;
  if (L.change_pp >= P.delta_pp - eps) L.state = "MAS_MANO_DE_FUERA";
  else if (L.change_pp <= -P.delta_pp + eps) L.state = "MENOS_MANO_DE_FUERA";
  else L.state = "SIN_CAMBIO";
  L.text = "Mano de fuera en curva " + f1(x.outside_pct) + " % frente a su mediana de " + f1(L.baseline_outside_pct) + " % (" +
           std::to_string(L.comparables) + " comparables): " +
           (L.state == "MAS_MANO_DE_FUERA" ? "galopa más en mano de fuera en las curvas" :
            L.state == "MENOS_MANO_DE_FUERA" ? "galopa menos en mano de fuera en las curvas" : "sin cambio relevante") +
           ". Experimental, sin validar con vídeo; no es un riesgo de lesión.";
  return L;
}

std::string training_lead_trend_json(const LeadTrendStatus& L, const TrainingConfig& c) {
  const auto& P = c.lead;
  std::ostringstream o;
  o << "{\"regla\":\"ML1\",\"activo\":" << (L.enabled ? "true" : "false") << ",\"experimental\":true,\"validado\":false,\"nivel\":\"INFO\""
    << ",\"estado\":" << q(L.state) << ",\"ultima\":" << (L.has_last ? stat_json(L.last) : "null")
    << ",\"comparables\":" << L.comparables << ",\"linea_base_mano_de_fuera_curva_pct\":" << num(L.baseline_outside_pct, 1)
    << ",\"cambio_pp\":" << num(L.change_pp, 1) << ",\"linea_base_asimetria_pp\":" << num(L.baseline_asym_pp, 1) << ",\"cambio_asimetria_pp\":" << num(L.change_asym_pp, 1)
    << ",\"signo_sugerido\":" << (L.suggested_sign != 0 ? num(L.suggested_sign) : "null") << ",\"sesiones_autocalibradas\":" << L.sign_sessions
    << ",\"consistencia_signo\":" << num(L.sign_consistency)
    << ",\"criterio_comparables\":\"mismo sentido de pista, signo de la mano fijado (OPCION) y zancadas en curva ≥ mínimo\""
    << ",\"referencia\":{\"fuente\":\"Parkes 2020, PLoS One 15:e0244105\",\"doi\":\"10.1371/journal.pone.0244105\",\"curva_mano_de_fuera_pct\":17.3,"
       "\"recta_mano_de_fuera_pct\":20.5,\"poblacion\":\"7 PSI, pista antihoraria, 6,0–13,7 m/s\",\"uso\":\"solo contexto, no es un umbral\",\"etiqueta\":\"[E]\"}"
    << ",\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"zancadas_curva_min\":" << P.min_curve_strides << ",\"comparables_min\":" << P.min_comparables
    << ",\"cambio_pp\":" << num(P.delta_pp) << ",\"solo_signo_fijo\":" << (P.only_fixed_sign ? "true" : "false") << ",\"sesiones_signo_min\":" << P.sign_min_sessions
    << ",\"consistencia_signo_min\":" << num(P.sign_min_consistency) << "}"
    << ",\"etiquetas\":{\"dias_ventana\":\"[I]\",\"zancadas_curva_min\":\"[I]\",\"comparables_min\":\"[I]\",\"cambio_pp\":\"[I] sin calibrar\",\"solo_signo_fijo\":\"[I]\","
       "\"sesiones_signo_min\":\"[I]\",\"consistencia_signo_min\":\"[I]\",\"deteccion_mano\":\"[I] sin validar con vídeo ≥ 120 fps\"}"
    << ",\"texto\":" << q(L.text) << ",\"notas\":[";
  for (size_t i = 0; i < L.notes.size(); i++) o << (i ? "," : "") << q(L.notes[i]);
  o << "],\"evidencia\":" << q(EV_ML1) << ",\"nota\":\"experimental; nunca cambia el estado; no es un riesgo de lesión ni un diagnóstico\"}";
  return o.str();
}

}  // namespace avoeq
