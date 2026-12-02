// Velocidad final relativa en la historia (TRAINING 1.9.0, KB 1.36.0, motor 2.0.0-dev45).
//  VF1  FS % = 100 · v del tramo final / v media del trabajo rápido de referencia (el de mayor v_max), con el último
//       parcial de 200 m (trabajos ≥ 600 m) y con los últimos 600 m (trabajos ≥ 1000 m). Es la Finishing Speed % de
//       Timeform llevada a los trabajos de AVO: > 100 % = terminó más rápido que su media; < 100 % = aflojó al final
//       [E: definición; cortes de distancia I].
//  VF2  par PROPIO del caballo: mediana del FS % en sus trabajos comparables (misma superficie y franja de playa, mismo
//       tipo —carrera/trial frente a trabajo—, distancia ±25 %, y los filtros de peso, jinete y going de PC2/GO1) de
//       los últimos 180 d (≥ 4, las 12 más recientes). Timeform no publica umbrales: solo el par de pista y distancia.
//  VF3  velocidad del último parcial de 200 m (la unidad de Wong 2023) mostrada SOLO junto a su dispersión propia (DE de
//       las comparables), nunca con un umbral fijo: el ruido entre carreras es ≈ 0,66 m/s (KB 1.14.0) [I].
// Todo SIN CALIBRAR [I]: descriptivo; las marcas son INFO y nunca cambian el estado del caballo. Depende de lo que pida
// el jinete (un trabajo «en mano» no es comparable con uno «apretado»). No es una predicción de lesiones.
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
double median(std::vector<double> v) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}
double sample_sd(const std::vector<double>& v) {
  if (v.size() < 2) return NAN;
  double m = 0; for (double x : v) m += x; m /= (double)v.size();
  double ss = 0; for (double x : v) ss += (x - m) * (x - m);
  return std::sqrt(ss / (double)(v.size() - 1));
}
std::string session_kind(const SessionSummary& s) { return s.counts_as_race() ? "CARRERA_O_TRIAL" : "TRABAJO"; }

const char* const EV_VF1 = "VF1 [E/I]: FS % = v del parcial final / v media × 100, comparado con el par de pista y distancia (Timeform, "
                           "Finishing Speed % [E], fuente comercial sin umbrales); distancias mínimas del trabajo [I]";
const char* const EV_VF2 = "VF2 [I]: par propio = mediana de ≥ 4 trabajos comparables (superficie, franja, tipo, distancia ±25 %, peso y "
                           "going de PC2/GO1); depende de lo que pida el jinete; sin calibrar";
const char* const EV_VF3 = "VF3 [E/I]: último parcial de 200 m, unidad de Wong 2023 [E] (HR 1,18 por cada 0,1 m/s de caída, en carreras; "
                           "solo contexto); ruido entre carreras ≈ 0,66 m/s [I]; solo junto a la DE propia, sin umbral fijo";

}  // namespace

double training_fs_pct(double v_final, double v_mean, double effort_m, double min_effort_m) {
  if (!std::isfinite(v_final) || !std::isfinite(v_mean) || !std::isfinite(effort_m) || !(v_mean > 0) || !(v_final > 0)) return NAN;
  if (effort_m < min_effort_m) return NAN;
  return 100.0 * v_final / v_mean;
}

