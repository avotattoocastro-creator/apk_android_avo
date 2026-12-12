// EC1 en la historia (TRAINING 1.21.0, KB 1.48.0, motor 2.0.0-dev58): tendencia PROPIA de los latidos prematuros
// candidatos por fase del ECG de la cincha, con la recuperación primero.
//  - Por qué: la lectura de arritmias en pleno ejercicio es poco fiable (acuerdo entre lectores 0–20 %; en la
//    recuperación de 0–5 min 18–82 %, en la de 6–45 min 55–100 %; Trachsel 2011 [E-r, warmblood I-raza]) y en PSI sanos ya hay ectópicos en el
//    máximo (≥ 1 en el 57 %, P90 de 5–10; van Erck-Westergren 2026 [E]). Un recuento aislado dice poco; lo útil para el
//    entrenador es saber si ESTE caballo tiene más candidatos de lo que es habitual en él, sobre todo en la recuperación
//    (donde aparecen más, Ter Woort 2023 [E], y se leen mejor).
//  - Grupos: RECUPERACION (RECUPERACION_0_2MIN + RECUPERACION_TARDIA, solo fases interpretables; fiabilidad MEDIA_ALTA)
//    y MAXIMA (fiabilidad BAJA, solo se informa). Una sesión cuenta con ≥ 100 latidos interpretables en el grupo [I].
//  - Línea base: las sesiones anteriores (≤ 120 d, las 10 más recientes, ≥ 3) del MISMO estrato: con fase MAXIMA
//    (FC > 185 lpm) o sin ella, porque la recuperación tras un galope no es la de un canter [I]. Tasa agrupada
//    λ = (Σ candidatos + 0,5) / Σ latidos (el 0,5 evita que una línea base con 0 candidatos lo marque todo) [I].
//  - «Por encima de lo habitual»: k ≥ 3 candidatos y P(X ≥ k) < 0,01 con X ~ Poisson(λ · latidos de la sesión) [I].
//    REPETIDO: ≥ 2 de las 3 últimas sesiones del grupo por encima (mismo criterio de persistencia que NV1) [I].
// Todo INFO y SIN CALIBRAR: nunca cambia el estado del caballo ni el nivel de A11, y nunca es un diagnóstico.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include "avo_eq/cardio.h"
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
std::string es(double v, int dec) { std::string s = num(v, dec); for (auto& ch : s) if (ch == '.') ch = ','; return s == "null" ? "—" : s; }

const char* const EC1_ALGORITHM = "AVO_EC1_TENDENCIA_V1";
const char* const EV_EC1 = "EC1: Trachsel 2011 [E-r, warmblood I-raza]: acuerdo en la detección de arritmias 0–20 % en ejercicio, 18–82 % en la "
                           "recuperación de 0–5 min y 55–100 % en la de 6–45 min; Ter Woort 2023 [E]: arritmias sobre todo en la recuperación (11 de 21 con arritmia); "
                           "van Erck-Westergren 2026 [E]: ≥ 1 ectópico en el máximo en el 57 % de los PSI con buena actuación, P90 de 5–10. "
                           "Línea base propia, estratos, Poisson y cortes [I], sin calibrar";

struct GroupDef { const char* name; const char* reliability; int phases[2]; int np; };
const GroupDef GROUPS[2] = {{"RECUPERACION", "MEDIA_ALTA", {PH_REC_EARLY, PH_REC_LATE}, 2}, {"MAXIMA", "BAJA", {PH_MAX, PH_MAX}, 1}};

