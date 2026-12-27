// SY1 en la historia (TRAINING 1.34.0, KB 1.63.0, motor 2.0.0-dev76): tendencia propia de la simetría de la señal
// vertical de la cincha AL TROTE.
//  - Por sesión: grupo TROTE del bloque «simetria» del análisis (EXPLORATORY_MOTION_SYMMETRY, ficha 09): mediana entre
//    ventanas de ln(A1/A2) (amplitud de los dos semitrancos) y de la asimetría temporal (d1 − d2)/(d1 + d2). Sesión APTA
//    con ≥ min_ventanas (5 [I]) ventanas regulares de trote.
//  - Comparables de una sesión j: aptas ANTERIORES en dias_ventana (60 d [I]; la variación crece con el intervalo entre
//    medidas, Pfau 2025 [E-r]), de la misma superficie (Hardeman 2019 [E-r]) y sin la primera sesión apta del caballo
//    (habituación del primer día, Hardeman 2019 [E-r]); las max_comparables (8 [I]) más recientes; hacen falta
//    min_comparables (3 [I]).
//  - Por métrica: línea base = mediana; dispersión = max(1,4826·MAD, suelo) (suelo 0,03 en ln(A1/A2) y 0,01 en la
//    temporal [I]: el MAD con 3 sesiones es inestable); z = (x − mediana)/dispersión; CAMBIO con |z| ≥ k (2 [I], del
//    orden del percentil 90–95 de las diferencias entre días de Sepulveda Caviedes 2018 [E-r, cabeza/pelvis en PSI]).
//  - Persistencia: sesiones de las persistencia_de (3) últimas aptas evaluables con |z| ≥ k en el MISMO sentido que la
//    última; CAMBIO_PERSISTENTE con ≥ persistencia_min (2 [I], como NV1); si no, CAMBIO_PUNTUAL.
// Indicador de la SEÑAL, no del caballo: INFO, sin calibrar, nunca cambia el estado. La cincha no dice qué extremidad
// ni qué lado cambia (Rhodin 2018 [E]: la cruz sigue a la cabeza en las manos y va contraria a la pelvis en los pies),
// y la colocación de la cincha y el suelo también la mueven. Sin vocabulario clínico.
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

double med(std::vector<double> v) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  const size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

const char* const EV_SY1 =
    "SY1: simetría de la señal vertical de la cincha al trote (ln(A1/A2) y asimetría temporal, ficha 09) frente a la línea "
    "base propia. Sin error típico publicado para un sensor en el tronco [NV]: k = 2 y los suelos son de diseño [I], del orden "
    "del percentil 90–95 de las diferencias entre días en PSI en entrenamiento (Sepulveda Caviedes 2018 [E-r], cabeza y pelvis); "
    "misma superficie y sin la primera sesión (Hardeman 2019 [E-r]); ventana reciente (Pfau 2025 [E-r]); la asimetría estable "
    "es frecuente en caballos sin problemas aparentes (Rhodin 2017 [E-r]), por eso solo cuenta el cambio propio; la cruz no "
    "dice qué extremidad cambia (Rhodin 2018 [E]). Indicador de la señal, no del caballo; sin calibrar";

bool apt(const SessionSummary& s, const TrainingConfig::SymmetryTrendCfg& P) {
  return s.sym.present && s.sym.windows >= P.min_windows && std::isfinite(s.sym.amp);
}

struct Eval { SymMetric amp, timing; std::vector<std::string> ids; };

void metric(const std::vector<double>& vals, double x, double floor, int min_n, double k, SymMetric* m) {
  m->value = x;
  if ((int)vals.size() < min_n || !std::isfinite(x)) return;
  m->baseline = med(vals);
  std::vector<double> dev;
  for (double v : vals) dev.push_back(std::fabs(v - m->baseline));
  const double mad = 1.4826 * med(dev);
  m->floor_used = !(mad >= floor);
  m->spread = m->floor_used ? floor : mad;
  if (m->spread > 0) { m->z = (x - m->baseline) / m->spread; m->change = std::fabs(m->z) >= k - 1e-12; }
}

Eval evaluate(const std::vector<const SessionSummary*>& A, size_t j, long first_idx, const TrainingConfig::SymmetryTrendCfg& P) {
  Eval e;
  const SessionSummary& s = *A[j];
  std::vector<const SessionSummary*> cmp;
  for (size_t i = 0; i < j; i++) {
    if (P.skip_first && (long)i == first_idx) continue;
    if (A[i]->day < s.day - P.window_days + 1) continue;
    if (P.same_surface && A[i]->surface != s.surface) continue;
    cmp.push_back(A[i]);
  }
  if ((int)cmp.size() > P.max_comparables) cmp.erase(cmp.begin(), cmp.end() - P.max_comparables);
  std::vector<double> va, vt;
  for (const auto* c : cmp) {
    e.ids.push_back(c->id);
    va.push_back(c->sym.amp);
    if (std::isfinite(c->sym.timing)) vt.push_back(c->sym.timing);
  }
  metric(va, s.sym.amp, P.amp_floor, P.min_comparables, P.k, &e.amp);
  metric(vt, s.sym.timing, P.timing_floor, P.min_comparables, P.k, &e.timing);
  return e;
}

