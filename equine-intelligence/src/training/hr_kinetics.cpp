// Cinética de la FC en la historia (TRAINING 1.6.0, KB 1.33.0, motor 2.0.0-dev40). Usa lo que el análisis de cada
// sesión saca del ECG de la cincha PROTOTIPO 0.5.x (cardio 1.2.0):
//  CF2  τ de recuperación de la FC (ajuste A + B·e^(−t/τ) de 60 a 600 s tras el esfuerzo): solo tendencia del propio
//       caballo, comparando la misma vuelta a la calma (WU4) y un calentamiento parecido (WU3). Sin valores de referencia:
//       en PSI no hay τ publicada con cifra que hayamos leído [NV]; ponis biexponencial (Rugh 1992 [E-r]); en PSI τ baja con
//       el entrenamiento y se relaciona con el VO2max (Hada 2007, resumen [E-r]).
//  RC1  THR100 (tiempo hasta FC < 100 lpm): tendencia propia; el corte de 200 s de la JRA es solo referencia [OFICIAL].
//  FW1  FC media del tramo fijo de trote del calentamiento a la misma velocidad (±0,3 m/s) y superficie: tendencia diaria
//       sustituta de la V200 (Yamanobe 1993 [E-r]).
//  WU3  comparables solo con calentamiento parecido (distancia ±20 %) [I]; la misma regla se aplica a A9 (training.cpp).
//  WU3B (TRAINING 1.26.0, KB 1.55.0): intensidad del calentamiento = su velocidad media. Mukai 2010 [E-r] (9 PSI, misma
//       distancia al 30, 60 o 100 % del VO2max): el calentamiento intenso sube la FC del sprint y acelera el VO2. La
//       distancia ±20 % de WU3 no lo ve; se informa la velocidad frente a la mediana de las comparables (±20 % [I]) y
//       cuántas comparables de CF2/RC1 tienen intensidad distinta. Filtrar es opcional (filtrar_intensidad_calentamiento).
//  TC2/TC3/GO1 (TRAINING 1.7.0): además, temperatura ±5 °C, misma clase de calor y mismo estrato de going (conditions.cpp).
//  RB1-CF (TRAINING 1.32.0, KB 1.61.0): error típico PROPIO de τ, THR100 y FC del tramo fijo con los bloques de RB1
//       (≥ 3 sesiones, ≤ 7 d, ≤ 21 d, temperatura anotada y |ΔT| ≤ 5 °C; training_te_blocks) sobre las MISMAS
//       comparables de la métrica (sin la sesión evaluada). CMD95 = 1,96·√2·TE (Hopkins 2000 [E]); τ y THR100 en % (escala
//       log), FW1 en lpm. Si |cambio| < CMD95 el cambio queda DENTRO_DEL_RUIDO. Sin TE propio, τ usa un TE de referencia
//       del 13,5 % (Bonato 2018, HRRτ tras sprints en 14 personas [I-especie]) → CMD95 ≈ 37 %, mayor que el umbral de
//       CF2 (25 % [I]); THR100 y FW1 sin TE de referencia [NV]. Poinsard 2026 (trotones [I-raza]): CMD95 de la FC a 60 s
//       de recuperación 22–26 lpm, solo contexto. Informativo; quitar las marcas en ruido es opcional.
// Todo SIN CALIBRAR: las marcas son INFO y nunca cambian el estado del caballo. No es un diagnóstico.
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

double med(std::vector<double> v) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}
double mad_of(const std::vector<double>& v, double m) {
  std::vector<double> d; for (double x : v) d.push_back(std::fabs(x - m));
  return med(d);
}
bool warmup_similar(double ref_m, double other_m, double pct) {
  if (!(pct > 0) || !std::isfinite(ref_m) || !std::isfinite(other_m) || !(ref_m > 0)) return true;
  return std::fabs(other_m - ref_m) <= pct / 100.0 * ref_m;
}
// WU3B: true si las dos velocidades de calentamiento existen y difieren más de pct % de la de referencia.
bool intensity_differs(double ref_v, double other_v, double pct) {
  if (!(pct > 0) || !std::isfinite(ref_v) || !std::isfinite(other_v) || !(ref_v > 0)) return false;
  return std::fabs(other_v - ref_v) > pct / 100.0 * ref_v + 1e-12;
}
std::string surf_of(const SessionSummary& s) { return (s.surface.empty() ? "sin anotar" : s.surface) + (s.beach_band.empty() ? "" : " · " + s.beach_band); }

