// ZT2 en la historia (TRAINING 1.24.0, KB 1.52.0, motor 2.0.0-dev64): tendencia PROPIA de la longitud de zancada por
// tramos de ≥ 200 m (ZT1, bloque «zancada_tramos» del análisis) a la velocidad de la última sesión, por aire.
//  - Por qué: ZT1 da una longitud por tramos con un error de medida de ≈ 1–1,5 % [I]; comparada sesión a sesión con la
//    del propio caballo a igual velocidad y en las mismas condiciones, un acortamiento sostenido es una señal útil para el
//    entrenador (terreno, herraje, cansancio acumulado). No hay error típico entre días publicado para la longitud de
//    zancada en caballos [NV] (búsqueda 16/12): el TE propio (RB1) manda y, sin él, 2 % por defecto [I].
//  - Ajuste de velocidad: la longitud sube con la velocidad, L' = L + b·(v_ult − v). b propia = regresión por mínimos
//    cuadrados de L frente a v entre las sesiones del aire en la ventana (≥ 8 sesiones y DE de v ≥ 0,5 m/s, 0 < b ≤ 1,5);
//    si no, la publicada: galope +0,359 m por m/s (Pfau 2024, 12 PSI outriders en tierra [E]); trote +0,46 m por m/s
//    (Gmel 2024, Franches-Montagnes en cinta, 3,25–5,5 m/s [E, I-raza]; Warmblood +0,521). Uso en PSI y árabes [I].
//  - Comparables: misma superficie y franja, condiciones mecánicas de conditions.cpp (peso, jinete, going, pendiente),
//    ≥ 2 tramos usados del aire y |Δv| ≤ 10 % de la velocidad de la última sesión, en 90 d.
//  - Ruido: CMD95 = 1,96·√2·TE (Hopkins 2000 [E]); TE propio por bloques RB1 de las comparables anteriores a las recientes,
//    nunca por debajo de la incertidumbre de ZT1 de la última sesión; sin TE propio, max(2 %, incertidumbre de ZT1).
//  - Sostenido: media de las 3 últimas frente a la mediana de ≥ 3 anteriores, las 3 en la misma dirección y con
//    |cambio| ≥ 1,96·TE·√(1/3 + (π/2)/n) [I] (como CC1).
// Todo INFO y SIN CALIBRAR: nunca cambia el estado del caballo ni es una predicción de lesiones.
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
std::string es(double v, int dec) { std::string s = num(v, dec); for (auto& ch : s) if (ch == '.') ch = ','; return s == "null" ? "—" : s; }
std::string sgn(double v, int dec) { return (v < 0 ? "−" : "+") + es(std::fabs(v), dec); }

double median(std::vector<double> v) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

const double PI_2 = 1.5707963267948966;
const double MAX_OWN_SLOPE = 1.5;   // m por m/s: por encima, la pendiente propia se descarta (confusión con la forma) [I]

const char* const EV_ZT2 = "ZT2: longitud de zancada por tramos de ZT1 (≈ 1–1,5 % de error de medida [I]). Pendiente con la velocidad: galope "
                           "+0,359 m por m/s (Pfau 2024, 12 PSI outriders [E]); trote +0,46 m por m/s (Gmel 2024, Franches-Montagnes en cinta "
                           "[E, I-raza]). Duración de zancada con ICC entre caballos 0,48 a los 2 años (Parkes 2019, PSI [E]). Sin error "
                           "típico entre días publicado [NV]: TE por defecto 2 % [I]. CMD95 = 1,96·√2·TE (Hopkins 2000 [E]). Cortes [I], sin calibrar";

bool gait_ok(const SessionSummary& z, int k, const TrainingConfig& c) {
  const StrideSegSummary& g = z.zt[k];
  return g.used >= c.zt.min_segments && std::isfinite(g.length_m) && g.length_m > 0 && std::isfinite(g.speed_m_s) && g.speed_m_s > 0;
}

const char* gait_text(const std::string& g) { return g == "TROTE" ? "al trote" : "al galope"; }

