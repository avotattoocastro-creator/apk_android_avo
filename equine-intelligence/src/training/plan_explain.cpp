// Planificador semanal, capa 3 (TRAINING 1.22.0, KB-1 1.49.0): explicación y confianza de la propuesta.
// Diseño del estudio ampliado de 18/11/2026 («Capa 3: explicación y confianza»): cada recomendación lleva la regla que
// la generó, los números y un nivel de confianza que depende de las semanas de datos; la interfaz distingue la evidencia
// [E] de los umbrales propios [I], y ninguna mejora de la V200 autoriza por sí sola a subir la carga de alta velocidad.
//  EX1  proyección de las ventanas de 30 d de A1 (canter > 44 km) y A2 (galope > 6 km; Verheyen 2006 [E-r], la fuente
//       los da juntos) con la semana propuesta: realizado + propuesto; DENTRO / CERCA (≥ 90 % [I]) / SUPERA.
//  EX2  confianza de la propuesta: ALTA con ≥ 6 de 8 semanas con datos de carga y ≥ 80 % de las sesiones de 28 d con
//       bloque GNSS; MEDIA con ≥ 3 semanas y ≥ 50 %; si no, BAJA. Sin edad o en árabes (pautas extrapoladas del PSI)
//       como mucho MEDIA, y tope MEDIA mientras las pautas no estén calibradas con datos propios. Todo [I].
//  EX3  V200 de los últimos 30 d frente a la mediana de las de los 60 d anteriores (mismo método): si sube más que su
//       ruido (TE 3 %, VT1), se dice expresamente que el plan no sube por ello la carga de alta velocidad.
//  EX4  (TRAINING 1.30.0, KB 1.59.0) A3 proyectada: galope rápido de los 30 d que acaban el último día de la semana
//       (hecho + propuesto) frente a los 30 d anteriores; SUPERA si el cociente > 1,4 (Estberg 1996 [E]), CERCA desde
//       el 90 % [I]; margen_m = metros que aún caben sin pasar de 1,4.
//  EX5  P5 proyectada: media diaria de galope rápido de 60 d con la semana propuesta frente al P75 propio (Estberg 1998
//       [E-r]); SUPERA solo si también la parte fuera del último mes supera el P75 (Hitchens 2018 [E]), como P5.
//  EX6  A6C proyectada al último rápido propuesto: (días de galope 60 d / 90 d) + 1 ≤ 1,6 (Choi & Parkin 2025 [E]);
//       y A5/A6: días sin rápido hasta el primer rápido propuesto (≥ 60 d A5, Carrier 1998 [E]; ≥ 90 d A6 [E]).
//  EX7  carreras previstas con distancia (opción «carreras_previstas» con objetos {fecha, distancia_m}): su distancia
//       entra como galope > 14 m/s en EX1, EX4 y EX5 (fracción 1,0 [I]); sin distancia se avisa como hasta ahora.
//  EX8  (TRAINING 1.31.0, KB 1.60.0) horizonte de N semanas (4 por defecto [I]) repitiendo la semana tipo: en qué
//       semana saltaría A1, A2, A3, P5, A6B o A6C con sus umbrales vigentes si la progresión no cambia.
//  EX9  (TRAINING 1.33.0, KB 1.62.0) desviación de la última sesión con datos de pista (≤ desviacion_dias, 14 d [I])
//       frente a su línea base de A7 (zancada a la 1.ª y 2.ª velocidad de referencia) y A8 (últimos 600 m): mismas
//       comparables (superficie, franja, going, pendiente, jinete y peso) y mediana de hasta 12 sesiones anteriores a las 3
//       últimas que A7/A8; cambio = última − línea base; BAJO_UMBRAL si cae ≥ el umbral de A7 (0,10 m, Wong 2023 [E]) o de
//       A8 (0,20 m/s, Schrurs 2024 [E]); ALERTA_ACTIVA si A7/A8 ya saltan (2 de 3 o CUSUM); POR_ENCIMA si sube ≥ el umbral.
//       Se escribe en el porqué de cada rápido propuesto y, con BAJO_UMBRAL o ALERTA_ACTIVA, una pauta de revisar antes.
// Todo SIN CALIBRAR e informativo: no cambia la propuesta ni el estado del caballo; no predice lesiones.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>
#include <sstream>
#include "avo_eq/training.h"