void metric_json(std::ostringstream& o, const SymMetric& m) {
  o << "{\"valor\":" << num(m.value, 4) << ",\"linea_base\":" << num(m.baseline, 4) << ",\"dispersion\":" << num(m.spread, 4)
    << ",\"suelo_usado\":" << (m.floor_used ? "true" : "false") << ",\"z\":" << num(m.z, 2) << ",\"cambio\":" << (m.change ? "true" : "false")
    << ",\"sesiones_mismo_sentido\":" << m.same_sign << "}";
}

}  // namespace

SymmetryTrendStatus training_symmetry_trend(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  const auto& P = c.sy1;
  SymmetryTrendStatus r; r.enabled = P.enabled;
  if (!P.enabled) { r.text = "Desactivado por opción."; return r; }
  std::vector<const SessionSummary*> A;
  for (const auto& s : ok) { if (s.day > at) break; if (apt(s, P)) A.push_back(&s); }
  const long first_idx = A.empty() ? -1 : 0;   // primera sesión apta del caballo (habituación)
  // A queda limitado a la ventana para la serie; los comparables se buscan por día dentro de evaluate().
  if (A.empty() || at - A.back()->day > P.last_max_days) {
    char b[200];
    snprintf(b, sizeof(b), "Sin sesiones con la simetría de la cincha al trote (≥ %d ventanas regulares) en los últimos %d d.", P.min_windows, P.last_max_days);
    r.text = b;
    return r;
  }
  r.available = true;
  const size_t L = A.size() - 1;
  const SessionSummary& last = *A[L];
  r.last_id = last.id; r.last_day = last.day; r.surface = last.surface; r.last_windows = last.sym.windows; r.last_half = last.sym.half;
  if (P.skip_first && first_idx == 0 && L > 0) r.excluded_first = A[0]->id;
  const std::string st = last.state;
  r.coincides_note = st == "RARO" || st == "COJERA" || st == "COJO" || st == "DOLOR" ||
                     (!last.incident_type.empty() && last.incident_type != "NINGUNA");
  Eval el = evaluate(A, L, first_idx, P);
  r.amp = el.amp; r.timing = el.timing; r.comparables = el.ids;
  // Serie (con sus propios z) y persistencia.
  const size_t from = A.size() > (size_t)P.max_series ? A.size() - P.max_series : 0;
  const size_t pfrom = A.size() > (size_t)P.persist_of ? A.size() - P.persist_of : 0;
  for (size_t j = std::min(from, pfrom); j < A.size(); j++) {
    Eval e = (j == L) ? el : evaluate(A, j, first_idx, P);
    if (j >= from) {
      SymPoint p; p.id = A[j]->id; p.surface = A[j]->surface; p.day = A[j]->day; p.windows = A[j]->sym.windows;
      p.amp = A[j]->sym.amp; p.timing = A[j]->sym.timing; p.z_amp = e.amp.z; p.z_timing = e.timing.z;
      r.series.push_back(p);
    }
    if (j >= pfrom) {
      if (std::isfinite(e.amp.z)) r.evaluated++;
      if (r.amp.change && std::isfinite(e.amp.z) && e.amp.z * (r.amp.z > 0 ? 1 : -1) >= P.k - 1e-12) r.amp.same_sign++;
      if (r.timing.change && std::isfinite(e.timing.z) && e.timing.z * (r.timing.z > 0 ? 1 : -1) >= P.k - 1e-12) r.timing.same_sign++;
    }
  }
  char b[600];
  if (!std::isfinite(r.amp.z)) {
    r.state = "POCOS_DATOS";
    snprintf(b, sizeof(b), "Simetría de la cincha al trote: %d sesiones comparables (%s%s) para la última; hacen falta %d para tener la línea base propia.",
             (int)r.comparables.size(), P.same_surface ? "misma superficie, " : "", (std::to_string(P.window_days) + " d").c_str(), P.min_comparables);
    r.text = b;
    return r;
  }
  const bool change = r.amp.change || r.timing.change;
  const int persist = std::max(r.amp.change ? r.amp.same_sign : 0, r.timing.change ? r.timing.same_sign : 0);
  if (!change) r.state = "ESTABLE";
  else r.state = persist >= P.persist_min ? "CAMBIO_PERSISTENTE" : "CAMBIO_PUNTUAL";
  if (!change) {
    snprintf(b, sizeof(b), "Simetría de la señal de la cincha al trote dentro de lo habitual del caballo (z de amplitud %s, temporal %s; %d comparables). ",
             es(r.amp.z, 1).c_str(), es(r.timing.z, 1).c_str(), (int)r.comparables.size());
    r.text = b;
  } else {
    std::string which = r.amp.change && r.timing.change ? "en amplitud (z " + es(r.amp.z, 1) + ") y en tiempo (z " + es(r.timing.z, 1) + ")"
                        : r.amp.change ? "en amplitud (z " + es(r.amp.z, 1) + ")" : "en tiempo (z " + es(r.timing.z, 1) + ")";
    snprintf(b, sizeof(b), "La simetría de la señal de la cincha al trote se sale de lo habitual del caballo %s en la última sesión", which.c_str());
    r.text = b;
    if (r.state == "CAMBIO_PERSISTENTE") { snprintf(b, sizeof(b), ", y en el mismo sentido en %d de las %d últimas", persist, (int)std::min<size_t>(A.size(), P.persist_of)); r.text += b; }
    r.text += ". Puede venir de la colocación de la cincha, del suelo o del propio caballo: conviene verlo trotar en recta antes del próximo "
              "trabajo exigente. La señal no indica qué extremidad ni qué lado. ";
  }
  if (r.coincides_note) r.text += "Coincide con una valoración o incidencia anotada en esa sesión. ";
  r.text += "Indicador de la señal, sin calibrar.";
  return r;
}