ZtGait eval_gait(const std::vector<SessionSummary>& ok, long at, int k, const TrainingConfig& c) {
  const auto& P = c.zt;
  ZtGait r; r.gait = stride_trend_gait_name(k);
  long li = -1;
  for (size_t i = 0; i < ok.size(); i++) { if (ok[i].day > at) break; if (gait_ok(ok[i], k, c)) li = (long)i; }
  if (li < 0) return r;
  const SessionSummary& s = ok[li];
  r.has_last = true; r.last_id = s.id; r.last_day = s.day; r.surface = s.surface; r.beach_band = s.beach_band;
  r.last = s.zt[k].length_m; r.speed = s.zt[k].speed_m_s; r.rel_unc = s.zt[k].rel_unc; r.segments = s.zt[k].used;
  // pendiente propia: sesiones del aire en la ventana, misma superficie y franja (sin exigir velocidad parecida)
  {
    std::vector<double> xs, ys;
    for (long i = 0; i <= li; i++) {
      const SessionSummary& z = ok[i];
      if (!gait_ok(z, k, c) || s.day - z.day > P.window_days || z.surface != s.surface || z.beach_band != s.beach_band) continue;
      xs.push_back(z.zt[k].speed_m_s); ys.push_back(z.zt[k].length_m);
    }
    const int n = (int)xs.size();
    r.slope_n = n;
    double mx = 0, my = 0;
    for (int i = 0; i < n; i++) { mx += xs[i]; my += ys[i]; }
    if (n > 0) { mx /= n; my /= n; }
    double sxx = 0, sxy = 0, syy = 0;
    for (int i = 0; i < n; i++) { sxx += (xs[i] - mx) * (xs[i] - mx); sxy += (xs[i] - mx) * (ys[i] - my); syy += (ys[i] - my) * (ys[i] - my); }
    const double sd_v = n > 1 ? std::sqrt(sxx / (n - 1)) : 0;
    if (n >= P.min_own && sd_v >= P.min_own_sd_v && sxx > 0) {
      double b = sxy / sxx;
      if (b > 0 && b <= MAX_OWN_SLOPE) { r.slope = b; r.slope_origin = "PROPIA"; r.slope_r2 = syy > 0 ? sxy * sxy / (sxx * syy) : NAN; }
    }
    if (r.slope_origin.empty()) { r.slope = k == 0 ? P.slope_trot : P.slope_gallop; r.slope_origin = "PUBLICADA"; }
  }
  auto adj = [&](const SessionSummary& z) { return z.zt[k].length_m + r.slope * (r.speed - z.zt[k].speed_m_s); };
  std::vector<size_t> idx = training_comparables(ok, (size_t)li, CondUse::MECANICA, [&](const SessionSummary& z) {
    return gait_ok(z, k, c) && z.surface == s.surface && z.beach_band == s.beach_band && s.day - z.day <= P.window_days &&
           std::fabs(z.zt[k].speed_m_s - r.speed) <= P.speed_match_pct / 100.0 * r.speed + 1e-12; }, c, 0, nullptr);
  // idx acaba en la propia última sesión
  std::vector<double> x;
  for (size_t j : idx) {
    x.push_back(adj(ok[j]));
    ZtPoint p; p.day = ok[j].day; p.id = ok[j].id; p.length = ok[j].zt[k].length_m; p.speed = ok[j].zt[k].speed_m_s;
    p.rel_unc = ok[j].zt[k].rel_unc; p.segments = ok[j].zt[k].used; p.adjusted = x.back();
    r.series.push_back(p);
  }
  const int n = (int)x.size();
  r.comparables = n - 1;
  const int nr = P.recent;
  std::vector<TePoint> pts;
  for (int j = 0; j < n - nr; j++) { TePoint p; p.day = ok[idx[j]].day; p.value = x[j]; p.temp_c = ok[idx[j]].temperature_c; pts.push_back(p); }
  TeEstimate e = training_te_blocks(pts, false, c);
  const double unc_pct = std::isfinite(r.rel_unc) ? 100.0 * r.rel_unc : 0.0;
  r.te_own = e.own;
  r.te_pct = std::max(e.own ? std::max(e.te_pct, c.te.floor_pct) : P.te_default_pct, unc_pct);
  r.mdc_pct = 1.96 * std::sqrt(2.0) * r.te_pct;
  if (r.comparables < P.min_baseline) { r.state = "SIN_LINEA_BASE"; return r; }
  auto base_of = [&](int end) { int from = std::max(0, end - P.max_baseline); return std::vector<double>(x.begin() + from, x.begin() + end); };
  std::vector<double> b1 = base_of(n - 1);
  r.baseline_n = (int)b1.size(); r.baseline = median(b1);
  r.change_m = r.last - r.baseline;
  r.change_pct = 100.0 * r.change_m / r.baseline;
  const double eps = 1e-9;
  r.state = r.change_pct >= r.mdc_pct - eps ? "MAS_LARGA" : r.change_pct <= -r.mdc_pct + eps ? "MAS_CORTA" : "DENTRO_DEL_RUIDO";
  if (n - nr >= P.min_baseline) {
    std::vector<double> b3 = base_of(n - nr);
    double m = median(b3), sum = 0; bool up = true, down = true;
    for (int j = n - nr; j < n; j++) { sum += x[j]; up = up && x[j] > m; down = down && x[j] < m; }
    r.sustained_n = (int)b3.size(); r.sustained_baseline = m;
    r.sustained_m = sum / nr - m;
    r.sustained_pct = 100.0 * r.sustained_m / m;
    r.sustained_limit_pct = 1.96 * r.te_pct * std::sqrt(1.0 / nr + PI_2 / (double)b3.size());
    if (up && r.sustained_pct >= r.sustained_limit_pct - eps) r.state = "MAS_LARGA_SOSTENIDA";
    else if (down && r.sustained_pct <= -r.sustained_limit_pct + eps) r.state = "MAS_CORTA_SOSTENIDA";
  }
  return r;
}

}  // namespace

