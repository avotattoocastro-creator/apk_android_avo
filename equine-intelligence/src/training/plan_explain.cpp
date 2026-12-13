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
      } else if (x.type == "CARRERA") e.races_without_distance = true;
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
  o << "],\"carreras_sin_distancia\":" << (e.races_without_distance ? "true" : "false")
    << ",\"v200\":{\"estado\":" << q(e.v200_state) << ",\"ultima\":" << num(e.v200_last) << ",\"referencia\":" << num(e.v200_ref)
    << ",\"n_referencia\":" << e.v200_ref_n << ",\"cambio_pct\":" << num(e.v200_change_pct) << ",\"te_pct\":" << num(e.v200_te_pct)
    << ",\"autoriza_subir_carga\":false}"
    << ",\"parametros\":{\"semanas\":" << P.ex_weeks_window << ",\"semanas_alta\":" << P.ex_high_weeks << ",\"semanas_media\":" << P.ex_mid_weeks
    << ",\"cobertura_alta\":" << num(P.ex_high_coverage) << ",\"cobertura_media\":" << num(P.ex_mid_coverage) << ",\"tope\":" << q(P.ex_cap)
    << ",\"cerca_fraccion\":" << num(P.ex_watch_fraction) << ",\"v200_dias\":" << P.ex_v200_days
    << ",\"etiquetas\":{\"confianza\":\"I\",\"tope\":\"I\",\"proyeccion\":\"E-r (umbrales A1/A2) / I\",\"cerca_fraccion\":\"I\",\"v200\":\"I / E-r (TE 3 %)\"}}"
    << ",\"validado\":false,\"nota\":\"explicación informativa sin calibrar: no cambia la propuesta ni el estado y no predice lesiones\"}";
  return o.str();
}

}  // namespace avoeq
