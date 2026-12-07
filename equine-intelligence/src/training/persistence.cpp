// Persistencia de las alertas de locomoción (NV1) y señales coincidentes de sobrecarga (SO1) en la historia
// (TRAINING 1.15.0, KB 1.42.0, motor 2.0.0-dev51).
//  NV1  A7 (zancada a velocidad de referencia) y A8 (últimos 600 m) solo suben a VIGILAR si la caída se repite en las
//       N = 3 últimas sesiones comparables SEGUIDAS (racha desde la última). Hall 2026, StrideSAFE (JAVMA 264(7)) [E-r]:
//       el valor predictivo positivo de una sola carrera «roja» es ≈ 0,08–0,09 y sube a 0,74 con puntuación alta en 3
//       salidas seguidas; trasladar el 3 de carreras a sesiones comparables de trabajo es diseño [I]. Sin persistencia,
//       A7/A8 salen INFO con la racha en el texto. La línea base es la misma de A7/A8 (mediana de las ≤ 12 comparables
//       anteriores a la ventana, ≥ 5) y el umbral también (0,10 m y 0,20 m/s) [I].
//  SO1  cuenta las señales coincidentes de sobrecarga: A9 (V200/VHRmax bajo su línea base), bajada de peso persistente
//       (PE2) y comportamiento anotado por el entrenador (≥ 2 sesiones CANSADO / RARO / MAL / IRRITABLE / NO_COMPLETA en
//       14 días) [I]; irritabilidad, resistencia al ejercicio y no completar el trabajo son el signo más precoz en los
//       estudios longitudinales (Bruin 1994 [E-ag], de Graaf-Roelfsema 2009 [E], Tyler-McGowan 1999 [E-r], McGowan &
//       Whitworth 2008 [E-r]; trotones y otras razas [I-raza]); el apetito NO (ingesta sin cambio, Tyler-McGowan 1999). Con ≥ 2
//       señales se anota «señales coincidentes»; SO1 de la KB pide 2 señales para severidad alta (de Graaf-Roelfsema
//       2009, Wijnberg 2008, trotones [E/I-raza]; Hamlin 2002 [E-r/I-raza]). Sin calibrar: NUNCA cambia el estado.
// No es un diagnóstico ni una predicción de lesiones.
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
std::string upper(std::string s) { for (auto& ch : s) if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A'); return s; }

const char* const EV_NV1 = "NV1 [E-r/I] (estudio 20/11 15:10): Hall 2026, StrideSAFE, VPP ≈ 0,08–0,09 de una sola carrera frente a 0,74 con "
                           "3 salidas seguidas [E-r, reseña]; 3 sesiones comparables de trabajo es diseño [I], sin calibrar";
const char* const EV_SO1 = "SO1 [I] (estudio 20/11 19:08): severidad alta solo con 2 señales (V200/rendimiento, peso, comportamiento); "
                           "de Graaf-Roelfsema 2009 y Wijnberg 2008 (trotones [E/I-raza]), Hamlin 2002 [E-r/I-raza]; conducta (irritabilidad, resistencia "
                           "al ejercicio, no completar el trabajo) como signo precoz: Bruin 1994, Tyler-McGowan 1999, McGowan & Whitworth 2008 "
                           "[E-r/I-raza]; no es un diagnóstico";

}  // namespace

Nv1Run training_nv1_run(const std::vector<double>& xin, double delta, int window, int min_baseline) {
  Nv1Run r;
  r.window = std::max(1, window);
  std::vector<double> x;
  for (double a : xin) if (std::isfinite(a)) x.push_back(a);
  r.n = (int)x.size();
  if (x.empty() || !std::isfinite(delta)) { r.state = "SIN_DATO"; return r; }
  r.last = x.back();
  if (r.n <= r.window) { r.state = "SIN_LINEA_BASE"; return r; }
  int end = r.n - r.window, beg = std::max(0, end - 12);
  std::vector<double> base(x.begin() + beg, x.begin() + end);
  r.baseline_n = (int)base.size();
  if (r.baseline_n < std::max(1, min_baseline)) { r.state = "SIN_LINEA_BASE"; return r; }
  std::sort(base.begin(), base.end());
  size_t m = base.size();
  r.baseline = m % 2 ? base[m / 2] : 0.5 * (base[m / 2 - 1] + base[m / 2]);
  r.threshold = r.baseline - delta;
  r.drop = r.baseline - r.last;
  r.evaluable = true;
  const double eps = 1e-12;
  for (int i = end; i < r.n; i++) if (x[i] <= r.threshold + eps) r.hits++;
  for (int i = r.n - 1; i >= end && x[i] <= r.threshold + eps; i--) r.streak++;
  r.persistent = r.streak >= r.window;
  r.state = r.persistent ? "PERSISTENTE" : (r.streak > 0 || r.hits > 0 ? "PARCIAL" : "SIN_CAIDA");
  return r;
}