bool make_point(const SessionSummary& z, const GroupDef& g, const TrainingConfig& c, EctopyPoint* out) {
  const CardioSummary& C = z.cardio;
  if (!C.present || C.quality == "NO_UTILIZABLE") return false;
  EctopyPoint p; p.id = z.id; p.day = z.day; p.with_max = C.ph_beats[PH_MAX] > 0;
  bool any = false;
  for (int k = 0; k < g.np; k++) {
    int ph = g.phases[k];
    if (C.ph_interp[ph] != 1) continue;
    any = true; p.beats += C.ph_beats[ph]; p.cand += C.ph_cand[ph]; p.complex += C.ph_complex[ph];
  }
  if (!any || p.beats < c.ect.min_beats) return false;
  p.rate = 1000.0 * p.cand / p.beats;
  *out = p;
  return true;
}

struct Eval { std::string state = "SIN_LINEA_BASE"; int n = 0, beats = 0, cand = 0; double rate = NAN, expected = NAN, p = NAN, ratio = NAN; };

Eval evaluate(const std::vector<EctopyPoint>& pts, size_t j, const TrainingConfig& c) {
  const auto& P = c.ect;
  Eval e;
  for (size_t i = j; i-- > 0 && e.n < P.max_baseline;) {
    if (pts[j].day - pts[i].day > P.window_days) break;
    if (pts[i].with_max != pts[j].with_max) continue;
    e.n++; e.beats += pts[i].beats; e.cand += pts[i].cand;
  }
  if (e.n < P.min_baseline || e.beats <= 0) return e;
  double lambda = (e.cand + P.prior_candidates) / e.beats;   // por latido
  e.rate = 1000.0 * lambda;
  e.expected = lambda * pts[j].beats;
  e.p = poisson_upper_tail(pts[j].cand, e.expected);
  e.ratio = lambda > 0 ? ((double)pts[j].cand / pts[j].beats) / lambda : NAN;
  e.state = pts[j].cand >= P.min_candidates && e.p < P.p_value ? "POR_ENCIMA" : "HABITUAL";
  return e;
}

EctopyGroup eval_group(const std::vector<SessionSummary>& ok, long at, const GroupDef& g, const TrainingConfig& c) {
  const auto& P = c.ect;
  EctopyGroup r; r.group = g.name; r.reliability = g.reliability;
  std::vector<EctopyPoint> pts;
  for (const auto& z : ok) { if (z.day > at) break; EctopyPoint p; if (make_point(z, g, c, &p)) pts.push_back(p); }
  if (pts.empty()) return r;
  for (size_t j = 0; j < pts.size(); j++) pts[j].state = evaluate(pts, j, c).state;
  size_t L = pts.size() - 1;
  Eval e = evaluate(pts, L, c);
  r.has_last = true; r.last = pts[L];
  r.baseline_n = e.n; r.baseline_beats = e.beats; r.baseline_cand = e.cand; r.baseline_rate = e.rate;
  r.expected = e.expected; r.p = e.p; r.ratio = e.ratio; r.state = e.state;
  for (size_t j = pts.size() > (size_t)P.recent ? pts.size() - P.recent : 0; j < pts.size(); j++) {
    r.recent_n++;
    if (pts[j].state == "POR_ENCIMA") r.recent_above++;
    if (pts[j].complex > 0) r.recent_complex++;
  }
  if (r.recent_above >= P.min_repeated) r.state = "REPETIDO";
  for (size_t j = pts.size() > 12 ? pts.size() - 12 : 0; j < pts.size(); j++) r.series.push_back(pts[j]);
  return r;
}

std::string group_sentence(const EctopyGroup& g, const TrainingConfig& c) {
  const auto& P = c.ect;
  std::string where = g.group == "RECUPERACION" ? "En la recuperación" : "En el galope (lectura poco fiable)";
  std::string head = where + ": " + std::to_string(g.last.cand) + (g.last.cand == 1 ? " candidato en " : " candidatos en ") + std::to_string(g.last.beats) + " latidos (" + es(g.last.rate, 1) +
                     " por 1000)";
  if (g.state == "SIN_LINEA_BASE")
    return head + "; faltan sesiones anteriores comparables (" + std::to_string(g.baseline_n) + " de " + std::to_string(P.min_baseline) +
           ", mismo tipo de trabajo).";
  std::string base = "lo habitual en este caballo (" + es(g.baseline_rate, 1) + " por 1000; esperados " + es(g.expected, 1) + ")";
  if (g.state == "REPETIDO")
    return head + ". " + std::to_string(g.recent_above) + " de las " + std::to_string(g.recent_n) + " últimas sesiones por encima de " + base +
           ": revisar el ECG con un veterinario.";
  if (g.state == "POR_ENCIMA")
    return head + ", por encima de " + base + " en una sola sesión: revisar el ECG con un veterinario y ver si se repite.";
  return head + ", dentro de " + base + ".";
}

}  // namespace