FinalSpeedStatus training_final_speed(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  FinalSpeedStatus f;
  const auto& P = c.fs;
  if (!P.enabled) { f.reason = "desactivada por opción"; return f; }
  auto fs200 = [&](const SessionSummary& z) { return training_fs_pct(z.race.vf_v_last_200, z.race.vf_v_mean, z.race.vf_dist_m, P.fs200_min_effort_m); };
  auto fs600 = [&](const SessionSummary& z) { return training_fs_pct(z.race.vf_v_last_600, z.race.vf_v_mean, z.race.vf_dist_m, P.fs600_min_effort_m); };
  auto has = [&](const SessionSummary& z) {
    return z.race.present && std::isfinite(z.race.vf_v_mean) && (std::isfinite(fs200(z)) || std::isfinite(fs600(z)));
  };
  long li = -1;
  for (size_t i = 0; i < ok.size(); i++) { if (ok[i].day > at) break; if (has(ok[i])) li = (long)i; }
  for (size_t i = 0; i < ok.size(); i++) {
    const SessionSummary& z = ok[i];
    if (z.day > at) break;
    if (!has(z) || at - z.day > P.series_days) continue;
    FsPoint p; p.day = z.day; p.id = z.id; p.surface = z.surface; p.band = z.beach_band; p.type = session_kind(z);
    p.dist_m = z.race.vf_dist_m; p.v_mean = z.race.vf_v_mean; p.v200 = z.race.vf_v_last_200; p.v600 = z.race.vf_v_last_600;
    p.fs200 = fs200(z); p.fs600 = fs600(z);
    f.series.push_back(p);
  }
  if (li < 0) { f.reason = "ninguna sesión con un trabajo rápido de al menos " + num(P.fs200_min_effort_m, 0) + " m y su velocidad final"; return f; }
  const SessionSummary& s = ok[li];
  f.available = true;
  f.last_id = s.id; f.last_day = s.day; f.surface = s.surface; f.band = s.beach_band; f.type = session_kind(s);
  f.dist_m = s.race.vf_dist_m; f.v_mean = s.race.vf_v_mean; f.v200 = s.race.vf_v_last_200; f.v400 = s.race.vf_v_last_400; f.v600 = s.race.vf_v_last_600;
  f.fs200 = fs200(s); f.fs600 = fs600(s);
  f.geom200 = s.race.vf_geom_200;
  // VF2: comparables (j < li) por superficie, franja, tipo, distancia, ventana y condiciones mecánicas (PC2, GO1)
  std::vector<size_t> idx = training_comparables(ok, (size_t)li, CondUse::MECANICA, [&](const SessionSummary& z) {
    if (!has(z) || z.surface != s.surface || z.beach_band != s.beach_band || z.counts_as_race() != s.counts_as_race()) return false;
    if (z.day > s.day || s.day - z.day > P.window_days) return false;
    if (P.distance_match_pct > 0 && std::isfinite(s.race.vf_dist_m) && std::isfinite(z.race.vf_dist_m) && s.race.vf_dist_m > 0 &&
        std::fabs(z.race.vf_dist_m - s.race.vf_dist_m) > P.distance_match_pct / 100.0 * s.race.vf_dist_m) return false;
    return true; }, c, P.min_sessions + 3, &f.count);
  std::vector<size_t> comp;
  for (size_t j : idx) if (j != (size_t)li) comp.push_back(j);
  if ((int)comp.size() > P.max_sessions) comp.erase(comp.begin(), comp.end() - P.max_sessions);
  f.comparables = (int)comp.size();
  struct M { const char* id; std::function<double(const SessionSummary&)> get; double floor; };
  const M ms[] = {{"FS_200_PCT", fs200, P.sd_floor_pct}, {"FS_600_PCT", fs600, P.sd_floor_pct},
                  {"V_ULTIMOS_200M", [&](const SessionSummary& z) { return std::isfinite(fs200(z)) ? z.race.vf_v_last_200 : NAN; }, P.sd_floor_v}};
  bool recent = at - s.day <= P.marks_days;
  char b[480];
  for (const auto& m : ms) {
    FsPar p; p.metric = m.id; p.last = m.get(s);
    if (!std::isfinite(p.last)) continue;
    std::vector<double> x;
    // GN1 (KB 1.38.0) [I]: el último 200 m solo se compara con parciales de la misma geometría (recta, curva o mixta);
    // las sesiones sin geometría (resúmenes anteriores) siguen contando
    const bool by_geom = P.same_geometry_200 && !s.race.vf_geom_200.empty() && p.metric != "FS_600_PCT";
    int geo_out = 0;
    for (size_t j : comp) {
      double v = m.get(ok[j]);
      if (!std::isfinite(v)) continue;
      if (by_geom && !ok[j].race.vf_geom_200.empty() && ok[j].race.vf_geom_200 != s.race.vf_geom_200) { geo_out++; continue; }
      x.push_back(v);
    }
    if (geo_out > f.geom_excluded) f.geom_excluded = geo_out;
    p.n = (int)x.size();
    if (p.n < P.min_sessions) { p.cls = "SIN_PAR"; f.pars.push_back(p); continue; }
    p.par = median(x); p.sd = sample_sd(x);
    p.sd_used = std::max(std::isfinite(p.sd) ? p.sd : 0.0, m.floor);
    p.diff = p.last - p.par;
    p.diff_sd = p.sd_used > 0 ? p.diff / p.sd_used : NAN;
    p.cls = !std::isfinite(p.diff_sd) ? "SIN_PAR" : p.diff_sd >= P.class_sd ? "POR_ENCIMA" : p.diff_sd <= -P.class_sd ? "POR_DEBAJO" : "DENTRO_DEL_RANGO";
    if (recent && std::isfinite(p.diff_sd) && p.diff_sd <= -P.mark_sd) {
      bool v = p.metric == "V_ULTIMOS_200M";
      if (v)
        snprintf(b, sizeof(b), "último parcial de 200 m a %s m/s, %s m/s por debajo de su par propio (%s m/s, DE %s m/s, %d trabajos comparables): "
                 "%s DE; comprobar que se pidió lo mismo al caballo; sin calibrar, no cambia el estado", num(p.last, 2).c_str(), num(-p.diff, 2).c_str(),
                 num(p.par, 2).c_str(), num(p.sd_used, 2).c_str(), p.n, num(p.diff_sd, 1).c_str());
      else
        snprintf(b, sizeof(b), "velocidad final relativa (%s) del %s %%, %s puntos por debajo de su par propio (%s %%, DE %s, %d trabajos comparables): "
                 "aflojó más al final que de costumbre; comprobar que se pidió lo mismo al caballo; sin calibrar, no cambia el estado",
                 p.metric == "FS_200_PCT" ? "último 200 m" : "últimos 600 m", num(p.last, 1).c_str(), num(-p.diff, 1).c_str(), num(p.par, 1).c_str(),
                 num(p.sd_used, 1).c_str(), p.n);
      f.marks.push_back({s.day, v ? "VF3" : "VF2", b, v ? EV_VF3 : EV_VF2});
    }
    f.pars.push_back(p);
  }
  if (f.comparables < P.min_sessions)
    f.notes.push_back("faltan " + std::to_string(P.min_sessions - f.comparables) + " trabajos comparables (misma superficie, franja, tipo y distancia ±" +
                      num(P.distance_match_pct, 0) + " %) para tener el par propio");
  if (!std::isfinite(f.fs600) && std::isfinite(f.dist_m) && f.dist_m < P.fs600_min_effort_m)
    f.notes.push_back("trabajo de " + num(f.dist_m, 0) + " m: el FS % de los últimos 600 m necesita al menos " + num(P.fs600_min_effort_m, 0) + " m");
  if (f.geom_excluded > 0)
    f.notes.push_back(std::to_string(f.geom_excluded) + " trabajos comparables con el último 200 m en otra geometría (" + f.geom200 +
                      " en esta sesión) quedan fuera del par del 200 m (GN1, sin calibrar)");
  if (f.count.weight + f.count.going + f.count.rider > 0)
    f.notes.push_back("sesiones fuera del par por condiciones: " + std::to_string(f.count.weight) + " por peso cargado, " + std::to_string(f.count.going) +
                      " por going y " + std::to_string(f.count.rider) + " de otro jinete (PC2/GO1)");
  return f;
}