const char* stride_trend_gait_name(int k) { return k == 0 ? "TROTE" : "GALOPE"; }

StrideTrendStatus training_stride_trend(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  StrideTrendStatus t;
  const auto& P = c.zt;
  t.enabled = P.enabled;
  if (!P.enabled) { t.state = "DESACTIVADO"; return t; }
  for (int k = 0; k < ZT_GAITS; k++) t.gaits.push_back(eval_gait(ok, at, k, c));
  // aire principal: el que tiene línea base; a igualdad, el del último día con dato y, después, el galope
  int best = -1; long best_day = -1; bool best_base = false;
  for (int k : {1, 0}) {
    const ZtGait& g = t.gaits[k];
    if (!g.has_last) continue;
    bool base = g.baseline_n > 0;
    if (best < 0 || (base && !best_base) || (base == best_base && g.last_day > best_day)) { best = k; best_day = g.last_day; best_base = base; }
  }
  if (best < 0) {
    t.text = "Sin tendencia de la zancada: hacen falta la cincha y el GNSS RTK con al menos " + std::to_string(P.min_segments) +
             " tramos de 200 m seguidos al trote o al galope (análisis 2.0.0-dev62 o posterior, bloque zancada_tramos).";
    return t;
  }
  const ZtGait& g = t.gaits[best];
  t.available = true; t.main_gait = g.gait; t.state = g.state;
  std::string head = "Zancada " + std::string(gait_text(g.gait)) + ": " + es(g.last, 2) + " m a " + es(g.speed, 1) + " m/s (" +
                     std::to_string(g.segments) + " tramos)";
  std::string te = g.te_own ? "ruido propio" : "ruido por defecto";
  if (g.state == "SIN_LINEA_BASE")
    t.text = head + "; faltan sesiones comparables (" + std::to_string(g.comparables) + " de " + std::to_string(P.min_baseline) + "). Sin calibrar.";
  else if (g.state == "MAS_LARGA_SOSTENIDA" || g.state == "MAS_CORTA_SOSTENIDA")
    t.text = head + ". Las " + std::to_string(P.recent) + " últimas comparables van " + sgn(100.0 * g.sustained_m, 0) + " cm a la misma velocidad (" +
             sgn(g.sustained_pct, 1) + " %, límite ±" + es(g.sustained_limit_pct, 1) + " % con " + te + "): " +
             (g.state == "MAS_LARGA_SOSTENIDA" ? "alarga la zancada a igual velocidad" :
              "acorta la zancada a igual velocidad; mirar terreno, herraje, equipo y cansancio acumulado") + ". Sin calibrar.";
  else
    t.text = head + ", " + sgn(100.0 * g.change_m, 0) + " cm frente a lo habitual a esa velocidad (" + sgn(g.change_pct, 1) + " %): " +
             (g.state == "MAS_LARGA" ? "por encima de su ruido en una sola sesión; esperar a que se repita" :
              g.state == "MAS_CORTA" ? "por debajo de su ruido en una sola sesión; esperar a que se repita" :
              "dentro del ruido de la medida (±" + es(g.mdc_pct, 1) + " %, " + te + ")") + ". Sin calibrar.";
  for (const auto& x : t.gaits) {
    if (!x.has_last) continue;
    if (!x.te_own)
      t.notes.push_back(x.gait + ": sin error típico propio (≥ 3 sesiones comparables con ≤ " + std::to_string(c.te.block_gap_days) +
                        " d entre ellas, antes de las " + std::to_string(P.recent) + " últimas); se usa el " + es(P.te_default_pct, 1) + " % por defecto");
    if (x.slope_origin == "PUBLICADA")
      t.notes.push_back(x.gait + ": pendiente con la velocidad publicada (" + es(x.slope, 3) + " m por m/s); la propia necesita ≥ " +
                        std::to_string(P.min_own) + " sesiones con velocidades distintas (DE ≥ " + es(P.min_own_sd_v, 1) + " m/s)");
  }
  return t;
}