double poisson_upper_tail(int k, double mu) {
  if (k <= 0) return 1.0;
  if (!(mu > 0)) return 0.0;
  double cdf = 0.0, lmu = std::log(mu);
  for (int j = 0; j < k; j++) cdf += std::exp(-mu + j * lmu - std::lgamma(j + 1.0));
  return std::min(1.0, std::max(0.0, 1.0 - cdf));
}

EctopyTrendStatus training_ectopy_trend(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  EctopyTrendStatus t; t.enabled = c.ect.enabled;
  if (!t.enabled) { t.state = "DESACTIVADO"; return t; }
  int old_ecg = 0;
  for (const auto& z : ok)
    if (z.day <= at && z.cardio.present && z.cardio.quality != "NO_UTILIZABLE" && z.cardio.ph_interp[0] < 0 && z.cardio.ph_interp[1] < 0 &&
        z.cardio.ph_interp[2] < 0 && z.cardio.ph_interp[3] < 0) old_ecg++;
  for (const auto& g : GROUPS) t.groups.push_back(eval_group(ok, at, g, c));
  const EctopyGroup& rec = t.groups[0];
  const EctopyGroup& mx = t.groups[1];
  if (old_ecg > 0)
    t.notes.push_back(std::to_string(old_ecg) + " sesiones con ECG analizadas antes del motor 2.0.0-dev58 no traen el recuento por fase: "
                      "reanalizarlas para que entren en la línea base");
  if (!rec.has_last && !mx.has_last) {
    t.text = "Sin tendencia de ectopia: hace falta el ECG de la cincha con ≥ " + std::to_string(c.ect.min_beats) +
             " latidos interpretables en la recuperación o en el galope (análisis 2.0.0-dev58 o posterior).";
    return t;
  }
  t.available = true;
  if (rec.has_last) {
    t.state = rec.state;
    t.text = group_sentence(rec, c);
    if (mx.has_last) t.text += " " + group_sentence(mx, c);
  } else {
    t.state = "SIN_RECUPERACION";
    t.text = "Sin recuperación interpretable grabada (dejar la cincha puesta 10–15 min después del trabajo). " + group_sentence(mx, c);
  }
  t.text += " No es un diagnóstico. Sin calibrar.";
  if (rec.has_last && rec.recent_complex > 0)
    t.notes.push_back("parejas, tripletes o rachas en la recuperación en " + std::to_string(rec.recent_complex) + " de las " + std::to_string(rec.recent_n) +
                      " últimas sesiones: enseñar esos tramos del ECG al veterinario");
  if (mx.has_last && mx.state != "SIN_LINEA_BASE" && mx.state != "HABITUAL" && (!rec.has_last || rec.state == "HABITUAL"))
    t.notes.push_back("más candidatos de lo habitual solo en el galope: con la lectura en ejercicio poco fiable, mirar antes la colocación de los "
                      "electrodos y el ruido del ECG");
  return t;
}

