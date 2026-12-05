// Índice tendinoso heurístico y orden de presentación TA1/TA2 (TRAINING 1.14.0, KB 1.41.0, motor 2.0.0-dev50).
//
// Índice tendinoso (regla TENDON_INDICE_HEURISTICO): bandas CUALITATIVAS por recuento de componentes presentes, sin
// pesos ni probabilidades (no hay curva S-N ni exponente de daño del tendón equino, Thorpe 2014 [E]; las OR publicadas
// no son combinables). Siete componentes, cada uno PRESENTE / AUSENTE / SIN_DATO:
//   EDAD              PSI ≥ 3 años (Perkins 2005: IRR 6,76 a 4 años y 15,26 a ≥ 5 frente a 2 [E-r]); árabes ≥ 3, con 3–4
//                     como grupo de más casos (Çalışkan 2020a, Pap 2026 [E-r]); cortes [I]
//   REENTRADA         A6 (≥ 90 d sin trabajo rápido; Choi & Parkin 2025: OR 3,098, IC 1,737–5,526 [E]), A6B o A6C activas
//   ANTECEDENTE_TFDS  opción «antecedente_tfds» (Reardon 2012, vallas, EVJ 44:564 [E-r]); sin opción = SIN_DATO
//   SUELO_FIRME       ≥ 50 % de los trabajos rápidos de 30 d con going anotado en el estrato FIRME o nota DURO
//                     (Reardon 2012 y 2013: suelo más firme [E-r]); corte [I]
//   VERANO            mes de la fecha de referencia en jun–sep (Reardon 2012/2013: «verano», sin meses [NV]) [I]
//   ECOGRAFIA_CSA     subida del área de sección del TFDS ≥ 10 % entre dos ecografías de la misma extremidad separadas
//                     28–90 d, la última de ≤ 60 d (Beaumont 2025, trotones [E-r, I-raza]: +6,8 % en sanos y +13 % en
//                     los que se lesionaron; el resumen propone ≥ 10 %); ventana [I]
//   FATIGA_SESION     último trabajo rápido (≤ 14 d) con la velocidad final POR_DEBAJO de su par propio (VF2) o A7/A8
//                     activas: plausible (Butcher 2007, Thorpe 2014), NO VALIDADO [I]
// Banda: < 3 evaluables = SIN_DATOS_SUFICIENTES; 0 presentes BAJA; 1–2 MODERADA; ≥ 3 ALTA [I]. Se da también la banda
// máxima posible si los SIN_DATO fueran presentes. Nivel INFO, «sin calibrar», nunca cambia el estado del caballo y
// nunca es una predicción de lesiones.
//
// TA1/TA2 (Yıldırım & Karaarslan 2025, TJVR 9(1):33 [E]: en la serie hospitalaria de İzmir el tendón es el 63,7 % de
// las 216 lesiones de árabes y la fractura el 61,5 % de las 337 de PSI): en árabes el resumen de riesgo muestra primero
// el tendón (TA1); en PSI y raza desconocida, primero el hueso (TA2). Solo orden de presentación: no cambia umbrales.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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
int year_of(long day) { return std::atoi(training_day_text(day).substr(0, 4).c_str()); }
int month_of(long day) { return std::atoi(training_day_text(day).substr(5, 2).c_str()); }
bool fast_session(const SessionSummary& s, const KbRuleConfig& kc) {
  return s.race.present && ((std::isfinite(s.race.kb_gallop_m) && s.race.kb_gallop_m >= kc.gallop_session_min_m) || s.race.fast_efforts > 0);
}
TendonComponent comp(const char* id, const char* label, const char* source) {
  TendonComponent k; k.id = id; k.label = label; k.source = source; k.state = "SIN_DATO"; return k;
}

}  // namespace

std::string training_tendon_band(int present, int evaluable, const TrainingConfig& c) {
  if (evaluable < c.tendon.min_evaluable) return "SIN_DATOS_SUFICIENTES";
  if (present <= 0) return "BAJA";
  return present >= c.tendon.high_count ? "ALTA" : "MODERADA";
}