std::string training_stride_trend_json(const StrideTrendStatus& t, const TrainingConfig& c) {
  const auto& P = c.zt;
  std::ostringstream o;
  o << "{\"regla\":\"ZT2\",\"activo\":" << (t.enabled ? "true" : "false") << ",\"disponible\":" << (t.available ? "true" : "false")
    << ",\"nivel\":\"INFO\",\"validado\":false,\"cambia_estado\":false,\"estado\":" << q(t.state) << ",\"aire_principal\":" << q(t.main_gait)
    << ",\"texto\":" << q(t.text)
    << ",\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"min_comparables\":" << P.min_baseline << ",\"max_comparables\":" << P.max_baseline
    << ",\"sesiones_recientes\":" << P.recent << ",\"min_tramos\":" << P.min_segments << ",\"dif_velocidad_pct\":" << num(P.speed_match_pct)
    << ",\"pendiente_galope_m_por_m_s\":" << num(P.slope_gallop) << ",\"pendiente_trote_m_por_m_s\":" << num(P.slope_trot)
    << ",\"min_sesiones_pendiente_propia\":" << P.min_own << ",\"min_de_v_pendiente_propia_m_s\":" << num(P.min_own_sd_v)
    << ",\"te_defecto_pct\":" << num(P.te_default_pct)
    << ",\"etiquetas\":{\"pendiente_galope_m_por_m_s\":\"E\",\"pendiente_trote_m_por_m_s\":\"E/I-raza\",\"te_defecto_pct\":\"I\",\"cmd95\":\"E\","
       "\"dif_velocidad_pct\":\"I\",\"min_comparables\":\"I\",\"max_comparables\":\"I\",\"sesiones_recientes\":\"I\",\"dias_ventana\":\"I\","
       "\"min_tramos\":\"I\",\"pendiente_propia\":\"I\",\"limite_sostenido\":\"I\"}}"
    << ",\"aires\":[";
  for (size_t i = 0; i < t.gaits.size(); i++) {
    const ZtGait& g = t.gaits[i];
    o << (i ? "," : "") << "{\"aire\":" << q(g.gait) << ",\"estado\":" << q(g.state) << ",\"ultima\":";
    if (!g.has_last) o << "null";
    else o << "{\"fecha\":" << q(training_day_text(g.last_day)) << ",\"sesion\":" << q(g.last_id) << ",\"superficie\":" << q(g.surface) << ",\"franja\":" << q(g.beach_band)
           << ",\"longitud_zancada_m\":" << num(g.last, 3) << ",\"velocidad_m_s\":" << num(g.speed, 2) << ",\"incertidumbre_rel\":" << num(g.rel_unc, 4)
           << ",\"tramos\":" << g.segments << "}";
    o << ",\"pendiente\":";
    if (!g.has_last) o << "null";
    else o << "{\"m_por_m_s\":" << num(g.slope, 4) << ",\"origen\":" << q(g.slope_origin) << ",\"r2\":" << num(g.slope_r2, 3) << ",\"sesiones\":" << g.slope_n << "}";
    o << ",\"comparables\":" << g.comparables << ",\"linea_base_m\":" << num(g.baseline, 3) << ",\"linea_base_n\":" << g.baseline_n
      << ",\"cambio_pct\":" << num(g.change_pct, 2) << ",\"cambio_cm\":" << num(100.0 * g.change_m, 1)
      << ",\"te_pct\":" << num(g.has_last ? g.te_pct : NAN, 2) << ",\"te_origen\":" << (!g.has_last ? "null" : g.te_own ? "\"PROPIO\"" : "\"POR_DEFECTO\"")
      << ",\"cambio_minimo_detectable_pct\":" << num(g.mdc_pct, 2) << ",\"sostenido\":";
    if (g.sustained_n == 0) o << "null";
    else o << "{\"sesiones\":" << P.recent << ",\"linea_base_m\":" << num(g.sustained_baseline, 3) << ",\"linea_base_n\":" << g.sustained_n
           << ",\"cambio_pct\":" << num(g.sustained_pct, 2) << ",\"cambio_cm\":" << num(100.0 * g.sustained_m, 1) << ",\"limite_pct\":" << num(g.sustained_limit_pct, 2) << "}";
    o << ",\"serie\":[";
    for (size_t j = 0; j < g.series.size(); j++) {
      const ZtPoint& p = g.series[j];
      o << (j ? "," : "") << "{\"fecha\":" << q(training_day_text(p.day)) << ",\"sesion\":" << q(p.id) << ",\"longitud_zancada_m\":" << num(p.length, 3)
        << ",\"ajustada_m\":" << num(p.adjusted, 3) << ",\"velocidad_m_s\":" << num(p.speed, 2) << ",\"tramos\":" << p.segments << "}";
    }
    o << "]}";
  }
  o << "],\"notas\":[";
  for (size_t i = 0; i < t.notes.size(); i++) o << (i ? "," : "") << q(t.notes[i]);
  o << "],\"evidencia\":" << q(EV_ZT2)
    << ",\"nota\":\"tendencia del propio caballo a la misma velocidad, sin calibrar; no sube el estado ni es una predicción de lesiones\"}";
  return o.str();
}

}  // namespace avoeq
