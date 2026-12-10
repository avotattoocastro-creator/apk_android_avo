// CC1 en la historia (TRAINING 1.19.0, KB 1.46.0, motor 2.0.0-dev56): coste cardíaco (latidos por metro) a velocidad
// submáxima, por banda (TROTE 3–6, CANTER 6–10, GALOPE_MEDIO 10–13,3 m/s), como tendencia del propio caballo.
//  - Por qué: en trotones fue el indicador de campo más repetible del trabajo submáximo (Poinsard 2026 [E, I-raza]: ICC
//    0,67 en el primer bloque; V200 0,50) y sale de cualquier trabajo suave, sin llegar a 200 lpm.
//  - Ajuste de velocidad: el coste baja al subir la velocidad (FC ≈ a + b·v), así que cada comparable se lleva a la
//    velocidad de la última sesión con FC' = FC + b·(v_ult − v) y CC' = FC' / (60·v_ult). b = 6 lpm por m/s, de las
//    medias V140 y V200 de 11 PSI (Lee 2019: 13,8 y 49,3 km/h → 60 lpm / 9,86 m/s = 6,08) [E medias / I uso]. Solo
//    comparables a ≤ 10 % de velocidad [I].
//  - Comparables: el valor de velocidad más parecida de cada sesión (aunque caiga en la banda vecina), misma superficie y franja, condiciones TC2/TC3/GO1/PD1 (conditions.cpp) y ECG utilizable, en 90 d.
//  - Ruido: CMD95 de una sesión = 1,96·√2·TE. TE propio por bloques RB1 de las comparables anteriores a las recientes;
//    si no hay, 4,4 % (0,04 latidos/m de CMD95 sobre 0,325 latidos/m de media = 12,3 %; Poinsard 2026 [E, I-raza]).
//  - Sostenido: media de las 3 últimas frente a la mediana de ≥ 3 anteriores, las 3 en la misma dirección y con
//    |cambio| ≥ 1,96·TE·√(1/3 + (π/2)/n) (error de una media y de una mediana) [I].
// Todo INFO y SIN CALIBRAR: nunca cambia el estado del caballo ni es un diagnóstico.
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
std::string sgn(double v, int dec) { return (v < 0 ? "−" : "+") + es(std::fabs(v), dec); }

double median(std::vector<double> v) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

const double PI_2 = 1.5707963267948966;

const char* const EV_CC1 = "CC1 (Poinsard 2026 [E, trotones I-raza]): coste cardíaco = FC media / velocidad media; ICC 0,67 en el primer bloque y 0,23 "
                           "en el segundo; CMD95 0,04 latidos/m; baja 0,005 latidos/m por año de edad. Pendiente de 6 lpm por m/s de las medias "
                           "V140 y V200 de 11 PSI (Lee 2019 [E]; uso [I]). Sin cifras publicadas en árabes de llano [NV]. Cortes [I], sin calibrar";

bool band_ok(const SessionSummary& z, int k) {
  const auto& C = z.cardio;
  return C.present && C.quality != "NO_UTILIZABLE" && std::isfinite(C.cc_hr[k]) && std::isfinite(C.cc_speed[k]) && C.cc_speed[k] > 0;
}

// Valor de la sesión z más parecido en velocidad a v, en cualquier banda: un canter a 9,9 y otro a 10,1 m/s caen en bandas
// distintas y son comparables. −1 sin dato.
int closest(const SessionSummary& z, double v) {
  int best = -1;
  for (int k = 0; k < CC_BANDS; k++)
    if (band_ok(z, k) && (best < 0 || std::fabs(z.cardio.cc_speed[k] - v) < std::fabs(z.cardio.cc_speed[best] - v))) best = k;
  return best;
}

const char* band_text(const std::string& b) { return b == "TROTE" ? "al trote" : b == "CANTER" ? "a canter" : "a galope medio"; }