std::string training_final_speed_json(const FinalSpeedStatus& f, const TrainingConfig& c) {
  const auto& P = c.fs;
  std::ostringstream o;
  o << "{\"algoritmo\":\"AVO_FINAL_SPEED_V1\",\"reglas\":[\"VF1\",\"VF2\",\"VF3\"],\"disponible\":" << (f.available ? "true" : "false")
    << ",\"activa\":" << (P.enabled ? "true" : "false") << ",\"nivel\":\"INFO\",\"validado\":false,\"cambia_estado\":false,\"motivo\":" << q(f.reason)
    << ",\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"min_sesiones\":" << P.min_sessions << ",\"max_sesiones\":" << P.max_sessions
    << ",\"fs200_min_trabajo_m\":" << num(P.fs200_min_effort_m) << ",\"fs600_min_trabajo_m\":" << num(P.fs600_min_effort_m)
    << ",\"distancia_comparable_pct\":" << num(P.distance_match_pct) << ",\"clase_de\":" << num(P.class_sd) << ",\"marca_de\":" << num(P.mark_sd)
    << ",\"de_minima_pct\":" << num(P.sd_floor_pct) << ",\"de_minima_v_m_s\":" << num(P.sd_floor_v) << ",\"dias_marcas\":" << P.marks_days
    << ",\"dias_serie\":" << P.series_days << ",\"misma_geometria_200m\":" << (P.same_geometry_200 ? "true" : "false")
    << ",\"etiquetas\":{\"formula_fs_pct\":\"E\",\"par_propio\":\"I\",\"dias_ventana\":\"I\",\"min_sesiones\":\"I\",\"max_sesiones\":\"I\","
       "\"fs200_min_trabajo_m\":\"I\",\"fs600_min_trabajo_m\":\"I\",\"distancia_comparable_pct\":\"E/I\",\"clase_de\":\"I\",\"marca_de\":\"I\","
       "\"de_minima_pct\":\"I\",\"de_minima_v_m_s\":\"E/I\",\"unidad_200m\":\"E\",\"misma_geometria_200m\":\"I\"}}";
  o << ",\"ultima\":";
  if (!f.available) o << "null";
  else {
    o << "{\"fecha\":" << q(training_day_text(f.last_day)) << ",\"sesion\":" << q(f.last_id) << ",\"superficie\":" << q(f.surface)
      << ",\"franja\":" << q(f.band) << ",\"tipo\":" << q(f.type) << ",\"distancia_trabajo_m\":" << num(f.dist_m, 0) << ",\"v_media\":" << num(f.v_mean, 2)
      << ",\"v_ultimos_200m\":" << num(f.v200, 2) << ",\"v_ultimos_400m\":" << num(f.v400, 2) << ",\"v_ultimos_600m\":" << num(f.v600, 2)
      << ",\"fs_200_pct\":" << num(f.fs200, 1) << ",\"fs_600_pct\":" << num(f.fs600, 1) << ",\"comparables\":" << f.comparables
      << ",\"excluidas\":{\"peso\":" << f.count.weight << ",\"going\":" << f.count.going << ",\"jinete\":" << f.count.rider << "},\"geometria_ultimos_200m\":" << q(f.geom200) << ",\"excluidas_por_geometria\":" << f.geom_excluded << ",\"par\":[";
    for (size_t i = 0; i < f.pars.size(); i++) {
      const FsPar& p = f.pars[i];
      int d = p.metric == "V_ULTIMOS_200M" ? 2 : 1;
      o << (i ? "," : "") << "{\"metrica\":" << q(p.metric) << ",\"regla\":" << q(p.metric == "V_ULTIMOS_200M" ? "VF3" : "VF2")
        << ",\"unidad\":" << q(p.metric == "V_ULTIMOS_200M" ? "m/s" : "%") << ",\"valor\":" << num(p.last, d) << ",\"par\":" << num(p.par, d)
        << ",\"de\":" << num(p.sd, d + 1) << ",\"de_usada\":" << num(p.sd_used, d + 1) << ",\"n\":" << p.n << ",\"diferencia\":" << num(p.diff, d)
        << ",\"diferencia_de\":" << num(p.diff_sd, 2) << ",\"clase\":" << q(p.cls) << "}";
    }
    o << "]}";
  }
  o << ",\"serie\":[";
  for (size_t i = 0; i < f.series.size(); i++) {
    const FsPoint& p = f.series[i];
    o << (i ? "," : "") << "{\"fecha\":" << q(training_day_text(p.day)) << ",\"sesion\":" << q(p.id) << ",\"superficie\":" << q(p.surface)
      << ",\"franja\":" << q(p.band) << ",\"tipo\":" << q(p.type) << ",\"distancia_trabajo_m\":" << num(p.dist_m, 0) << ",\"v_media\":" << num(p.v_mean, 2)
      << ",\"v_ultimos_200m\":" << num(p.v200, 2) << ",\"v_ultimos_600m\":" << num(p.v600, 2) << ",\"fs_200_pct\":" << num(p.fs200, 1)
      << ",\"fs_600_pct\":" << num(p.fs600, 1) << "}";
  }
  o << "],\"marcas\":[";
  for (size_t i = 0; i < f.marks.size(); i++)
    o << (i ? "," : "") << "{\"fecha\":" << q(training_day_text(f.marks[i].day)) << ",\"regla\":" << q(f.marks[i].rule) << ",\"nivel\":\"INFO\""
      << ",\"texto\":" << q(f.marks[i].text) << ",\"evidencia\":" << q(f.marks[i].evidence) << "}";
  o << "],\"notas\":[";
  for (size_t i = 0; i < f.notes.size(); i++) o << (i ? "," : "") << q(f.notes[i]);
  o << "],\"evidencia\":" << q(EV_VF1)
    << ",\"nota\":\"velocidad final relativa sin calibrar: descriptiva, frente al par propio del caballo; depende de lo que pida el jinete; "
       "no sube el estado del caballo ni es una predicción de lesiones\"}";
  return o.str();
}

}  // namespace avoeq