std::string training_ectopy_trend_json(const EctopyTrendStatus& t, const TrainingConfig& c) {
  const auto& P = c.ect;
  std::ostringstream o;
  o << "{\"regla\":\"EC1\",\"algoritmo\":\"" << EC1_ALGORITHM << "\",\"activo\":" << (t.enabled ? "true" : "false")
    << ",\"disponible\":" << (t.available ? "true" : "false") << ",\"nivel\":\"INFO\",\"validado\":false,\"cambia_estado\":false,\"diagnostico\":false"
    << ",\"estado\":" << q(t.state) << ",\"grupo_principal\":\"RECUPERACION\",\"texto\":" << q(t.text)
    << ",\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"min_linea_base\":" << P.min_baseline << ",\"max_linea_base\":" << P.max_baseline
    << ",\"sesiones_recientes\":" << P.recent << ",\"min_repetidas\":" << P.min_repeated << ",\"min_latidos\":" << P.min_beats
    << ",\"min_candidatos\":" << P.min_candidates << ",\"p_valor\":" << num(P.p_value, 6) << ",\"candidatos_previos\":" << num(P.prior_candidates)
    << ",\"etiquetas\":{\"orden_recuperacion_primero\":\"E/I\",\"fiabilidad_MAXIMA\":\"E-r/I-raza\",\"fiabilidad_RECUPERACION\":\"E-r/I\","
       "\"estrato_fase_maxima\":\"I\",\"poisson\":\"I\",\"p_valor\":\"I\",\"min_candidatos\":\"I\",\"min_latidos\":\"I\",\"candidatos_previos\":\"I\","
       "\"dias_ventana\":\"I\",\"min_linea_base\":\"I\",\"max_linea_base\":\"I\",\"sesiones_recientes\":\"I\",\"min_repetidas\":\"I\"}}"
    << ",\"grupos\":[";
  auto pt = [&](const EctopyPoint& p) {
    std::ostringstream s;
    s << "{\"fecha\":" << q(training_day_text(p.day)) << ",\"sesion\":" << q(p.id) << ",\"latidos\":" << p.beats << ",\"candidatos\":" << p.cand
      << ",\"complejos\":" << p.complex << ",\"por_1000_latidos\":" << num(p.rate, 2) << ",\"con_fase_maxima\":" << (p.with_max ? "true" : "false")
      << ",\"estado\":" << q(p.state) << "}";
    return s.str();
  };
  for (size_t i = 0; i < t.groups.size(); i++) {
    const EctopyGroup& g = t.groups[i];
    o << (i ? "," : "") << "{\"grupo\":" << q(g.group) << ",\"fiabilidad_lectura\":" << q(g.reliability) << ",\"estado\":" << q(g.state)
      << ",\"ultima\":" << (g.has_last ? pt(g.last) : std::string("null")) << ",\"linea_base\":";
    if (!g.has_last || g.baseline_n == 0) o << "null";
    else o << "{\"sesiones\":" << g.baseline_n << ",\"latidos\":" << g.baseline_beats << ",\"candidatos\":" << g.baseline_cand
           << ",\"por_1000_latidos\":" << num(g.baseline_rate, 2) << "}";
    o << ",\"esperados\":" << num(g.expected, 2) << ",\"p_valor\":" << num(g.p, 6) << ",\"razon_tasas\":" << num(g.ratio, 2)
      << ",\"recientes\":" << (g.has_last ? "{\"sesiones\":" + std::to_string(g.recent_n) + ",\"por_encima\":" + std::to_string(g.recent_above) +
                                               ",\"con_complejos\":" + std::to_string(g.recent_complex) + "}" : std::string("null"))
      << ",\"serie\":[";
    for (size_t j = 0; j < g.series.size(); j++) o << (j ? "," : "") << pt(g.series[j]);
    o << "]}";
  }
  o << "],\"notas\":[";
  for (size_t i = 0; i < t.notes.size(); i++) o << (i ? "," : "") << q(t.notes[i]);
  o << "],\"evidencia\":" << q(EV_EC1)
    << ",\"nota\":\"candidatos a revisar frente a lo habitual en el propio caballo; sin calibrar; no sube el estado ni es un diagnóstico\"}";
  return o.str();
}

}  // namespace avoeq
