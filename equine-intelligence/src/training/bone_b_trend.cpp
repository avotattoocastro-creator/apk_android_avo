// OB2 y OB3 en la historia (TRAINING 1.28.0, KB 1.57.0, motor 2.0.0-dev69): modelo óseo B (Pan 2025 / Anwar 2026) con
// adaptación y reparación sobre las sesiones reales del caballo. EN SOMBRA e INFO. Ver include/avo_eq/bone_b.h.
//  OB2 · integra día a día desde la primera sesión con OB1. El daño entra el día de la sesión; el estímulo de cada día es
//        la mayor velocidad de estímulo de los últimos dias_estimulo días (Anwar usa «la más rápida que se entrena en ese
//        momento», con distancias semanales repartidas por día [E]; la ventana de 7 d es [I]). Días sin sesión = reposo.
//        Como no se conoce el punto de partida, se integra desde tres: SIN_ENTRENAR (0,61 / 0; Pan 2025 [E]),
//        TRAS_DESCANSO (0,864 / 0,460) y EN_FORMA (0,931 / 0,913), mínimos y máximos del programa moderado de Anwar 2026,
//        tabla 4 [E, simulación]. Se informa el central (TRAS_DESCANSO) y el intervalo; el arranque queda «olvidado» cuando
//        el intervalo del índice baja de margen_arranque [I].
//        Tendencia de 28 d: razón = formado/reparado; ACUMULA si > 1 + margen, REPARA si < 1 − margen; si no, EQUILIBRIO.
//  OB3 · proyección desde hoy: SEGUIR_IGUAL (repite los últimos 28 d), SOLO_CANTER (2000 m/día a 7,5 m/s) y DESCANSO de
//        14, 28 y 42 días. Compara opciones; no dice cuál es segura.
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
  return s == "-0" ? "0" : s;
}
std::string q(const std::string& s) { return s.empty() ? "null" : "\"" + json::escape(s) + "\""; }
std::string es(double v, int dec) {
  if (!std::isfinite(v)) return "—";
  char b[40]; snprintf(b, sizeof(b), "%.*f", dec, v);
  std::string s = b; for (auto& ch : s) if (ch == '.') ch = ',';
  return s;
}

const char* const EV_OB = "OB1–OB3: ecuaciones y constantes de Anwar 2026 (arXiv 2603.22680v1, apéndice A y tabla 9; R Soc Open Sci 13:260818) y "
                          "Pan 2025 (bioRxiv 10.1101/2025.04.06.646486) [E, simulación calibrada en PSI de Victoria]; b de Hitchens 2018 [E]. "
                          "Ventana de estímulo, márgenes y punto de partida del caballo [I], sin calibrar; en árabes [I-raza]; en sombra";

}  // namespace

const char* bone_b_start_name(int k) { return k == 0 ? "SIN_ENTRENAR" : k == 1 ? "TRAS_DESCANSO" : "EN_FORMA"; }
BoneBState bone_b_start_state(int k) {
  BoneBState s;                                       // 0,61 / 0 (Pan 2025)
  if (k == 1) { s.f = 0.864; s.damage = 0.460; }      // Anwar 2026, tabla 4, programa moderado: mínimos
  if (k == 2) { s.f = 0.931; s.damage = 0.913; }      // … y máximos
  return s;
}