CcBand eval_band(const std::vector<SessionSummary>& ok, long at, int k, const TrainingConfig& c) {
  const auto& P = c.cc;
  CcBand r; r.band = cardiac_cost_band_name(k);
  long li = -1;
  for (size_t i = 0; i < ok.size(); i++) { if (ok[i].day > at) break; if (band_ok(ok[i], k)) li = (long)i; }
  if (li < 0) return r;
  const SessionSummary& s = ok[li];
  r.has_last = true; r.last_id = s.id; r.last_day = s.day; r.surface = s.surface; r.beach_band = s.beach_band;
  r.hr = s.cardio.cc_hr[k]; r.speed = s.cardio.cc_speed[k];
  r.last = r.hr / (60.0 * r.speed);
  auto adj = [&](const SessionSummary& z) {
    int j = closest(z, r.speed);
    return (z.cardio.cc_hr[j] + P.hr_slope * (r.speed - z.cardio.cc_speed[j])) / (60.0 * r.speed);
  };
  std::vector<size_t> idx = training_comparables(ok, (size_t)li, CondUse::FC, [&](const SessionSummary& z) {
    int j = closest(z, r.speed);
    return j >= 0 && z.surface == s.surface && z.beach_band == s.beach_band && s.day - z.day <= P.window_days &&
           std::fabs(z.cardio.cc_speed[j] - r.speed) <= P.speed_match_pct / 100.0 * r.speed + 1e-12; }, c, 0, nullptr);
  // idx acaba en la propia última sesión
  std::vector<double> x;
  for (size_t j : idx) {
    x.push_back(adj(ok[j]));
    CcPoint p; p.day = ok[j].day; p.id = ok[j].id; const int bj = closest(ok[j], r.speed); p.speed = ok[j].cardio.cc_speed[bj]; p.hr = ok[j].cardio.cc_hr[bj];
    p.raw = p.hr / (60.0 * p.speed); p.adjusted = x.back();
    r.series.push_back(p);
  }
  const int n = (int)x.size();
  r.comparables = n - 1;
  // TE propio de los bloques anteriores a las sesiones recientes (para no confundir el cambio con ruido)
  const int nr = P.recent;
  std::vector<TePoint> pts;
  for (int j = 0; j < n - nr; j++) { TePoint p; p.day = ok[idx[j]].day; p.value = x[j]; p.temp_c = ok[idx[j]].temperature_c; pts.push_back(p); }
  TeEstimate e = training_te_blocks(pts, true, c);
  r.te_own = e.own;
  r.te_pct = e.own ? std::max(e.te_pct, c.te.floor_pct) : P.te_default_pct;
  r.mdc_pct = 1.96 * std::sqrt(2.0) * r.te_pct;
  if (r.comparables < P.min_baseline) { r.state = "SIN_LINEA_BASE"; return r; }
  auto base_of = [&](int end) { int from = std::max(0, end - P.max_baseline); return std::vector<double>(x.begin() + from, x.begin() + end); };
  std::vector<double> b1 = base_of(n - 1);
  r.baseline_n = (int)b1.size(); r.baseline = median(b1);
  r.change_pct = 100.0 * (r.last - r.baseline) / r.baseline;
  r.change_bpm = (r.last - r.baseline) * 60.0 * r.speed;
  const double eps = 1e-9;
  r.state = r.change_pct >= r.mdc_pct - eps ? "SUBE" : r.change_pct <= -r.mdc_pct + eps ? "BAJA" : "DENTRO_DEL_RUIDO";
  if (n - nr >= P.min_baseline) {
    std::vector<double> b3 = base_of(n - nr);
    double m = median(b3), sum = 0; bool up = true, down = true;
    for (int j = n - nr; j < n; j++) { sum += x[j]; up = up && x[j] > m; down = down && x[j] < m; }
    r.sustained_n = (int)b3.size(); r.sustained_baseline = m;
    r.sustained_pct = 100.0 * (sum / nr - m) / m;
    r.sustained_bpm = (sum / nr - m) * 60.0 * r.speed;
    r.sustained_limit_pct = 1.96 * r.te_pct * std::sqrt(1.0 / nr + PI_2 / (double)b3.size());
    if (up && r.sustained_pct >= r.sustained_limit_pct - eps) r.state = "SUBE_SOSTENIDO";
    else if (down && r.sustained_pct <= -r.sustained_limit_pct + eps) r.state = "MEJORA_SOSTENIDA";
  }
  return r;
}

}  // namespace