TendonStatus training_tendon_index(const std::vector<SessionSummary>& ok, long at, const KbStatus& kb, const FinalSpeedStatus& fs, const TrainingConfig& c) {
  const auto& T = c.tendon;
  TendonStatus t;
  t.enabled = T.enabled;
  if (!T.enabled) return t;
  char b[400];
  // raza y edad: mismas fuentes que el prior poblacional (opción, última sesión con trabajo_pista, planificador)
  if (!T.breed.empty()) { t.breed = T.breed; t.breed_origin = "OPCION"; }
  else if (!c.prior.breed.empty()) { t.breed = c.prior.breed; t.breed_origin = "OPCION"; }
  else for (const auto& s : ok) if (s.day <= at && s.race.present && !s.race.breed.empty()) { t.breed = s.race.breed; t.breed_origin = "SESIONES"; }
  if (c.planner.has_birth) t.age_years = year_of(at) - year_of(c.planner.birth_day);
  else if (c.planner.age_years >= 0) t.age_years = c.planner.age_years;
  const bool arabe = t.breed == "ARABE";

  // ---- EDAD ----
  {
    TendonComponent k = comp("EDAD", "E-r/I", arabe ? "CALISKAN_2020A_JRVM, PAP_2026_ICRAV" : "PERKINS_2005");
    if (t.age_years >= 0) {
      k.value = t.age_years;
      int lim = arabe ? T.arabe_min_age : T.psi_min_age;
      k.state = t.age_years >= lim ? "PRESENTE" : "AUSENTE";
      if (arabe && t.age_years >= T.arabe_min_age && t.age_years <= T.arabe_peak_to)
        snprintf(b, sizeof(b), "árabe de %d años: grupo de edad con más casos de tendón en las series publicadas", t.age_years);
      else snprintf(b, sizeof(b), "%d años (%s ≥ %d años)", t.age_years, k.state == "PRESENTE" ? "componente presente con" : "ausente: se cuenta con", lim);
      k.text = b;
    } else k.text = "sin edad del caballo (opción fecha_nacimiento o edad_anos)";
    t.comps.push_back(k);
  }
  // ---- REENTRADA (A6, A6B, A6C ya evaluadas a la fecha de referencia) ----
  {
    TendonComponent k = comp("REENTRADA", "E", "CHOI_PARKIN_2025_TEXTO");
    if (kb.available) {
      std::string which;
      for (const auto& f : kb.flags)
        if (f.rule == "A6_VUELTA_TENDON" || f.rule == "A6B_POCO_GALOPE_60D" || f.rule == "A6C_COCIENTE_GALOPE") which += (which.empty() ? "" : ", ") + f.rule;
      k.state = which.empty() ? "AUSENTE" : "PRESENTE";
      k.text = which.empty() ? "sin vuelta tras descanso largo ni poco galope reciente (A6, A6B y A6C inactivas)"
                             : "vuelta tras descanso o poco galope reciente: " + which;
    } else k.text = "sin bloque de carga de la base científica (A6/A6B/A6C no evaluables)";
    t.comps.push_back(k);
  }
  // ---- ANTECEDENTE_TFDS (opción) ----
  {
    TendonComponent k = comp("ANTECEDENTE_TFDS", "E-r", "REARDON_2012");
    if (T.prior_injury >= 0) {
      k.state = T.prior_injury ? "PRESENTE" : "AUSENTE"; k.value = T.prior_injury;
      k.text = T.prior_injury ? "antecedente anotado en el tendón flexor superficial" : "sin antecedente anotado en el tendón flexor superficial";
    } else k.text = "sin dato (opción indice_tendinoso.antecedente_tfds)";
    t.comps.push_back(k);
  }
  // ---- SUELO_FIRME ----
  {
    TendonComponent k = comp("SUELO_FIRME", "E-r/I", "REARDON_2012");
    int fast = 0, known = 0, firm = 0;
    for (const auto& s : ok) {
      if (s.day > at || s.day <= at - T.firm_window_days || !fast_session(s, c.kb)) continue;
      fast++;
      std::string gs = training_going_stratum(s.going);
      if (gs.empty() && s.ground_note.empty()) continue;
      known++;
      if (gs == "FIRME" || s.ground_note == "DURO") firm++;
    }
    if (known > 0) {
      k.value = (double)firm / known;
      k.state = k.value >= T.firm_min_fraction ? "PRESENTE" : "AUSENTE";
      snprintf(b, sizeof(b), "%d de %d trabajos rápidos con suelo anotado en %d d fueron en going firme o suelo duro (%.0f %%; corte %.0f %%)",
               firm, known, T.firm_window_days, 100.0 * k.value, 100.0 * T.firm_min_fraction);
      k.text = b;
    } else {
      snprintf(b, sizeof(b), "%s en %d d sin going ni nota del suelo anotados", fast ? (std::to_string(fast) + " trabajos rápidos").c_str() : "ningún trabajo rápido",
               T.firm_window_days);
      k.text = b;
    }
    t.comps.push_back(k);
  }
  // ---- VERANO ----
  {
    TendonComponent k = comp("VERANO", "E-r/I", "REARDON_2012");
    int m = month_of(at);
    k.value = m;
    bool sum = std::find(T.summer_months.begin(), T.summer_months.end(), m) != T.summer_months.end();
    k.state = sum ? "PRESENTE" : "AUSENTE";
    snprintf(b, sizeof(b), "mes %d de la fecha de referencia %s en los meses de verano configurados", m, sum ? "está" : "no está");
    k.text = b;
    t.comps.push_back(k);
  }
  // ---- ECOGRAFIA_CSA ----
  {
    TendonComponent k = comp("ECOGRAFIA_CSA", "E-r/I-raza", "BEAUMONT_2025");
    std::vector<TrainingConfig::TendonCsa> m;
    for (const auto& e : T.csa) if (e.day <= at && std::isfinite(e.csa_mm2) && e.csa_mm2 > 0) m.push_back(e);
    std::sort(m.begin(), m.end(), [](const TrainingConfig::TendonCsa& a, const TrainingConfig::TendonCsa& z) { return a.day < z.day; });
    // por extremidad: la última medida y la base más cercana a 60 d antes dentro de [28, 90] d
    std::vector<std::string> limbs;
    for (const auto& e : m) if (std::find(limbs.begin(), limbs.end(), e.limb) == limbs.end()) limbs.push_back(e.limb);
    double best = NAN; std::string best_limb; bool stale = false;
    for (const auto& L : limbs) {
      const TrainingConfig::TendonCsa* last = nullptr;
      for (const auto& e : m) if (e.limb == L) last = &e;
      if (!last) continue;
      if (at - last->day > T.csa_max_age_days) { stale = true; continue; }
      const TrainingConfig::TendonCsa* base = nullptr; long bd = 1000000;
      for (const auto& e : m) {
        if (e.limb != L) continue;
        long g = last->day - e.day;
        if (g < T.csa_min_gap_days || g > T.csa_max_gap_days) continue;
        if (std::labs(g - 60) < bd) { bd = std::labs(g - 60); base = &e; }
      }
      if (!base) continue;
      double inc = 100.0 * (last->csa_mm2 / base->csa_mm2 - 1.0);
      if (!std::isfinite(best) || inc > best) { best = inc; best_limb = L; }
    }
    if (std::isfinite(best)) {
      k.value = best;
      k.state = best >= T.csa_increase_pct ? "PRESENTE" : "AUSENTE";
      snprintf(b, sizeof(b), "área de sección del tendón %+.1f %% en la extremidad %s entre dos ecografías (corte +%.0f %%)",
               best, best_limb.empty() ? "sin anotar" : best_limb.c_str(), T.csa_increase_pct);
      k.text = b;
    } else if (m.empty()) k.text = "sin ecografías anotadas (opción indice_tendinoso.ecografias_tfds)";
    else if (stale) k.text = "la última ecografía tiene más de " + std::to_string(T.csa_max_age_days) + " días";
    else k.text = "falta una pareja de ecografías de la misma extremidad separadas " + std::to_string(T.csa_min_gap_days) + "–" +
                  std::to_string(T.csa_max_gap_days) + " días";
    t.comps.push_back(k);
  }
  // ---- FATIGA_SESION ----
  {
    TendonComponent k = comp("FATIGA_SESION", "I", "BUTCHER_2007, THORPE_2014 (plausible, no validado)");
    long last_fast = -1; bool drift = false;   // drift: el último rápido trae zancada o velocidad final (A7/A8 evaluables)
    for (const auto& s : ok)
      if (s.day <= at && fast_session(s, c.kb)) {
        last_fast = s.day;
        drift = std::isfinite(s.race.v_last_600) || std::isfinite(s.race.sl_ref[0]) || std::isfinite(s.race.sl_ref[1]);
      }
    if (last_fast < 0 || at - last_fast > T.fatigue_window_days)
      k.text = "ningún trabajo rápido en los últimos " + std::to_string(T.fatigue_window_days) + " días";
    else {
      std::string which;
      for (const auto& f : kb.flags) if (f.rule == "A7_CAIDA_ZANCADA" || f.rule == "A8_CAIDA_VELOCIDAD_FINAL") which += (which.empty() ? "" : ", ") + f.rule;
      bool par = false;
      if (fs.available && fs.last_day == last_fast)
        for (const auto& p : fs.pars) {
          if (p.metric != "FS_600_PCT" && p.metric != "FS_200_PCT") continue;
          if (p.cls != "SIN_PAR" && !p.cls.empty()) par = true;
          if (p.cls == "POR_DEBAJO") { which += (which.empty() ? "" : ", ") + p.metric + " por debajo de su par"; }
        }
      if (!which.empty()) { k.state = "PRESENTE"; k.text = "final del último trabajo rápido más flojo de lo habitual: " + which; }
      else if (par || (drift && kb.available)) { k.state = "AUSENTE"; k.text = "último trabajo rápido sin caída de zancada ni de velocidad final frente a lo propio"; }
      else k.text = "sin par propio de velocidad final ni línea base de zancada";
    }
    t.comps.push_back(k);
  }

  for (const auto& k : t.comps) {
    if (k.state == "PRESENTE") { t.present++; t.evaluable++; }
    else if (k.state == "AUSENTE") t.evaluable++;
    else t.unknown++;
  }
  t.band = training_tendon_band(t.present, t.evaluable, c);
  t.band_max = training_tendon_band(t.present + t.unknown, t.evaluable + t.unknown, c);
  snprintf(b, sizeof(b), "índice tendinoso %s (%d de %d componentes evaluables presentes; %d sin dato): bandas cualitativas sin calibrar, no cambian el estado",
           t.band.c_str(), t.present, t.evaluable, t.unknown);
  t.notes.push_back(b);
  if (t.unknown > 0 && t.band_max != t.band) t.notes.push_back("con los componentes sin dato la banda podría llegar a " + t.band_max + ": anotar los que falten");

  // ---- TA1 / TA2 ----
  if (arabe) { t.order = {"TENDON", "HUESO"}; t.order_rule = "TA1"; t.order_origin = "RAZA"; }
  else { t.order = {"HUESO", "TENDON"}; t.order_rule = "TA2"; t.order_origin = t.breed == "PSI" ? "RAZA" : "POR_DEFECTO"; }
  return t;
}