BoneBStatus training_bone_b(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  const auto& P = c.ob;
  BoneBStatus r; r.enabled = P.enabled;
  if (!P.enabled) { r.state = "DESACTIVADO"; r.text = "Desactivado por opción."; return r; }
  long first = -1;
  for (const auto& s : ok) {
    if (s.day > at || at - s.day >= P.window_days) continue;
    if (!s.race.breed.empty()) r.breed = s.race.breed;
    if (!std::isfinite(s.race.kb_ob_damage0)) { r.sessions_without++; continue; }
    r.sessions++;
    if (first < 0 || s.day < first) first = s.day;
  }
  if (first < 0) { r.text = "Sin sesiones con la entrada del modelo óseo B (OB1): vuelve a analizarlas con este motor."; return r; }
  r.available = true; r.first_day = first; r.days = (int)(at - first + 1);

  // Entrada diaria: varias sesiones el mismo día suman daño y mandan con la más rápida.
  std::vector<BoneBDay> day(r.days);
  std::vector<char> has(r.days, 0);
  for (const auto& s : ok) {
    if (s.day > at || s.day < first || !std::isfinite(s.race.kb_ob_damage0)) continue;
    BoneBDay& d = day[s.day - first];
    d.damage0 += s.race.kb_ob_damage0; has[s.day - first] = 1;
    if (std::isfinite(s.race.kb_ob_vstim) && !(d.v_stim >= s.race.kb_ob_vstim)) d.v_stim = s.race.kb_ob_vstim;
  }
  // El día i de la serie extendida, con el estímulo de su ventana.
  auto input = [&](const std::vector<BoneBDay>& v, int i) {
    BoneBDay x; x.damage0 = v[i].damage0;
    for (int k = std::max(0, i - P.stim_days + 1); k <= i; k++)
      if (std::isfinite(v[k].v_stim) && !(x.v_stim >= v[k].v_stim)) x.v_stim = v[k].v_stim;
    return x;
  };

  const int W = P.trend_days;
  BoneBState st[BONE_B_STARTS];
  double formed[BONE_B_STARTS] = {0}, repaired[BONE_B_STARTS] = {0};
  for (int k = 0; k < BONE_B_STARTS; k++) {
    st[k] = bone_b_start_state(k);
    if (k == 1) {   // punto de partida central configurable
      if (std::isfinite(P.start_f)) st[k].f = P.start_f;
      if (std::isfinite(P.start_damage)) st[k].damage = P.start_damage;
    }
    for (int i = 0; i < r.days; i++) {
      BoneBFlow w = bone_b_advance_day(&st[k], input(day, i), P.model);
      if (i >= r.days - W) { formed[k] += w.formed; repaired[k] += w.repaired; }
      if (k == 1 && ((r.days - 1 - i) % 7 == 0) && (r.days - 1 - i) / 7 < P.max_weeks)
        r.series.push_back({first + i, st[k].damage, st[k].f});
    }
  }
  r.index = st[1].damage; r.bone_fraction = st[1].f;
  r.index_min = r.index_max = r.index;
  for (const auto& s : st) { r.index_min = std::min(r.index_min, s.damage); r.index_max = std::max(r.index_max, s.damage); }
  r.start_forgotten = r.index_max - r.index_min <= P.start_margin;
  for (int i = std::max(0, r.days - W); i < r.days; i++) r.session_days += has[i];

  if (r.days < W) {
    r.state = "INICIANDO";
    r.text = "Modelo óseo con reparación: " + std::to_string(r.days) + " días de historia (mínimo " + std::to_string(W) + "); todavía sin tendencia.";
  } else {
    r.formed = formed[1]; r.repaired = repaired[1];
    auto trend = [&](int k) {
      const double x = repaired[k] > 1e-9 ? formed[k] / repaired[k] : INFINITY;
      return x > 1 + P.balance_margin ? 1 : x < 1 - P.balance_margin ? -1 : 0;
    };
    if (r.repaired > 1e-9) r.ratio = r.formed / r.repaired;
    const int t = trend(1);
    r.trend_firm = trend(0) == t && trend(2) == t;
    r.state = t > 0 ? "ACUMULA" : t < 0 ? "REPARA" : "EQUILIBRIO";
  }

  // OB3 · proyecciones desde el estado central
  auto project = [&](const char* name, int days, const std::vector<BoneBDay>& extra) {
    std::vector<BoneBDay> v = day; v.insert(v.end(), extra.begin(), extra.end());
    BoneBState s = st[1];
    for (int i = r.days; i < (int)v.size(); i++) bone_b_advance_day(&s, input(v, i), P.model);
    BoneBScenario e; e.name = name; e.days = days; e.index = s.damage; e.bone_fraction = s.f;
    if (r.index > 1e-9) e.change_pct = (s.damage / r.index - 1) * 100;
    r.scenarios.push_back(e);
  };
  if (r.days >= W) project("SEGUIR_IGUAL", W, std::vector<BoneBDay>(day.end() - W, day.end()));
  BoneBDay canter; canter.v_stim = P.canter_speed; canter.damage0 = bone_b_distance_damage0(P.canter_speed, P.canter_m, P.model.sigma_max_mpa);
  project("SOLO_CANTER", W, std::vector<BoneBDay>(W, canter));
  for (int d : {14, 28, 42}) project("DESCANSO", d, std::vector<BoneBDay>(d));

  if (r.state != "INICIANDO") {
    r.text = "Modelo óseo con reparación: en " + std::to_string(W) + " días " +
             (r.state == "ACUMULA" ? "se acumula más de lo que se repara" : r.state == "REPARA" ? "se repara más de lo que se acumula" : "lo acumulado y lo reparado van a la par") +
             " (" + es(r.formed, 2) + " frente a " + es(r.repaired, 2) + "); índice " + es(r.index, 2) + " (" + es(r.index_min, 2) + "–" + es(r.index_max, 2) +
             " según el punto de partida). Informativo, sin calibrar: compara opciones de trabajo y descanso, no predice lesiones.";
  }
  if (r.state == "ACUMULA")
    r.notes.push_back("Acumular durante una preparación es lo esperable en el modelo (de 0,46 a 0,91 en el programa moderado publicado); se compensa con descansos.");
  if (!r.start_forgotten)
    r.notes.push_back("El índice todavía depende del estado inicial del caballo, que no se conoce: usa la tendencia y las comparaciones, no el valor.");
  r.notes.push_back("Los días sin sesión grabada cuentan como descanso: si se entrenó sin grabar, el índice sale bajo.");
  if (r.sessions_without > 0) r.notes.push_back(std::to_string(r.sessions_without) + " sesiones sin la entrada del modelo (análisis antiguos o sin GNSS) no cuentan.");
  if (r.breed != "PSI") r.notes.push_back("Constantes de PSI, sin calibrar en esta raza.");
  return r;
}