CardiacCostStatus training_cardiac_cost(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  CardiacCostStatus t;
  const auto& P = c.cc;
  t.enabled = P.enabled;
  if (!P.enabled) { t.state = "DESACTIVADO"; return t; }
  for (int k = 0; k < CC_BANDS; k++) t.bands.push_back(eval_band(ok, at, k, c));
  // banda principal: la del último día con dato; a igualdad, la que tiene línea base y, después, canter > galope medio > trote
  const int order[CC_BANDS] = {1, 2, 0};
  int best = -1; long best_day = -1; bool best_base = false;
  for (int k : order) {
    const CcBand& b = t.bands[k];
    if (!b.has_last) continue;
    bool base = b.baseline_n > 0;
    if (best < 0 || (base && !best_base) || (base == best_base && b.last_day > best_day)) { best = k; best_day = b.last_day; best_base = base; }
  }
  if (best < 0) {
    t.text = "Sin coste cardíaco: hace falta el ECG de la cincha y ≥ 90 s seguidos de trote o canter estable antes del trabajo rápido "
             "(análisis 2.0.0-dev56 o posterior).";
    return t;
  }
  const CcBand& b = t.bands[best];
  t.available = true; t.main_band = b.band; t.state = b.state;
  std::string head = "Coste cardíaco " + std::string(band_text(b.band)) + ": " + es(1000.0 * b.last, 0) + " latidos por km a " + es(b.speed, 1) + " m/s";
  std::string te = b.te_own ? "ruido propio" : "ruido por defecto de trotones";
  if (b.state == "SIN_LINEA_BASE")
    t.text = head + "; faltan sesiones comparables (" + std::to_string(b.comparables) + " de " + std::to_string(P.min_baseline) + "). Sin calibrar.";
  else if (b.state == "MEJORA_SOSTENIDA" || b.state == "SUBE_SOSTENIDO")
    t.text = head + ". Las " + std::to_string(P.recent) + " últimas comparables van " + sgn(b.sustained_bpm, 0) + " lpm a la misma velocidad (" + sgn(b.sustained_pct, 1) +
             " %, límite ±" + es(b.sustained_limit_pct, 1) + " % con " + te + "): " +
             (b.state == "MEJORA_SOSTENIDA" ? "hace el mismo trabajo con menos latidos" :
              "el mismo trabajo le cuesta más latidos; mirar calor, cansancio, peso, terreno y colocación de los electrodos") + ". Sin calibrar.";
  else
    t.text = head + ", " + sgn(b.change_bpm, 0) + " lpm frente a lo habitual a esa velocidad (" + sgn(b.change_pct, 1) + " %): " +
             (b.state == "SUBE" ? "por encima de su ruido en una sola sesión; esperar a que se repita" :
              b.state == "BAJA" ? "por debajo de su ruido en una sola sesión; esperar a que se repita" : "dentro del ruido de la medida (±" + es(b.mdc_pct, 1) + " %, " + te + ")") +
             ". Sin calibrar.";
  for (const auto& x : t.bands)
    if (x.has_last && !x.te_own)
      t.notes.push_back(x.band + ": sin error típico propio (≥ 3 sesiones comparables con ≤ " + std::to_string(c.te.block_gap_days) +
                        " d entre ellas y la temperatura anotada, antes de las " + std::to_string(P.recent) + " últimas); se usa el de trotones");
  return t;
}