const char* const EV_CF2 = "CF2 [I] (estudio 20/11 16:10): τ solo como tendencia propia; ponis biexponencial τ 15 y 455 s (Rugh 1992 [E-r]); "
                           "PSI: τ baja con el entrenamiento (Hada 2007 [E-r], sin cifra leída); umbral del 25 % sin calibrar";
const char* const EV_RC1 = "RC1 (JRA, informe técnico 134 [OFICIAL, sin revisión por pares]): THR100 como tendencia propia; 200 s solo referencia; "
                           "umbral del 25 % sin calibrar";
const char* const EV_FW1 = "FW1 (Yamanobe 1993 [E-r], n 5 PSI): la FC del calentamiento fijo baja con el entrenamiento; tramo y umbral de 8 lpm [I], "
                           "sin calibrar";

const double MDC_K = 1.96 * 1.4142135623730951;   // 1,96·√2 (Hopkins 2000)

}  // namespace

// RB1-CF: TE de la métrica con los bloques de RB1 sobre las comparables y clase de ruido de m->change.
// relative = cambio en % (TE en escala log); si no, en las unidades de la métrica (TE = DE intra-bloque agrupada).
void hrkin_noise(const std::vector<TePoint>& pts, bool relative, double default_pct, const TrainingConfig& c, HrKinMetric* m) {
  TeEstimate e = training_te_blocks(pts, true, c);
  m->te_blocks = e.blocks; m->te_sessions = e.sessions;
  if (e.own) {
    m->te_origin = "PROPIO";
    m->te_pct = std::max(e.te_pct, c.te.floor_pct);
    m->te_abs = e.te_abs;
    m->mdc = relative ? MDC_K * m->te_pct : MDC_K * e.te_abs;
  } else if (relative && default_pct > 0) {
    m->te_origin = "REFERENCIA_HUMANA";
    m->te_pct = default_pct;
    m->mdc = MDC_K * default_pct;
  } else m->te_origin = "SIN_TE";
  if (std::isfinite(m->mdc) && std::isfinite(m->change))
    m->noise = std::fabs(m->change) < m->mdc ? "DENTRO_DEL_RUIDO" : "FUERA_DEL_RUIDO";
}