std::string training_symmetry_trend_json(const SymmetryTrendStatus& t, const TrainingConfig& c) {
  const auto& P = c.sy1;
  std::ostringstream o;
  o << "{\"regla\":\"SY1\",\"activo\":" << (t.enabled ? "true" : "false") << ",\"disponible\":" << (t.available ? "true" : "false")
    << ",\"estado\":" << q(t.state) << ",\"nivel\":\"INFO\",\"cambia_estado\":false,\"validado\":false,\"aire\":\"TROTE\"";
  if (t.available)
    o << ",\"ultima\":{\"id\":" << q(t.last_id) << ",\"dia\":" << t.last_day << ",\"superficie\":" << q(t.surface) << ",\"ventanas\":" << t.last_windows
      << ",\"similitud_mitades\":" << num(t.last_half, 3) << "}";
  else o << ",\"ultima\":null";
  o << ",\"amplitud\":"; metric_json(o, t.amp);
  o << ",\"temporal\":"; metric_json(o, t.timing);
  o << ",\"comparables\":[";
  for (size_t i = 0; i < t.comparables.size(); i++) o << (i ? "," : "") << q(t.comparables[i]);
  o << "],\"evaluadas_persistencia\":" << t.evaluated << ",\"primera_excluida\":" << q(t.excluded_first)
    << ",\"coincide_valoracion\":" << (t.coincides_note ? "true" : "false") << ",\"serie\":[";
  for (size_t i = 0; i < t.series.size(); i++) {
    const auto& p = t.series[i];
    o << (i ? "," : "") << "{\"id\":" << q(p.id) << ",\"dia\":" << p.day << ",\"superficie\":" << q(p.surface) << ",\"ventanas\":" << p.windows
      << ",\"log_cociente_amplitud\":" << num(p.amp, 4) << ",\"asimetria_temporal\":" << num(p.timing, 4) << ",\"z_amplitud\":" << num(p.z_amp, 2)
      << ",\"z_temporal\":" << num(p.z_timing, 2) << "}";
  }
  o << "],\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"dias_ultima\":" << P.last_max_days << ",\"min_ventanas\":" << P.min_windows
    << ",\"min_comparables\":" << P.min_comparables << ",\"max_comparables\":" << P.max_comparables << ",\"k\":" << num(P.k, 3)
    << ",\"suelo_amplitud\":" << num(P.amp_floor, 4) << ",\"suelo_temporal\":" << num(P.timing_floor, 4) << ",\"persistencia_de\":" << P.persist_of
    << ",\"persistencia_min\":" << P.persist_min << ",\"misma_superficie\":" << (P.same_surface ? "true" : "false")
    << ",\"excluir_primera\":" << (P.skip_first ? "true" : "false") << ",\"max_serie\":" << P.max_series
    << ",\"etiquetas\":{\"dias_ventana\":\"I (E-r Pfau 2025)\",\"dias_ultima\":\"I\",\"min_ventanas\":\"I\",\"min_comparables\":\"I\",\"max_comparables\":\"I\","
       "\"k\":\"I (E-r Sepulveda Caviedes 2018)\",\"suelo_amplitud\":\"I\",\"suelo_temporal\":\"I\",\"persistencia\":\"I\",\"misma_superficie\":\"E-r (Hardeman 2019)\","
       "\"excluir_primera\":\"E-r (Hardeman 2019)\",\"mad_1_4826\":\"E (método)\"},\"calibrado\":false}"
    << ",\"evidencia\":" << q(EV_SY1) << ",\"texto\":" << q(t.text) << "}";
  return o.str();
}

}  // namespace avoeq