PersistenceStatus training_persistence(const std::vector<SessionSummary>& ok, long at, int days_since_last, bool a9,
                                       const BodyWeightStatus& w, const TrainingConfig& c) {
  PersistenceStatus p;
  const auto& P = c.persist;
  p.enabled = P.enabled;
  // NV1: última sesión ≤ «at» con datos de carrera, si está dentro de los días agudos (como A7/A8 en el estado)
  size_t li = ok.size();
  for (size_t i = ok.size(); i-- > 0;) if (ok[i].day <= at) { li = i; break; }
  if (li < ok.size() && days_since_last >= 0 && days_since_last <= c.acute_days && ok[li].race.present) {
    const SessionSummary& s = ok[li];
    p.session_id = s.id; p.session_day = s.day;
    const char* names[3] = {"zancada_v1_m", "zancada_v2_m", "v_ultimos_600m"};
    for (int k = 0; k < 3; k++) {
      double val = k < 2 ? s.race.sl_ref[k] : s.race.v_last_600;
      if (std::isnan(val)) continue;
      Nv1Metric m; m.rule = k < 2 ? "A7" : "A8"; m.metric = names[k];
      m.delta = k < 2 ? c.kb.stride_drop_m : c.kb.final_speed_drop;
      m.run = training_nv1_run(training_drift_series(ok, li, k, c), m.delta, P.min_sessions, c.kb.drift_min_baseline);
      p.metrics.push_back(m);
    }
    if (p.metrics.empty()) p.notes.push_back("la última sesión no trae zancada a velocidad de referencia ni últimos 600 m: NV1 sin dato");
  } else {
    p.notes.push_back("sin sesión con datos de carrera en los últimos " + std::to_string(c.acute_days) + " días: NV1 no se evalúa");
  }
  if (!P.enabled) p.notes.push_back("NV1 desactivado por opción: A7 y A8 vuelven a subir a VIGILAR sin persistencia");
  // SO1: señales coincidentes
  p.a9 = a9;
  p.weight_down = w.available && (w.direction == "BAJA" || w.growth.direction == "BAJA");   // PE2 o SO3 (potros)
  if (P.so1_behaviour) {
    for (const auto& s : ok) {
      if (s.day > at || s.day <= at - P.behaviour_days) continue;
      std::string st = upper(s.state);
      if (st == "CANSADO" || st == "RARO" || st == "MAL" || st == "IRRITABLE" || st == "NO_COMPLETA") { p.behaviour_sessions++; p.behaviour_marks.push_back(training_day_text(s.day) + " " + st); }
    }
    p.behaviour = p.behaviour_sessions >= P.behaviour_min;
  }
  p.signals = (p.a9 ? 1 : 0) + (p.weight_down ? 1 : 0) + (p.behaviour ? 1 : 0);
  if (p.signals >= 2) {
    std::vector<std::string> v;
    if (p.a9) v.push_back("pérdida de forma (A9)");
    if (p.weight_down) v.push_back(w.direction == "BAJA" ? "bajada de peso persistente (PE2)" : "peso por debajo de su tendencia de crecimiento (SO3)");
    if (p.behaviour) v.push_back("comportamiento anotado " + std::to_string(p.behaviour_sessions) + " veces en " + std::to_string(P.behaviour_days) + " días");
    std::string t = std::to_string(p.signals) + " señales coinciden: ";
    for (size_t i = 0; i < v.size(); i++) t += (i ? (i + 1 == v.size() ? " y " : ", ") : "") + v[i];
    t += "; revisar carga, descanso y alimentación con el veterinario; sin calibrar, no cambia el estado ni es un diagnóstico";
    p.so1_text = t;
  }
  return p;
}