namespace {

// Métrica de la sesión i frente a sus comparables anteriores.
HrKinMetric eval_metric(const std::vector<SessionSummary>& ok, size_t i, const TrainingConfig& c, const char* metric, const char* rule,
                        const char* unit, bool relative) {
  const auto& P = c.hrkin;
  const SessionSummary& s = ok[i];
  HrKinMetric m; m.metric = metric; m.rule = rule; m.unit = unit;
  auto get = [&](const SessionSummary& z) {
    if (m.rule == "CF2") return z.cardio.tau_s;
    if (m.rule == "RC1") return z.cardio.thr100_s;
    return z.cardio.fw_hr;
  };
  m.last = get(s);
  if (!std::isfinite(m.last)) return m;
  std::vector<double> x;
  std::vector<TePoint> pts;   // RB1-CF
  for (size_t jj = i; jj-- > 0 && (int)x.size() < P.max_baseline;) {
    const SessionSummary& z = ok[jj];
    if (s.day - z.day > P.window_days) break;
    if (!z.cardio.present || !std::isfinite(get(z))) continue;
    if (z.surface != s.surface || z.beach_band != s.beach_band) continue;
    if (!training_conditions_comparable(s, z, CondUse::FC, c, nullptr)) continue;   // TC2/TC3/GO1 (TRAINING 1.7.0)
    if (m.rule == "FW1") {
      if (!std::isfinite(z.cardio.fw_speed) || !std::isfinite(s.cardio.fw_speed) || std::fabs(z.cardio.fw_speed - s.cardio.fw_speed) > P.fw_speed_match_m_s) continue;
    } else {
      if (z.cardio.cooldown_class.empty() || z.cardio.cooldown_class != s.cardio.cooldown_class) continue;
      if (!warmup_similar(s.cardio.warmup_m, z.cardio.warmup_m, P.warmup_match_pct)) continue;
      if (intensity_differs(s.cardio.warmup_speed, z.cardio.warmup_speed, P.warmup_intensity_pct)) {
        if (P.warmup_intensity_filter) { m.n_intensity_excluded++; continue; }
        m.n_intensity_diff++;
      }
    }
    x.push_back(get(z));
    TePoint tp; tp.day = z.day; tp.value = get(z); tp.temp_c = z.temperature_c; pts.push_back(tp);
  }
  m.n = (int)x.size();
  char b[160];
  if (m.rule == "FW1") snprintf(b, sizeof(b), "misma superficie «%s» y velocidad %.2f ± %.2f m/s", surf_of(s).c_str(), s.cardio.fw_speed, P.fw_speed_match_m_s);
  else snprintf(b, sizeof(b), "misma superficie «%s», vuelta a la calma %s y calentamiento ±%.0f %%%s", surf_of(s).c_str(),
                s.cardio.cooldown_class.empty() ? "sin clase" : s.cardio.cooldown_class.c_str(), P.warmup_match_pct,
                P.warmup_intensity_filter ? " de distancia y de intensidad" : "");
  m.comparable = b;
  if (m.n < P.min_baseline) return m;
  m.baseline = med(x); m.mad = mad_of(x, m.baseline);
  if (relative) { if (m.baseline > 0) m.change = 100.0 * (m.last - m.baseline) / m.baseline; }
  else m.change = m.last - m.baseline;
  double thr = m.rule == "CF2" ? P.tau_rise_pct : m.rule == "RC1" ? P.thr100_rise_pct : P.fw_hr_rise_bpm;
  m.marked = std::isfinite(m.change) && m.change >= thr;
  if (P.te_enabled) {
    hrkin_noise(pts, relative, m.rule == "CF2" ? P.te_tau_default_pct : 0.0, c, &m);
    if (m.marked && m.noise == "DENTRO_DEL_RUIDO" && P.suppress_marks_in_noise) { m.marked = false; m.suppressed = true; }
  }
  return m;
}

// WU3B: velocidad media del calentamiento de la sesión i frente a la mediana de sus comparables anteriores.
HrKinetics::WarmupIntensity eval_intensity(const std::vector<SessionSummary>& ok, size_t i, const TrainingConfig& c) {
  const auto& P = c.hrkin;
  const SessionSummary& s = ok[i];
  HrKinetics::WarmupIntensity w;
  w.speed = s.cardio.warmup_speed; w.hr = s.cardio.warmup_hr;
  if (!std::isfinite(w.speed) || !(w.speed > 0)) { w.state = "SIN_DATO"; return w; }
  std::vector<double> x;
  for (size_t jj = i; jj-- > 0 && (int)x.size() < P.max_baseline;) {
    const SessionSummary& z = ok[jj];
    if (s.day - z.day > P.window_days) break;
    if (!z.cardio.present || !std::isfinite(z.cardio.warmup_speed) || !(z.cardio.warmup_speed > 0)) continue;
    if (z.surface != s.surface || z.beach_band != s.beach_band) continue;
    if (!training_conditions_comparable(s, z, CondUse::FC, c, nullptr)) continue;
    if (!warmup_similar(s.cardio.warmup_m, z.cardio.warmup_m, P.warmup_match_pct)) continue;
    x.push_back(z.cardio.warmup_speed);
  }
  w.n = (int)x.size();
  if (w.n < P.min_baseline) { w.state = "SIN_BASE"; return w; }
  w.baseline = med(x);
  w.change_pct = 100.0 * (w.speed - w.baseline) / w.baseline;
  w.state = !intensity_differs(w.baseline, w.speed, P.warmup_intensity_pct) ? "PARECIDA" : w.change_pct > 0 ? "MAS_INTENSA" : "MENOS_INTENSA";
  return w;
}

// RB1-CF: texto añadido a una marca según la clase de ruido.
std::string noise_suffix(const HrKinMetric& m) {
  if (m.noise != "DENTRO_DEL_RUIDO") return "";
  char b[200];
  const char* u = m.rule == "FW1" ? " lpm" : " %";
  snprintf(b, sizeof(b), "; dentro del ruido %s (cambio mínimo detectable %.*f%s%s)", m.te_origin == "PROPIO" ? "propio" : "de referencia",
           m.rule == "FW1" ? 1 : 0, m.mdc, u, m.te_origin == "PROPIO" ? "" : ", TE de personas, no validado en caballos");
  return b;
}

const char* const EV_RB1CF = "RB1-CF [E/I-especie/I]: TE por bloques de RB1 y CMD95 = 1,96·√2·TE (Hopkins 2000 [E]; Poinsard 2026 [E-r]); "
                             "TE de referencia de τ 13,5 % (Bonato 2018, PLoS ONE 13:e0192231, 14 personas [I-especie]); "
                             "THR100 y tramo fijo sin TE publicado [NV]";

const char* const EV_WU3B = "WU3B [I] (KB 1.55.0): Mukai 2010 (EVJ Suppl 38:33, 9 PSI [E-r]): calentamientos de igual distancia al 30, 60 "
                            "o 100 % del VO2max cambian la FC y la cinética del VO2 del sprint; intensidad = velocidad media del "
                            "calentamiento y corte del 20 % sin calibrar";

}  // namespace