namespace avoeq {
namespace {

const double kNaN = std::nan("");

std::string num(double v) {
  if (std::isnan(v) || std::isinf(v)) return "null";
  char b[48]; snprintf(b, sizeof(b), "%.6g", v); return b;
}
std::string q(const std::string& s) { return "\"" + json::escape(s) + "\""; }
std::string qn(const std::string& s) { return s.empty() ? std::string("null") : q(s); }
double med(std::vector<double> v) {
  if (v.empty()) return kNaN;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}
int rank(const std::string& c) { return c == "ALTA" ? 2 : c == "MEDIA" ? 1 : 0; }
const char* level(int r) { return r >= 2 ? "ALTA" : r == 1 ? "MEDIA" : "BAJA"; }

// Etiqueta de evidencia de cada regla del planificador (misma que en la base científica).
const char* rule_label(const std::string& r) {
  if (r == "PLANIFICADOR_P1") return "P1: E (práctica, Morrice-West 2020) / I (objetivo)";
  if (r == "PLANIFICADOR_P2") return "P2: E (día libre, práctica) / I (separación)";
  if (r == "PLANIFICADOR_P3") return "P3: E (intervalo entre carreras) / I";
  if (r == "PLANIFICADOR_P4") return "P4: E (4 semanas lentas, Morrice-West 2020)";
  if (r == "PLANIFICADOR_P7") return "P7: E-r (Carrier 1998) / I";
  if (r == "PLANIFICADOR_DM1") return "DM1: E (Oliveira 2006, n = 42) / I";
  if (r == "RECUPERACION_RT1") return "RT1: E-r (glucógeno 48–72 h) / I (72 h)";
  if (r == "RECUPERACION_RT2") return "RT2: I";
  return "I";
}

}  // namespace

double training_plan_race_distance(const TrainingConfig& c, long day) {
  for (const auto& r : c.planner.race_distance_m) if (r.first == day) return r.second;
  return kNaN;
}

// EX4–EX6. daily: día (≤ at) → (galope rápido, canter) de las sesiones con bloque de carga.
void training_plan_project_long(WeekPlan* wp, const std::map<long, std::pair<double, double>>& daily, long at, long first_day,
                                const TrainingConfig& c) {
  WeekPlan& w = *wp;
  PlanExplanation& e = w.ex;
  const auto& P = c.planner;
  const auto& kc = c.kb;
  char b[600];
  const long to = w.to_day;
  const double fast_m = !std::isnan(w.fast_max_m) ? w.fast_max_m : w.fast_ref_m;
  // Días propuestos con galope: RAPIDO (distancia propia) y CARRERA (distancia de la opción, si la hay).
  std::map<long, double> plan;      // día → metros (NaN: desconocidos)
  for (const auto& x : w.days) {
    if (x.done || x.day <= at) continue;
    if (x.type == "RAPIDO") plan[x.day] = fast_m;
    else if (x.type == "CARRERA") { double rd = training_plan_race_distance(c, x.day); plan[x.day] = std::isnan(rd) ? kNaN : rd * P.race_gallop_fraction; }
  }
  auto done_sum = [&](long a, long z) {
    double s = 0;
    for (auto it = daily.lower_bound(a); it != daily.end() && it->first <= z; ++it) s += it->second.first;
    return s;
  };
  auto plan_sum = [&](long a, long z, bool* unknown) {
    double s = 0;
    for (const auto& x : plan) if (x.first >= a && x.first <= z) { if (std::isnan(x.second)) *unknown = true; else s += x.second; }
    return s;
  };
  bool has_load = !daily.empty();
  const char* no_load = "sin sesiones con bloque de carga GNSS";

  // ---- EX4: A3 rampa 30/30 d
  {
    PlanProjectionLong p;
    p.rule = "A3_RAMPA"; p.unit = "COCIENTE"; p.from_day = to - 29; p.to_day = to;
    p.limit = kc.ramp_ratio; p.watch = P.ex_watch_fraction * kc.ramp_ratio;
    p.label = "umbral E (Estberg 1996: +40 % de trabajo rápido, OR 3,9) / ventanas 30/30 d, proyección y CERCA al 90 % I";
    bool unk = false;
    if (!has_load) { p.state = "SIN_DATOS"; p.reason = no_load; }
    else if (first_day > to - 59) { p.state = "SIN_DATOS"; p.reason = "menos de 60 d de historia al final de la semana"; }
    else {
      p.done_m = done_sum(p.from_day, to);
      p.planned_m = plan_sum(p.from_day, to, &unk);
      p.prev_m = done_sum(to - 59, to - 30);
      if (unk) { p.state = "SIN_DATOS"; p.reason = "distancia de un rápido o de una carrera propuestos desconocida"; p.planned_m = kNaN; }
      else {
        p.projected_m = p.done_m + p.planned_m;
        if (p.prev_m <= 0) { p.state = "DENTRO"; p.reason = "sin galope rápido en los 30 d anteriores: A3 no aplica (lo cubren A5/A6)"; }
        else {
          p.value = p.projected_m / p.prev_m;
          p.room_m = std::max(0.0, kc.ramp_ratio * p.prev_m - p.done_m);
          if (p.projected_m < kc.ramp_min_m) { p.state = "DENTRO"; p.reason = "menos del mínimo de galope en 30 d para A3"; }
          else p.state = p.value > kc.ramp_ratio ? "SUPERA" : p.value >= p.watch ? "CERCA" : "DENTRO";
        }
        snprintf(b, sizeof(b), "galope rápido de los 30 d del %s al %s: %.0f m (%.0f hechos + %.0f propuestos) frente a %.0f m en los 30 d anteriores%s",
                 kb_day_text(p.from_day).c_str(), kb_day_text(to).c_str(), p.projected_m, p.done_m, p.planned_m, p.prev_m,
                 std::isnan(p.value) ? "" : ("; cociente " + num(std::round(p.value * 100) / 100) + " (A3 con más de " + num(kc.ramp_ratio) + ")").c_str());
        p.text = b;
      }
    }
    e.proj_long.push_back(p);
  }

  // ---- EX5: P5 media diaria de 60 d frente al P75 propio
  {
    PlanProjectionLong p;
    p.rule = "PLANIFICADOR_P5"; p.unit = "M_DIA"; p.from_day = to - (P.p5_window_days - 1); p.to_day = to;
    p.limit = w.p5_p75_m; p.watch = std::isnan(w.p5_p75_m) ? kNaN : P.ex_watch_fraction * w.p5_p75_m;
    p.label = "umbral E-r (Estberg 1998: 60 d > P75) y E (Hitchens 2018: el último mes no cuenta) / P75 propio y proyección I";
    bool unk = false;
    if (!has_load) { p.state = "SIN_DATOS"; p.reason = no_load; }
    else if (std::isnan(w.p5_p75_m)) { p.state = "SIN_DATOS"; p.reason = "sin P75 propio (hacen falta " + std::to_string(P.p5_min_history_days) + " d de historia)"; }
    else {
      double days = (double)P.p5_window_days;
      p.done_m = done_sum(p.from_day, to);
      p.planned_m = plan_sum(p.from_day, to, &unk);
      long old_to = to - 30;
      p.older_mean_m = old_to >= p.from_day ? done_sum(p.from_day, old_to) / (double)(old_to - p.from_day + 1) : kNaN;
      if (unk) { p.state = "SIN_DATOS"; p.reason = "distancia de un rápido o de una carrera propuestos desconocida"; p.planned_m = kNaN; }
      else {
        p.projected_m = p.done_m + p.planned_m;
        p.value = p.projected_m / days;
        p.room_m = std::max(0.0, w.p5_p75_m * days - p.done_m);
        bool older_over = !std::isnan(p.older_mean_m) && p.older_mean_m > w.p5_p75_m;
        if (p.value > w.p5_p75_m && older_over) p.state = "SUPERA";
        else if (p.value > w.p5_p75_m) { p.state = "CERCA"; p.reason = "por encima del P75 solo por el último mes (no cuenta como acumulación sostenida)"; }
        else p.state = p.value >= p.watch ? "CERCA" : "DENTRO";
        snprintf(b, sizeof(b), "media de galope rápido de %d d con la semana propuesta: %.0f m/día frente a su P%.0f propio de %.0f m/día (fuera del último mes %.0f m/día)",
                 P.p5_window_days, p.value, P.p5_percentile, w.p5_p75_m, p.older_mean_m);
        p.text = b;
      }
    }
    e.proj_long.push_back(p);
  }

  // Días de galope reales (≥ mínimo de sesión rápida) y propuestos.
  std::vector<long> gdays;
  for (const auto& x : daily) if (x.second.first >= kc.gallop_session_min_m) gdays.push_back(x.first);
  long last_real = gdays.empty() ? -1 : gdays.back();
  std::vector<long> pdays;
  for (const auto& x : plan) if (std::isnan(x.second) || x.second >= kc.gallop_session_min_m) pdays.push_back(x.first);

  // ---- EX6a: A6C cociente de galope al último rápido propuesto
  {
    PlanProjectionLong p;
    p.rule = "A6C_COCIENTE_GALOPE"; p.unit = "COCIENTE";
    p.limit = kc.gallop_ratio_max; p.watch = kc.gallop_ratio_max + P.ex_a6c_watch_margin;
    p.label = "umbral E (Choi & Parkin 2025: (g60/g90) + 1 ≤ 1,6, OR 2,19) / proyección y margen de CERCA I (bajo es peor)";
    if (!has_load) { p.state = "SIN_DATOS"; p.reason = no_load; }
    else if (pdays.empty()) { p.state = "SIN_DATOS"; p.reason = "sin rápidos ni carreras propuestos en la semana"; }
    else {
      long last = pdays.back();
      p.to_day = last; p.from_day = last - 89;
      if (first_day > last - 89) { p.state = "SIN_DATOS"; p.reason = "menos de 90 d de historia antes del último rápido propuesto"; }
      else {
        std::set<long> all(gdays.begin(), gdays.end());
        all.insert(pdays.begin(), pdays.end());
        p.g60 = 0; p.g90 = 0;
        for (long d : all) { if (d >= last - 59 && d <= last) p.g60++; if (d >= last - 89 && d <= last) p.g90++; }
        p.value = (double)p.g60 / p.g90 + 1.0;
        p.state = p.value <= p.limit + 1e-9 ? "SUPERA" : p.value <= p.watch + 1e-9 ? "CERCA" : "DENTRO";
        snprintf(b, sizeof(b), "al último rápido propuesto (%s): %d días de galope en 60 d y %d en 90 d, cociente %.2f (A6C con %.1f o menos)",
                 kb_day_text(last).c_str(), p.g60, p.g90, p.value, p.limit);
        p.text = b;
      }
    }
    e.proj_long.push_back(p);
  }

  // ---- EX6b: A5/A6 días sin rápido hasta el primer rápido propuesto
  {
    PlanProjectionLong p;
    p.rule = "A5A6_VUELTA"; p.unit = "DIAS";
    p.limit = kc.tendon_rest_days; p.watch = kc.return_rest_days;
    p.label = "umbrales E (Carrier 1998: ≥ 60 d sin rápido; Choi & Parkin 2025: ≥ 90 d, OR 3,10) / proyección I";
    if (!has_load) { p.state = "SIN_DATOS"; p.reason = no_load; }
    else if (pdays.empty()) { p.state = "SIN_DATOS"; p.reason = "sin rápidos ni carreras propuestos en la semana"; }
    else {
      long f = pdays.front();
      long ref = last_real >= 0 ? last_real : daily.begin()->first;
      p.first_fast_day = f; p.from_day = ref; p.to_day = f;
      p.value = (double)(f - ref);
      p.state = p.value >= p.limit ? "SUPERA" : p.value >= p.watch ? "CERCA" : "DENTRO";
      snprintf(b, sizeof(b), "el primer rápido propuesto (%s) llega tras %.0f días sin trabajo rápido%s", kb_day_text(f).c_str(), p.value,
               last_real >= 0 ? "" : " (desde la primera sesión con carga)");
      p.text = b;
    }
    e.proj_long.push_back(p);
  }

  // Pautas (solo lo que se activaría con la semana propuesta).
  for (const auto& p : e.proj_long) {
    if (p.state == "SUPERA" && p.rule == "A3_RAMPA") {
      snprintf(b, sizeof(b), "con la semana propuesta, A3 se activaría: %s; caben %.0f m más de galope rápido en la ventana (proyección sin calibrar)", p.text.c_str(), p.room_m);
      w.notes.push_back({"PLANIFICADOR_EX4", b, "Estberg 1996 (+40 % en 2 meses, OR 3,9) [E]; ventanas 30/30 d y proyección [I]"});
    } else if (p.state == "SUPERA" && p.rule == "PLANIFICADOR_P5") {
      snprintf(b, sizeof(b), "con la semana propuesta, P5 seguiría por encima del P75 propio: %s (proyección sin calibrar)", p.text.c_str());
      w.notes.push_back({"PLANIFICADOR_EX5", b, "Estberg 1998 [E-r]; Hitchens 2018 [E]; P75 propio y proyección [I]"});
    } else if (p.state == "SUPERA" && p.rule == "A6C_COCIENTE_GALOPE") {
      snprintf(b, sizeof(b), "con la semana propuesta, el galope seguiría espaciado: %s; valorar repartir mejor los rápidos (proyección sin calibrar)", p.text.c_str());
      w.notes.push_back({"PLANIFICADOR_EX6", b, "Choi & Parkin 2025 (Seúl) [E]; proyección [I]"});
    } else if ((p.state == "SUPERA" || p.state == "CERCA") && p.rule == "A5A6_VUELTA") {
      snprintf(b, sizeof(b), "%s: abre la ventana de vuelta de %s (subir la distancia rápida poco a poco%s; proyección sin calibrar)", p.text.c_str(),
               p.state == "SUPERA" ? "A6" : "A5", p.state == "SUPERA" ? "; considerar ecografía de los tendones flexores antes" : "");
      w.notes.push_back({"PLANIFICADOR_EX6", b, "Carrier 1998 [E]; Choi & Parkin 2025 [E]; proyección [I]"});
    }
  }
}

// EX8 (TRAINING 1.31.0, KB 1.60.0): horizonte de varias semanas repitiendo la semana tipo.
// Supuesto [I]: las semanas 2…N repiten día a día la semana actual (lo hecho con su carga real y lo propuesto con la
// distancia rápida propuesta y el canter mediano propio de 30 d); un día CARRERA no se repite (cuenta como LENTO) y las
// carreras previstas que caen en el horizonte suman su distancia como galope (EX7). Para cada semana se evalúan las
// reglas de carga con sus umbrales vigentes: A1 (canter 30 d), A2 (galope 30 d), A3 (rampa 30/30 d), P5 (60 d frente al
// P75 propio), A6B (≤ 2 días de galope en 60 d) y A6C (cociente de galope). Dice en qué semana saltaría cada una.
void training_plan_project_horizon(WeekPlan* wp, const std::map<long, std::pair<double, double>>& daily, long at, long first_day,
                                   const TrainingConfig& c) {
  WeekPlan& w = *wp;
  PlanHorizon& h = w.ex.horizon;
  h = PlanHorizon();
  const auto& P = c.planner;
  const auto& kc = c.kb;
  h.weeks = P.ex_horizon_weeks;
  if (P.ex_horizon_weeks <= 0) { h.reason = "desactivado"; return; }
  if (daily.empty()) { h.reason = "sin sesiones con bloque de carga GNSS"; return; }
  if (w.days.empty()) { h.reason = "semana sin días"; return; }
  // Canter mediano propio de 30 d en días con y sin rápido (como EX1).
  std::vector<double> cf, cs, ca;
  for (const auto& x : daily) {
    if (x.first <= at - 30 || x.first > at) continue;
    ca.push_back(x.second.second);
    (x.second.first >= kc.gallop_session_min_m ? cf : cs).push_back(x.second.second);
  }
  const double canter_fast = cf.empty() ? med(ca) : med(cf), canter_slow = cs.empty() ? med(ca) : med(cs);
  const double fast_m = !std::isnan(w.fast_max_m) ? w.fast_max_m : w.fast_ref_m;
  // Semana tipo: desplazamiento (0–6) → (galope, canter). race_k: días CARRERA de la semana propuesta.
  struct T { long off; double g, cn; bool race; double race_g; };
  std::vector<T> tpl;
  for (const auto& x : w.days) {
    T t{x.day - w.from_day, 0, 0, false, kNaN};
    if (x.done || x.day <= at) {
      auto it = daily.find(x.day);
      if (it != daily.end()) { t.g = it->second.first; t.cn = it->second.second; }
    } else if (x.type == "RAPIDO") {
      if (std::isnan(fast_m)) { h.reason = "sin distancia rápida propia para los rápidos propuestos"; return; }
      if (std::isnan(canter_fast)) { h.reason = "sin días con canter en 30 d para estimar el canter de los días propuestos"; return; }
      t.g = fast_m; t.cn = canter_fast;
    } else if (x.type == "LENTO" || x.type == "CARRERA") {
      if (std::isnan(canter_slow)) { h.reason = "sin días con canter en 30 d para estimar el canter de los días propuestos"; return; }
      t.cn = canter_slow;   // CARRERA: en las semanas repetidas cuenta como LENTO [I]
      if (x.type == "CARRERA") {
        t.race = true; t.cn = 0;
        double rd = training_plan_race_distance(c, x.day);
        t.race_g = std::isnan(rd) ? kNaN : rd * P.race_gallop_fraction;
      }
    }
    tpl.push_back(t);
  }
  // Serie diaria extendida: lo hecho (≤ at) + las N semanas supuestas.
  std::map<long, std::pair<double, double>> sim;
  for (const auto& x : daily) if (x.first <= at) sim[x.first] = x.second;
  std::set<long> races(kc.planned_race_days.begin(), kc.planned_race_days.end());
  for (int k = 1; k <= h.weeks; k++) {
    for (const auto& t : tpl) {
      long d = w.from_day + 7L * (k - 1) + t.off;
      if (d <= at) continue;
      double g = t.g, cn = t.cn;
      if (t.race && k == 1) {
        h.races_in_horizon++;
        if (std::isnan(t.race_g)) { h.races_without_distance = true; g = 0; } else g = t.race_g;
      } else if (t.race) cn = canter_slow;
      if (k >= 2 && races.count(d)) {   // carrera prevista en una semana repetida
        h.races_in_horizon++;
        double rd = training_plan_race_distance(c, d);
        if (std::isnan(rd)) { h.races_without_distance = true; g = 0; } else g = rd * P.race_gallop_fraction;
        cn = 0;
      }
      sim[d] = {g, cn};
    }
  }
  for (const auto& t : tpl) {
    if (t.race) continue;
    h.week_gallop_m = (std::isnan(h.week_gallop_m) ? 0 : h.week_gallop_m) + t.g;
    h.week_canter_m = (std::isnan(h.week_canter_m) ? 0 : h.week_canter_m) + t.cn;
    if (t.g >= kc.gallop_session_min_m) h.week_fast_days++;
  }
  auto sum = [&](long a, long z, bool gallop) {
    double s = 0;
    for (auto it = sim.lower_bound(a); it != sim.end() && it->first <= z; ++it) s += gallop ? it->second.first : it->second.second;
    return s;
  };
  auto gdays = [&](long a, long z) {
    int n = 0;
    for (auto it = sim.lower_bound(a); it != sim.end() && it->first <= z; ++it) if (it->second.first >= kc.gallop_session_min_m) n++;
    return n;
  };
  h.available = true;
  const char* rules[] = {"A1_CANTER_30D", "A2_GALOPE_30D", "A3_RAMPA", "PLANIFICADOR_P5", "A6B_POCO_GALOPE_60D", "A6C_COCIENTE_GALOPE"};
  for (const char* r : rules) { PlanHorizonFirst f; f.rule = r; h.first.push_back(f); }
  int worst = -1;
  auto srank = [](const std::string& s) { return s == "SUPERA" ? 2 : s == "CERCA" ? 1 : s == "DENTRO" ? 0 : -1; };
  for (int k = 1; k <= h.weeks; k++) {
    PlanHorizonWeek wk;
    wk.week = k; wk.from_day = w.from_day + 7L * (k - 1); wk.to_day = w.to_day + 7L * (k - 1);
    const long to = wk.to_day;
    wk.gallop_m = sum(wk.from_day, to, true); wk.canter_m = sum(wk.from_day, to, false);
    auto three = [](double v, double lim, double watch) { return v > lim ? "SUPERA" : v >= watch ? "CERCA" : "DENTRO"; };
    {   // A1
      PlanHorizonRule r; r.rule = "A1_CANTER_30D"; r.unit = "M";
      r.limit = kc.canter_30d_limit_km * 1000; r.watch = kc.canter_30d_watch_km * 1000;
      r.value = sum(to - 29, to, false); r.state = three(r.value, r.limit, r.watch);
      wk.rules.push_back(r);
    }
    {   // A2
      PlanHorizonRule r; r.rule = "A2_GALOPE_30D"; r.unit = "M";
      r.limit = kc.gallop_30d_limit_km * 1000; r.watch = P.ex_watch_fraction * r.limit;
      r.value = sum(to - 29, to, true); r.state = three(r.value, r.limit, r.watch);
      wk.rules.push_back(r);
    }
    {   // A3
      PlanHorizonRule r; r.rule = "A3_RAMPA"; r.unit = "COCIENTE";
      r.limit = kc.ramp_ratio; r.watch = P.ex_watch_fraction * kc.ramp_ratio;
      if (first_day > to - 59) { r.state = "SIN_DATOS"; r.reason = "menos de 60 d de historia"; }
      else {
        double cur = sum(to - 29, to, true), prev = sum(to - 59, to - 30, true);
        if (prev <= 0) { r.state = "DENTRO"; r.reason = "sin galope rápido en los 30 d anteriores (lo cubren A5/A6)"; }
        else {
          r.value = cur / prev;
          if (cur < kc.ramp_min_m) { r.state = "DENTRO"; r.reason = "menos del mínimo de galope en 30 d para A3"; }
          else r.state = three(r.value, r.limit, r.watch);
        }
      }
      wk.rules.push_back(r);
    }
    {   // P5
      PlanHorizonRule r; r.rule = "PLANIFICADOR_P5"; r.unit = "M_DIA";
      r.limit = w.p5_p75_m; r.watch = std::isnan(w.p5_p75_m) ? kNaN : P.ex_watch_fraction * w.p5_p75_m;
      if (std::isnan(w.p5_p75_m)) { r.state = "SIN_DATOS"; r.reason = "sin P75 propio"; }
      else {
        long from = to - (P.p5_window_days - 1), old_to = to - 30;
        r.value = sum(from, to, true) / (double)P.p5_window_days;
        double older = old_to >= from ? sum(from, old_to, true) / (double)(old_to - from + 1) : kNaN;
        bool older_over = !std::isnan(older) && older > w.p5_p75_m;
        if (r.value > w.p5_p75_m && older_over) r.state = "SUPERA";
        else if (r.value > w.p5_p75_m) { r.state = "CERCA"; r.reason = "por encima del P75 solo por el último mes"; }
        else r.state = r.value >= r.watch ? "CERCA" : "DENTRO";
      }
      wk.rules.push_back(r);
    }
    {   // A6B (bajo es peor): días de galope en 60 d
      PlanHorizonRule r; r.rule = "A6B_POCO_GALOPE_60D"; r.unit = "DIAS";
      r.limit = kc.low_gallop_60d_max_days; r.watch = kc.low_gallop_60d_max_days + P.ex_horizon_a6b_watch_days;
      if (first_day > to - 59) { r.state = "SIN_DATOS"; r.reason = "menos de 60 d de historia"; }
      else if (sum(to - 59, to, false) <= 0 && sum(to - 59, to, true) <= 0) { r.state = "SIN_DATOS"; r.reason = "sin trabajo en 60 d (A6B solo con el caballo en entrenamiento)"; }
      else {
        r.value = gdays(to - 59, to);
        r.state = r.value <= r.limit + 1e-9 ? "SUPERA" : r.value <= r.watch + 1e-9 ? "CERCA" : "DENTRO";
      }
      wk.rules.push_back(r);
    }
    {   // A6C (bajo es peor): cociente al último día de galope de la ventana
      PlanHorizonRule r; r.rule = "A6C_COCIENTE_GALOPE"; r.unit = "COCIENTE";
      r.limit = kc.gallop_ratio_max; r.watch = kc.gallop_ratio_max + P.ex_a6c_watch_margin;
      long last = -1;
      for (auto it = sim.begin(); it != sim.end() && it->first <= to; ++it) if (it->second.first >= kc.gallop_session_min_m) last = it->first;
      if (last < 0) { r.state = "SIN_DATOS"; r.reason = "sin días de galope"; }
      else if (to - last > kc.gallop_ratio_max_age_days) { r.state = "DENTRO"; r.reason = "último galope de hace más de " + std::to_string(kc.gallop_ratio_max_age_days) + " d: A6C no vigente (lo cubren A5/A6/A6B)"; }
      else if (first_day > last - 89) { r.state = "SIN_DATOS"; r.reason = "menos de 90 d de historia antes del último galope"; }
      else {
        r.value = (double)gdays(last - 59, last) / gdays(last - 89, last) + 1.0;
        r.state = r.value <= r.limit + 1e-9 ? "SUPERA" : r.value <= r.watch + 1e-9 ? "CERCA" : "DENTRO";
      }
      wk.rules.push_back(r);
    }
    for (size_t i = 0; i < wk.rules.size(); i++) {
      const auto& r = wk.rules[i];
      int s = srank(r.state);
      worst = std::max(worst, s);
      PlanHorizonFirst& f = h.first[i];
      if (s >= 1 && f.week_watch < 0) f.week_watch = k;
      if (s >= 2 && f.week_over < 0) { f.week_over = k; f.day_over = to; }
    }
    h.wk.push_back(wk);
  }
  h.state = worst >= 2 ? "SUPERA" : worst == 1 ? "CERCA" : worst == 0 ? "DENTRO" : "SIN_DATOS";
  // Texto y pauta.
  char b[700];
  std::string over, inside;
  auto short_name = [](const std::string& r) {
    return r == "A1_CANTER_30D" ? std::string("A1") : r == "A2_GALOPE_30D" ? std::string("A2") : r == "A3_RAMPA" ? std::string("A3")
         : r == "PLANIFICADOR_P5" ? std::string("P5") : r == "A6B_POCO_GALOPE_60D" ? std::string("A6B") : std::string("A6C");
  };
  bool note = false;
  for (const auto& f : h.first) {
    if (f.week_over > 0) {
      over += (over.empty() ? "" : "; ") + short_name(f.rule) + " en la semana " + std::to_string(f.week_over) + " (hasta el " + kb_day_text(f.day_over) + ")";
      if (f.week_over >= 2 || f.rule == "A6B_POCO_GALOPE_60D") note = true;
    } else inside += (inside.empty() ? "" : ", ") + short_name(f.rule);
  }
  snprintf(b, sizeof(b), "repitiendo %d semanas la semana tipo (%d días de rápido, %.0f m de galope rápido y %.1f km de canter): %s%s%s",
           h.weeks, h.week_fast_days, h.week_gallop_m, h.week_canter_m / 1000,
           over.empty() ? "ninguna regla de carga saltaría" : ("saltaría " + over).c_str(),
           inside.empty() ? "" : ("; sin saltar: " + inside).c_str(),
           h.races_without_distance ? "; hay carreras previstas sin distancia (no suman galope)" : "");
  h.text = b;
  if (note) {
    snprintf(b, sizeof(b), "si se repite esta semana: %s; replantear la progresión antes de esa semana (proyección sin calibrar)", over.c_str());
    w.notes.push_back({"PLANIFICADOR_EX8", b, "umbrales vigentes de A1/A2 (Verheyen 2006 [E-r]), A3 (Estberg 1996 [E]), P5 (Estberg 1998 [E-r], Hitchens 2018 [E]), "
                                               "A6B y A6C (Choi & Parkin 2025 [E]); repetir la semana y el horizonte [I]"});
  }
}

std::string training_plan_confidence(int weeks, double cov, const TrainingConfig& c) {
  const auto& P = c.planner;
  if (std::isnan(cov)) return "BAJA";
  if (weeks >= P.ex_high_weeks && cov >= P.ex_high_coverage) return "ALTA";
  if (weeks >= P.ex_mid_weeks && cov >= P.ex_mid_coverage) return "MEDIA";
  return "BAJA";
}

void training_plan_explain(WeekPlan* wp, const std::vector<SessionSummary>& ok, const std::vector<KbDay>& kbdays, long at,
                           long first_day, const TrainingConfig& c) {
  WeekPlan& w = *wp;
  const auto& P = c.planner;
  const auto& kc = c.kb;
  PlanExplanation& e = w.ex;
  e = PlanExplanation();
  if (!w.available) return;
  e.available = true;
  char b[512];

  // Carga diaria con bloque GNSS (día → galope, canter) y sesiones por día.
  std::map<long, std::pair<double, double>> daily;
  for (const auto& d : kbdays) {
    if (d.day > at || std::isnan(d.bone_pct)) continue;
    auto& x = daily[d.day];
    if (!std::isnan(d.gallop_m)) x.first += d.gallop_m;
    if (!std::isnan(d.canter_m)) x.second += d.canter_m;
  }

  // ---------------------------------------------------------------- EX2: confianza
  e.weeks_window = P.ex_weeks_window;
  for (int k = 0; k < P.ex_weeks_window; k++) {
    long hi = at - 7L * k, lo = hi - 6;
    auto it = daily.lower_bound(lo);
    if (it != daily.end() && it->first <= hi) e.weeks_with_data++;
  }
  for (const auto& d : kbdays)
    if (d.day <= at && d.day > at - 28) { e.sessions_28d++; if (!std::isnan(d.bone_pct)) e.sessions_28d_load++; }
  e.coverage_28d = e.sessions_28d > 0 ? (double)e.sessions_28d_load / e.sessions_28d : kNaN;
  e.history_days = (int)(at - first_day + 1);
  e.age_known = w.age_years >= 0;
  e.breed = w.breed;
  e.data_confidence = training_plan_confidence(e.weeks_with_data, e.coverage_28d, c);
  if (e.weeks_with_data < P.ex_high_weeks) e.limited_by.push_back("SEMANAS_CON_DATOS");
  if (std::isnan(e.coverage_28d) || e.coverage_28d < P.ex_high_coverage) e.limited_by.push_back("COBERTURA_CARGA");
  int r = rank(e.data_confidence);
  if (!e.age_known && r > 1) { r = 1; e.limited_by.push_back("EDAD"); }
  if (e.breed == "ARABE" && r > 1) { r = 1; e.limited_by.push_back("RAZA_EXTRAPOLADA"); }
  if (rank(P.ex_cap) < r) { r = rank(P.ex_cap); e.limited_by.push_back("SIN_CALIBRAR"); }
  e.confidence = level(r);
  {
    std::string cov = std::isnan(e.coverage_28d) ? std::string("sin sesiones en 28 d") : (num(std::round(100 * e.coverage_28d)) + " % de las sesiones de 28 d con GNSS de carga");
    std::string conf = e.confidence == "ALTA" ? "alta" : e.confidence == "MEDIA" ? "media" : "baja";
    snprintf(b, sizeof(b), "Confianza %s: %d de %d semanas con datos de carga y %s%s%s", conf.c_str(),
             e.weeks_with_data, e.weeks_window, cov.c_str(), e.age_known ? "" : "; sin edad del caballo",
             e.data_confidence != e.confidence ? "; pautas sin calibrar con datos propios" : "");
    e.text = b;
  }

  // ---------------------------------------------------------------- EX9: desviación frente a la línea base de A7/A8
  std::string dev_short;   // frase corta para el porqué de los rápidos propuestos
  bool dev_check = false;  // BAJO_UMBRAL o ALERTA_ACTIVA en alguna métrica
  if (P.ex_dev_days <= 0) { e.dev_state = "DESACTIVADO"; e.dev_reason = "desactivado por opción"; }
  else {
    size_t li = ok.size();
    for (size_t i = 0; i < ok.size(); i++) if (ok[i].day <= at && ok[i].race.present) li = i;
    if (li >= ok.size()) e.dev_reason = "sin sesiones con datos de pista";
    else if (at - ok[li].day > P.ex_dev_days) e.dev_reason = "la última sesión con datos de pista tiene más de " + std::to_string(P.ex_dev_days) + " días";
    else {
      const SessionSummary& s = ok[li];
      e.dev_session_id = s.id; e.dev_day = s.day;
      const char* names[3] = {"zancada_v1_m", "zancada_v2_m", "v_ultimos_600m"};
      std::vector<std::string> parts;
      for (int k = 0; k < 3; k++) {
        double val = k < 2 ? s.race.sl_ref[k] : s.race.v_last_600;
        if (std::isnan(val)) continue;
        PlanBaselineDev m;
        m.rule = k < 2 ? "A7" : "A8"; m.metric = names[k]; m.unit = k < 2 ? "m" : "m/s";
        m.threshold = k < 2 ? kc.stride_drop_m : kc.final_speed_drop;
        KbDriftConfig dc; dc.delta = m.threshold; dc.h = kc.drift_h; dc.warmup = kc.drift_warmup; dc.min_baseline = kc.drift_min_baseline;
        KbDriftResult d = kb_drift_down(training_drift_series(ok, li, k, c), dc);
        m.last = d.n > 0 ? d.last : val; m.baseline_n = d.baseline_n; m.hits = d.hits;
        if (std::isnan(d.baseline)) m.state = "SIN_LINEA_BASE";
        else {
          m.baseline = d.baseline; m.change = d.last - d.baseline;
          if (d.delta_alarm || d.cusum_alarm) m.state = "ALERTA_ACTIVA";
          else if (m.change <= -m.threshold + 1e-12) m.state = "BAJO_UMBRAL";
          else if (m.change >= m.threshold - 1e-12) m.state = "POR_ENCIMA";
          else m.state = "DENTRO";
        }
        if (m.state == "BAJO_UMBRAL" || m.state == "ALERTA_ACTIVA") dev_check = true;
        const char* what = k == 0 ? "zancada a la 1.ª v de referencia" : k == 1 ? "zancada a la 2.ª v de referencia" : "últimos 600 m";
        if (m.state == "SIN_LINEA_BASE") snprintf(b, sizeof(b), "%s sin línea base (%d de %d comparables)", what, m.baseline_n, kc.drift_min_baseline);
        else snprintf(b, sizeof(b), "%s %s%.2f %s frente a su línea base (%s, umbral %.2f%s)", what, m.change < 0 ? "−" : "+", std::fabs(m.change),
                      m.unit.c_str(), m.rule.c_str(), m.threshold,
                      m.state == "ALERTA_ACTIVA" ? "; la alerta ya está activa" : m.state == "BAJO_UMBRAL" ? "; por debajo del umbral" : "");
        parts.push_back(b);
        e.dev.push_back(m);
      }
      if (e.dev.empty()) e.dev_reason = "la última sesión no trae zancada a velocidad de referencia ni últimos 600 m";
      else {
        e.dev_state = "DISPONIBLE";
        std::string j;
        for (size_t i = 0; i < parts.size(); i++) j += (i ? "; " : "") + parts[i];
        e.dev_text = "Última sesión (" + kb_day_text(s.day) + "): " + j + ". Informativo, sin calibrar.";
        dev_short = "última sesión (" + kb_day_text(s.day) + "): " + j;
      }
    }
  }

  // ---------------------------------------------------------------- por día: por qué y evidencia
  long last_hard = -1;
  for (const auto& x : daily) if (x.first <= at && x.second.first >= kc.gallop_session_min_m) last_hard = std::max(last_hard, x.first);
  for (const auto& s : ok) if (s.day <= at && s.counts_as_race()) last_hard = std::max(last_hard, s.day);
  int fast_k = w.fast_done;
  int free_k = 0;
  for (const auto& x : w.days) if (x.done && x.type == "LIBRE") free_k++;
  for (auto& x : w.days) {
    if (x.done) { if ((x.type == "RAPIDO" || x.type == "CARRERA") && x.day > last_hard) last_hard = x.day; continue; }
    x.days_since_hard = last_hard >= 0 ? (int)(x.day - last_hard) : -1;
    std::string ev;
    std::set<std::string> seen;
    for (const auto& rr : x.rules) {
      std::string l = rule_label(rr);
      if (seen.insert(l).second) ev += (ev.empty() ? "" : "; ") + l;
    }
    x.evidence = ev;
    std::string since = x.days_since_hard < 0 ? std::string("sin esfuerzo previo registrado")
                                              : (std::to_string(x.days_since_hard) + " días desde el último rápido o carrera");
    if (x.type == "RAPIDO") {
      fast_k++;
      std::string ref = std::isnan(w.fast_ref_m) ? std::string("") : "su mediana de 60 d es " + num(w.fast_ref_m) + " m";
      std::string cap = std::isnan(x.fast_max_m) ? "sin tope de distancia" + (ref.empty() ? std::string("") : "; " + ref)
                                                 : "tope " + num(x.fast_max_m) + " m" + (ref.empty() ? std::string("") : " (" + ref + ")");
      snprintf(b, sizeof(b), "rápido %d de %d de la pauta (P1, fase %s); %s, mínimo %d (RT1); %s", fast_k, w.fast_target,
               w.phase.c_str(), since.c_str(), w.min_gap_used, cap.c_str());
      if (!dev_short.empty()) {   // EX9
        x.why = std::string(b) + "; " + dev_short + (dev_check ? "; revisar al caballo antes de este rápido (A7/A8)" : "");
        if (x.type == "RAPIDO" || x.type == "CARRERA") last_hard = x.day;
        continue;
      }
    } else if (x.type == "CARRERA") {
      snprintf(b, sizeof(b), "carrera prevista (P3): sin rápido %d días antes ni %d después", P.prerace_no_fast_days, P.postrace_no_fast_days);
    } else if (x.type == "SUAVE") {
      snprintf(b, sizeof(b), "día siguiente a un rápido: paso o trote suave para recuperar (RT2); %s", since.c_str());
    } else if (x.type == "LIBRE") {
      bool after_race = std::find(x.rules.begin(), x.rules.end(), "RECUPERACION_RT2") != x.rules.end() && x.reason.find("carrera") != std::string::npos;
      free_k++;
      if (after_race) snprintf(b, sizeof(b), "día siguiente a la carrera: libre (RT2)");
      else snprintf(b, sizeof(b), "día libre %d de %d de la semana (P2)", free_k, P.free_days);
    } else {   // LENTO
      std::string why;
      if (fast_k >= w.fast_target) why = w.fast_target == 0 ? "la fase " + w.phase + " no lleva rápidos esta semana"
                                                           : "ya están los " + std::to_string(w.fast_target) + " rápidos de la pauta";
      else if (x.days_since_hard >= 0 && x.days_since_hard < w.min_gap_used)
        why = "solo " + std::to_string(x.days_since_hard) + " días desde el último esfuerzo (mínimo " + std::to_string(w.min_gap_used) + ")";
      else why = "cerca de una carrera o sin hueco para un rápido";
      snprintf(b, sizeof(b), "trabajo lento: %s (P2)", why.c_str());
    }
    x.why = b;
    if (x.type == "RAPIDO" || x.type == "CARRERA") last_hard = x.day;
  }

  if (dev_check) {   // EX9: pauta solo si hay rápidos propuestos
    long first_fast = -1;
    for (const auto& x : w.days) if (!x.done && x.type == "RAPIDO") { first_fast = x.day; break; }
    if (first_fast >= 0) {
      std::string t = "antes del rápido del " + kb_day_text(first_fast) + ", revisar al caballo: " + dev_short + " (informativo, sin calibrar; no cambia la propuesta)";
      w.notes.push_back({"PLANIFICADOR_EX9", t, "Wong 2023 (zancada −10 cm, HR 1,11) y Schrurs 2024 (últimos 600 m) [E]; comparables y línea base de A7/A8 [I]"});
    }
  }

  // ---------------------------------------------------------------- EX1: proyección de A1/A2
  {
    long to = w.to_day, from = to - 29;
    double done_g = 0, done_c = 0;
    int missing = 0;
    for (const auto& d : kbdays) {
      if (d.day < from || d.day > at) continue;
      if (std::isnan(d.bone_pct)) { missing++; continue; }
      if (!std::isnan(d.gallop_m)) done_g += d.gallop_m;
      if (!std::isnan(d.canter_m)) done_c += d.canter_m;
    }
    std::vector<double> cf, cs, ca;
    for (const auto& x : daily) {
      if (x.first <= at - 30) continue;
      ca.push_back(x.second.second);
      (x.second.first >= kc.gallop_session_min_m ? cf : cs).push_back(x.second.second);
    }
    double canter_fast = cf.empty() ? med(ca) : med(cf), canter_slow = cs.empty() ? med(ca) : med(cs);
    double fast_m = !std::isnan(w.fast_max_m) ? w.fast_max_m : w.fast_ref_m;
    double plan_g = 0, plan_c = 0;
    bool g_ok = true, c_ok = true;
    for (const auto& x : w.days) {
      if (x.done || x.day < from) continue;
      if (x.type == "RAPIDO") {
        if (std::isnan(fast_m)) g_ok = false; else plan_g += fast_m;
        if (std::isnan(canter_fast)) c_ok = false; else plan_c += canter_fast;
      } else if (x.type == "LENTO") {
        if (std::isnan(canter_slow)) c_ok = false; else plan_c += canter_slow;
      } else if (x.type == "CARRERA") {
        double rd = training_plan_race_distance(c, x.day);
        if (std::isnan(rd)) e.races_without_distance = true;
        else { plan_g += rd * P.race_gallop_fraction; e.races_with_distance++; e.races_planned_m += rd * P.race_gallop_fraction; }
      }
    }
    auto make = [&](const char* rule, const char* metric, double done, double plan, bool okp, double limit, double watch,
                    const char* label, const char* why_missing) {
      PlanProjection p;
      p.rule = rule; p.metric = metric; p.from_day = from; p.to_day = to; p.limit_m = limit; p.watch_m = watch; p.label = label;
      p.done_m = done;
      if (!okp) { p.state = "SIN_DATOS"; p.reason = why_missing; }
      else {
        p.planned_m = plan; p.projected_m = done + plan;
        p.state = p.projected_m > limit ? "SUPERA" : p.projected_m >= watch ? "CERCA" : "DENTRO";
      }
      if (missing > 0) p.reason += std::string(p.reason.empty() ? "" : "; ") + std::to_string(missing) + " sesiones de la ventana sin bloque de carga (la proyección se queda corta)";
      return p;
    };
    const char* lab = "umbral E-r (Verheyen 2006, resumen; la fuente da canter y galope juntos) / proyección I";
    e.proj.push_back(make("A1_CANTER_30D", "CANTER", done_c, plan_c, c_ok, kc.canter_30d_limit_km * 1000, kc.canter_30d_watch_km * 1000, lab,
                          "sin días con canter en 30 d para estimar el canter de los días propuestos"));
    e.proj.push_back(make("A2_GALOPE_30D", "GALOPE", done_g, plan_g, g_ok, kc.gallop_30d_limit_km * 1000,
                          P.ex_watch_fraction * kc.gallop_30d_limit_km * 1000, lab,
                          "sin rápidos propios en 60 d para estimar la distancia de los rápidos propuestos"));
    for (const auto& p : e.proj) {
      if (p.state != "SUPERA" && p.state != "CERCA") continue;
      snprintf(b, sizeof(b), "con la semana propuesta, el %s de los 30 d del %s al %s quedaría en %.1f km (%.1f hechos + %.1f propuestos) frente a %.0f km de %s: %s (proyección sin calibrar)",
               p.metric == "CANTER" ? "canter" : "galope rápido", kb_day_text(p.from_day).c_str(), kb_day_text(p.to_day).c_str(),
               p.projected_m / 1000, p.done_m / 1000, p.planned_m / 1000, p.limit_m / 1000, p.rule.substr(0, 2).c_str(),
               p.state == "SUPERA" ? "valorar quitar o acortar un rápido o bajar el canter" : "cerca del umbral");
      w.notes.push_back({"PLANIFICADOR_EX1", b, "Verheyen 2006 [E-r]: > 44 km de canter y > 6 km de galope (> 14 m/s) en 30 d, umbrales dados juntos en el resumen; proyección y corte del 90 % [I]"});
    }
  }

  // ---------------------------------------------------------------- EX4–EX6: proyección de 60 d
  if (P.ex_long) training_plan_project_long(&w, daily, at, first_day, c);
  // ---------------------------------------------------------------- EX8: horizonte de varias semanas
  training_plan_project_horizon(&w, daily, at, first_day, c);

  // ---------------------------------------------------------------- EX3: V200 y carga de alta velocidad
  {
    e.v200_te_pct = kc.v200_te_pct;
    e.v200_state = "SIN_DATOS";
    const SessionSummary* last = nullptr;
    for (const auto& s : ok)
      if (s.day <= at && s.day > at - P.ex_v200_days && s.cardio.present && std::isfinite(s.cardio.v200)) last = &s;
    if (last) {
      std::vector<double> ref;
      for (const auto& s : ok)
        if (s.day < last->day && s.day >= last->day - 60 && s.cardio.present && std::isfinite(s.cardio.v200) && s.cardio.v200_method == last->cardio.v200_method)
          ref.push_back(s.cardio.v200);
      e.v200_last = last->cardio.v200;
      e.v200_ref_n = (int)ref.size();
      if (ref.size() >= 3) {
        e.v200_ref = med(ref);
        e.v200_change_pct = 100.0 * (e.v200_last / e.v200_ref - 1.0);
        e.v200_state = e.v200_change_pct > e.v200_te_pct ? "SUBE" : e.v200_change_pct < -e.v200_te_pct ? "BAJA" : "ESTABLE";
      }
    }
    if (e.v200_state == "SUBE") {
      snprintf(b, sizeof(b), "la V200 sube un %.1f %% sobre su mediana de 60 d (ruido ±%.0f %%): no autoriza por sí sola subir la carga de alta velocidad; el corazón se adapta en semanas, y el hueso y el tendón en meses. El plan no la sube por ello",
               e.v200_change_pct, e.v200_te_pct);
      w.notes.push_back({"PLANIFICADOR_EX3", b, "[I] (estudio ampliado 18/11, capa 3); TE de V200 3 % (VT1) [E-r/I]; V200 no validada"});
    }
  }
}

std::string training_plan_explain_json(const PlanExplanation& e, const TrainingConfig& c) {
  const auto& P = c.planner;
  std::ostringstream o;
  if (!e.available) return "{\"disponible\":false}";
  o << "{\"disponible\":true,\"confianza\":" << q(e.confidence) << ",\"confianza_datos\":" << q(e.data_confidence) << ",\"limitada_por\":[";
  for (size_t i = 0; i < e.limited_by.size(); i++) o << (i ? "," : "") << q(e.limited_by[i]);
  o << "],\"texto\":" << q(e.text) << ",\"semanas_ventana\":" << e.weeks_window << ",\"semanas_con_datos\":" << e.weeks_with_data
    << ",\"sesiones_28d\":" << e.sessions_28d << ",\"sesiones_28d_con_carga\":" << e.sessions_28d_load
    << ",\"cobertura_carga_28d\":" << num(e.coverage_28d) << ",\"dias_historia\":" << e.history_days
    << ",\"edad_conocida\":" << (e.age_known ? "true" : "false") << ",\"raza\":" << qn(e.breed) << ",\"proyeccion_30d\":[";
  for (size_t i = 0; i < e.proj.size(); i++) {
    const PlanProjection& p = e.proj[i];
    o << (i ? "," : "") << "{\"regla\":" << q(p.rule) << ",\"metrica\":" << q(p.metric) << ",\"desde\":" << q(kb_day_text(p.from_day))
      << ",\"hasta\":" << q(kb_day_text(p.to_day)) << ",\"realizado_m\":" << num(p.done_m) << ",\"propuesto_m\":" << num(p.planned_m)
      << ",\"proyectado_m\":" << num(p.projected_m) << ",\"umbral_m\":" << num(p.limit_m) << ",\"cerca_m\":" << num(p.watch_m)
      << ",\"estado\":" << q(p.state) << ",\"etiqueta\":" << q(p.label) << ",\"motivo\":" << qn(p.reason) << "}";
  }
  o << "],\"proyeccion_60d\":";
  if (!P.ex_long) o << "null";
  else {
    o << "[";
    for (size_t i = 0; i < e.proj_long.size(); i++) {
      const PlanProjectionLong& p = e.proj_long[i];
      bool has_win = p.state != "SIN_DATOS" || p.to_day != 0;
      o << (i ? "," : "") << "{\"regla\":" << q(p.rule) << ",\"desde\":" << (has_win ? q(kb_day_text(p.from_day)) : std::string("null"))
        << ",\"hasta\":" << (has_win ? q(kb_day_text(p.to_day)) : std::string("null")) << ",\"realizado_m\":" << num(p.done_m)
        << ",\"propuesto_m\":" << num(p.planned_m) << ",\"proyectado_m\":" << num(p.projected_m) << ",\"anterior_30d_m\":" << num(p.prev_m)
        << ",\"media_fuera_ultimo_mes_m_dia\":" << num(p.older_mean_m) << ",\"valor\":" << num(p.value) << ",\"umbral\":" << num(p.limit)
        << ",\"cerca\":" << num(p.watch) << ",\"unidad\":" << q(p.unit) << ",\"margen_m\":" << num(p.room_m)
        << ",\"dias_galope_60d\":" << (p.g60 < 0 ? std::string("null") : std::to_string(p.g60))
        << ",\"dias_galope_90d\":" << (p.g90 < 0 ? std::string("null") : std::to_string(p.g90))
        << ",\"primer_rapido\":" << (p.first_fast_day < 0 ? std::string("null") : q(kb_day_text(p.first_fast_day)))
        << ",\"estado\":" << q(p.state) << ",\"etiqueta\":" << q(p.label) << ",\"motivo\":" << qn(p.reason) << ",\"texto\":" << qn(p.text) << "}";
    }
    o << "]";
  }
  o << ",\"proyeccion_semanas\":";
  const PlanHorizon& h = e.horizon;
  if (P.ex_horizon_weeks <= 0) o << "null";
  else {
    o << "{\"disponible\":" << (h.available ? "true" : "false") << ",\"motivo\":" << qn(h.reason) << ",\"semanas_horizonte\":" << h.weeks
      << ",\"supuesto\":\"las semanas siguientes repiten la semana tipo (lo hecho con su carga real y lo propuesto con la distancia rápida propuesta y el canter mediano propio de 30 d); una carrera no se repite\""
      << ",\"semana_tipo\":{\"dias_rapido\":" << h.week_fast_days << ",\"galope_m\":" << num(h.week_gallop_m) << ",\"canter_m\":" << num(h.week_canter_m) << "}"
      << ",\"carreras_en_horizonte\":" << h.races_in_horizon << ",\"carreras_sin_distancia\":" << (h.races_without_distance ? "true" : "false")
      << ",\"estado\":" << (h.available ? q(h.state) : std::string("null")) << ",\"texto\":" << qn(h.text) << ",\"semanas\":[";
    for (size_t i = 0; i < h.wk.size(); i++) {
      const PlanHorizonWeek& k = h.wk[i];
      o << (i ? "," : "") << "{\"semana\":" << k.week << ",\"desde\":" << q(kb_day_text(k.from_day)) << ",\"hasta\":" << q(kb_day_text(k.to_day))
        << ",\"galope_m\":" << num(k.gallop_m) << ",\"canter_m\":" << num(k.canter_m) << ",\"reglas\":[";
      for (size_t j = 0; j < k.rules.size(); j++) {
        const PlanHorizonRule& r = k.rules[j];
        o << (j ? "," : "") << "{\"regla\":" << q(r.rule) << ",\"valor\":" << num(r.value) << ",\"umbral\":" << num(r.limit)
          << ",\"cerca\":" << num(r.watch) << ",\"unidad\":" << q(r.unit) << ",\"estado\":" << q(r.state) << ",\"motivo\":" << qn(r.reason) << "}";
      }
      o << "]}";
    }
    o << "],\"primera_semana\":[";
    for (size_t i = 0; i < h.first.size(); i++) {
      const PlanHorizonFirst& f = h.first[i];
      o << (i ? "," : "") << "{\"regla\":" << q(f.rule) << ",\"cerca\":" << (f.week_watch < 0 ? std::string("null") : std::to_string(f.week_watch))
        << ",\"supera\":" << (f.week_over < 0 ? std::string("null") : std::to_string(f.week_over))
        << ",\"supera_hasta\":" << (f.day_over < 0 ? std::string("null") : q(kb_day_text(f.day_over))) << "}";
    }
    o << "],\"etiqueta\":\"umbrales vigentes E / E-r (A1/A2 Verheyen 2006, A3 Estberg 1996, P5 Estberg 1998 y Hitchens 2018, A6B/A6C Choi & Parkin 2025) / repetir la semana tipo, horizonte y CERCA I\""
      << ",\"validado\":false}";
  }
  o << ",\"desviacion_linea_base\":{\"regla\":\"EX9\",\"estado\":" << q(e.dev_state) << ",\"motivo\":" << qn(e.dev_reason)
    << ",\"sesion\":" << qn(e.dev_session_id) << ",\"fecha\":" << (e.dev_day < 0 ? std::string("null") : q(kb_day_text(e.dev_day)))
    << ",\"metricas\":[";
  for (size_t i = 0; i < e.dev.size(); i++) {
    const PlanBaselineDev& m = e.dev[i];
    o << (i ? "," : "") << "{\"regla\":" << q(m.rule) << ",\"metrica\":" << q(m.metric) << ",\"unidad\":" << q(m.unit)
      << ",\"ultima\":" << num(m.last) << ",\"linea_base\":" << num(m.baseline) << ",\"n_linea_base\":" << m.baseline_n
      << ",\"cambio\":" << num(m.change) << ",\"umbral\":" << num(m.threshold) << ",\"bajo_umbral_3_ultimas\":" << m.hits
      << ",\"estado\":" << q(m.state) << "}";
  }
  o << "],\"texto\":" << qn(e.dev_text) << ",\"dias_max\":" << P.ex_dev_days
    << ",\"etiqueta\":\"umbrales E (A7 0,10 m Wong 2023; A8 0,20 m/s Schrurs 2024) / comparables, línea base y antigüedad I\",\"validado\":false}";
  o << ",\"carreras_sin_distancia\":" << (e.races_without_distance ? "true" : "false")
    << ",\"carreras_con_distancia\":" << e.races_with_distance << ",\"carreras_galope_m\":" << num(e.races_planned_m)
    << ",\"v200\":{\"estado\":" << q(e.v200_state) << ",\"ultima\":" << num(e.v200_last) << ",\"referencia\":" << num(e.v200_ref)
    << ",\"n_referencia\":" << e.v200_ref_n << ",\"cambio_pct\":" << num(e.v200_change_pct) << ",\"te_pct\":" << num(e.v200_te_pct)
    << ",\"autoriza_subir_carga\":false}"
    << ",\"parametros\":{\"semanas\":" << P.ex_weeks_window << ",\"semanas_alta\":" << P.ex_high_weeks << ",\"semanas_media\":" << P.ex_mid_weeks
    << ",\"cobertura_alta\":" << num(P.ex_high_coverage) << ",\"cobertura_media\":" << num(P.ex_mid_coverage) << ",\"tope\":" << q(P.ex_cap)
    << ",\"cerca_fraccion\":" << num(P.ex_watch_fraction) << ",\"v200_dias\":" << P.ex_v200_days
    << ",\"proyeccion_60d\":" << (P.ex_long ? "true" : "false") << ",\"a6c_margen_cerca\":" << num(P.ex_a6c_watch_margin)
    << ",\"carrera_fraccion_galope\":" << num(P.race_gallop_fraction)
    << ",\"horizonte_semanas\":" << P.ex_horizon_weeks << ",\"horizonte_a6b_cerca_dias\":" << P.ex_horizon_a6b_watch_days
    << ",\"etiquetas\":{\"horizonte_semanas\":\"I\",\"horizonte_a6b_cerca_dias\":\"I\",\"confianza\":\"I\",\"tope\":\"I\",\"proyeccion\":\"E-r (umbrales A1/A2) / I\",\"cerca_fraccion\":\"I\",\"v200\":\"I / E-r (TE 3 %)\",\"proyeccion_60d\":\"E / E-r (umbrales A3, P5, A6C, A5/A6) / I (proyección)\",\"a6c_margen_cerca\":\"I\",\"carrera_fraccion_galope\":\"I\"}}"
    << ",\"validado\":false,\"nota\":\"explicación informativa sin calibrar: no cambia la propuesta ni el estado y no predice lesiones\"}";
  return o.str();
}

}  // namespace avoeq