std::string training_persistence_json(const PersistenceStatus& p, const TrainingConfig& c) {
  const auto& P = c.persist;
  std::ostringstream o;
  o << "{\"reglas\":[\"NV1\",\"SO1\"],\"activa\":" << (P.enabled ? "true" : "false")
    << ",\"nivel\":\"INFO\",\"validado\":false,\"cambia_estado\":false,\"limita_a7_a8\":" << (P.enabled ? "true" : "false")
    << ",\"parametros\":{\"sesiones_minimas\":" << P.min_sessions << ",\"caida_zancada_m\":" << num(c.kb.stride_drop_m)
    << ",\"caida_velocidad_final\":" << num(c.kb.final_speed_drop) << ",\"min_linea_base\":" << c.kb.drift_min_baseline
    << ",\"so1_comportamiento\":" << (P.so1_behaviour ? "true" : "false") << ",\"dias_comportamiento\":" << P.behaviour_days
    << ",\"min_comportamiento\":" << P.behaviour_min
    << ",\"etiquetas\":{\"sesiones_minimas\":\"E-r/I\",\"caida_zancada_m\":\"E/I\",\"caida_velocidad_final\":\"I\",\"min_linea_base\":\"I\","
       "\"dias_comportamiento\":\"I\",\"min_comportamiento\":\"I\",\"senales_so1\":\"E/E-r/I-raza/I\"}}";
  o << ",\"sesion\":" << q(p.session_id) << ",\"fecha\":" << (p.session_day < 0 ? std::string("null") : q(training_day_text(p.session_day)));
  o << ",\"metricas\":[";
  for (size_t i = 0; i < p.metrics.size(); i++) {
    const Nv1Metric& m = p.metrics[i]; const Nv1Run& r = m.run;
    o << (i ? "," : "") << "{\"regla\":" << q(m.rule) << ",\"metrica\":" << q(m.metric) << ",\"valor\":" << num(r.last)
      << ",\"linea_base\":" << num(r.baseline) << ",\"linea_base_n\":" << r.baseline_n << ",\"umbral\":" << num(r.threshold)
      << ",\"caida\":" << num(r.drop) << ",\"ventana\":" << r.window << ",\"bajo_umbral\":" << (r.evaluable ? std::to_string(r.hits) : "null")
      << ",\"racha\":" << (r.evaluable ? std::to_string(r.streak) : "null")
      << ",\"faltan\":" << (r.evaluable ? std::to_string(std::max(0, r.window - r.streak)) : "null")
      << ",\"persistente\":" << (r.persistent ? "true" : "false") << ",\"estado\":" << q(r.state) << ",\"comparables\":" << r.n << "}";
  }
  o << "],\"so1\":{\"senales\":" << p.signals << ",\"a9\":" << (p.a9 ? "true" : "false") << ",\"peso\":" << (p.weight_down ? "true" : "false")
    << ",\"comportamiento\":" << (P.so1_behaviour ? (p.behaviour ? "true" : "false") : "null")
    << ",\"sesiones_comportamiento\":" << p.behaviour_sessions << ",\"anotaciones\":[";
  for (size_t i = 0; i < p.behaviour_marks.size(); i++) o << (i ? "," : "") << q(p.behaviour_marks[i]);
  o << "],\"coinciden\":" << (p.signals >= 2 ? "true" : "false") << ",\"nivel\":" << (p.signals >= 2 ? "\"AVISO\"" : "null")
    << ",\"texto\":" << q(p.so1_text) << ",\"evidencia\":" << q(EV_SO1) << "}";
  o << ",\"evidencia_nv1\":" << q(EV_NV1) << ",\"notas\":[";
  for (size_t i = 0; i < p.notes.size(); i++) o << (i ? "," : "") << q(p.notes[i]);
  o << "],\"nota\":\"persistencia y señales coincidentes sin calibrar: informativas, no son un diagnóstico ni una predicción de lesiones\"}";
  return o.str();
}

}  // namespace avoeq