HrKinetics training_hr_kinetics(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  HrKinetics k;
  const auto& P = c.hrkin;
  if (!P.enabled) { k.reason = "desactivada por opción"; return k; }
  long last_i = -1;
  for (size_t i = 0; i < ok.size(); i++) {
    if (ok[i].day > at) break;
    if (ok[i].cardio.present) { k.ecg_sessions++; last_i = (long)i; }
  }
  if (last_i < 0) { k.reason = "ninguna sesión con ECG de la cincha"; return k; }
  const SessionSummary& s = ok[last_i];
  k.available = true;
  k.last_id = s.id; k.last_day = s.day; k.cooldown_class = s.cardio.cooldown_class;
  k.warmup_m = s.cardio.warmup_m; k.warmup_s = s.cardio.warmup_s;
  k.metrics.push_back(eval_metric(ok, last_i, c, "TAU_RECUPERACION", "CF2", "s", true));
  k.metrics.push_back(eval_metric(ok, last_i, c, "THR100", "RC1", "s", true));
  k.metrics.push_back(eval_metric(ok, last_i, c, "FC_TRAMO_FIJO", "FW1", "lpm", false));
  k.intensity = eval_intensity(ok, (size_t)last_i, c);
  // marcas de las sesiones de los últimos marks_days días (cada una frente a sus comparables anteriores)
  char b[400];
  for (size_t i = 0; i < ok.size(); i++) {
    const SessionSummary& z = ok[i];
    if (z.day > at) break;
    if (!z.cardio.present || at - z.day > P.marks_days) continue;
    HrKinMetric tau = eval_metric(ok, i, c, "TAU_RECUPERACION", "CF2", "s", true);
    if (tau.suppressed) k.marks_suppressed++;
    if (tau.marked) {
      snprintf(b, sizeof(b), "recuperación de la FC más lenta: τ %.0f s frente a %.0f s de mediana propia (%+.0f %%, %d sesiones con %s); "
               "puede deberse a calor, cansancio o a otra vuelta a la calma; sin calibrar%s", tau.last, tau.baseline, tau.change, tau.n, tau.comparable.c_str(),
               noise_suffix(tau).c_str());
      k.marks.push_back({z.day, z.id, "CF2", b, EV_CF2});
    }
    HrKinMetric t1 = eval_metric(ok, i, c, "THR100", "RC1", "s", true);
    if (t1.suppressed) k.marks_suppressed++;
    if (t1.marked) {
      snprintf(b, sizeof(b), "la FC tarda más en bajar de 100 lpm: %.0f s frente a %.0f s de mediana propia (%+.0f %%, %d sesiones con %s); sin calibrar%s",
               t1.last, t1.baseline, t1.change, t1.n, t1.comparable.c_str(), noise_suffix(t1).c_str());
      k.marks.push_back({z.day, z.id, "RC1", b, EV_RC1});
    }
    HrKinetics::WarmupIntensity wi = eval_intensity(ok, i, c);
    if (wi.state == "MAS_INTENSA" || wi.state == "MENOS_INTENSA") {
      snprintf(b, sizeof(b), "calentamiento %s que el habitual con distancia parecida: %.2f m/s frente a %.2f m/s de mediana (%+.0f %%, %d sesiones); "
               "la FC del esfuerzo, la V200 y la recuperación de esta sesión pueden no ser comparables; no validado",
               wi.state == "MAS_INTENSA" ? "más intenso" : "más suave", wi.speed, wi.baseline, wi.change_pct, wi.n);
      k.marks.push_back({z.day, z.id, "WU3B", b, EV_WU3B});
    }
    HrKinMetric fw = eval_metric(ok, i, c, "FC_TRAMO_FIJO", "FW1", "lpm", false);
    if (fw.suppressed) k.marks_suppressed++;
    if (fw.marked) {
      snprintf(b, sizeof(b), "FC del tramo fijo del calentamiento %.0f lpm, %+.0f lpm sobre su mediana propia (%.0f lpm, %d sesiones con %s); "
               "comprobar calor, excitación o la colocación de los electrodos; sin calibrar%s", fw.last, fw.change, fw.baseline, fw.n, fw.comparable.c_str(),
               noise_suffix(fw).c_str());
      k.marks.push_back({z.day, z.id, "FW1", b, EV_FW1});
    }
  }
  if (std::isfinite(s.cardio.thr100_s) && s.cardio.thr100_s > 200)
    k.notes.push_back("THR100 por encima de 200 s: en la JRA se considera carga alta (referencia institucional, no una alerta)");
  if (!std::isfinite(s.cardio.tau_s))
    k.notes.push_back("sin τ en la última sesión: hace falta grabar ≥ 10 min tras el esfuerzo con el ECG puesto");
  if (!std::isfinite(s.cardio.fw_hr))
    k.notes.push_back("sin tramo fijo en la última sesión: ≥ 60 s de trote estable (3–6 m/s) antes del trabajo rápido");
  return k;
}