std::string training_cardiac_cost_json(const CardiacCostStatus& t, const TrainingConfig& c) {
  const auto& P = c.cc;
  std::ostringstream o;
  o << "{\"regla\":\"CC1\",\"algoritmo\":\"" << CARDIAC_COST_ALGORITHM << "\",\"activo\":" << (t.enabled ? "true" : "false")
    << ",\"disponible\":" << (t.available ? "true" : "false") << ",\"nivel\":\"INFO\",\"validado\":false,\"cambia_estado\":false,\"estado\":" << q(t.state)
    << ",\"banda_principal\":" << q(t.main_band) << ",\"texto\":" << q(t.text)
    << ",\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"min_comparables\":" << P.min_baseline << ",\"max_comparables\":" << P.max_baseline
    << ",\"sesiones_recientes\":" << P.recent << ",\"dif_velocidad_pct\":" << num(P.speed_match_pct) << ",\"pendiente_lpm_por_m_s\":" << num(P.hr_slope)
    << ",\"te_defecto_pct\":" << num(P.te_default_pct)
    << ",\"etiquetas\":{\"formula\":\"E/I-raza\",\"te_defecto_pct\":\"E/I-raza\",\"pendiente_lpm_por_m_s\":\"E medias/I uso\",\"dif_velocidad_pct\":\"I\","
       "\"min_comparables\":\"I\",\"max_comparables\":\"I\",\"sesiones_recientes\":\"I\",\"dias_ventana\":\"I\",\"limite_sostenido\":\"I\",\"cmd95\":\"E\"}}"
    << ",\"bandas\":[";
  for (size_t i = 0; i < t.bands.size(); i++) {
    const CcBand& b = t.bands[i];
    o << (i ? "," : "") << "{\"banda\":" << q(b.band) << ",\"estado\":" << q(b.state) << ",\"ultima\":";
    if (!b.has_last) o << "null";
    else o << "{\"fecha\":" << q(training_day_text(b.last_day)) << ",\"sesion\":" << q(b.last_id) << ",\"superficie\":" << q(b.surface) << ",\"franja\":" << q(b.beach_band)
           << ",\"latidos_por_km\":" << num(1000.0 * b.last, 1) << ",\"fc_media_lpm\":" << num(b.hr, 1) << ",\"velocidad_media_m_s\":" << num(b.speed, 2) << "}";
    o << ",\"comparables\":" << b.comparables << ",\"linea_base_latidos_por_km\":" << num(1000.0 * b.baseline, 1) << ",\"linea_base_n\":" << b.baseline_n
      << ",\"cambio_pct\":" << num(b.change_pct, 1) << ",\"cambio_lpm\":" << num(b.change_bpm, 1)
      << ",\"te_pct\":" << num(b.has_last ? b.te_pct : NAN, 2) << ",\"te_origen\":" << (!b.has_last ? "null" : b.te_own ? "\"PROPIO\"" : "\"POR_DEFECTO_TROTONES\"")
      << ",\"cambio_minimo_detectable_pct\":" << num(b.mdc_pct, 1) << ",\"sostenido\":";
    if (b.sustained_n == 0) o << "null";
    else o << "{\"sesiones\":" << P.recent << ",\"linea_base_latidos_por_km\":" << num(1000.0 * b.sustained_baseline, 1) << ",\"linea_base_n\":" << b.sustained_n
           << ",\"cambio_pct\":" << num(b.sustained_pct, 1) << ",\"cambio_lpm\":" << num(b.sustained_bpm, 1) << ",\"limite_pct\":" << num(b.sustained_limit_pct, 1) << "}";
    o << ",\"serie\":[";
    for (size_t j = 0; j < b.series.size(); j++) {
      const CcPoint& p = b.series[j];
      o << (j ? "," : "") << "{\"fecha\":" << q(training_day_text(p.day)) << ",\"sesion\":" << q(p.id) << ",\"latidos_por_km\":" << num(1000.0 * p.raw, 1)
        << ",\"ajustado_latidos_por_km\":" << num(1000.0 * p.adjusted, 1) << ",\"fc_media_lpm\":" << num(p.hr, 1) << ",\"velocidad_media_m_s\":" << num(p.speed, 2) << "}";
    }
    o << "]}";
  }
  o << "],\"notas\":[";
  for (size_t i = 0; i < t.notes.size(); i++) o << (i ? "," : "") << q(t.notes[i]);
  o << "],\"evidencia\":" << q(EV_CC1)
    << ",\"nota\":\"tendencia del propio caballo a la misma velocidad, sin calibrar; no sube el estado ni es un diagnóstico\"}";
  return o.str();
}

}  // namespace avoeq