std::string training_tendon_index_json(const TendonStatus& t, const TrainingConfig& c) {
  const auto& T = c.tendon;
  std::ostringstream o;
  o << "{\"reglas\":[\"TENDON_INDICE_HEURISTICO\",\"TA1\",\"TA2\"],\"activo\":" << (t.enabled ? "true" : "false")
    << ",\"nivel\":\"INFO\",\"validado\":false";
  if (!t.enabled) { o << "}"; return o.str(); }
  o << ",\"raza\":" << q(t.breed) << ",\"raza_origen\":" << q(t.breed_origin)
    << ",\"edad_anos\":" << (t.age_years < 0 ? std::string("null") : std::to_string(t.age_years)) << ",\"componentes\":[";
  for (size_t i = 0; i < t.comps.size(); i++) {
    const auto& k = t.comps[i];
    o << (i ? "," : "") << "{\"componente\":" << q(k.id) << ",\"estado\":" << q(k.state) << ",\"valor\":" << num(k.value)
      << ",\"etiqueta\":" << q(k.label) << ",\"fuente\":" << q(k.source) << ",\"texto\":" << q(k.text) << "}";
  }
  o << "],\"presentes\":" << t.present << ",\"evaluables\":" << t.evaluable << ",\"sin_dato\":" << t.unknown
    << ",\"banda\":" << q(t.band) << ",\"banda_maxima_posible\":" << q(t.band_max)
    << ",\"orden_presentacion\":{\"regla\":" << q(t.order_rule) << ",\"origen\":" << q(t.order_origin) << ",\"orden\":[";
  for (size_t i = 0; i < t.order.size(); i++) o << (i ? "," : "") << q(t.order[i]);
  o << "],\"evidencia\":\"Yildirim & Karaarslan 2025 (TJVR 9(1):33, serie hospitalaria de Izmir) [E]: tendon 63,7 % de las lesiones de arabes y "
       "fractura 61,5 % de las de PSI; solo orden de presentacion [I], no cambia umbrales\"}";
  o << ",\"parametros\":{\"edad_min_psi\":" << T.psi_min_age << ",\"edad_min_arabe\":" << T.arabe_min_age << ",\"edad_pico_arabe_hasta\":" << T.arabe_peak_to
    << ",\"dias_suelo_firme\":" << T.firm_window_days << ",\"fraccion_suelo_firme\":" << num(T.firm_min_fraction) << ",\"meses_verano\":[";
  for (size_t i = 0; i < T.summer_months.size(); i++) o << (i ? "," : "") << T.summer_months[i];
  o << "],\"csa_subida_pct\":" << num(T.csa_increase_pct) << ",\"csa_dias_min\":" << T.csa_min_gap_days << ",\"csa_dias_max\":" << T.csa_max_gap_days
    << ",\"csa_antiguedad_max_dias\":" << T.csa_max_age_days << ",\"dias_fatiga\":" << T.fatigue_window_days
    << ",\"min_evaluables\":" << T.min_evaluable << ",\"presentes_alta\":" << T.high_count
    << ",\"etiquetas\":{\"edad\":\"E-r\",\"reentrada\":\"E\",\"antecedente\":\"E-r\",\"suelo_firme\":\"E-r\",\"verano\":\"E-r\",\"meses_verano\":\"I\","
       "\"csa\":\"E-r/I-raza\",\"fatiga_sesion\":\"I\",\"cortes_y_bandas\":\"I\"}}";
  o << ",\"notas\":[";
  for (size_t i = 0; i < t.notes.size(); i++) o << (i ? "," : "") << q(t.notes[i]);
  o << "],\"nota\":\"bandas cualitativas sin calibrar: no es una prediccion de lesiones ni un diagnostico y no cambia el estado del caballo\"}";
  return o.str();
}

}  // namespace avoeq