std::string training_bone_b_json(const BoneBStatus& t, const TrainingConfig& c) {
  const auto& P = c.ob;
  std::ostringstream o;
  o << "{\"regla\":\"OB2\",\"algoritmo\":\"" << BONE_B_ALGORITHM << "\",\"activo\":" << (t.enabled ? "true" : "false") << ",\"disponible\":" << (t.available ? "true" : "false")
    << ",\"estado\":" << q(t.state) << ",\"nivel\":" << (t.applied ? "\"VIGILAR\"" : "\"INFO\"") << ",\"en_sombra\":" << (c.ob.apply_status ? "false" : "true")
    << ",\"cambia_estado\":" << (t.applied ? "true" : "false") << ",\"activado\":" << (c.ob.apply_status ? "true" : "false") << ",\"validado\":false"
    << ",\"raza\":" << q(t.breed) << ",\"sesiones\":" << t.sessions << ",\"sesiones_sin_entrada\":" << t.sessions_without
    << ",\"desde\":" << (t.available ? q(training_day_text(t.first_day)) : std::string("null")) << ",\"dias\":" << t.days
    << ",\"indice\":" << num(t.index) << ",\"indice_min\":" << num(t.index_min) << ",\"indice_max\":" << num(t.index_max)
    << ",\"arranque_olvidado\":" << (t.start_forgotten ? "true" : "false") << ",\"fraccion_osea\":" << num(t.bone_fraction)
    << ",\"ventana\":{\"dias\":" << P.trend_days << ",\"dias_con_sesion\":" << t.session_days << ",\"formado\":" << num(t.formed) << ",\"reparado\":" << num(t.repaired)
    << ",\"razon\":" << num(t.ratio, 3) << ",\"tendencia_firme\":" << (t.trend_firm ? "true" : "false") << "},\"proyeccion\":{\"regla\":\"OB3\",\"escenarios\":[";
  for (size_t i = 0; i < t.scenarios.size(); i++) {
    const auto& e = t.scenarios[i];
    o << (i ? "," : "") << "{\"escenario\":" << q(e.name) << ",\"dias\":" << e.days << ",\"indice\":" << num(e.index) << ",\"cambio_pct\":" << num(e.change_pct, 1)
      << ",\"fraccion_osea\":" << num(e.bone_fraction) << "}";
  }
  o << "]},\"serie_semanal\":[";
  for (size_t i = 0; i < t.series.size(); i++)
    o << (i ? "," : "") << "{\"fecha\":" << q(training_day_text(t.series[i].day)) << ",\"indice\":" << num(t.series[i].index) << ",\"fraccion_osea\":" << num(t.series[i].bone_fraction) << "}";
  o << "],\"parametros\":{\"sigma0_mpa\":" << num(P.model.sigma0_mpa) << ",\"sigma_max_mpa\":" << num(P.model.sigma_max_mpa) << ",\"sigma_reposo_mpa\":" << num(P.model.sigma_rest_mpa)
    << ",\"etiqueta_constantes\":" << q(t.breed == "PSI" ? "E" : "I-raza") << ",\"dias_estimulo\":" << P.stim_days << ",\"dias_tendencia\":" << P.trend_days
    << ",\"margen_equilibrio\":" << num(P.balance_margin) << ",\"margen_arranque\":" << num(P.start_margin) << ",\"dias_ventana\":" << P.window_days
    << ",\"canter_m_dia\":" << num(P.canter_m) << ",\"canter_m_s\":" << num(P.canter_speed) << ",\"pasos_dia\":" << P.model.steps_per_day
    << ",\"etiqueta\":\"I\",\"calibrado\":false},\"notas\":[";
  for (size_t i = 0; i < t.notes.size(); i++) o << (i ? "," : "") << q(t.notes[i]);
  o << "],\"evidencia\":" << q(EV_OB) << ",\"texto\":" << q(t.text) << ",\"nota\":\"en sombra: el indice oficial no cambia; no es una prediccion de lesiones\"}";
  return o.str();
}

}  // namespace avoeq