std::string training_hr_kinetics_json(const HrKinetics& k, const TrainingConfig& c) {
  const auto& P = c.hrkin;
  std::ostringstream o;
  o << "{\"reglas\":[\"CF2\",\"RC1\",\"FW1\",\"WU3\",\"WU3B\",\"RB1_CF\"],\"disponible\":" << (k.available ? "true" : "false")
    << ",\"nivel\":\"INFO\",\"validado\":false,\"motivo\":" << q(k.reason)
    << ",\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"min_comparables\":" << P.min_baseline << ",\"max_comparables\":" << P.max_baseline
    << ",\"tau_subida_pct\":" << num(P.tau_rise_pct) << ",\"thr100_subida_pct\":" << num(P.thr100_rise_pct) << ",\"tramo_fijo_subida_lpm\":" << num(P.fw_hr_rise_bpm)
    << ",\"tramo_fijo_dif_v_m_s\":" << num(P.fw_speed_match_m_s) << ",\"calentamiento_dif_pct\":" << num(P.warmup_match_pct)
    << ",\"calentamiento_dif_intensidad_pct\":" << num(P.warmup_intensity_pct) << ",\"filtrar_intensidad_calentamiento\":" << (P.warmup_intensity_filter ? "true" : "false")
    << ",\"dias_marcas\":" << P.marks_days << ",\"error_tipico\":" << (P.te_enabled ? "true" : "false")
    << ",\"te_tau_referencia_pct\":" << num(P.te_tau_default_pct) << ",\"suprimir_marcas_en_ruido\":" << (P.suppress_marks_in_noise ? "true" : "false")
    << ",\"etiquetas\":{\"formula_cmd95\":\"E\",\"te_tau_referencia\":\"I-especie\",\"te_thr100_referencia\":\"NV\",\"te_tramo_fijo_referencia\":\"NV\",\"tau_subida\":\"I\",\"thr100_subida\":\"I\",\"thr100_referencia_200_s\":\"OFICIAL\",\"tramo_fijo_subida\":\"I\",\"tramo_fijo_dif_v\":\"I\","
       "\"calentamiento_dif\":\"I\",\"calentamiento_dif_intensidad\":\"I\",\"intensidad_direccion\":\"E-r\",\"min_comparables\":\"E-r\",\"ventana\":\"I\"}}"
    << ",\"sesiones_ecg\":" << k.ecg_sessions << ",\"ultima\":";
  if (!k.available) o << "null";
  else {
    o << "{\"id\":" << q(k.last_id) << ",\"fecha\":" << q(training_day_text(k.last_day)) << ",\"vuelta_calma\":" << q(k.cooldown_class)
      << ",\"calentamiento_m\":" << num(k.warmup_m, 0) << ",\"calentamiento_s\":" << num(k.warmup_s, 0);
    const auto& W = k.intensity;
    o << ",\"calentamiento_intensidad\":{\"regla\":\"WU3B\",\"validado\":false,\"velocidad_media_m_s\":" << num(W.speed, 2)
      << ",\"fc_media_lpm\":" << num(W.hr, 0) << ",\"mediana_comparables_m_s\":" << num(W.baseline, 2) << ",\"n\":" << W.n
      << ",\"cambio_pct\":" << num(W.change_pct, 1) << ",\"estado\":" << q(W.state) << "}"
      << ",\"metricas\":[";
    for (size_t i = 0; i < k.metrics.size(); i++) {
      const HrKinMetric& m = k.metrics[i];
      o << (i ? "," : "") << "{\"metrica\":" << q(m.metric) << ",\"regla\":" << q(m.rule) << ",\"unidad\":" << q(m.unit)
        << ",\"valor\":" << num(m.last, 1) << ",\"mediana\":" << num(m.baseline, 1) << ",\"mad\":" << num(m.mad, 1) << ",\"n\":" << m.n
        << ",\"cambio\":" << num(m.change, 1) << ",\"cambio_unidad\":" << (m.rule == "FW1" ? "\"lpm\"" : "\"%\"")
        << ",\"comparables\":" << q(m.comparable) << ",\"comparables_intensidad_distinta\":" << m.n_intensity_diff
        << ",\"excluidas_intensidad\":" << m.n_intensity_excluded << ",\"marcada\":" << (m.marked ? "true" : "false")
        << ",\"error_tipico\":{\"regla\":\"RB1_CF\",\"validado\":false,\"origen\":" << q(m.te_origin) << ",\"bloques\":" << m.te_blocks
        << ",\"sesiones_en_bloques\":" << m.te_sessions << ",\"te_pct\":" << num(m.te_pct, 2) << ",\"te\":" << num(m.te_abs, 2)
        << ",\"cambio_minimo_detectable\":" << num(m.mdc, 1) << ",\"ruido\":" << q(m.noise) << ",\"marca_suprimida\":" << (m.suppressed ? "true" : "false")
        << ",\"etiqueta\":" << q(m.te_origin == "PROPIO" ? "I (propio, sin calibrar)" : m.te_origin == "REFERENCIA_HUMANA" ? "I-especie" : m.te_origin.empty() ? "" : "NV") << "}}";
    }
    o << "]}";
  }
  o << ",\"marcas\":[";
  for (size_t i = 0; i < k.marks.size(); i++)
    o << (i ? "," : "") << "{\"fecha\":" << q(training_day_text(k.marks[i].day)) << ",\"id\":" << q(k.marks[i].id) << ",\"regla\":" << q(k.marks[i].rule)
      << ",\"nivel\":\"INFO\",\"texto\":" << q(k.marks[i].text) << ",\"evidencia\":" << q(k.marks[i].evidence) << "}";
  o << "],\"marcas_suprimidas_ruido\":" << k.marks_suppressed << ",\"evidencia_error_tipico\":" << q(EV_RB1CF) << ",\"notas\":[";
  for (size_t i = 0; i < k.notes.size(); i++) o << (i ? "," : "") << q(k.notes[i]);
  o << "],\"nota\":\"tendencia del propio caballo, sin calibrar; no sube el estado ni es un diagnóstico\"}";
  return o.str();
}

}  // namespace avoeq
