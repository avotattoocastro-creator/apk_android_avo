// AVO Training Analytics (fase 1). Ver include/avo_eq/training.h y docs/algoritmos/12_ENTRENAMIENTO.md.
#include "avo_eq/training.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <functional>
#include <initializer_list>
#include <map>
#include <set>
#include <sstream>
#include "avo_eq/cardio.h"

namespace avoeq {

const char* tgait_name(TGait g) {
  switch (g) { case TGait::WALK: return "PASO"; case TGait::TROT: return "TROTE"; case TGait::CANTER: return "GALOPE"; default: return "?"; }
}

namespace {

const double kNaN = std::nan("");

std::string num(double v) {
  if (std::isnan(v) || std::isinf(v)) return "null";
  char b[40]; snprintf(b, sizeof(b), "%.6g", v); return b;
}
std::string q(const std::string& s) { return "\"" + json::escape(s) + "\""; }

// Numbers that may be null in the analysis JSON.
double nnum(const json::Value& v) { return v.type == json::Value::NUM ? v.n : kNaN; }
// ML1 (TRAINING 1.18.0): mismo bloque «ml1» en el análisis (mano.ml1) y en el resumen (trabajo_pista.mano.ml1)
void read_ml1(const json::Value& m, RaceSummary* R) {
  if (m.type != json::Value::OBJ) return;
  R->ml1_present = true;
  R->ml1_cl_n = (int)m["curva_izquierda"]["zancadas"].num(0); R->ml1_cl_out = (int)m["curva_izquierda"]["mano_de_fuera"].num(0);
  R->ml1_cr_n = (int)m["curva_derecha"]["zancadas"].num(0); R->ml1_cr_out = (int)m["curva_derecha"]["mano_de_fuera"].num(0);
  R->ml1_st_left = (int)m["recta"]["zancadas_izquierda"].num(0); R->ml1_st_right = (int)m["recta"]["zancadas_derecha"].num(0);
  R->ml1_time_left_pct = nnum(m["tiempo_izquierda_pct"]);
  R->ml1_dir = m["sentido_pista"].str(); R->ml1_dir_source = m["sentido_fuente"].str();
}
std::string ml1_summary_json(const RaceSummary& R) {
  if (!R.ml1_present) return "null";
  std::ostringstream o;
  o << "{\"curva_izquierda\":{\"zancadas\":" << R.ml1_cl_n << ",\"mano_de_fuera\":" << R.ml1_cl_out << "},\"curva_derecha\":{\"zancadas\":" << R.ml1_cr_n
    << ",\"mano_de_fuera\":" << R.ml1_cr_out << "},\"recta\":{\"zancadas_izquierda\":" << R.ml1_st_left << ",\"zancadas_derecha\":" << R.ml1_st_right
    << "},\"tiempo_izquierda_pct\":" << num(R.ml1_time_left_pct) << ",\"sentido_pista\":" << q(R.ml1_dir) << ",\"sentido_fuente\":" << q(R.ml1_dir_source) << "}";
  return o.str();
}

int gait_index(const std::string& code) {
  if (code == "WALK" || code == "PASO") return 0;
  if (code == "TROT" || code == "TROTE") return 1;
  if (code == "CANTER_GALLOP" || code == "GALOPE") return 2;
  return -1;
}

double median(std::vector<double> v) {
  if (v.empty()) return kNaN;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}
double percentile(std::vector<double> v, double p) {   // linear interpolation, p in [0,1]
  if (v.empty()) return kNaN;
  std::sort(v.begin(), v.end());
  double x = p * (v.size() - 1);
  size_t i = (size_t)std::floor(x);
  if (i + 1 >= v.size()) return v.back();
  return v[i] + (x - i) * (v[i + 1] - v[i]);
}
// Median weighted by duration (values with NaN are skipped).
double weighted_median(std::vector<std::pair<double, double>> vw) {
  vw.erase(std::remove_if(vw.begin(), vw.end(), [](const std::pair<double, double>& p) {
             return std::isnan(p.first) || !(p.second > 0); }), vw.end());
  if (vw.empty()) return kNaN;
  std::sort(vw.begin(), vw.end());
  double total = 0; for (auto& p : vw) total += p.second;
  double acc = 0;
  for (size_t i = 0; i < vw.size(); i++) {
    acc += vw[i].second;
    if (acc >= total / 2 - 1e-12) {
      if (std::fabs(acc - total / 2) < 1e-9 && i + 1 < vw.size()) return 0.5 * (vw[i].first + vw[i + 1].first);
      return vw[i].first;
    }
  }
  return vw.back().first;
}

// Civil date <-> days since 1970-01-01 (H. Hinnant's algorithm).
long days_from_civil(long y, unsigned m, unsigned d) {
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (long)doe - 719468;
}
void civil_from_days(long z, long* y, unsigned* m, unsigned* d) {
  z += 719468;
  const long era = (z >= 0 ? z : z - 146096) / 146097;
  const unsigned doe = (unsigned)(z - era * 146097);
  const unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const unsigned mp = (5 * doy + 2) / 153;
  *d = doy - (153 * mp + 2) / 5 + 1;
  *m = mp < 10 ? mp + 3 : mp - 9;
  *y = (long)yoe + era * 400 + (*m <= 2);
}

struct MetricDef { const char* key; double GaitSummary::*field; bool raises_level; int worse; double floor_abs; };
// worse: +1 higher is worse, -1 lower is worse, 0 both directions matter. Speed is the rider's choice: informative only.
const MetricDef kMetrics[] = {
    {"velocidad_media", &GaitSummary::speed_mean, false, 0, 0.05},
    {"longitud_tranco_m", &GaitSummary::stride_length_m, true, 0, 0.03},
    {"cadencia_hz", &GaitSummary::cadence_hz, true, 0, 0.01},
    {"correlacion_ciclos", &GaitSummary::cycle_corr, true, -1, 0.01},
    {"cv_intervalos", &GaitSummary::interval_cv, true, +1, 0.005},
};

// Every metric judged against the horse's own history: per gait plus racing (AVO Racing).
struct MetricSpec {
  std::string name; std::function<double(const SessionSummary&)> get; bool raises_level; int worse; double floor_abs;
};
std::vector<MetricSpec> metric_specs() {
  std::vector<MetricSpec> v;
  for (int gi = 0; gi < 3; gi++)
    for (const auto& m : kMetrics) {
      auto field = m.field;
      v.push_back({std::string(tgait_name((TGait)gi)) + "." + m.key, [gi, field](const SessionSummary& s) { return s.gait[gi].*field; },
                   m.raises_level, m.worse, m.floor_abs});
    }
  auto race = [](double RaceSummary::*f) { return [f](const SessionSummary& s) { return s.race.present ? s.race.*f : kNaN; }; };
  v.push_back({"TRABAJO.f_v1_hz", [](const SessionSummary& s) { return s.race.present ? s.race.sf_ref[0] : kNaN; }, true, 0, 0.02});
  v.push_back({"TRABAJO.l_v1_m", [](const SessionSummary& s) { return s.race.present ? s.race.sl_ref[0] : kNaN; }, true, -1, 0.10});
  v.push_back({"TRABAJO.f_v2_hz", [](const SessionSummary& s) { return s.race.present ? s.race.sf_ref[1] : kNaN; }, true, 0, 0.02});
  v.push_back({"TRABAJO.l_v2_m", [](const SessionSummary& s) { return s.race.present ? s.race.sl_ref[1] : kNaN; }, true, -1, 0.10});
  v.push_back({"TRABAJO.mano_de_fuera_curva_pct", race(&RaceSummary::wrong_lead_curve_pct), true, +1, 5.0});
  v.push_back({"TRABAJO.indice_caida_pct", race(&RaceSummary::fatigue_pct), false, +1, 2.0});
  v.push_back({"TRABAJO.v_max", race(&RaceSummary::vmax), false, 0, 0.2});
  v.push_back({"TRABAJO.mejor_200m_s", race(&RaceSummary::best_200_s), false, 0, 0.2});
  v.push_back({"TRABAJO.f_en_v_max_hz", race(&RaceSummary::sf_at_vmax), false, 0, 0.02});
  v.push_back({"TRABAJO.l_en_v_max_m", race(&RaceSummary::sl_at_vmax), false, 0, 0.10});
  v.push_back({"TRABAJO.desplazamiento_vertical_m", race(&RaceSummary::vert_disp_m), false, 0, 0.005});
  v.push_back({"CINCHA.vedba_galope_g", race(&RaceSummary::vedba_gallop_g), false, 0, 0.02});
  v.push_back({"TRABAJO.recuperacion_hasta_paso_s", race(&RaceSummary::recovery_mean_s), false, +1, 3.0});
  v.push_back({"TRABAJO.caida_entre_series_pct", race(&RaceSummary::vmax_drop_pct), false, +1, 2.0});
  v.push_back({"TRABAJO.calentamiento_s", race(&RaceSummary::warmup_s), false, 0, 60.0});
  v.push_back({"RECORRIDO.mejor_pasada_s", race(&RaceSummary::best_pass_s), false, 0, 0.5});
  v.push_back({"RECORRIDO.v_media_mejor", race(&RaceSummary::best_pass_speed), false, 0, 0.1});
  return v;
}


int level_rank(const std::string& l) { return l == "REVISAR" ? 2 : l == "VIGILAR" ? 1 : 0; }
void raise(std::string* level, const std::string& to) { if (level_rank(to) > level_rank(*level)) *level = to; }

std::string upper_ascii(std::string s) { for (auto& c : s) if (c >= 'a' && c <= 'z') c = (char)(c - 32); return s; }

}  // namespace

// ------------------------------------------------------------------ dates
bool training_parse_day(const std::string& iso, long* day) {
  int y = 0, m = 0, d = 0;
  if (iso.size() < 10 || sscanf(iso.c_str(), "%4d-%2d-%2d", &y, &m, &d) != 3) return false;
  if (y < 1970 || y > 9999 || m < 1 || m > 12 || d < 1 || d > 31) return false;
  static const int mdays[] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  if (d > mdays[m - 1]) return false;
  bool leap = (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
  if (m == 2 && d == 29 && !leap) return false;
  *day = days_from_civil(y, (unsigned)m, (unsigned)d);
  return true;
}
std::string training_day_text(long day) {
  long y; unsigned m, d; civil_from_days(day, &y, &m, &d);
  char b[40]; snprintf(b, sizeof(b), "%04ld-%02u-%02u", y, m, d); return b;
}

// ------------------------------------------------------------------ session summary
bool training_summary_from_analysis(const json::Value& a, const TrainingConfig& c, SessionSummary* out, std::string* err) {
  if (a.type != json::Value::OBJ || a["formato"].str() != "avo-equine-analysis") {
    if (err) *err = "no es un análisis avo-equine-analysis";
    return false;
  }
  SessionSummary s;
  TrainingConfig cc = c;
  if (a["trabajo_pista"]["perfil"]["v_alta"].type == json::Value::NUM) cc.high_speed_m_s = a["trabajo_pista"]["perfil"]["v_alta"].n;
  const json::Value& ses = a["sesion"];
  s.id = ses["id"].str(); s.horse = ses["caballo"].str(); s.rider = ses["jinete"].str();
  s.date_utc = ses["inicio_utc"].str();
  s.has_imu = a["procedencia"]["tiene_cincha"].boolean(false);
  {  // AVO BEACH 1.0.0: franja automática del trabajo y marea (la ficha de campo, que se aplica después, manda)
    const json::Value& en = a["entorno"];
    std::string fb = en["franjas"]["trabajo"].str();
    if (!fb.empty()) { s.beach_band = fb; s.beach_band_auto = true; }
    s.tide_level = en["marea"]["nivel"].str(); s.tide_trend = en["marea"]["tendencia"].str();
    s.tide_height_m = nnum(en["marea"]["altura_trabajo_m"]);
    if (!fb.empty()) s.beach_band_pct = nnum(en["franjas"]["trabajo_pct"]);   // PL6
  }
  {  // PD1 (TRAINING 1.12.0): perfil de pendiente automático (la ficha de campo, que se aplica después, manda)
    const json::Value& pd = a["pendiente"];
    std::string pf = pd["perfil"].str();
    if (pf == "LLANO" || pf == "SUBIDA" || pf == "BAJADA" || pf == "ONDULADO") {
      s.slope_profile = pf; s.slope_auto = true; s.slope_grade_pct = nnum(pd["pendiente_pct"]);
    }
  }

  // Per-gait segments (rendimiento, format v2). Fallback: gait segments of v1 (durations only).
  std::vector<std::pair<double, double>> wm[3][4];   // stride, cadence, corr, cv : (value, duration)
  double speed_wsum[3] = {0, 0, 0}, speed_w[3] = {0, 0, 0};
  const json::Value& segs = a["rendimiento"]["segmentos"];
  bool have_perf = segs.type == json::Value::ARR;
  if (have_perf) {
    for (const auto& g : segs.a) {
      int gi = gait_index(g["codigo"].str());
      double dur = g["duracion_s"].num(0);
      std::string code = g["codigo"].str();
      if (gi < 0) { if (code == "TRANSITION") s.moving_s += dur; continue; }
      s.moving_s += dur;
      GaitSummary& G = s.gait[gi];
      G.duration_s += dur;
      double dist = nnum(g["distancia_m"]);
      if (!std::isnan(dist)) G.distance_m += dist;
      bool gnss_ok = g["calidad_gnss"].str() != "NO_UTILIZABLE";
      double v = nnum(g["velocidad_media"]), vmax = nnum(g["velocidad_max"]);
      if (gnss_ok && !std::isnan(v) && dur > 0) { speed_wsum[gi] += v * dur; speed_w[gi] += dur; }
      if (gnss_ok && !std::isnan(vmax) && (std::isnan(G.speed_max) || vmax > G.speed_max)) G.speed_max = vmax;
      if (gnss_ok && !std::isnan(v) && v > cc.high_speed_m_s && !std::isnan(dist)) s.high_speed_m += dist;
      bool imu_ok = g["calidad_imu"].str() != "NO_UTILIZABLE";
      if (gnss_ok) wm[gi][0].push_back({nnum(g["longitud_tranco_m"]), dur});
      if (imu_ok) {
        wm[gi][1].push_back({nnum(g["cadencia_media_hz"]), dur});
        wm[gi][2].push_back({nnum(g["correlacion_ciclos"]), dur});
        wm[gi][3].push_back({nnum(g["cv_intervalos"]), dur});
      }
    }
    double d = nnum(a["rendimiento"]["sesion"]["distancia_m"]);
    if (!std::isnan(d)) s.distance_m = d;
    else for (auto& G : s.gait) s.distance_m += G.distance_m;
  } else {
    s.warnings.push_back("análisis sin bloque «rendimiento» (formato 1): solo tiempos por aire");
    for (const auto& g : a["aires"]["segmentos"].a) {
      int gi = gait_index(g["codigo"].str().empty() ? g["aire"].str() : g["codigo"].str());
      double dur = g["t1"].num(0) - g["t0"].num(0);
      if (dur <= 0) continue;
      if (gi >= 0) { s.gait[gi].duration_s += dur; s.moving_s += dur; }
    }
  }
  // High-speed distance from the speed series when present (more exact than whole segments).
  const json::Value& st = a["series"]["t"];
  const json::Value& sv = a["series"]["velocidad"];
  if (st.type == json::Value::ARR && sv.type == json::Value::ARR && st.a.size() == sv.a.size() && st.a.size() > 1) {
    double hs = 0;
    for (size_t i = 1; i < st.a.size(); i++) {
      double dt = nnum(st.a[i]) - nnum(st.a[i - 1]), v0 = nnum(sv.a[i - 1]), v1 = nnum(sv.a[i]);
      if (std::isnan(dt) || dt <= 0 || dt > 2 || std::isnan(v0) || std::isnan(v1)) continue;
      double vm = 0.5 * (v0 + v1);
      if (vm > cc.high_speed_m_s) hs += vm * dt;
    }
    s.high_speed_m = hs;
  }
  for (int gi = 0; gi < 3; gi++) {
    GaitSummary& G = s.gait[gi];
    if (G.duration_s < c.min_gait_seconds) continue;   // too little time to judge stride, cadence or regularity
    if (speed_w[gi] > 0) G.speed_mean = speed_wsum[gi] / speed_w[gi];
    G.stride_length_m = weighted_median(wm[gi][0]);
    G.cadence_hz = weighted_median(wm[gi][1]);
    G.cycle_corr = weighted_median(wm[gi][2]);
    G.interval_cv = weighted_median(wm[gi][3]);
  }
  for (const auto& G : s.gait) if (!std::isnan(G.speed_max) && (std::isnan(s.speed_max) || G.speed_max > s.speed_max)) s.speed_max = G.speed_max;

  // GNSS trajectory accelerations (only usable quality).
  for (const auto& e : a["cinematica"]["eventos"].a) {
    std::string qq = e["calidad"].str();
    if (qq == "NO_UTILIZABLE" || qq == "BAJA") continue;
    std::string t = e["tipo"].str();
    double pk = std::fabs(e["pico_m_s2"].num(0));
    if (t == "ACELERACION_SOSTENIDA") s.accel_events++;
    else if (t == "DESACELERACION_SOSTENIDA") s.decel_events++;
    else if (t == "PICO_LATERAL") s.lateral_peaks++;
    if (t == "ACELERACION_SOSTENIDA" || t == "PICO_ACELERACION") { if (std::isnan(s.accel_peak) || pk > s.accel_peak) s.accel_peak = pk; }
    if (t == "DESACELERACION_SOSTENIDA" || t == "PICO_DESACELERACION") { if (std::isnan(s.decel_peak) || pk > s.decel_peak) s.decel_peak = pk; }
  }
  for (const auto& qv : a["calidad"].a) {
    if (qv["dominio"].str() == "GNSS") s.gnss_quality = qv["nivel"].str();
    if (qv["dominio"].str() == "IMU") s.imu_quality = qv["nivel"].str();
  }
  // SY1 (TRAINING 1.34.0): grupo TROTE de la simetría de la cincha (IMU de menor id)
  for (const auto& g : a["simetria"]["grupos"].a) {
    if (g["aire"].str() != "TROTE") continue;
    const int id = (int)g["imu"].num(0);
    if (s.sym.present && id >= s.sym.imu) continue;
    const double amp = nnum(g["log_cociente_amplitud"]["mediana"]);
    if (!std::isfinite(amp)) continue;
    s.sym.present = true; s.sym.imu = id; s.sym.windows = (int)g["ventanas"].num(0);
    s.sym.amp = amp; s.sym.amp_iqr = nnum(g["log_cociente_amplitud"]["iqr"]);
    s.sym.timing = nnum(g["asimetria_temporal"]["mediana"]); s.sym.half = nnum(g["similitud_mitades"]["mediana"]);
  }
  // AVO Racing
  const json::Value& rc = a["trabajo_pista"];
  if (rc.type == json::Value::OBJ) {
    RaceSummary& R = s.race;
    R.present = true;
    R.breed = rc["perfil"]["raza"].str();
    R.vedba_load_gmin = nnum(rc["cincha"]["carga_vedba_g_min"]);
    R.vedba_gallop_g = nnum(rc["cincha"]["vedba_por_aire_g"]["GALOPE"]);
    R.gallop_left_s = rc["cincha"]["giros_por_aire"]["GALOPE"]["izquierda_s"].num(0);
    R.gallop_right_s = rc["cincha"]["giros_por_aire"]["GALOPE"]["derecha_s"].num(0);
    R.lead_calibration = rc["mano"]["calibracion"].str();
    R.lead_left = (int)rc["mano"]["zancadas_izquierda"].num(0); R.lead_right = (int)rc["mano"]["zancadas_derecha"].num(0);
    R.lead_changes = (int)rc["mano"]["cambios"].num(0);
    R.wrong_lead_curve_pct = nnum(rc["mano"]["mano_de_fuera_en_curva_pct"]);
    R.lead_sign = rc["mano"]["signo"].num(0); R.lead_agreement = nnum(rc["mano"]["acuerdo_curvas"]);
    read_ml1(rc["mano"]["ml1"], &R);   // ML1 (TRAINING 1.18.0)
    R.vert_disp_m = nnum(rc["zancadas"]["desplazamiento_vertical_mediano_m"]);
    {   // PL3B / PL4B (TRAINING 1.29.0): zancadas de galope de la cincha a v ≥ v_trabajo
      std::vector<StrideSample> zs;
      for (const auto& z : rc["zancadas"]["lista"].a) {
        StrideSample x; x.v = nnum(z["v"]); x.l = nnum(z["l_m"]); x.f = nnum(z["f_hz"]); x.peak_g = nnum(z["pico_v_g"]);
        x.clipped = z["pico_recortado"].boolean(false);
        zs.push_back(x);
      }
      double vw = nnum(rc["perfil"]["v_trabajo"]);
      if (!zs.empty() && std::isfinite(vw)) training_stride_stats(zs, vw, c.beach.peak_outlier_k, &s.zpairs, &s.zpeak);
    }
    const json::Value& tr = rc["trabajos"];
    R.vmax = nnum(tr["v_max"]); R.best_200_s = nnum(tr["mejor_200m_s"]);
    R.dist_fast_m = tr["distancia_rapida_m"].num(0); R.dist_work_m = tr["distancia_galope_trabajo_m"].num(0);
    R.ref_speed[0] = nnum(rc["perfil"]["v_referencia"][0]); R.ref_speed[1] = nnum(rc["perfil"]["v_referencia"][1]);
    std::vector<double> sf[2], sl[2];
    double best_v = -1, best_fast_v = -1, best_vf_v = -1;
    for (const auto& e : tr["lista"].a) {
      R.efforts++;
      if (e["tipo"].str() == "TRABAJO_RAPIDO") R.fast_efforts++;
      double v = nnum(e["v_max"]);
      if (!std::isnan(v) && e["tipo"].str() == "TRABAJO_RAPIDO" && (std::isnan(R.v_last_600) || v >= best_fast_v)) {
        double v6 = nnum(e["v_ultimos_600m"]);
        if (!std::isnan(v6)) { best_fast_v = v; R.v_last_600 = v6; }
      }
      // VF1 (TRAINING 1.9.0): trabajo rápido de referencia = el TRABAJO_RAPIDO de mayor v_max
      if (!std::isnan(v) && e["tipo"].str() == "TRABAJO_RAPIDO" && v > best_vf_v) {
        best_vf_v = v; R.vf_dist_m = nnum(e["distancia_m"]); R.vf_v_mean = nnum(e["v_media"]);
        R.vf_v_last_200 = nnum(e["v_ultimos_200m"]); R.vf_v_last_400 = nnum(e["v_ultimos_400m"]); R.vf_v_last_600 = nnum(e["v_ultimos_600m"]);
        R.vf_geom_200 = e["geometria_ultimos_200m"].str("");   // GN1 (KB 1.38.0)
      }
      if (!std::isnan(v) && v > best_v) { best_v = v; R.fatigue_pct = nnum(e["indice_caida_pct"]); R.sf_at_vmax = nnum(e["f_en_v_max_hz"]); R.sl_at_vmax = nnum(e["l_en_v_max_m"]); }
      for (int k = 0; k < 2; k++) {
        double f = nnum(e["referencia"][k]["f_hz"]), l = nnum(e["referencia"][k]["l_m"]);
        if (!std::isnan(f)) sf[k].push_back(f);
        if (!std::isnan(l)) sl[k].push_back(l);
      }
    }
    for (int k = 0; k < 2; k++) { R.sf_ref[k] = median(sf[k]); R.sl_ref[k] = median(sl[k]); }
    if (rc["fases"]["calentamiento"].type == json::Value::OBJ) R.warmup_s = nnum(rc["fases"]["calentamiento"]["duracion_s"]);
    if (rc["fases"]["vuelta_a_la_calma"].type == json::Value::OBJ) R.cooldown_s = nnum(rc["fases"]["vuelta_a_la_calma"]["duracion_s"]);
    R.reps = (int)rc["series"]["repeticiones"].num(0); R.fast_reps = (int)rc["series"]["rapidas"].num(0);
    R.vmax_drop_pct = nnum(rc["series"]["caida_v_max_pct"]); R.stride_drop_pct = nnum(rc["series"]["caida_zancada_pct"]);
    R.recovery_mean_s = nnum(rc["series"]["recuperacion_media_s"]); R.warmup_short = rc["series"]["calentamiento_corto"].boolean(false);
    const json::Value& co = rc["recorrido"];
    if (co.type == json::Value::OBJ) {
      R.course_name = co["nombre"].str();
      R.passes = (int)co["pasadas"].a.size();
      for (const auto& p : co["pasadas"].a) {
        double d = nnum(p["duracion_s"]);
        if (!std::isnan(d) && (std::isnan(R.best_pass_s) || d < R.best_pass_s)) { R.best_pass_s = d; R.best_pass_speed = nnum(p["v_media"]); R.best_pass_fatigue_pct = nnum(p["indice_caida_pct"]); }
      }
    }
    const json::Value& kb = rc["base_cientifica"];
    if (kb.type == json::Value::OBJ) {
      R.kb_race_pace = nnum(kb["v_carrera_m_s"]);
      for (int k = 0; k < KB_BANDS; k++) R.kb_band_m[k] = nnum(kb["bandas"][k]["distancia_m"]);
      R.kb_canter_m = nnum(kb["verheyen"]["canter_m"]); R.kb_gallop_m = nnum(kb["verheyen"]["galope_rapido_m"]);
      R.kb_bone_pct = nnum(kb["fatiga_osea"]["pct"]); R.kb_bone_low_pct = nnum(kb["fatiga_osea"]["pct_extrapolado_lento"]);
      R.kb_strides = nnum(kb["fatiga_osea"]["zancadas_estimadas"]);
      const json::Value& ce = kb["carga_externa"];   // CG2 (KB 1.30.0)
      if (ce.type == json::Value::OBJ) {
        for (int k = 0; k < KB_CG_BANDS; k++) R.kb_cg_band_m[k] = nnum(ce["bandas"][k]["distancia_m"]);
        R.kb_hs_m = nnum(ce["rapido_m"]); R.kb_cg_scale = ce["escala"].str();
      }
      const json::Value& zf = kb["fatiga_osea"]["zancada_medida"];   // ZF1 (KB 1.56.0)
      if (zf.type == json::Value::OBJ && zf["valido"].boolean(false)) {
        R.kb_zf_ratio = nnum(zf["razon_ciclos"]); R.kb_zf_coverage = nnum(zf["cobertura"]);
        R.kb_zf_bone_pct = nnum(zf["pct_zancada_medida"]); R.kb_zf_strides = (int)zf["zancadas_medidas"].num(0);
      }
      const json::Value& ob = kb["fatiga_osea"]["modelo_b"];   // OB1 (KB 1.57.0)
      if (ob.type == json::Value::OBJ) { R.kb_ob_damage0 = nnum(ob["dano_base"]); R.kb_ob_vstim = nnum(ob["v_estimulo_m_s"]); }
    }
    for (const auto& e : rc["eventos"].a) {
      std::string t = e["tipo"].str();
      if (t == "IMPACTO_ATIPICO") R.impacts++; else if (t == "MOVIMIENTO_LATERAL_BRUSCO") R.lateral_jolts++; else if (t == "SATURACION") R.saturations++;
    }
    { const json::Value& sg = rc["cincha"]["saturacion_galope"];   // SAT2 (TRAINING 1.33.0)
      if (sg.type == json::Value::OBJ && sg["evaluada"].boolean(false) && sg["muestras_galope"].num(0) > 0) {
        R.sat_eval = true; R.sat_gallop_n = (long)sg["muestras_galope"].num(0); R.sat_gallop_sat = (long)sg["saturadas_galope"].num(0);
        R.sat_runs = (int)sg["tramos_galope"].num(0); R.sat_runs_bad = (int)sg["tramos_no_fiables"].num(0);
        R.sat_clipped = (int)sg["zancadas_pico_no_fiable"].num(0); R.sat_max_run_pct = nnum(sg["peor_tramo_pct"]);
      } }
  }
  // ECG de la cincha 0.5.x (motor 2.0.0-dev29)
  const json::Value& ca = a["cardio"];
  if (ca.type == json::Value::OBJ && ca["presente"].boolean(false)) {
    CardioSummary& C = s.cardio;
    C.present = true; C.quality = ca["calidad"].str();
    C.v200 = nnum(ca["v200"]["valor_m_s"]); C.v200_method = ca["v200"]["metodo"].str();
    C.v200_warmup_ok = ca["v200"]["calentamiento_suficiente"].boolean(false);
    C.v200_regression = nnum(ca["v200_regresion"]["valor_m_s"]);
    C.vhrmax = nnum(ca["vhrmax"]["valor_m_s"]); C.vhrmax_method = ca["vhrmax"]["metodo"].str();
    C.hr_peak = nnum(ca["fc_pico_lpm"]);
    for (size_t k = 0; k < 6 && k < ca["recuperacion"].a.size(); k++) C.recovery_hr[k] = nnum(ca["recuperacion"][k]["fc_lpm"]);
    C.ectopy_candidates = (int)ca["ectopia"]["candidatos"].num(0);
    C.ectopy_level = ca["ectopia"]["nivel"].str(); C.ectopy_text = ca["ectopia"]["texto"].str();
    C.cooldown_class = ca["vuelta_calma"].str();
    const json::Value& kn = ca["cinetica"];   // cardio 1.2.0 (KB 1.33.0)
    if (kn.type == json::Value::OBJ) {
      C.warmup_s = nnum(kn["calentamiento"]["duracion_s"]); C.warmup_m = nnum(kn["calentamiento"]["distancia_m"]);
      C.warmup_hr = nnum(kn["calentamiento"]["fc_media_lpm"]);
      C.warmup_speed = nnum(kn["calentamiento"]["velocidad_media_m_s"]); C.high_hr_still_s = nnum(kn["calentamiento"]["s_fc_alta_sin_velocidad"]);
      C.fw_hr = nnum(kn["tramo_fijo"]["fc_media_lpm"]); C.fw_speed = nnum(kn["tramo_fijo"]["velocidad_media_m_s"]);
      C.tau_s = nnum(kn["recuperacion_tau"]["tau_s"]); C.tau_r2 = nnum(kn["recuperacion_tau"]["r2"]);
      C.thr100_s = nnum(kn["thr100"]["s"]);
    }
    C.v150 = nnum(ca["v150"]["valor_m_s"]);   // CC1 (cardio 1.4.0)
    C.hr_basal = nnum(ca["carga_interna"]["fc_basal"]["lpm"]);   // CG1-FB (cardio 1.6.0)
    for (int p = 0; p < 4; p++) {   // EC1 (cardio 1.5.0): recuento por fase
      const json::Value& f = ca["fases"][cardio_phase_name(p)];
      if (f.type != json::Value::OBJ) continue;
      C.ph_beats[p] = (int)f["latidos"].num(0); C.ph_cand[p] = (int)f["ectopicos_candidatos"].num(0);
      C.ph_complex[p] = (int)f["complejos"].num(0); C.ph_interp[p] = f["interpretable"].boolean(false) ? 1 : 0;
    }
    for (const auto& b : ca["coste_cardiaco"]["bandas"].a)
      for (int k = 0; k < CC_BANDS; k++)
        if (b["banda"].str() == cardiac_cost_band_name(k)) { C.cc_hr[k] = nnum(b["fc_media_lpm"]); C.cc_speed[k] = nnum(b["velocidad_media_m_s"]); }
    const json::Value& ci = ca["carga_interna"];   // CG1 (cardio 1.1.0)
    if (ci.type == json::Value::OBJ) {
      C.trimp = nnum(ci["trimp"]); C.trimp_coverage_pct = nnum(ci["cobertura_pct"]);
      for (const auto& b : ci["histograma_fc"]["s"].a) {
        double lo = nnum(b[0]), sec = nnum(b[1]);
        if (std::isfinite(lo) && std::isfinite(sec) && sec > 0) C.hr_hist.push_back({lo, sec});
      }
    }
    if (C.quality == "NO_UTILIZABLE") { C.v200 = NAN; C.v200_regression = NAN; C.vhrmax = NAN; C.v150 = NAN; s.warnings.push_back("ECG no utilizable: sin V200 ni ectopia"); }
  }
  // ZT1 (motor 2.0.0-dev62): longitud de zancada por tramos, para ZT2 (TRAINING 1.24.0)
  const json::Value& zt = a["zancada_tramos"];
  if (zt.type == json::Value::OBJ && zt["presente"].boolean(false))
    for (const auto& g : zt["por_aire"].a)
      for (int k = 0; k < ZT_GAITS; k++)
        if (g["aire"].str() == stride_trend_gait_name(k)) {
          StrideSegSummary& Z = s.zt[k];
          Z.used = (int)g["tramos_usados"].num(0); Z.length_m = nnum(g["longitud_zancada_m"]); Z.speed_m_s = nnum(g["velocidad_m_s"]);
          Z.rel_unc = nnum(g["incertidumbre_rel"]); Z.distance_m = nnum(g["distancia_m"]);
        }
  // PA1 (motor 2.0.0-dev66): perfil aceleración–velocidad válido, para PA2 (TRAINING 1.25.0)
  const json::Value& pa = a["perfil_aceleracion"];
  if (pa.type == json::Value::OBJ && pa["valido"].boolean(false)) {
    s.pa_a0 = nnum(pa["lineal"]["a0_m_s2"]); s.pa_s0 = nnum(pa["lineal"]["s0_m_s"]);
    s.pa_power = nnum(pa["potencia"]["p_envolvente_w_kg"]); s.pa_vmax = nnum(pa["v_max_observada_m_s"]);
  }
  // VD1 (motor 2.0.0-dev80): curva de velocidad media máxima por duración, para VD2 (TRAINING 1.38.0)
  { const json::Value& vd = a["velocidad_duracion"];
    if (vd.type == json::Value::OBJ && vd["presente"].boolean(false))
      for (const auto& p : vd["curva"].a) {
        const double D = nnum(p["duracion_s"]), vv = nnum(p["v_media_max_m_s"]);
        if (std::isfinite(D) && D > 0 && std::isfinite(vv) && vv > 0) s.vd.push_back({D, vv});
      }
    const json::Value& bl = vd["balance_d_prima"];   // VD4 (motor 2.0.0-dev82)
    if (bl.type == json::Value::OBJ && bl["presente"].boolean(false) && bl["clase"].type == json::Value::STR) {
      s.vd_bal_used_pct = nnum(bl["d_prima_usada_max_pct"]); s.vd_bal_min_m = nnum(bl["minimo_m"]);
      s.vd_bal_cs = nnum(bl["cs_m_s"]); s.vd_bal_dp = nnum(bl["d_prima_m"]); s.vd_bal_cls = bl["clase"].str();
    } }
  if (s.gnss_quality == "NO_UTILIZABLE") s.warnings.push_back("GNSS no utilizable: distancias y velocidades no fiables");
  if (!s.has_imu) s.warnings.push_back("sesión sin cincha: sin cadencia ni regularidad");
  *out = s;
  return true;
}

std::string training_summary_to_json(const SessionSummary& s) {
  std::ostringstream o;
  o << "{\"formato\":\"avo-training-session\",\"version_formato\":1,\"version\":\"" << TRAINING_VERSION << "\",\"id\":" << q(s.id)
    << ",\"caballo\":" << q(s.horse) << ",\"jinete\":" << q(s.rider) << ",\"fecha_utc\":" << (s.date_utc.empty() ? "null" : q(s.date_utc))
    << ",\"tiempo_movimiento_s\":" << num(s.moving_s) << ",\"distancia_m\":" << num(s.distance_m) << ",\"velocidad_max\":" << num(s.speed_max)
    << ",\"distancia_alta_velocidad_m\":" << num(s.high_speed_m) << ",\"tiene_cincha\":" << (s.has_imu ? "true" : "false") << ",\"aires\":{";
  for (int gi = 0; gi < 3; gi++) {
    const GaitSummary& G = s.gait[gi];
    o << (gi ? "," : "") << q(tgait_name((TGait)gi)) << ":{\"duracion_s\":" << num(G.duration_s) << ",\"distancia_m\":" << num(G.distance_m)
      << ",\"velocidad_media\":" << num(G.speed_mean) << ",\"velocidad_max\":" << num(G.speed_max) << ",\"longitud_tranco_m\":" << num(G.stride_length_m)
      << ",\"cadencia_hz\":" << num(G.cadence_hz) << ",\"correlacion_ciclos\":" << num(G.cycle_corr) << ",\"cv_intervalos\":" << num(G.interval_cv) << "}";
  }
  o << "},\"aceleraciones\":{\"sostenidas\":" << s.accel_events << ",\"frenadas_sostenidas\":" << s.decel_events << ",\"picos_laterales\":" << s.lateral_peaks
    << ",\"pico_aceleracion_m_s2\":" << num(s.accel_peak) << ",\"pico_frenada_m_s2\":" << num(s.decel_peak) << ",\"fuente\":\"TRAYECTORIA_GNSS\"}"
    << ",\"calidad\":{\"gnss\":" << q(s.gnss_quality) << ",\"imu\":" << q(s.imu_quality) << "}"
    << ",\"valoracion\":{\"rpe\":" << num(s.rpe) << ",\"estado\":" << q(s.state) << ",\"nota\":" << q(s.note) << "}"
    << (s.sym.present ? ",\"simetria_trote\":[" + std::to_string(s.sym.imu) + "," + std::to_string(s.sym.windows) + "," + num(s.sym.amp) + ","
                        + num(s.sym.amp_iqr) + "," + num(s.sym.timing) + "," + num(s.sym.half) + "]" : std::string())
    << ",\"pista\":{\"superficie\":" << q(s.surface) << ",\"estado\":" << q(s.track_state) << ",\"franja\":" << q(s.beach_band)
    << ",\"franja_origen\":" << q(s.beach_band.empty() ? "" : s.beach_band_auto ? "AUTO" : "MANUAL")
    << ",\"sentido\":" << q(s.track_direction) << ",\"going\":" << q(s.going) << ",\"going_fuente\":" << q(s.going_source) << ",\"penetracion\":" << num(s.penetration) << ",\"marea\":{\"hora\":" << q(s.tide_time) << ",\"tipo\":" << q(s.tide_type)
    << ",\"nivel\":" << q(s.tide_level) << ",\"tendencia\":" << q(s.tide_trend) << ",\"altura_m\":" << num(s.tide_height_m) << "}"
    << ",\"franja_trabajo_pct\":" << num(s.beach_band_pct) << ",\"humedad_suelo_pct\":" << num(s.soil_moisture_pct)
    << ",\"lluvia_48h_mm\":" << num(s.rain_48h_mm) << ",\"nota_suelo\":" << q(s.ground_note)
    << ",\"pendiente\":{\"perfil\":" << (s.slope_profile.empty() ? std::string("null") : q(s.slope_profile))
    << ",\"pendiente_pct\":" << num(s.slope_grade_pct)
    << ",\"origen\":" << (s.slope_profile.empty() ? std::string("null") : q(s.slope_auto ? "AUTO" : "MANUAL")) << "}}"
    << ",\"tipo_sesion\":" << q(s.session_type)
    << ",\"condiciones\":{\"temperatura_c\":" << num(s.temperature_c) << ",\"humedad_pct\":" << num(s.humidity_pct) << ",\"wbgt_c\":" << num(s.wbgt_c) << "}"
    << ",\"pesos\":{\"jinete_kg\":" << num(s.rider_kg) << ",\"caballo_kg\":" << num(s.horse_kg) << ",\"caballo_momento\":" << q(s.horse_kg_moment) << "}"
    << ",\"transporte\":{\"horas\":" << num(s.transport_h) << "}"
    << ",\"incidencia\":{\"tipo\":" << q(s.incident_type) << ",\"texto\":" << q(s.incident_text) << "}";
  if (s.race.present) {
    const RaceSummary& R = s.race;
    o << ",\"trabajo_pista\":{\"raza\":" << q(R.breed) << ",\"carga_vedba_g_min\":" << num(R.vedba_load_gmin) << ",\"vedba_galope_g\":" << num(R.vedba_gallop_g)
      << ",\"galope_girando_izquierda_s\":" << num(R.gallop_left_s) << ",\"galope_girando_derecha_s\":" << num(R.gallop_right_s)
      << ",\"mano\":{\"calibracion\":" << q(R.lead_calibration) << ",\"izquierda\":" << R.lead_left << ",\"derecha\":" << R.lead_right << ",\"cambios\":" << R.lead_changes
      << ",\"mano_de_fuera_en_curva_pct\":" << num(R.wrong_lead_curve_pct) << ",\"signo\":" << num(R.lead_sign) << ",\"acuerdo_curvas\":" << num(R.lead_agreement)
      << ",\"ml1\":" << ml1_summary_json(R) << "},\"trabajos\":" << R.efforts << ",\"trabajos_rapidos\":" << R.fast_efforts
      << ",\"v_max\":" << num(R.vmax) << ",\"mejor_200m_s\":" << num(R.best_200_s) << ",\"distancia_rapida_m\":" << num(R.dist_fast_m)
      << ",\"distancia_galope_trabajo_m\":" << num(R.dist_work_m) << ",\"indice_caida_pct\":" << num(R.fatigue_pct)
      << ",\"v_ultimos_600m\":" << num(R.v_last_600);
    if (std::isfinite(R.vf_v_mean))
      o << ",\"velocidad_final\":{\"distancia_m\":" << num(R.vf_dist_m) << ",\"v_media\":" << num(R.vf_v_mean) << ",\"v_ultimos_200m\":" << num(R.vf_v_last_200)
        << ",\"v_ultimos_400m\":" << num(R.vf_v_last_400) << ",\"v_ultimos_600m\":" << num(R.vf_v_last_600)
        << ",\"geometria_ultimos_200m\":" << (R.vf_geom_200.empty() ? std::string("null") : "\"" + json::escape(R.vf_geom_200) + "\"") << "}";
    o << ",\"referencia\":[";
    for (int k = 0; k < 2; k++) o << (k ? "," : "") << "{\"v\":" << num(R.ref_speed[k]) << ",\"f_hz\":" << num(R.sf_ref[k]) << ",\"l_m\":" << num(R.sl_ref[k]) << "}";
    o << "],\"f_en_v_max_hz\":" << num(R.sf_at_vmax) << ",\"l_en_v_max_m\":" << num(R.sl_at_vmax) << ",\"desplazamiento_vertical_m\":" << num(R.vert_disp_m)
      << ",\"eventos\":{\"impactos_atipicos\":" << R.impacts << ",\"laterales_bruscos\":" << R.lateral_jolts << ",\"saturacion\":" << R.saturations << "}";
    if (R.sat_eval)   // SAT2: [muestras de galope, saturadas, tramos, tramos no fiables, peor tramo %, zancadas con pico no fiable]
      o << ",\"saturacion_galope\":[" << R.sat_gallop_n << "," << R.sat_gallop_sat << "," << R.sat_runs << "," << R.sat_runs_bad << ","
        << num(R.sat_max_run_pct) << "," << R.sat_clipped << "]";
    o << ",\"sesion\":{\"calentamiento_s\":" << num(R.warmup_s) << ",\"vuelta_a_la_calma_s\":" << num(R.cooldown_s) << ",\"repeticiones\":" << R.reps
      << ",\"rapidas\":" << R.fast_reps << ",\"caida_v_max_pct\":" << num(R.vmax_drop_pct) << ",\"caida_zancada_pct\":" << num(R.stride_drop_pct)
      << ",\"recuperacion_media_s\":" << num(R.recovery_mean_s) << ",\"calentamiento_corto\":" << (R.warmup_short ? "true" : "false") << "}"
      << ",\"recorrido\":{\"nombre\":" << q(R.course_name) << ",\"pasadas\":" << R.passes << ",\"mejor_pasada_s\":" << num(R.best_pass_s)
      << ",\"v_media_mejor\":" << num(R.best_pass_speed) << ",\"indice_caida_mejor_pct\":" << num(R.best_pass_fatigue_pct) << "}";
    if (!std::isnan(R.kb_bone_pct) || !std::isnan(R.kb_hs_m))
      o << ",\"base_cientifica\":{\"v_carrera_m_s\":" << num(R.kb_race_pace) << ",\"bandas_m\":[" << num(R.kb_band_m[0]) << "," << num(R.kb_band_m[1]) << ","
        << num(R.kb_band_m[2]) << "],\"canter_m\":" << num(R.kb_canter_m) << ",\"galope_rapido_m\":" << num(R.kb_gallop_m)
        << ",\"fatiga_osea_pct\":" << num(R.kb_bone_pct) << ",\"fatiga_osea_lenta_pct\":" << num(R.kb_bone_low_pct) << ",\"zancadas_estimadas\":" << num(R.kb_strides)
        << ",\"bandas_cg_m\":[" << num(R.kb_cg_band_m[0]) << "," << num(R.kb_cg_band_m[1]) << "," << num(R.kb_cg_band_m[2]) << "," << num(R.kb_cg_band_m[3])
        << "," << num(R.kb_cg_band_m[4]) << "," << num(R.kb_cg_band_m[5]) << "],\"rapido_m\":" << num(R.kb_hs_m)
        << ",\"escala_cg\":" << (R.kb_cg_scale.empty() ? std::string("null") : q(R.kb_cg_scale))
        << (std::isfinite(R.kb_zf_ratio) ? ",\"zancada_medida\":[" + num(R.kb_zf_ratio) + "," + num(R.kb_zf_coverage) + "," + num(R.kb_zf_bone_pct) + "," +
                                               std::to_string(R.kb_zf_strides) + "]" : std::string())
        << (std::isfinite(R.kb_ob_damage0) ? ",\"modelo_b\":[" + num(R.kb_ob_damage0) + "," + num(R.kb_ob_vstim) + "]" : std::string()) << "}";
    o << "}";
  }
  if (s.cardio.present) {
    const CardioSummary& C = s.cardio;
    o << ",\"cardio\":{\"calidad\":" << q(C.quality) << ",\"v200_m_s\":" << num(C.v200) << ",\"v200_metodo\":" << q(C.v200_method)
      << ",\"v200_calentamiento_suficiente\":" << (C.v200_warmup_ok ? "true" : "false") << ",\"v200_regresion_m_s\":" << num(C.v200_regression)
      << ",\"vhrmax_m_s\":" << num(C.vhrmax) << ",\"vhrmax_metodo\":" << q(C.vhrmax_method) << ",\"fc_pico_lpm\":" << num(C.hr_peak)
      << ",\"recuperacion_fc_lpm\":[";
    for (int k = 0; k < 6; k++) o << (k ? "," : "") << num(C.recovery_hr[k]);
    o << "],\"ectopia\":{\"candidatos\":" << C.ectopy_candidates << ",\"nivel\":" << q(C.ectopy_level) << ",\"texto\":" << q(C.ectopy_text) << "}"
      << ",\"trimp\":" << num(C.trimp) << ",\"trimp_cobertura_pct\":" << num(C.trimp_coverage_pct) << ",\"histograma_fc\":[";
    for (size_t k = 0; k < C.hr_hist.size(); k++) o << (k ? "," : "") << "[" << num(C.hr_hist[k].first) << "," << num(C.hr_hist[k].second) << "]";
    o << "],\"vuelta_calma\":" << q(C.cooldown_class) << ",\"cinetica\":{\"calentamiento_s\":" << num(C.warmup_s) << ",\"calentamiento_m\":" << num(C.warmup_m)
      << ",\"calentamiento_fc_lpm\":" << num(C.warmup_hr) << ",\"calentamiento_v_m_s\":" << num(C.warmup_speed) << ",\"s_fc_alta_sin_velocidad\":" << num(C.high_hr_still_s)
      << ",\"tramo_fijo_fc_lpm\":" << num(C.fw_hr) << ",\"tramo_fijo_v_m_s\":" << num(C.fw_speed)
      << ",\"tau_s\":" << num(C.tau_s) << ",\"tau_r2\":" << num(C.tau_r2) << ",\"thr100_s\":" << num(C.thr100_s) << "},\"v150_m_s\":" << num(C.v150) << ",\"fc_basal_lpm\":" << num(C.hr_basal)
      << ",\"coste_cardiaco\":[";   // CC1: [FC media, velocidad media] por banda (TROTE, CANTER, GALOPE_MEDIO)
    for (int k = 0; k < CC_BANDS; k++) o << (k ? "," : "") << "[" << num(C.cc_hr[k]) << "," << num(C.cc_speed[k]) << "]";
    o << "],\"fases_ectopia\":[";   // EC1: [latidos, candidatos, complejos, interpretable] por fase
    for (int p = 0; p < 4; p++)
      o << (p ? "," : "") << "[" << C.ph_beats[p] << "," << C.ph_cand[p] << "," << C.ph_complex[p] << ","
        << (C.ph_interp[p] < 0 ? std::string("null") : std::to_string(C.ph_interp[p])) << "]";
    o << "]}";
  }
  bool any_zt = false;
  for (int k = 0; k < ZT_GAITS; k++) any_zt = any_zt || s.zt[k].used > 0;
  if (any_zt) {   // ZT2: [tramos usados, longitud m, velocidad m/s, incertidumbre relativa, distancia m] por aire (TROTE, GALOPE)
    o << ",\"zancada_tramos\":[";
    for (int k = 0; k < ZT_GAITS; k++) {
      const StrideSegSummary& Z = s.zt[k];
      o << (k ? "," : "") << "[" << Z.used << "," << num(Z.length_m) << "," << num(Z.speed_m_s) << "," << num(Z.rel_unc) << "," << num(Z.distance_m) << "]";
    }
    o << "]";
  }
  if (std::isfinite(s.pa_power) || std::isfinite(s.pa_a0))   // PA2: [A0 m/s², S0 m/s, p W/kg, v máxima observada m/s]
    o << ",\"perfil_aceleracion\":[" << num(s.pa_a0) << "," << num(s.pa_s0) << "," << num(s.pa_power) << "," << num(s.pa_vmax) << "]";
  if (!s.vd.empty()) {   // VD2: [[duración s, v media máxima m/s], …] de VD1
    o << ",\"velocidad_duracion\":[";
    for (size_t i = 0; i < s.vd.size(); i++) o << (i ? "," : "") << "[" << num(s.vd[i].first) << "," << num(s.vd[i].second) << "]";
    o << "]";
  }
  if (!s.vd_bal_cls.empty())   // VD4: [D′ usada máx %, mínimo m, CS m/s, D′ m] y clase
    o << ",\"balance_d_prima\":[" << num(s.vd_bal_used_pct) << "," << num(s.vd_bal_min_m) << "," << num(s.vd_bal_cs) << "," << num(s.vd_bal_dp)
      << "],\"balance_d_prima_clase\":" << q(s.vd_bal_cls);
  if (s.zpairs.n > 0) {   // PL3B: [n, v media, l media, f media, Sxx, Sxl, Sxf] de las zancadas de galope (centradas en la sesión)
    const StridePairStats& Z = s.zpairs;
    o << ",\"zancadas_pares\":[" << Z.n << "," << num(Z.v_mean) << "," << num(Z.l_mean) << "," << num(Z.f_mean) << "," << num(Z.sxx) << "," << num(Z.sxl) << "," << num(Z.sxf) << "]";
  }
  if (s.zpeak.n > 0) {    // PL4B: [n, v media, pico medio g, Sxx, Sxp, excluidas]
    const StridePeakStats& Z = s.zpeak;
    o << ",\"zancadas_pico\":[" << Z.n << "," << num(Z.v_mean) << "," << num(Z.p_mean) << "," << num(Z.sxx) << "," << num(Z.sxp) << "," << Z.excluded << "]";
  }
  o << ",\"avisos\":[";
  for (size_t i = 0; i < s.warnings.size(); i++) o << (i ? "," : "") << q(s.warnings[i]);
  o << "]}";
  return o.str();
}

bool training_summary_from_json(const json::Value& v, SessionSummary* out, std::string* err) {
  if (v.type != json::Value::OBJ || v["formato"].str() != "avo-training-session") { if (err) *err = "no es un resumen avo-training-session"; return false; }
  SessionSummary s;
  s.id = v["id"].str(); s.horse = v["caballo"].str(); s.rider = v["jinete"].str(); s.date_utc = v["fecha_utc"].str();
  s.moving_s = v["tiempo_movimiento_s"].num(0); s.distance_m = v["distancia_m"].num(0); s.speed_max = nnum(v["velocidad_max"]);
  s.high_speed_m = v["distancia_alta_velocidad_m"].num(0); s.has_imu = v["tiene_cincha"].boolean(false);
  for (int gi = 0; gi < 3; gi++) {
    const json::Value& g = v["aires"][tgait_name((TGait)gi)];
    GaitSummary& G = s.gait[gi];
    G.duration_s = g["duracion_s"].num(0); G.distance_m = g["distancia_m"].num(0);
    G.speed_mean = nnum(g["velocidad_media"]); G.speed_max = nnum(g["velocidad_max"]); G.stride_length_m = nnum(g["longitud_tranco_m"]);
    G.cadence_hz = nnum(g["cadencia_hz"]); G.cycle_corr = nnum(g["correlacion_ciclos"]); G.interval_cv = nnum(g["cv_intervalos"]);
  }
  const json::Value& ac = v["aceleraciones"];
  s.accel_events = (int)ac["sostenidas"].num(0); s.decel_events = (int)ac["frenadas_sostenidas"].num(0); s.lateral_peaks = (int)ac["picos_laterales"].num(0);
  s.accel_peak = nnum(ac["pico_aceleracion_m_s2"]); s.decel_peak = nnum(ac["pico_frenada_m_s2"]);
  s.gnss_quality = v["calidad"]["gnss"].str(); s.imu_quality = v["calidad"]["imu"].str();
  s.rpe = nnum(v["valoracion"]["rpe"]); s.state = v["valoracion"]["estado"].str(); s.note = v["valoracion"]["nota"].str();
  { const json::Value& sy = v["simetria_trote"];   // SY1: [imu, ventanas, ln(A1/A2), IQR, asimetría temporal, similitud]; ausente antes de 1.34.0
    if (sy.a.size() >= 6 && sy[2].type == json::Value::NUM) {
      s.sym.present = true; s.sym.imu = (int)sy[0].num(0); s.sym.windows = (int)sy[1].num(0); s.sym.amp = sy[2].n;
      s.sym.amp_iqr = nnum(sy[3]); s.sym.timing = nnum(sy[4]); s.sym.half = nnum(sy[5]);
    } }
  s.surface = v["pista"]["superficie"].str(); s.track_state = v["pista"]["estado"].str();
  training_read_field_sheet(v, &s);
  s.beach_band_auto = !s.beach_band.empty() && v["pista"]["franja_origen"].str() == "AUTO";   // AVO BEACH
  s.tide_level = v["pista"]["marea"]["nivel"].str(); s.tide_trend = v["pista"]["marea"]["tendencia"].str();
  s.tide_height_m = nnum(v["pista"]["marea"]["altura_m"]);
  s.beach_band_pct = s.beach_band_auto ? nnum(v["pista"]["franja_trabajo_pct"]) : NAN;   // PL6 (solo franja AUTO)
  {  // PD1 (TRAINING 1.12.0)
    const json::Value& pd = v["pista"]["pendiente"];
    std::string pf = pd["perfil"].str();
    if (pf == "LLANO" || pf == "SUBIDA" || pf == "BAJADA" || pf == "ONDULADO") {
      s.slope_profile = pf; s.slope_grade_pct = nnum(pd["pendiente_pct"]); s.slope_auto = pd["origen"].str() == "AUTO";
    }
  }
  const json::Value& rc = v["trabajo_pista"];
  if (rc.type == json::Value::OBJ) {
    RaceSummary& R = s.race;
    R.present = true; R.breed = rc["raza"].str();
    R.vedba_load_gmin = nnum(rc["carga_vedba_g_min"]); R.vedba_gallop_g = nnum(rc["vedba_galope_g"]);
    R.gallop_left_s = rc["galope_girando_izquierda_s"].num(0); R.gallop_right_s = rc["galope_girando_derecha_s"].num(0);
    R.lead_calibration = rc["mano"]["calibracion"].str(); R.lead_left = (int)rc["mano"]["izquierda"].num(0);
    R.lead_right = (int)rc["mano"]["derecha"].num(0); R.lead_changes = (int)rc["mano"]["cambios"].num(0);
    R.wrong_lead_curve_pct = nnum(rc["mano"]["mano_de_fuera_en_curva_pct"]);
    R.lead_sign = rc["mano"]["signo"].num(0); R.lead_agreement = nnum(rc["mano"]["acuerdo_curvas"]);
    read_ml1(rc["mano"]["ml1"], &R);   // ML1 (TRAINING 1.18.0)
    R.efforts = (int)rc["trabajos"].num(0); R.fast_efforts = (int)rc["trabajos_rapidos"].num(0);
    R.vmax = nnum(rc["v_max"]); R.best_200_s = nnum(rc["mejor_200m_s"]); R.dist_fast_m = rc["distancia_rapida_m"].num(0);
    R.dist_work_m = rc["distancia_galope_trabajo_m"].num(0); R.fatigue_pct = nnum(rc["indice_caida_pct"]);
    R.v_last_600 = nnum(rc["v_ultimos_600m"]);
    { const json::Value& vf = rc["velocidad_final"];   // VF1 (TRAINING 1.9.0); ausente en resúmenes anteriores
      R.vf_dist_m = nnum(vf["distancia_m"]); R.vf_v_mean = nnum(vf["v_media"]); R.vf_v_last_200 = nnum(vf["v_ultimos_200m"]);
      R.vf_v_last_400 = nnum(vf["v_ultimos_400m"]); R.vf_v_last_600 = nnum(vf["v_ultimos_600m"]);
      R.vf_geom_200 = vf["geometria_ultimos_200m"].str(""); }
    for (int k = 0; k < 2; k++) { R.ref_speed[k] = nnum(rc["referencia"][k]["v"]); R.sf_ref[k] = nnum(rc["referencia"][k]["f_hz"]); R.sl_ref[k] = nnum(rc["referencia"][k]["l_m"]); }
    R.sf_at_vmax = nnum(rc["f_en_v_max_hz"]); R.sl_at_vmax = nnum(rc["l_en_v_max_m"]); R.vert_disp_m = nnum(rc["desplazamiento_vertical_m"]);
    R.impacts = (int)rc["eventos"]["impactos_atipicos"].num(0); R.lateral_jolts = (int)rc["eventos"]["laterales_bruscos"].num(0);
    R.saturations = (int)rc["eventos"]["saturacion"].num(0);
    { const json::Value& sg = rc["saturacion_galope"];   // SAT2; ausente en resúmenes anteriores o sin SAT1 evaluada
      if (sg.a.size() >= 6 && sg[0].num(0) > 0) {
        R.sat_eval = true; R.sat_gallop_n = (long)sg[0].num(0); R.sat_gallop_sat = (long)sg[1].num(0); R.sat_runs = (int)sg[2].num(0);
        R.sat_runs_bad = (int)sg[3].num(0); R.sat_max_run_pct = nnum(sg[4]); R.sat_clipped = (int)sg[5].num(0);
      } }
    const json::Value& se = rc["sesion"];
    R.warmup_s = nnum(se["calentamiento_s"]); R.cooldown_s = nnum(se["vuelta_a_la_calma_s"]);
    R.reps = (int)se["repeticiones"].num(0); R.fast_reps = (int)se["rapidas"].num(0);
    R.vmax_drop_pct = nnum(se["caida_v_max_pct"]); R.stride_drop_pct = nnum(se["caida_zancada_pct"]);
    R.recovery_mean_s = nnum(se["recuperacion_media_s"]); R.warmup_short = se["calentamiento_corto"].boolean(false);
    const json::Value& co = rc["recorrido"];
    R.course_name = co["nombre"].str(); R.passes = (int)co["pasadas"].num(0); R.best_pass_s = nnum(co["mejor_pasada_s"]);
    R.best_pass_speed = nnum(co["v_media_mejor"]); R.best_pass_fatigue_pct = nnum(co["indice_caida_mejor_pct"]);
    const json::Value& kb = rc["base_cientifica"];
    if (kb.type == json::Value::OBJ) {
      R.kb_race_pace = nnum(kb["v_carrera_m_s"]);
      for (int k = 0; k < KB_BANDS; k++) R.kb_band_m[k] = nnum(kb["bandas_m"][k]);
      R.kb_canter_m = nnum(kb["canter_m"]); R.kb_gallop_m = nnum(kb["galope_rapido_m"]);
      R.kb_bone_pct = nnum(kb["fatiga_osea_pct"]); R.kb_bone_low_pct = nnum(kb["fatiga_osea_lenta_pct"]); R.kb_strides = nnum(kb["zancadas_estimadas"]);
      for (int k = 0; k < KB_CG_BANDS; k++) R.kb_cg_band_m[k] = nnum(kb["bandas_cg_m"][k]);
      R.kb_hs_m = nnum(kb["rapido_m"]); R.kb_cg_scale = kb["escala_cg"].str();
      if (kb["zancada_medida"].a.size() >= 4) {   // ZF1 (KB 1.56.0): [razón de ciclos, cobertura, %SBFL con zancada medida, zancadas]
        const json::Value& z = kb["zancada_medida"];
        R.kb_zf_ratio = nnum(z[0]); R.kb_zf_coverage = nnum(z[1]); R.kb_zf_bone_pct = nnum(z[2]); R.kb_zf_strides = (int)z[3].num(0);
      }
      if (kb["modelo_b"].a.size() >= 2) { R.kb_ob_damage0 = nnum(kb["modelo_b"][0]); R.kb_ob_vstim = nnum(kb["modelo_b"][1]); }   // OB1 (KB 1.57.0)
    }
  }
  const json::Value& ca = v["cardio"];
  if (ca.type == json::Value::OBJ) {
    CardioSummary& C = s.cardio;
    C.present = true; C.quality = ca["calidad"].str();
    C.v200 = nnum(ca["v200_m_s"]); C.v200_method = ca["v200_metodo"].str(); C.v200_warmup_ok = ca["v200_calentamiento_suficiente"].boolean(false);
    C.v200_regression = nnum(ca["v200_regresion_m_s"]); C.vhrmax = nnum(ca["vhrmax_m_s"]); C.vhrmax_method = ca["vhrmax_metodo"].str();
    C.hr_peak = nnum(ca["fc_pico_lpm"]);
    for (size_t k = 0; k < 6 && k < ca["recuperacion_fc_lpm"].a.size(); k++) C.recovery_hr[k] = nnum(ca["recuperacion_fc_lpm"][k]);
    C.ectopy_candidates = (int)ca["ectopia"]["candidatos"].num(0);
    C.ectopy_level = ca["ectopia"]["nivel"].str(); C.ectopy_text = ca["ectopia"]["texto"].str();
    C.trimp = nnum(ca["trimp"]); C.trimp_coverage_pct = nnum(ca["trimp_cobertura_pct"]);
    C.cooldown_class = ca["vuelta_calma"].str();
    const json::Value& kn = ca["cinetica"];
    C.warmup_s = nnum(kn["calentamiento_s"]); C.warmup_m = nnum(kn["calentamiento_m"]); C.warmup_hr = nnum(kn["calentamiento_fc_lpm"]);
    C.warmup_speed = nnum(kn["calentamiento_v_m_s"]);
    C.high_hr_still_s = nnum(kn["s_fc_alta_sin_velocidad"]); C.fw_hr = nnum(kn["tramo_fijo_fc_lpm"]); C.fw_speed = nnum(kn["tramo_fijo_v_m_s"]);
    C.tau_s = nnum(kn["tau_s"]); C.tau_r2 = nnum(kn["tau_r2"]); C.thr100_s = nnum(kn["thr100_s"]);
    C.v150 = nnum(ca["v150_m_s"]);
    C.hr_basal = nnum(ca["fc_basal_lpm"]);   // CG1-FB
    for (size_t k = 0; k < (size_t)CC_BANDS && k < ca["coste_cardiaco"].a.size(); k++) {
      C.cc_hr[k] = nnum(ca["coste_cardiaco"][k][0]); C.cc_speed[k] = nnum(ca["coste_cardiaco"][k][1]);
    }
    for (size_t p = 0; p < 4 && p < ca["fases_ectopia"].a.size(); p++) {   // EC1
      const json::Value& f = ca["fases_ectopia"][p];
      C.ph_beats[p] = (int)f[0].num(0); C.ph_cand[p] = (int)f[1].num(0); C.ph_complex[p] = (int)f[2].num(0);
      C.ph_interp[p] = f[3].type == json::Value::NUM ? (f[3].n != 0 ? 1 : 0) : -1;
    }
    for (const auto& b : ca["histograma_fc"].a) {
      double lo = nnum(b[0]), sec = nnum(b[1]);
      if (std::isfinite(lo) && std::isfinite(sec) && sec > 0) C.hr_hist.push_back({lo, sec});
    }
  }
  for (size_t k = 0; k < (size_t)ZT_GAITS && k < v["zancada_tramos"].a.size(); k++) {   // ZT2
    const json::Value& z = v["zancada_tramos"][k];
    StrideSegSummary& Z = s.zt[k];
    Z.used = (int)z[0].num(0); Z.length_m = nnum(z[1]); Z.speed_m_s = nnum(z[2]); Z.rel_unc = nnum(z[3]); Z.distance_m = nnum(z[4]);
  }
  { const json::Value& z = v["perfil_aceleracion"];   // PA2
    if (z.a.size() >= 4) { s.pa_a0 = nnum(z[0]); s.pa_s0 = nnum(z[1]); s.pa_power = nnum(z[2]); s.pa_vmax = nnum(z[3]); } }
  for (const auto& p : v["velocidad_duracion"].a) {   // VD2
    if (p.a.size() < 2) continue;
    const double D = nnum(p[0]), vv = nnum(p[1]);
    if (std::isfinite(D) && D > 0 && std::isfinite(vv) && vv > 0) s.vd.push_back({D, vv});
  }
  { const json::Value& z = v["balance_d_prima"];   // VD4
    if (z.a.size() >= 4 && v["balance_d_prima_clase"].type == json::Value::STR) {
      s.vd_bal_used_pct = nnum(z[0]); s.vd_bal_min_m = nnum(z[1]); s.vd_bal_cs = nnum(z[2]); s.vd_bal_dp = nnum(z[3]); s.vd_bal_cls = v["balance_d_prima_clase"].str();
    } }
  { const json::Value& z = v["zancadas_pares"];   // PL3B
    if (z.a.size() >= 7 && z[0].num(0) > 0) {
      StridePairStats& Z = s.zpairs;
      Z.n = (int)z[0].num(0); Z.v_mean = nnum(z[1]); Z.l_mean = nnum(z[2]); Z.f_mean = nnum(z[3]); Z.sxx = z[4].num(0); Z.sxl = z[5].num(0); Z.sxf = z[6].num(0);
    } }
  { const json::Value& z = v["zancadas_pico"];    // PL4B
    if (z.a.size() >= 6 && z[0].num(0) > 0) {
      StridePeakStats& Z = s.zpeak;
      Z.n = (int)z[0].num(0); Z.v_mean = nnum(z[1]); Z.p_mean = nnum(z[2]); Z.sxx = z[3].num(0); Z.sxp = z[4].num(0); Z.excluded = (int)z[5].num(0);
    } }
  for (const auto& w : v["avisos"].a) s.warnings.push_back(w.str());
  *out = s;
  return true;
}

// ------------------------------------------------------------------ configuration
// ------------------------------------------------------------------ ficha de campo (TRAINING 1.1.0)
namespace {
bool in_list(const std::string& x, std::initializer_list<const char*> l) {
  for (const char* e : l) if (x == e) return true;
  return false;
}
}  // namespace

void training_read_field_sheet(const json::Value& x, SessionSummary* s) {
  if (x.type != json::Value::OBJ) return;
  auto code = [&](const json::Value& v, std::initializer_list<const char*> l, const char* what, std::string* dst) {
    if (v.type != json::Value::STR || v.s.empty()) return;
    std::string u = upper_ascii(v.s);
    if (in_list(u, l)) *dst = u; else s->warnings.push_back(std::string(what) + " «" + v.s + "» no reconocido: no se usa");
  };
  auto number = [&](const json::Value& v, double lo, double hi, const char* what, double* dst) {
    if (v.type != json::Value::NUM) return;
    if (v.n >= lo && v.n <= hi) *dst = v.n; else s->warnings.push_back(std::string(what) + " fuera de rango: no se usa");
  };
  code(x["tipo_sesion"], {"TRABAJO", "TRABAJO_REFERENCIA_1000", "CARRERA", "TRIAL", "DESCANSO_ACTIVO"}, "tipo de sesión", &s->session_type);
  const json::Value& p = x["pista"];
  {
    std::string before = s->beach_band;
    code(p["franja"], {"ORILLA_FIRME", "HUMEDA_PROFUNDA", "SECA_PROFUNDA", "TRANSICION"}, "franja de playa", &s->beach_band);
    if (p["franja"].type == json::Value::STR && !p["franja"].s.empty() && s->beach_band != before) s->beach_band_auto = false;   // la anotada manda
    else if (p["franja"].type == json::Value::STR && !p["franja"].s.empty() && p["franja_origen"].str() != "AUTO") s->beach_band_auto = false;
  }
  if (!s->beach_band_auto) s->beach_band_pct = NAN;   // el % de la franja dominante solo vale para la automática
  // PL2 (TRAINING 1.5.0): suelo de la playa
  number(p["humedad_suelo_pct"], 0, 60, "humedad del suelo", &s->soil_moisture_pct);
  number(p["lluvia_48h_mm"], 0, 500, "lluvia de 48 h", &s->rain_48h_mm);
  code(p["nota_suelo"], {"DURO", "NORMAL", "BLANDO", "PROFUNDO"}, "nota del suelo", &s->ground_note);
  code(p["sentido"], {"ANTIHORARIO", "HORARIO"}, "sentido de la pista", &s->track_direction);   // ML1 (TRAINING 1.18.0)
  code(p["going"], {"FIRME", "BUENO_FIRME", "BUENO", "BUENO_BLANDO", "BLANDO", "PESADO"}, "going", &s->going);
  code(p["going_fuente"], {"OFICIAL", "JINETE", "MEDIDO"}, "fuente del going", &s->going_source);   // GO3 (TRAINING 1.17.0)
  number(p["penetracion"], 0, 30, "penetración del suelo", &s->penetration);                         // GO2/GO3: nunca la cizalla
  {  // PD1 (TRAINING 1.12.0): «cuesta» de la ficha de campo; manda sobre el perfil automático
    std::string before = s->slope_profile;
    code(p["cuesta"], {"LLANO", "SUBIDA", "BAJADA", "ONDULADO"}, "perfil de pendiente", &s->slope_profile);
    if (p["cuesta"].type == json::Value::STR && !p["cuesta"].s.empty() && s->slope_profile == upper_ascii(p["cuesta"].s)) {
      if (s->slope_auto && s->slope_profile != before) s->slope_grade_pct = NAN;   // la pendiente medida no corresponde a la anotada
      s->slope_auto = false;
    }
  }
  const json::Value& m = p["marea"];
  if (m["hora"].type == json::Value::STR && !m["hora"].s.empty()) {
    const std::string& h = m["hora"].s;
    bool ok = h.size() == 5 && h[2] == ':' && isdigit((unsigned char)h[0]) && isdigit((unsigned char)h[1]) && isdigit((unsigned char)h[3]) &&
              isdigit((unsigned char)h[4]) && std::stoi(h.substr(0, 2)) < 24 && std::stoi(h.substr(3, 2)) < 60;
    if (ok) s->tide_time = h; else s->warnings.push_back("hora de marea «" + h + "» no válida (HH:MM): no se usa");
  }
  code(m["tipo"], {"BAJAMAR", "PLEAMAR"}, "tipo de marea", &s->tide_type);
  number(x["condiciones"]["temperatura_c"], -30, 55, "temperatura", &s->temperature_c);
  number(x["condiciones"]["humedad_pct"], 0, 100, "humedad", &s->humidity_pct);
  number(x["condiciones"]["wbgt_c"], -20, 50, "WBGT", &s->wbgt_c);   // TC1 (TRAINING 1.7.0)
  number(x["pesos"]["jinete_kg"], 30, 150, "peso del jinete", &s->rider_kg);
  number(x["pesos"]["caballo_kg"], 150, 1000, "peso del caballo", &s->horse_kg);
  code(x["pesos"]["caballo_momento"], {"MATINAL_AYUNAS", "OTRO"}, "momento del pesaje", &s->horse_kg_moment);   // PE1 (TRAINING 1.8.0)
  number(x["transporte"]["horas"], 0, 72, "horas de transporte", &s->transport_h);                              // PE3
  const json::Value& inc = x["incidencia"];
  code(inc["tipo"], {"NINGUNA", "TROPIEZO", "CAIDA", "ESPANTADA", "COJERA", "HERRAJE", "EQUIPO", "OTRA"}, "tipo de incidencia", &s->incident_type);
  if (inc["texto"].type == json::Value::STR && !inc["texto"].s.empty()) s->incident_text = inc["texto"].s.substr(0, 500);
}

bool training_config_from_json(const json::Value& v, TrainingConfig* c, std::string* err) {
  if (v.is_null()) return true;
  if (v.type != json::Value::OBJ) { if (err) *err = "las opciones deben ser un objeto JSON"; return false; }
  struct D { const char* k; double* p; double lo, hi; };
  const D ds[] = {{"factor_paso", &c->factor_walk, 0, 100}, {"factor_trote", &c->factor_trot, 0, 100}, {"factor_galope", &c->factor_canter, 0, 100},
                  {"alta_velocidad_m_s", &c->high_speed_m_s, 1, 30}, {"factor_alta_velocidad", &c->factor_high_speed, 0, 100},
                  {"acwr_alto", &c->acwr_high, 0.5, 5}, {"acwr_bajo", &c->acwr_low, 0, 2}, {"monotonia_alta", &c->monotony_high, 0.5, 20},
                  {"z_vigilar", &c->z_watch, 0.5, 10}, {"z_revisar", &c->z_review, 0.5, 20}, {"min_segundos_aire", &c->min_gait_seconds, 0, 3600}};
  for (const auto& d : ds) {
    if (!v.has(d.k)) continue;
    const json::Value& x = v[d.k];
    if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: ") + d.k; return false; }
    *d.p = x.n;
  }
  struct I { const char* k; int* p; int lo, hi; };
  const I is[] = {{"dias_aguda", &c->acute_days, 1, 60}, {"dias_cronica", &c->chronic_days, 7, 180}, {"dias_linea_base", &c->baseline_days, 7, 730},
                  {"min_sesiones_linea_base", &c->baseline_min_sessions, 3, 100}, {"dias_tendencia", &c->trend_days, 14, 730},
                  {"min_sesiones_tendencia", &c->trend_min_sessions, 3, 100}, {"dias_descanso_aviso", &c->rest_watch_days, 1, 365}};
  for (const auto& d : is) {
    if (!v.has(d.k)) continue;
    const json::Value& x = v[d.k];
    if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: ") + d.k; return false; }
    *d.p = (int)x.n;
  }
  // Base científica KB-1
  if (v.has("base_cientifica")) {
    const json::Value& k = v["base_cientifica"];
    if (k.type == json::Value::BOOL) c->kb.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      c->kb.enabled = k["activa"].boolean(true);
      c->kb.drift_rules = k["reglas_linea_base"].boolean(true);
      c->kb.vc1_shadow = k["vc1_combinada"].boolean(true);
      c->kb.vc_apply = k["vc_aplicar"].boolean(true);                 // VC1–VC3 activadas (22/12/2026)
      const D kd[] = {{"canter_30d_aviso_km", &c->kb.canter_30d_watch_km, 1, 500}, {"canter_30d_limite_km", &c->kb.canter_30d_limit_km, 1, 500},
                      {"galope_30d_limite_km", &c->kb.gallop_30d_limit_km, 0.1, 100}, {"rampa_ratio", &c->kb.ramp_ratio, 1, 10},
                      {"rampa_min_m", &c->kb.ramp_min_m, 0, 100000}, {"galope_sesion_min_m", &c->kb.gallop_session_min_m, 0, 10000},
                      {"fatiga_osea_ratio", &c->kb.bone_week_ratio, 1, 10},
                      {"cociente_galope_max", &c->kb.gallop_ratio_max, 1, 2},
                      {"caida_zancada_m", &c->kb.stride_drop_m, 0.01, 1}, {"caida_v_600m", &c->kb.final_speed_drop, 0.01, 3},
                      {"cusum_h", &c->kb.drift_h, 2, 20},
                      {"te_v200_pct", &c->kb.v200_te_pct, 0.5, 20}, {"swc_v200_pct", &c->kb.v200_swc_pct, 0, 20},
                      {"salto_v200_pct", &c->kb.v200_jump_pct, 1, 50}, {"vc1_fraccion_cerca", &c->kb.vc1_near_fraction, 0.5, 1}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: base_cientifica.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_descanso_vuelta", &c->kb.return_rest_days, 7, 365}, {"dias_ventana_vuelta", &c->kb.return_window_days, 1, 90},
                      {"dias_descanso_tendon", &c->kb.tendon_rest_days, 7, 730}, {"semanas_min_fatiga_osea", &c->kb.bone_min_weeks, 1, 8},
                      {"dias_galope_60d_max", &c->kb.low_gallop_60d_max_days, 0, 24},
                      {"dias_vigencia_cociente_galope", &c->kb.gallop_ratio_max_age_days, 1, 365},
                      {"sesiones_min_linea_base", &c->kb.drift_min_baseline, 3, 50}, {"cusum_calentamiento", &c->kb.drift_warmup, 2, 50},
                      {"dias_salto_v200", &c->kb.v200_jump_days, 1, 365},
                      {"dias_precarrera", &c->kb.prerace_days, 7, 90}, {"min_dias_rapidos_precarrera", &c->kb.prerace_min_fast_days, 1, 20},
                      {"dias_aviso_precarrera", &c->kb.prerace_warn_days, 0, 90}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: base_cientifica.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (c->kb.canter_30d_watch_km > c->kb.canter_30d_limit_km) { if (err) *err = "base_cientifica: el aviso de canter debe ser ≤ el límite"; return false; }
    } else { if (err) *err = "«base_cientifica» debe ser true/false o un objeto"; return false; }
  }
  // CG1–CG3 (KB 1.30.0): «carga_cg»: true/false o un objeto
  if (v.has("carga_cg")) {
    const json::Value& k = v["carga_cg"];
    if (k.type == json::Value::BOOL) c->cg.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      c->cg.enabled = k["activa"].boolean(true);
      if (k.has("usar_fc_basal_propia") && k["usar_fc_basal_propia"].type != json::Value::BOOL) { if (err) *err = "carga_cg.usar_fc_basal_propia debe ser true/false"; return false; }
      c->cg.use_basal_rest = k["usar_fc_basal_propia"].boolean(false);   // CG1-FB (TRAINING 1.32.0)
      auto& T = c->cg.trimp;
      const D kd[] = {{"fc_reposo_lpm", &T.hr_rest, 20, 60}, {"fc_max_lpm", &T.hr_max, 150, 260}, {"trimp_b", &T.b, 0.01, 10},
                      {"trimp_c", &T.c, 0, 5}, {"fc_zona1_lpm", &T.zone1_bpm, 100, 260}, {"fc_zona2_lpm", &T.zone2_bpm, 100, 260},
                      {"cobertura_min", &T.min_coverage, 0, 1}, {"fraccion_max_sin_dato", &c->cg.max_missing_fraction, 0, 1}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: carga_cg.") + d.k; return false; }
        *d.p = x.n;
        if (d.p == &T.hr_rest) T.hr_rest_own = true;
        if (d.p == &T.hr_max) T.hr_max_own = true;
      }
      const I ki[] = {{"dias_ewma_aguda", &c->cg.ewma_acute_days, 2, 60}, {"dias_ewma_cronica", &c->cg.ewma_chronic_days, 7, 180},
                      {"dias_total_corto", &c->cg.window_short_days, 1, 60}, {"dias_total_largo", &c->cg.window_long_days, 7, 180},
                      {"min_sesiones_fc_max", &c->cg.hr_max_min_sessions, 1, 50},
                      {"min_sesiones_fc_basal", &c->cg.basal_min_sessions, 1, 50}, {"dias_fc_basal", &c->cg.basal_days, 7, 365}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: carga_cg.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (c->cg.ewma_acute_days >= c->cg.ewma_chronic_days) { if (err) *err = "carga_cg: dias_ewma_aguda debe ser menor que dias_ewma_cronica"; return false; }
      if (T.hr_max <= T.hr_rest + 50) { if (err) *err = "carga_cg: fc_max_lpm debe superar a fc_reposo_lpm en más de 50 lpm"; return false; }
    } else { if (err) *err = "«carga_cg» debe ser true/false o un objeto"; return false; }
  }
  // Línea base de la playa por franja (TRAINING 1.5.0): «playa»: true/false o un objeto
  if (v.has("playa")) {
    const json::Value& k = v["playa"];
    auto& P = c->beach;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activa"].boolean(true);
      for (const char* key : {"pl3_zancadas", "pl4_pico_g"})
        if (k.has(key) && k[key].type != json::Value::BOOL) { if (err) *err = std::string("playa.") + key + " debe ser true/false"; return false; }
      P.stride_slope = k["pl3_zancadas"].boolean(P.stride_slope);
      P.impact_g = k["pl4_pico_g"].boolean(P.impact_g);
      const D kd[] = {{"pendiente_zancada_previa_m_por_m_s", &P.slope_sl_prior, 0, 1}, {"pendiente_frecuencia_previa_hz_por_m_s", &P.slope_sf_prior, -0.1, 0.2},
                      {"dispersion_v_min_m_s", &P.min_speed_sd, 0, 5}, {"humedad_seca_max_pct", &P.soil_dry_max_pct, 0, 60},
                      {"humedad_humeda_min_pct", &P.soil_wet_min_pct, 0, 60}, {"humedad_compacta_max_pct", &P.compact_soil_max_pct, 0, 60},
                      {"franja_dominante_min_pct", &P.band_pct_min, 0, 100}, {"lluvia_reciente_mm", &P.rain_recent_mm, 0, 500},
                      {"dispersion_v_zancadas_min_m_s", &P.min_stride_speed_sd, 0, 5}, {"pico_atipico_k", &P.peak_outlier_k, 2, 20},
                      {"pico_pendiente_max_g_por_m_s", &P.peak_slope_abs_max, 0, 5}, {"pico_dv_max_sin_pendiente_m_s", &P.peak_max_dv_no_slope, 0, 5},
                      {"pico_cambio_pct", &P.impact_g_change_pct, 1, 100}, {"pico_z", &P.impact_g_z, 0, 10}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: playa.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 14, 730}, {"min_sesiones_franja", &P.min_sessions_band, 2, 30},
                      {"min_pares_pendiente_propia", &P.min_pairs_own_slope, 3, 200}, {"dias_cambio_franja", &P.band_change_days, 1, 60},
                      {"dias_marcas", &P.marks_days, 1, 120}, {"min_zancadas_pendiente_propia", &P.min_strides_own_slope, 10, 100000},
                      {"min_zancadas_pico_sesion", &P.min_strides_session_peak, 5, 10000}, {"min_zancadas_pendiente_pico", &P.min_strides_peak_slope, 10, 100000}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: playa.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (P.soil_dry_max_pct >= P.soil_wet_min_pct) { if (err) *err = "playa: humedad_seca_max_pct debe ser menor que humedad_humeda_min_pct"; return false; }
    } else { if (err) *err = "«playa» debe ser true/false o un objeto"; return false; }
  }
  // Cinética de la FC (TRAINING 1.6.0): «cinetica_fc»: true/false o un objeto
  if (v.has("cinetica_fc")) {
    const json::Value& k = v["cinetica_fc"];
    auto& P = c->hrkin;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activa"].boolean(true);
      P.warmup_intensity_filter = k["filtrar_intensidad_calentamiento"].boolean(false);
      for (const char* bk : {"error_tipico", "suprimir_marcas_en_ruido"})   // RB1-CF (TRAINING 1.32.0)
        if (k.has(bk) && k[bk].type != json::Value::BOOL) { if (err) *err = std::string("cinetica_fc.") + bk + " debe ser true/false"; return false; }
      P.te_enabled = k["error_tipico"].boolean(true);
      P.suppress_marks_in_noise = k["suprimir_marcas_en_ruido"].boolean(false);
      const D kd[] = {{"tau_subida_pct", &P.tau_rise_pct, 1, 500}, {"te_tau_referencia_pct", &P.te_tau_default_pct, 0, 50}, {"thr100_subida_pct", &P.thr100_rise_pct, 1, 500},
                      {"tramo_fijo_subida_lpm", &P.fw_hr_rise_bpm, 1, 60}, {"tramo_fijo_dif_v_m_s", &P.fw_speed_match_m_s, 0.05, 3},
                      {"calentamiento_dif_pct", &P.warmup_match_pct, 0, 200}, {"calentamiento_dif_intensidad_pct", &P.warmup_intensity_pct, 1, 200}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: cinetica_fc.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 14, 730}, {"min_comparables", &P.min_baseline, 2, 30},
                      {"max_comparables", &P.max_baseline, 2, 60}, {"dias_marcas", &P.marks_days, 1, 120}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: cinetica_fc.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (P.min_baseline > P.max_baseline) { if (err) *err = "cinetica_fc: min_comparables no puede superar a max_comparables"; return false; }
      c->kb.v200_warmup_match_pct = P.warmup_match_pct;
    } else { if (err) *err = "«cinetica_fc» debe ser true/false o un objeto"; return false; }
  }
  // Comparables por condiciones (TRAINING 1.7.0): «condiciones»: true/false o un objeto
  if (v.has("condiciones")) {
    const json::Value& k = v["condiciones"];
    auto& P = c->cond;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activa"].boolean(true);
      P.wbgt_estimate = k["wbgt_estimado"].boolean(P.wbgt_estimate);
      P.prefer_same_rider = k["mismo_jinete"].boolean(P.prefer_same_rider);
      P.going_strata = k["estrato_going"].boolean(P.going_strata);
      P.slope_strata = k["estrato_pendiente"].boolean(P.slope_strata);   // PD1 (TRAINING 1.12.0)
      const D kd[] = {{"temperatura_dif_c", &P.temp_match_c, 0.5, 40}, {"wbgt_calor_c", &P.wbgt_heat_c, 15, 40},
                      {"calor_temperatura_c", &P.heat_temp_c, 15, 50}, {"calor_humedad_pct", &P.heat_humidity_pct, 0, 100},
                      {"peso_dif_kg", &P.weight_match_kg, 0.5, 50}, {"peso_cargado_info_pct", &P.cwbw_info_pct, 5, 40}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: condiciones.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_aclimatacion", &P.acclim_days, 1, 60}, {"dias_corte_calor", &P.heat_gap_days, 1, 120}, {"dias_marcas", &P.marks_days, 1, 120}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: condiciones.") + d.k; return false; }
        *d.p = (int)x.n;
      }
    } else { if (err) *err = "«condiciones» debe ser true/false o un objeto"; return false; }
  }
  // Peso corporal (TRAINING 1.8.0): «peso_corporal»: true/false o un objeto; «pesajes» y «transportes» en la raíz.
  if (v.has("peso_corporal")) {
    const json::Value& k = v["peso_corporal"];
    auto& P = c->bw;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activa"].boolean(true);
      const D kd[] = {{"aviso_pct", &P.warn_pct, 0.2, 20}, {"alto_pct", &P.high_pct, 0.2, 30}, {"horas_min_tras_rapido", &P.min_hours_after_fast, 0, 72},
                      {"perdida_transporte_pct_h", &P.transport_loss_pct_h, 0, 5}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: peso_corporal.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_referencia", &P.ref_days, 3, 60}, {"min_pesajes_referencia", &P.min_ref, 1, 30}, {"mananas_persistencia", &P.persist_mornings, 1, 14},
                      {"max_dias_entre_pesajes", &P.max_gap_days, 1, 14}, {"dias_gracia_transporte", &P.transport_grace_days, 0, 14},
                      {"dias_marcas", &P.marks_days, 1, 120}, {"dias_serie", &P.series_days, 7, 730},
                      {"crecimiento_edad_max_anos", &P.growth_max_age, 0, 10}, {"crecimiento_dias_ajuste", &P.growth_fit_days, 14, 365},
                      {"crecimiento_dias_hueco", &P.growth_gap_days, 0, 60}, {"crecimiento_min_pesajes", &P.growth_min_points, 3, 100},
                      {"crecimiento_min_dias", &P.growth_min_span_days, 7, 365}, {"crecimiento_max_extrapolacion_dias", &P.growth_max_extrap_days, 1, 90},
                      {"te_dias_ventana", &P.te_window_days, 7, 730}, {"te_max_dias_par", &P.te_max_pair_gap_days, 1, 7}, {"te_min_pares", &P.te_min_pairs, 3, 100}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: peso_corporal.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (k.has("error_tipico")) {   // PE4 (KB 1.51.0)
        if (k["error_tipico"].type != json::Value::BOOL) { if (err) *err = "peso_corporal.error_tipico debe ser true/false"; return false; }
        P.te_enabled = k["error_tipico"].b;
      }
      if (k.has("crecimiento")) {
        if (k["crecimiento"].type != json::Value::BOOL) { if (err) *err = "peso_corporal.crecimiento debe ser true/false"; return false; }
        P.growth_enabled = k["crecimiento"].b;
      }
      if (P.warn_pct > P.high_pct) { if (err) *err = "peso_corporal: aviso_pct debe ser ≤ alto_pct"; return false; }
      if (P.growth_min_span_days >= P.growth_fit_days) { if (err) *err = "peso_corporal: crecimiento_min_dias debe ser < crecimiento_dias_ajuste"; return false; }
    } else { if (err) *err = "«peso_corporal» debe ser true/false o un objeto"; return false; }
  }
  // Velocidad final relativa (TRAINING 1.9.0): «velocidad_final»: true/false o un objeto.
  if (v.has("velocidad_final")) {
    const json::Value& k = v["velocidad_final"];
    auto& P = c->fs;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activa"].boolean(true);
      P.same_geometry_200 = k["misma_geometria_200m"].boolean(P.same_geometry_200);   // GN1 (KB 1.38.0)
      const D kd[] = {{"fs200_min_trabajo_m", &P.fs200_min_effort_m, 200, 5000}, {"fs600_min_trabajo_m", &P.fs600_min_effort_m, 600, 5000},
                      {"distancia_comparable_pct", &P.distance_match_pct, 0, 100}, {"clase_de", &P.class_sd, 0.1, 5},
                      {"marca_de", &P.mark_sd, 0.1, 5}, {"de_minima_pct", &P.sd_floor_pct, 0, 10}, {"de_minima_v_m_s", &P.sd_floor_v, 0, 2}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: velocidad_final.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 14, 730}, {"min_sesiones", &P.min_sessions, 2, 30}, {"max_sesiones", &P.max_sessions, 2, 60},
                      {"dias_marcas", &P.marks_days, 1, 120}, {"dias_serie", &P.series_days, 7, 730}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: velocidad_final.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (P.min_sessions > P.max_sessions) { if (err) *err = "velocidad_final: min_sesiones debe ser ≤ max_sesiones"; return false; }
    } else { if (err) *err = "«velocidad_final» debe ser true/false o un objeto"; return false; }
  }
  // Error típico propio (TRAINING 1.10.0): «error_tipico»: true/false o un objeto.
  if (v.has("error_tipico")) {
    const json::Value& k = v["error_tipico"];
    auto& P = c->te;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      P.require_temperature = k["exigir_temperatura"].boolean(P.require_temperature);
      P.use_in_a9 = k["usar_en_a9"].boolean(P.use_in_a9);
      const D kd[] = {{"temperatura_bloque_c", &P.block_temp_match_c, 0.5, 30}, {"te_minimo_pct", &P.floor_pct, 0, 10},
                      {"te2_no_estandar_pct", &P.nonstd_pct, 0.5, 20}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: error_tipico.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 14, 1095}, {"dias_entre_sesiones_bloque", &P.block_gap_days, 1, 30},
                      {"min_sesiones_bloque", &P.block_min_sessions, 2, 20}, {"dias_max_bloque", &P.block_max_span_days, 2, 120},
                      {"min_gl", &P.min_df, 1, 100}, {"dias_serie", &P.series_days, 7, 1095}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: error_tipico.") + d.k; return false; }
        *d.p = (int)x.n;
      }
    } else { if (err) *err = "«error_tipico» debe ser true/false o un objeto"; return false; }
  }
  auto parse_hhmm = [](const json::Value& h, int* minute) {
    if (h.is_null()) return true;
    if (h.type != json::Value::STR || h.s.size() != 5 || h.s[2] != ':') return false;
    for (int i : {0, 1, 3, 4}) if (!isdigit((unsigned char)h.s[i])) return false;
    int hh = std::stoi(h.s.substr(0, 2)), mm = std::stoi(h.s.substr(3, 2));
    if (hh > 23 || mm > 59) return false;
    *minute = hh * 60 + mm;
    return true;
  };
  if (v.has("pesajes")) {
    const json::Value& l = v["pesajes"];
    if (l.type != json::Value::ARR) { if (err) *err = "«pesajes» debe ser una lista"; return false; }
    for (const auto& e : l.a) {
      TrainingConfig::Weighing x;
      if (e.type != json::Value::OBJ || e["fecha"].type != json::Value::STR || !training_parse_day(e["fecha"].s, &x.day)) { if (err) *err = "fecha de «pesajes» no válida"; return false; }
      if (e["kg"].type != json::Value::NUM || !(e["kg"].n >= 150 && e["kg"].n <= 1000)) { if (err) *err = "«pesajes»: kg fuera de rango (150–1000)"; return false; }
      x.kg = e["kg"].n;
      if (!parse_hhmm(e["hora_utc"], &x.minute_utc)) { if (err) *err = "«pesajes»: hora_utc no válida (HH:MM)"; return false; }
      if (e.has("momento")) {
        std::string m = e["momento"].str();
        if (m != "MATINAL_AYUNAS" && m != "OTRO") { if (err) *err = "«pesajes»: momento debe ser MATINAL_AYUNAS u OTRO"; return false; }
        x.morning = m == "MATINAL_AYUNAS";
      }
      c->bw.weighings.push_back(x);
    }
    std::stable_sort(c->bw.weighings.begin(), c->bw.weighings.end(), [](const TrainingConfig::Weighing& a, const TrainingConfig::Weighing& b) { return a.day < b.day; });
  }
  if (v.has("transportes")) {
    const json::Value& l = v["transportes"];
    if (l.type != json::Value::ARR) { if (err) *err = "«transportes» debe ser una lista"; return false; }
    for (const auto& e : l.a) {
      TrainingConfig::Transport t;
      if (e.type != json::Value::OBJ || e["fecha"].type != json::Value::STR || !training_parse_day(e["fecha"].s, &t.day)) { if (err) *err = "fecha de «transportes» no válida"; return false; }
      if (e.has("horas")) {
        if (e["horas"].type != json::Value::NUM || !(e["horas"].n >= 0 && e["horas"].n <= 72)) { if (err) *err = "«transportes»: horas fuera de rango (0–72)"; return false; }
        t.hours = e["horas"].n;
      }
      c->bw.transports.push_back(t);
    }
  }
  // Planificador semanal, capa 2 (TRAINING 1.3.0): «planificador»: true/false o un objeto
  if (v.has("planificador")) {
    const json::Value& k = v["planificador"];
    auto& P = c->planner;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      if (k.has("semana_calendario")) {
        if (k["semana_calendario"].type != json::Value::BOOL) { if (err) *err = "planificador.semana_calendario debe ser true/false"; return false; }
        P.calendar_week = k["semana_calendario"].b;
      }
      const D kd[] = {{"p7_fraccion_distancia", &P.p7_distance_fraction, 0.1, 1}, {"p5_percentil", &P.p5_percentile, 50, 99},
                      {"dm1_rapido_max_m", &P.dm1_fast_max_m, 100, 2000}, {"dm2_ratio", &P.dm2_ratio, 1, 10},
                      {"dm2_min_rapido_m", &P.dm2_min_fast_m, 0, 10000}, {"dm2_min_canter_m", &P.dm2_min_canter_m, 0, 100000},
                      {"dm4_desde_m", &P.dm4_from_m, 100, 3000}, {"dm4_hasta_m", &P.dm4_to_m, 100, 3000}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: planificador.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_horizonte", &P.horizon_days, 7, 14}, {"rapidos_semana_maduro", &P.fast_per_week_mature, 0, 4},
                      {"rapidos_semana_2anos", &P.fast_per_week_2y, 0, 4}, {"dias_min_entre_rapidos", &P.min_days_between_fast, 1, 7},
                      {"dias_libres", &P.free_days, 0, 3}, {"dias_sin_rapido_precarrera", &P.prerace_no_fast_days, 0, 14},
                      {"dias_sin_rapido_poscarrera", &P.postrace_no_fast_days, 0, 21}, {"p4_dias_lentos", &P.p4_slow_days, 0, 120},
                      {"p4_dias_hueco_bloque", &P.p4_block_gap_days, 3, 90}, {"p7_dias_ventana", &P.p7_window_days, 7, 60},
                      {"p5_dias", &P.p5_window_days, 14, 180}, {"p5_min_historia_dias", &P.p5_min_history_days, 60, 1000},
                      {"p6_descanso_min_dias", &P.p6_break_min_days, 7, 180}, {"p6_intervalo_dias", &P.p6_interval_days, 60, 730},
                      {"dm4_semanas", &P.dm4_weeks, 1, 52}, {"dm2_min_historia_dias", &P.dm2_min_history_days, 7, 180}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: planificador.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (P.dm4_from_m > P.dm4_to_m) { if (err) *err = "planificador: dm4_desde_m debe ser ≤ dm4_hasta_m"; return false; }
      // EX10 (TRAINING 1.35.0): «cumplimiento»: false o un objeto
      if (k.has("cumplimiento")) {
        const json::Value& x = k["cumplimiento"];
        if (x.type == json::Value::BOOL) P.adh_weeks = x.b ? std::max(P.adh_weeks, 1) : 0;
        else if (x.type == json::Value::OBJ) {
          const I ci[] = {{"semanas", &P.adh_weeks, 0, 26}, {"tolerancia_dias", &P.adh_tolerance_days, 0, 3},
                          {"semanas_min", &P.adh_min_weeks, 1, 26}};
          for (const auto& d : ci) {
            if (!x.has(d.k)) continue;
            const json::Value& y = x[d.k];
            if (y.type != json::Value::NUM || y.n != std::floor(y.n) || y.n < d.lo || y.n > d.hi) { if (err) *err = std::string("opción fuera de rango: planificador.cumplimiento.") + d.k; return false; }
            *d.p = (int)y.n;
          }
          const D cd[] = {{"tolerancia_tope_pct", &P.adh_cap_tolerance_pct, 0, 100}, {"umbral_sigue_pct", &P.adh_follow_pct, 0, 100},
                          {"cobertura_min", &P.adh_min_coverage, 0, 1}, {"fraccion_semanas_sigue", &P.adh_follow_weeks_fraction, 0, 1},
                          {"diferencia_objetivo", &P.adh_target_gap, 0.5, 4}};
          for (const auto& d : cd) {
            if (!x.has(d.k)) continue;
            const json::Value& y = x[d.k];
            if (y.type != json::Value::NUM || !(y.n >= d.lo && y.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: planificador.cumplimiento.") + d.k; return false; }
            *d.p = y.n;
          }
        } else { if (err) *err = "planificador.cumplimiento debe ser true/false o un objeto"; return false; }
      }
      // Capa 3 (TRAINING 1.22.0): «explicacion»: true/false o un objeto
      if (k.has("explicacion")) {
        const json::Value& x = k["explicacion"];
        if (x.type == json::Value::BOOL) P.explain = x.b;
        else if (x.type == json::Value::OBJ) {
          P.explain = x["activo"].boolean(true);
          const I xi[] = {{"semanas", &P.ex_weeks_window, 2, 26}, {"semanas_alta", &P.ex_high_weeks, 1, 26},
                          {"semanas_media", &P.ex_mid_weeks, 1, 26}, {"v200_dias", &P.ex_v200_days, 7, 90},
                          {"horizonte_semanas", &P.ex_horizon_weeks, 0, 12}, {"horizonte_a6b_cerca_dias", &P.ex_horizon_a6b_watch_days, 0, 10},
                          {"desviacion_dias", &P.ex_dev_days, 0, 60}};
          for (const auto& d : xi) {
            if (!x.has(d.k)) continue;
            const json::Value& y = x[d.k];
            if (y.type != json::Value::NUM || y.n != std::floor(y.n) || y.n < d.lo || y.n > d.hi) { if (err) *err = std::string("opción fuera de rango: planificador.explicacion.") + d.k; return false; }
            *d.p = (int)y.n;
          }
          const D xd[] = {{"cobertura_alta", &P.ex_high_coverage, 0, 1}, {"cobertura_media", &P.ex_mid_coverage, 0, 1},
                          {"cerca_fraccion", &P.ex_watch_fraction, 0.5, 1}};
          for (const auto& d : xd) {
            if (!x.has(d.k)) continue;
            const json::Value& y = x[d.k];
            if (y.type != json::Value::NUM || !(y.n >= d.lo && y.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: planificador.explicacion.") + d.k; return false; }
            *d.p = y.n;
          }
          if (x.has("proyeccion_60d")) {   // EX4–EX6 (TRAINING 1.30.0)
            if (x["proyeccion_60d"].type != json::Value::BOOL) { if (err) *err = "planificador.explicacion.proyeccion_60d debe ser true/false"; return false; }
            P.ex_long = x["proyeccion_60d"].b;
          }
          const D xl[] = {{"a6c_margen_cerca", &P.ex_a6c_watch_margin, 0, 0.4}, {"carrera_fraccion_galope", &P.race_gallop_fraction, 0.5, 1}};
          for (const auto& d : xl) {
            if (!x.has(d.k)) continue;
            const json::Value& y = x[d.k];
            if (y.type != json::Value::NUM || !(y.n >= d.lo && y.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: planificador.explicacion.") + d.k; return false; }
            *d.p = y.n;
          }
          if (x.has("tope")) {
            std::string t = x["tope"].str();
            if (t != "ALTA" && t != "MEDIA" && t != "BAJA") { if (err) *err = "planificador.explicacion.tope debe ser ALTA, MEDIA o BAJA"; return false; }
            P.ex_cap = t;
          }
          if (P.ex_mid_weeks > P.ex_high_weeks || P.ex_high_weeks > P.ex_weeks_window || P.ex_mid_coverage > P.ex_high_coverage) {
            if (err) *err = "planificador.explicacion: semanas_media ≤ semanas_alta ≤ semanas y cobertura_media ≤ cobertura_alta"; return false;
          }
        } else { if (err) *err = "planificador.explicacion debe ser true/false o un objeto"; return false; }
      }
    } else { if (err) *err = "«planificador» debe ser true/false o un objeto"; return false; }
  }
  // Prior poblacional ES1/ES3 (TRAINING 1.13.0): «prior_poblacional»: true/false o un objeto.
  if (v.has("prior_poblacional")) {
    const json::Value& k = v["prior_poblacional"];
    auto& P = c->prior;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      const D kd[] = {{"factor_tau2_jovenes", &P.young_tau2_factor, 1, 4}, {"fcmax_media", &P.hr_max_mean, 180, 260},
                      {"fcmax_de", &P.hr_max_sd, 1, 30}, {"fcmax_alta_de", &P.hr_max_high_sd, 1, 6}, {"fcmax_baja_de", &P.hr_max_low_sd, 1, 6},
                      {"percentil_bajo", &P.low_pct, 1, 49}, {"percentil_alto", &P.high_pct, 51, 99}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: prior_poblacional.") + d.k; return false; }
        *d.p = x.n;
      }
      if (k.has("dias_ventana")) {
        const json::Value& x = k["dias_ventana"];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < 7 || x.n > 730) { if (err) *err = "opción fuera de rango: prior_poblacional.dias_ventana"; return false; }
        P.window_days = (int)x.n;
      }
      if (k.has("raza")) {
        const json::Value& x = k["raza"];
        if (x.type != json::Value::STR || (x.s != "PSI" && x.s != "ARABE" && x.s != "GENERICO")) { if (err) *err = "prior_poblacional.raza debe ser PSI, ARABE o GENERICO"; return false; }
        P.breed = x.s;
      }
      // estratos: sustituyen (por estrato y métrica) o se añaden a los de por defecto
      if (k.has("estratos")) {
        const json::Value& l = k["estratos"];
        if (l.type != json::Value::ARR) { if (err) *err = "prior_poblacional.estratos debe ser una lista"; return false; }
        static const char* const valid[] = {"PSI_2", "PSI_3", "PSI_4_MAS", "ARABE_3", "ARABE_4", "ARABE_5_MAS"};
        for (const auto& e : l.a) {
          if (e.type != json::Value::OBJ) { if (err) *err = "prior_poblacional.estratos: cada estrato debe ser un objeto"; return false; }
          TrainingConfig::PriorStratum st;
          st.stratum = e["estrato"].str();
          bool okst = false; for (const char* x : valid) if (st.stratum == x) okst = true;
          if (!okst) { if (err) *err = "prior_poblacional.estratos: estrato no válido (PSI_2, PSI_3, PSI_4_MAS, ARABE_3, ARABE_4, ARABE_5_MAS)"; return false; }
          if (e.has("metrica") && e["metrica"].str() != "V200") { if (err) *err = "prior_poblacional.estratos: solo la métrica V200"; return false; }
          const json::Value& m = e["media"]; const json::Value& sd = e["de"];
          if (m.type != json::Value::NUM || !(m.n >= 4 && m.n <= 16)) { if (err) *err = "prior_poblacional.estratos: media de V200 fuera de rango (4–16 m/s)"; return false; }
          if (sd.type != json::Value::NUM || !(sd.n > 0 && sd.n <= 4)) { if (err) *err = "prior_poblacional.estratos: de fuera de rango (0–4 m/s)"; return false; }
          st.mean = m.n; st.sd = sd.n;
          st.method = e["metodo"].str();
          st.label = e.has("etiqueta") ? e["etiqueta"].str() : "I";
          st.source = e.has("fuente") ? e["fuente"].str() : "CUADRA";
          bool rep = false;
          for (auto& old : P.strata) if (old.stratum == st.stratum && old.metric == st.metric) { old = st; rep = true; }
          if (!rep) P.strata.push_back(st);
        }
      }
    } else { if (err) *err = "«prior_poblacional» debe ser true/false o un objeto"; return false; }
  }
  // Índice tendinoso y TA1/TA2 (TRAINING 1.14.0): «indice_tendinoso»: true/false o un objeto.
  if (v.has("indice_tendinoso")) {
    const json::Value& k = v["indice_tendinoso"];
    auto& T = c->tendon;
    if (k.type == json::Value::BOOL) T.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      T.enabled = k["activo"].boolean(true);
      const D kd[] = {{"fraccion_suelo_firme", &T.firm_min_fraction, 0.05, 1}, {"csa_subida_pct", &T.csa_increase_pct, 1, 50}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: indice_tendinoso.") + d.k; return false; }
        *d.p = x.n;
      }
      struct I { const char* k; int* p; int lo, hi; };
      const I ki[] = {{"edad_min_psi", &T.psi_min_age, 2, 10}, {"edad_min_arabe", &T.arabe_min_age, 2, 10}, {"edad_pico_arabe_hasta", &T.arabe_peak_to, 2, 12},
                      {"dias_suelo_firme", &T.firm_window_days, 7, 120}, {"csa_dias_min", &T.csa_min_gap_days, 7, 180}, {"csa_dias_max", &T.csa_max_gap_days, 14, 365},
                      {"csa_antiguedad_max_dias", &T.csa_max_age_days, 7, 365}, {"dias_fatiga", &T.fatigue_window_days, 1, 60},
                      {"min_evaluables", &T.min_evaluable, 1, 7}, {"presentes_alta", &T.high_count, 1, 7}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: indice_tendinoso.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (T.csa_min_gap_days > T.csa_max_gap_days) { if (err) *err = "indice_tendinoso: csa_dias_min debe ser ≤ csa_dias_max"; return false; }
      if (k.has("antecedente_tfds")) {
        const json::Value& x = k["antecedente_tfds"];
        if (x.type == json::Value::BOOL) T.prior_injury = x.b ? 1 : 0;
        else if (x.type == json::Value::NUL) T.prior_injury = -1;
        else { if (err) *err = "indice_tendinoso.antecedente_tfds debe ser true, false o null"; return false; }
      }
      if (k.has("raza")) {
        const json::Value& x = k["raza"];
        if (x.type != json::Value::STR || (x.s != "PSI" && x.s != "ARABE" && x.s != "GENERICO")) { if (err) *err = "indice_tendinoso.raza debe ser PSI, ARABE o GENERICO"; return false; }
        T.breed = x.s;
      }
      if (k.has("meses_verano")) {
        const json::Value& l = k["meses_verano"];
        if (l.type != json::Value::ARR) { if (err) *err = "indice_tendinoso.meses_verano debe ser una lista de meses (1–12)"; return false; }
        T.summer_months.clear();
        for (const auto& e : l.a) {
          if (e.type != json::Value::NUM || e.n != std::floor(e.n) || e.n < 1 || e.n > 12) { if (err) *err = "indice_tendinoso.meses_verano: mes fuera de rango (1–12)"; return false; }
          T.summer_months.push_back((int)e.n);
        }
      }
      if (k.has("ecografias_tfds")) {
        const json::Value& l = k["ecografias_tfds"];
        if (l.type != json::Value::ARR) { if (err) *err = "indice_tendinoso.ecografias_tfds debe ser una lista"; return false; }
        T.csa.clear();
        for (const auto& e : l.a) {
          TrainingConfig::TendonCsa m;
          if (e.type != json::Value::OBJ || e["fecha"].type != json::Value::STR || !training_parse_day(e["fecha"].s, &m.day)) {
            if (err) *err = "indice_tendinoso.ecografias_tfds: cada ecografía necesita «fecha» (AAAA-MM-DD)";
            return false;
          }
          const json::Value& a = e["csa_mm2"];
          if (a.type != json::Value::NUM || !(a.n >= 20 && a.n <= 400)) { if (err) *err = "indice_tendinoso.ecografias_tfds: csa_mm2 fuera de rango (20–400)"; return false; }
          m.csa_mm2 = a.n;
          m.limb = e["extremidad"].str();
          T.csa.push_back(m);
        }
      }
    } else { if (err) *err = "«indice_tendinoso» debe ser true/false o un objeto"; return false; }
  }
  // NV1 y SO1 (TRAINING 1.15.0): «persistencia»: true/false o un objeto.
  if (v.has("persistencia")) {
    const json::Value& k = v["persistencia"];
    auto& P = c->persist;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      P.so1_behaviour = k["so1_comportamiento"].boolean(true);
      struct I { const char* k; int* p; int lo, hi; };
      const I ki[] = {{"sesiones_minimas", &P.min_sessions, 2, 6}, {"dias_comportamiento", &P.behaviour_days, 3, 60},
                      {"min_comportamiento", &P.behaviour_min, 1, 10}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: persistencia.") + d.k; return false; }
        *d.p = (int)x.n;
      }
    } else { if (err) *err = "«persistencia» debe ser true/false o un objeto"; return false; }
  }
  // CC1 (TRAINING 1.19.0): «coste_cardiaco»: true/false o un objeto.
  if (v.has("coste_cardiaco")) {
    const json::Value& k = v["coste_cardiaco"];
    auto& P = c->cc;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      const D kd[] = {{"dif_velocidad_pct", &P.speed_match_pct, 0.5, 30}, {"pendiente_lpm_por_m_s", &P.hr_slope, 0, 20},
                      {"te_defecto_pct", &P.te_default_pct, 0.5, 20}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: coste_cardiaco.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 14, 730}, {"min_comparables", &P.min_baseline, 2, 30},
                      {"max_comparables", &P.max_baseline, 2, 60}, {"sesiones_recientes", &P.recent, 2, 10}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: coste_cardiaco.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (P.min_baseline > P.max_baseline) { if (err) *err = "coste_cardiaco: min_comparables no puede superar a max_comparables"; return false; }
    } else { if (err) *err = "«coste_cardiaco» debe ser true/false o un objeto"; return false; }
  }
  // FF1 (TRAINING 1.36.0): «respuesta_carga»: true/false o un objeto.
  if (v.has("respuesta_carga")) {
    const json::Value& k = v["respuesta_carga"];
    auto& P = c->ff;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      const D kd[] = {{"tau_forma_d", &P.tau_fitness_d, 5, 120}, {"tau_fatiga_d", &P.tau_fatigue_d, 1, 30},
                      {"r_max", &P.max_corr, 0.5, 0.999}, {"min_fraccion_trimp", &P.min_trimp_fraction, 0, 1}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: respuesta_carga.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ajuste", &P.fit_days, 28, 1095}, {"dias_carga", &P.load_days, 28, 1095}, {"min_v200", &P.min_points, 4, 100},
                      {"min_dias", &P.min_span_days, 0, 365}, {"horizonte_dias", &P.horizon_days, 1, 60}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: respuesta_carga.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (k.has("fuente")) {
        std::string f = k["fuente"].str();
        if (f != "AUTO" && f != "TRIMP" && f != "EXTERNA") { if (err) *err = "respuesta_carga.fuente debe ser AUTO, TRIMP o EXTERNA"; return false; }
        P.load_source = f;
      }
      if (!(P.tau_fatigue_d < P.tau_fitness_d)) { if (err) *err = "respuesta_carga: tau_fatiga_d debe ser menor que tau_forma_d"; return false; }
      // FF2 (TRAINING 1.37.0): «tau_propias»: true/false o un objeto.
      if (k.has("tau_propias")) {
        const json::Value& u = k["tau_propias"];
        if (u.type == json::Value::BOOL) P.own_tau = u.b;
        else if (u.type == json::Value::OBJ) {
          P.own_tau = u["activo"].boolean(true);
          P.apply_own_tau = u["aplicar"].boolean(P.apply_own_tau);
          const D ud[] = {{"tau_forma_min_d", &P.tau1_min_d, 2, 365}, {"tau_forma_max_d", &P.tau1_max_d, 2, 365}, {"paso_forma_d", &P.tau1_step_d, 0.5, 60},
                          {"tau_fatiga_min_d", &P.tau2_min_d, 0.5, 120}, {"tau_fatiga_max_d", &P.tau2_max_d, 0.5, 120}, {"paso_fatiga_d", &P.tau2_step_d, 0.25, 30},
                          {"mejora_minima_pct", &P.min_improvement_pct, 0, 90}, {"zona_pct", &P.near_pct, 0, 100}};
          for (const auto& d : ud) {
            if (!u.has(d.k)) continue;
            const json::Value& x = u[d.k];
            if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: respuesta_carga.tau_propias.") + d.k; return false; }
            *d.p = x.n;
          }
          if (u.has("min_v200")) {
            const json::Value& x = u["min_v200"];
            if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < 8 || x.n > 200) { if (err) *err = "opción fuera de rango: respuesta_carga.tau_propias.min_v200"; return false; }
            P.own_min_points = (int)x.n;
          }
          if (!(P.tau1_min_d < P.tau1_max_d) || !(P.tau2_min_d < P.tau2_max_d)) { if (err) *err = "respuesta_carga.tau_propias: cada mínimo debe ser menor que su máximo"; return false; }
          double combos = (std::floor((P.tau1_max_d - P.tau1_min_d) / P.tau1_step_d) + 1) * (std::floor((P.tau2_max_d - P.tau2_min_d) / P.tau2_step_d) + 1);
          if (combos > 2000) { if (err) *err = "respuesta_carga.tau_propias: la rejilla supera 2000 parejas"; return false; }
        } else { if (err) *err = "«respuesta_carga.tau_propias» debe ser true/false o un objeto"; return false; }
      }
    } else { if (err) *err = "«respuesta_carga» debe ser true/false o un objeto"; return false; }
  }
  // ZT2 (TRAINING 1.24.0): «zancada_tendencia»: true/false o un objeto.
  if (v.has("zancada_tendencia")) {
    const json::Value& k = v["zancada_tendencia"];
    auto& P = c->zt;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      const D kd[] = {{"dif_velocidad_pct", &P.speed_match_pct, 1, 30}, {"pendiente_galope_m_por_m_s", &P.slope_gallop, 0, 1.5},
                      {"pendiente_trote_m_por_m_s", &P.slope_trot, 0, 1.5}, {"min_de_v_pendiente_propia_m_s", &P.min_own_sd_v, 0.1, 5},
                      {"te_defecto_pct", &P.te_default_pct, 0.5, 20}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: zancada_tendencia.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 14, 730}, {"min_comparables", &P.min_baseline, 2, 30},
                      {"max_comparables", &P.max_baseline, 2, 60}, {"sesiones_recientes", &P.recent, 2, 10},
                      {"min_tramos", &P.min_segments, 1, 50}, {"min_sesiones_pendiente_propia", &P.min_own, 4, 100}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: zancada_tendencia.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (P.min_baseline > P.max_baseline) { if (err) *err = "zancada_tendencia: min_comparables no puede superar a max_comparables"; return false; }
    } else { if (err) *err = "«zancada_tendencia» debe ser true/false o un objeto"; return false; }
  }
  // ZF2 (TRAINING 1.27.0): «cadencia_osea»: true/false o un objeto.
  if (v.has("cadencia_osea")) {
    const json::Value& k = v["cadencia_osea"];
    auto& P = c->zf;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      P.apply_official = k["indice_oficial"].boolean(true);             // ZF2 en el índice óseo oficial (22/12/2026)
      const D kd[] = {{"aviso_pct", &P.note_pct, 1, 30}, {"dispersion_max_pct", &P.max_spread_pct, 1, 50}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: cadencia_osea.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 14, 730}, {"min_sesiones", &P.min_sessions, 2, 30}, {"max_sesiones", &P.max_sessions, 2, 60}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: cadencia_osea.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (P.min_sessions > P.max_sessions) { if (err) *err = "cadencia_osea: min_sesiones no puede superar a max_sesiones"; return false; }
    } else { if (err) *err = "«cadencia_osea» debe ser true/false o un objeto"; return false; }
  }
  // OB2–OB3 (TRAINING 1.28.0): «modelo_oseo_b»: true/false o un objeto.
  if (v.has("modelo_oseo_b")) {
    const json::Value& k = v["modelo_oseo_b"];
    auto& P = c->ob;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      P.apply_status = k["estado"].boolean(true);                       // OB2 en el estado (22/12/2026)
      const D kd[] = {{"sigma0_mpa", &P.model.sigma0_mpa, 100, 180}, {"sigma_max_mpa", &P.model.sigma_max_mpa, 54, 110}, {"sigma_reposo_mpa", &P.model.sigma_rest_mpa, 5, 60},
                      {"margen_equilibrio", &P.balance_margin, 0, 0.9}, {"margen_arranque", &P.start_margin, 0.01, 1}, {"fraccion_osea_inicial", &P.start_f, 0.4, 0.98},
                      {"indice_inicial", &P.start_damage, 0, 2}, {"canter_m_dia", &P.canter_m, 0, 10000}, {"canter_m_s", &P.canter_speed, 4, 14}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: modelo_oseo_b.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 28, 1825}, {"dias_estimulo", &P.stim_days, 1, 28}, {"dias_tendencia", &P.trend_days, 7, 90},
                      {"max_semanas", &P.max_weeks, 1, 104}, {"pasos_dia", &P.model.steps_per_day, 1, 100}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: modelo_oseo_b.") + d.k; return false; }
        *d.p = (int)x.n;
      }
    } else { if (err) *err = "«modelo_oseo_b» debe ser true/false o un objeto"; return false; }
  }
  // SAT2 (TRAINING 1.33.0): «saturacion_cincha»: true/false o un objeto.
  if (v.has("saturacion_cincha")) {
    const json::Value& k = v["saturacion_cincha"];
    auto& P = c->sat2;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      const D kd[] = {{"v_rapida_m_s", &P.v_fast_m_s, 8, 20}, {"frac_frecuente", &P.frequent_frac, 0.05, 1}, {"limite_tramo_pct", &P.run_limit_pct, 0, 10}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: saturacion_cincha.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 7, 730}, {"min_rapidas", &P.min_fast, 1, 30}, {"max_serie", &P.max_series, 1, 200}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: saturacion_cincha.") + d.k; return false; }
        *d.p = (int)x.n;
      }
    } else { if (err) *err = "«saturacion_cincha» debe ser true/false o un objeto"; return false; }
  }
  // SY1 (TRAINING 1.34.0): «simetria_tendencia»: true/false o un objeto.
  if (v.has("simetria_tendencia")) {
    const json::Value& k = v["simetria_tendencia"];
    auto& P = c->sy1;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      P.same_surface = k["misma_superficie"].boolean(P.same_surface);
      P.skip_first = k["excluir_primera"].boolean(P.skip_first);
      const D kd[] = {{"k", &P.k, 1, 5}, {"suelo_amplitud", &P.amp_floor, 0, 1}, {"suelo_temporal", &P.timing_floor, 0, 0.5}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: simetria_tendencia.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 7, 730}, {"dias_ultima", &P.last_max_days, 1, 120}, {"min_ventanas", &P.min_windows, 1, 100},
                      {"min_comparables", &P.min_comparables, 2, 30}, {"max_comparables", &P.max_comparables, 2, 60},
                      {"persistencia_de", &P.persist_of, 1, 10}, {"persistencia_min", &P.persist_min, 1, 10}, {"max_serie", &P.max_series, 1, 200}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: simetria_tendencia.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (P.max_comparables < P.min_comparables) { if (err) *err = "simetria_tendencia: max_comparables < min_comparables"; return false; }
      if (P.persist_min > P.persist_of) { if (err) *err = "simetria_tendencia: persistencia_min > persistencia_de"; return false; }
    } else { if (err) *err = "«simetria_tendencia» debe ser true/false o un objeto"; return false; }
  }
  // PA2 (TRAINING 1.25.0): «perfil_aceleracion_tendencia»: true/false o un objeto.
  if (v.has("perfil_aceleracion_tendencia")) {
    const json::Value& k = v["perfil_aceleracion_tendencia"];
    auto& P = c->pa;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      const D kd[] = {{"dif_vmax_pct", &P.vmax_match_pct, 1, 50}, {"te_defecto_pct", &P.te_default_pct, 0.5, 30}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: perfil_aceleracion_tendencia.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 14, 730}, {"min_comparables", &P.min_baseline, 2, 30}, {"max_comparables", &P.max_baseline, 2, 60}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: perfil_aceleracion_tendencia.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (P.min_baseline > P.max_baseline) { if (err) *err = "perfil_aceleracion_tendencia: min_comparables no puede superar a max_comparables"; return false; }
    } else { if (err) *err = "«perfil_aceleracion_tendencia» debe ser true/false o un objeto"; return false; }
  }
  // VD2 (TRAINING 1.38.0): «velocidad_critica»: true/false o un objeto.
  if (v.has("velocidad_critica")) {
    const json::Value& k = v["velocidad_critica"];
    auto& P = c->vd;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activa"].boolean(true);
      const D kd[] = {{"ajuste_min_s", &P.fit_min_s, 5, 1800}, {"ajuste_max_s", &P.fit_max_s, 10, 3600}, {"r2_min", &P.r2_min, 0, 1},
                      {"v_min_m_s", &P.min_speed_m_s, 0, 20}, {"cambio_pct", &P.change_pct, 0.5, 50}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: velocidad_critica.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 7, 365}, {"min_puntos", &P.min_points, 2, 30}, {"dias_marcas", &P.marks_days, 1, 365}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: velocidad_critica.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (!(P.fit_min_s < P.fit_max_s)) { if (err) *err = "velocidad_critica: ajuste_min_s debe ser menor que ajuste_max_s"; return false; }
      // VD3 (TRAINING 1.39.0): uso de la D′ y distancias modeladas
      if (k.has("uso_d_prima")) {
        if (k["uso_d_prima"].type != json::Value::BOOL) { if (err) *err = "velocidad_critica.uso_d_prima debe ser true/false"; return false; }
        P.d_use_enabled = k["uso_d_prima"].b;
      }
      const D ku[] = {{"corte_moderado_pct", &P.d_use_moderate_pct, 0, 200}, {"corte_fuerte_pct", &P.d_use_strong_pct, 0, 200}, {"corte_maximo_pct", &P.d_use_max_pct, 0, 200},
                      {"v_max_modelada_m_s", &P.model_v_max_m_s, 10, 30}};
      for (const auto& d : ku) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: velocidad_critica.") + d.k; return false; }
        *d.p = x.n;
      }
      if (!(P.d_use_moderate_pct < P.d_use_strong_pct && P.d_use_strong_pct < P.d_use_max_pct)) {
        if (err) *err = "velocidad_critica: corte_moderado_pct < corte_fuerte_pct < corte_maximo_pct"; return false;
      }
      if (k.has("dias_fuertes")) {
        const json::Value& x = k["dias_fuertes"];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < 1 || x.n > 60) { if (err) *err = "opción fuera de rango: velocidad_critica.dias_fuertes"; return false; }
        P.strong_days = (int)x.n;
      }
      if (k.has("distancias_m")) {
        const json::Value& a = k["distancias_m"];
        if (a.type != json::Value::ARR || a.a.size() > 20) { if (err) *err = "velocidad_critica.distancias_m debe ser una lista de hasta 20 distancias"; return false; }
        std::vector<double> ds;
        for (const auto& x : a.a) {
          if (x.type != json::Value::NUM || !(x.n >= 50 && x.n <= 10000)) { if (err) *err = "opción fuera de rango: velocidad_critica.distancias_m (50–10000 m)"; return false; }
          ds.push_back(x.n);
        }
        P.distances_m = ds;
      }
    } else { if (err) *err = "«velocidad_critica» debe ser true/false o un objeto"; return false; }
  }
  // EC1 (TRAINING 1.21.0): «ectopia_tendencia»: true/false o un objeto.
  if (v.has("ectopia_tendencia")) {
    const json::Value& k = v["ectopia_tendencia"];
    auto& P = c->ect;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      const D kd[] = {{"p_valor", &P.p_value, 1e-6, 0.2}, {"candidatos_previos", &P.prior_candidates, 0, 5}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: ectopia_tendencia.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 14, 730}, {"min_linea_base", &P.min_baseline, 2, 30},
                      {"max_linea_base", &P.max_baseline, 2, 60}, {"sesiones_recientes", &P.recent, 1, 10},
                      {"min_repetidas", &P.min_repeated, 1, 10}, {"min_latidos", &P.min_beats, 10, 100000},
                      {"min_candidatos", &P.min_candidates, 1, 1000}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: ectopia_tendencia.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (P.min_baseline > P.max_baseline) { if (err) *err = "ectopia_tendencia: min_linea_base no puede superar a max_linea_base"; return false; }
      if (P.min_repeated > P.recent) { if (err) *err = "ectopia_tendencia: min_repetidas no puede superar a sesiones_recientes"; return false; }
    } else { if (err) *err = "«ectopia_tendencia» debe ser true/false o un objeto"; return false; }
  }
  // TC5 y PC4 (TRAINING 1.20.0): «coeficientes_propios»: true/false o un objeto.
  if (v.has("coeficientes_propios")) {
    const json::Value& k = v["coeficientes_propios"];
    auto& P = c->coef;
    if (k.type == json::Value::BOOL) P.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      P.enabled = k["activo"].boolean(true);
      if (k.has("tendencia_temporal")) {
        if (k["tendencia_temporal"].type != json::Value::BOOL) { if (err) *err = "coeficientes_propios.tendencia_temporal debe ser true/false"; return false; }
        P.time_trend = k["tendencia_temporal"].b;
      }
      if (k.has("covariable")) {
        std::string cv = k["covariable"].str();
        if (cv != "TEMPERATURA" && cv != "WBGT") { if (err) *err = "coeficientes_propios.covariable debe ser TEMPERATURA o WBGT"; return false; }
        P.wbgt = cv == "WBGT";
      }
      const D kd[] = {{"rango_temperatura_c", &P.temp_range_c, 2, 30}, {"rango_peso_kg", &P.weight_range_kg, 1, 30},
                      {"temperatura_ref_c", &P.ref_temp_c, -10, 45}, {"colinealidad_r", &P.collinear_r, 0.3, 1}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: coeficientes_propios.") + d.k; return false; }
        *d.p = x.n;
      }
      const I ki[] = {{"dias_ventana", &P.window_days, 30, 1095}, {"min_sesiones", &P.min_sessions, 4, 60},
                      {"min_por_extremo", &P.min_per_end, 2, 20}, {"min_sesiones_jinete", &P.rider_min_sessions, 2, 30}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: coeficientes_propios.") + d.k; return false; }
        *d.p = (int)x.n;
      }
    } else { if (err) *err = "«coeficientes_propios» debe ser true/false o un objeto"; return false; }
  }
  // ML1 (TRAINING 1.18.0): «mano_galope»: true/false o un objeto.
  if (v.has("mano_galope")) {
    const json::Value& k = v["mano_galope"];
    auto& L = c->lead;
    if (k.type == json::Value::BOOL) L.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      L.enabled = k["activo"].boolean(true);
      L.only_fixed_sign = k["solo_signo_fijo"].boolean(true);
      struct I { const char* k; int* p; int lo, hi; };
      const I ki[] = {{"dias_ventana", &L.window_days, 14, 730}, {"zancadas_curva_min", &L.min_curve_strides, 4, 500},
                      {"comparables_min", &L.min_comparables, 2, 20}, {"sesiones_signo_min", &L.sign_min_sessions, 2, 20}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: mano_galope.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      struct D { const char* k; double* p; double lo, hi; };
      const D kd[] = {{"cambio_pp", &L.delta_pp, 1, 50}, {"consistencia_signo_min", &L.sign_min_consistency, 0.5, 1}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { if (err) *err = std::string("opción fuera de rango: mano_galope.") + d.k; return false; }
        *d.p = x.n;
      }
    } else { if (err) *err = "«mano_galope» debe ser true/false o un objeto"; return false; }
  }
  // GO2–GO4 (TRAINING 1.17.0): «going»: true/false o un objeto.
  if (v.has("going")) {
    const json::Value& k = v["going"];
    auto& G = c->going;
    if (k.type == json::Value::BOOL) G.enabled = k.b;
    else if (k.type == json::Value::OBJ) {
      G.enabled = k["activo"].boolean(true);
      G.prior_turf = k["prior_cesped"].boolean(G.prior_turf);
      G.official_in_comparables = k["oficial_en_comparables"].boolean(G.official_in_comparables);
      struct I { const char* k; int* p; int lo, hi; };
      const I ki[] = {{"dias_ventana", &G.window_days, 14, 730}, {"min_propias", &G.min_own, 3, 100}, {"min_niveles", &G.min_levels, 2, 6},
                      {"dias_firme", &G.go4_days, 7, 120}, {"min_comparables_firme", &G.go4_min_comparables, 1, 50}};
      for (const auto& d : ki) {
        if (!k.has(d.k)) continue;
        const json::Value& x = k[d.k];
        if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < d.lo || x.n > d.hi) { if (err) *err = std::string("opción fuera de rango: going.") + d.k; return false; }
        *d.p = (int)x.n;
      }
      if (k.has("prior_zancadas_200m")) {
        const json::Value& m = k["prior_zancadas_200m"];
        if (m.type != json::Value::OBJ) { if (err) *err = "going.prior_zancadas_200m debe ser un objeto {FIRME: …, PESADO: …}"; return false; }
        const char* names[6] = {"FIRME", "BUENO_FIRME", "BUENO", "BUENO_BLANDO", "BLANDO", "PESADO"};
        for (int i = 0; i < 6; i++) {
          if (!m.has(names[i])) continue;
          const json::Value& x = m[names[i]];
          if (x.type != json::Value::NUM || !(x.n >= -2 && x.n <= 5)) { if (err) *err = std::string("opción fuera de rango: going.prior_zancadas_200m.") + names[i]; return false; }
          G.prior_strides_200m[i] = x.n;
        }
      }
      if (k.has("superficies_prior")) {
        const json::Value& l = k["superficies_prior"];
        if (l.type != json::Value::ARR) { if (err) *err = "going.superficies_prior debe ser una lista"; return false; }
        G.prior_surfaces.clear();
        for (const auto& e : l.a) {
          if (e.type != json::Value::STR || e.s.empty()) { if (err) *err = "going.superficies_prior: cada superficie debe ser un texto"; return false; }
          G.prior_surfaces.push_back(upper_ascii(e.s));
        }
      }
    } else { if (err) *err = "«going» debe ser true/false o un objeto"; return false; }
  }
  // Edad del caballo (planificador, DM1–DM4): «fecha_nacimiento» (AAAA-MM-DD) o «edad_anos» (edad de carreras).
  if (v.has("fecha_nacimiento")) {
    long d = 0;
    if (v["fecha_nacimiento"].type != json::Value::STR || !training_parse_day(v["fecha_nacimiento"].s, &d)) { if (err) *err = "«fecha_nacimiento» no válida"; return false; }
    c->planner.birth_day = d; c->planner.has_birth = true;
  }
  if (v.has("edad_anos")) {
    const json::Value& x = v["edad_anos"];
    if (x.type != json::Value::NUM || x.n != std::floor(x.n) || x.n < 1 || x.n > 30) { if (err) *err = "opción fuera de rango: edad_anos"; return false; }
    c->planner.age_years = (int)x.n;
  }
  // A4: fechas de carrera previstas del caballo (lista de AAAA-MM-DD), en la raíz de las opciones.
  if (v.has("carreras_previstas")) {
    const json::Value& l = v["carreras_previstas"];
    if (l.type != json::Value::ARR) { if (err) *err = "«carreras_previstas» debe ser una lista de fechas"; return false; }
    // EX7 (TRAINING 1.30.0): cada elemento es "AAAA-MM-DD" o {"fecha":"AAAA-MM-DD","distancia_m":1600}
    c->planner.race_distance_m.clear();
    for (const auto& e : l.a) {
      long d = 0;
      if (e.type == json::Value::OBJ) {
        if (e["fecha"].type != json::Value::STR || !training_parse_day(e["fecha"].s, &d)) { if (err) *err = "fecha de «carreras_previstas» no válida"; return false; }
        if (e.has("distancia_m") && !e["distancia_m"].is_null()) {
          const json::Value& m = e["distancia_m"];
          if (m.type != json::Value::NUM || !(m.n >= 400 && m.n <= 7000)) { if (err) *err = "«carreras_previstas»: distancia_m fuera de rango (400–7000)"; return false; }
          bool dup = false;
          for (auto& r : c->planner.race_distance_m) if (r.first == d) { r.second = m.n; dup = true; }
          if (!dup) c->planner.race_distance_m.push_back({d, m.n});
        }
      } else if (e.type != json::Value::STR || !training_parse_day(e.s, &d)) { if (err) *err = "fecha de «carreras_previstas» no válida"; return false; }
      c->kb.planned_race_days.push_back(d);
    }
    std::sort(c->kb.planned_race_days.begin(), c->kb.planned_race_days.end());
    c->kb.planned_race_days.erase(std::unique(c->kb.planned_race_days.begin(), c->kb.planned_race_days.end()), c->kb.planned_race_days.end());
  }
  if (c->acute_days >= c->chronic_days) { if (err) *err = "dias_aguda debe ser menor que dias_cronica"; return false; }
  if (c->z_watch >= c->z_review) { if (err) *err = "z_vigilar debe ser menor que z_revisar"; return false; }
  if (c->acwr_low >= c->acwr_high) { if (err) *err = "acwr_bajo debe ser menor que acwr_alto"; return false; }
  return true;
}

// ------------------------------------------------------------------ analysis
namespace {

double external_load(const SessionSummary& s, const TrainingConfig& c) {
  return s.gait[0].duration_s / 60.0 * c.factor_walk + s.gait[1].duration_s / 60.0 * c.factor_trot +
         s.gait[2].duration_s / 60.0 * c.factor_canter + s.high_speed_m / 100.0 * c.factor_high_speed;
}

struct Baseline { double med = kNaN, mad = kNaN; int n = 0; };
Baseline baseline_of(const std::vector<double>& vals) {
  Baseline b; b.n = (int)vals.size();
  if (vals.empty()) return b;
  b.med = median(vals);
  std::vector<double> dev; dev.reserve(vals.size());
  for (double x : vals) dev.push_back(std::fabs(x - b.med));
  b.mad = median(dev);
  return b;
}

// Secondary load (sRPE, girth VeDBA): only when every session of the chronic window has it.
struct Series2 { std::map<long, double> load; std::map<long, int> missing; };

// Load windows at day d. loads: day -> load; first_day: first day of the history.
void windows_at(long d, const std::map<long, double>& loads, const Series2& rpe, const Series2& imu, long first_day,
                const TrainingConfig& c, SessionLoad* L, std::vector<std::string>* notes) {
  double acute = 0, chronic = 0;
  std::vector<double> week;
  for (long k = d - c.chronic_days + 1; k <= d; k++) {
    auto it = loads.find(k);
    double l = it == loads.end() ? 0 : it->second;
    chronic += l;
    if (k > d - c.acute_days) { acute += l; week.push_back(l); }
  }
  double weeks = c.chronic_days / 7.0, acute_weeks = c.acute_days / 7.0;
  L->acute = acute;
  L->chronic_weekly = chronic / weeks;
  bool covered = first_day <= d - c.chronic_days + 1;
  if (covered && L->chronic_weekly > 0) L->acwr = (acute / acute_weeks) / L->chronic_weekly;
  else if (notes && !covered) notes->push_back("historia menor de " + std::to_string(c.chronic_days) + " días: sin ACWR");
  auto second = [&](const Series2& S, double* a_out, double* c_out, double* r_out) {
    double a = 0, ch = 0; int miss = 0;
    for (long k = d - c.chronic_days + 1; k <= d; k++) {
      auto it = S.load.find(k); double l = it == S.load.end() ? 0 : it->second;
      ch += l; if (k > d - c.acute_days) a += l;
      auto im = S.missing.find(k); if (im != S.missing.end()) miss += im->second;
    }
    if (miss == 0 && ch > 0) {
      *a_out = a; *c_out = ch / weeks;
      if (covered && *c_out > 0) *r_out = (a / acute_weeks) / *c_out;
    }
  };
  second(rpe, &L->acute_srpe, &L->chronic_weekly_srpe, &L->acwr_srpe);
  second(imu, &L->acute_imu, &L->chronic_weekly_imu, &L->acwr_imu);
  // Foster monotony over the acute window (days without training count as 0).
  double mean = 0; for (double x : week) mean += x; mean /= week.size();
  double var = 0; for (double x : week) var += (x - mean) * (x - mean); var /= week.size();
  double sd = std::sqrt(var);
  if (sd > 1e-9 && mean > 0) { L->monotony = mean / sd; L->strain = acute * L->monotony; }
}

void load_flags(const SessionLoad& L, const TrainingConfig& c, std::string* level, std::vector<std::string>* reasons) {
  char b[200];
  if (!std::isnan(L.acwr) && L.acwr > c.acwr_high) {
    snprintf(b, sizeof(b), "carga de los últimos %d días %.2f veces la habitual (ACWR > %.2f): subida brusca", c.acute_days, L.acwr, c.acwr_high);
    raise(level, "VIGILAR"); reasons->push_back(b);
  }
  if (!std::isnan(L.acwr_srpe) && L.acwr_srpe > c.acwr_high) {
    snprintf(b, sizeof(b), "carga percibida (sRPE) %.2f veces la habitual", L.acwr_srpe);
    raise(level, "VIGILAR"); reasons->push_back(b);
  }
  if (!std::isnan(L.acwr_imu) && L.acwr_imu > c.acwr_high) {
    snprintf(b, sizeof(b), "carga de la cincha (VeDBA) %.2f veces la habitual", L.acwr_imu);
    raise(level, "VIGILAR"); reasons->push_back(b);
  }
  if (!std::isnan(L.monotony) && L.monotony > c.monotony_high) {
    snprintf(b, sizeof(b), "entrenamientos muy parecidos día tras día (monotonía %.2f > %.2f)", L.monotony, c.monotony_high);
    raise(level, "VIGILAR"); reasons->push_back(b);
  }
}

double theil_sen(const std::vector<std::pair<double, double>>& xy, double* lo, double* hi) {
  std::vector<double> slopes;
  for (size_t i = 0; i < xy.size(); i++)
    for (size_t j = i + 1; j < xy.size(); j++) {
      double dx = xy[j].first - xy[i].first;
      if (std::fabs(dx) > 1e-9) slopes.push_back((xy[j].second - xy[i].second) / dx);
    }
  if (slopes.empty()) { *lo = *hi = kNaN; return kNaN; }
  *lo = percentile(slopes, 0.10); *hi = percentile(slopes, 0.90);
  return median(slopes);
}


// CG1–CG3 (KB 1.30.0): carga interna (TRIMP) y externa (metros de trabajo rápido) solo descriptivas.
bool cg_fast_session(const SessionSummary& s, const KbRuleConfig& kc) {
  return s.race.present && ((std::isfinite(s.race.kb_gallop_m) && s.race.kb_gallop_m >= kc.gallop_session_min_m) || s.race.fast_efforts > 0);
}
double cg_session_trimp(const SessionSummary& s, const KbTrimpConfig& T) {
  const CardioSummary& C = s.cardio;
  if (!C.present || C.quality == "NO_UTILIZABLE") return kNaN;
  if (!std::isfinite(C.trimp_coverage_pct) || C.trimp_coverage_pct < 100.0 * T.min_coverage) return kNaN;
  if (C.hr_hist.empty()) return C.trimp;
  std::vector<double> h(KB_HR_BINS, 0.0);
  for (const auto& b : C.hr_hist) {
    int k = (int)std::floor(b.first / KB_HR_BIN_BPM + 1e-9);
    if (k >= 0 && k < KB_HR_BINS) h[k] += b.second;
  }
  return kb_trimp_from_histogram(h, T).trimp;
}
struct CgDaily { std::map<long, double> v; std::map<long, int> with, missing; };
void cg_series(const CgDaily& D, long d, long first_day, const TrainingConfig& c, CgSeries* S) {
  const auto& g = c.cg;
  auto val = [&](long k) { auto it = D.v.find(k); return it == D.v.end() ? 0.0 : it->second; };
  auto cnt = [](const std::map<long, int>& m, long k) { auto it = m.find(k); return it == m.end() ? 0 : it->second; };
  int with_long = 0, miss_long = 0, with_short = 0, with_sum = 0;
  double ss = 0, sl = 0;
  for (long k = d - g.window_long_days + 1; k <= d; k++) { if (cnt(D.with, k)) { sl += val(k); with_sum++; } }
  for (long k = d - g.window_short_days + 1; k <= d; k++) { if (cnt(D.with, k)) { ss += val(k); with_short++; } }
  for (long k = d - g.ewma_chronic_days + 1; k <= d; k++) { with_long += cnt(D.with, k); miss_long += cnt(D.missing, k); }
  S->sessions_long = with_long; S->missing_long = miss_long;
  if (cnt(D.with, d)) S->session = val(d);
  bool any = false; for (const auto& kv : D.with) if (kv.first <= d && kv.second) { any = true; break; }
  if (!any) { S->reason = "sin datos"; return; }
  S->sum_short = with_short ? ss : 0.0;   // días sin sesión = 0 (ya hay datos antes)
  S->sum_long = with_sum ? sl : 0.0;
  std::vector<double> daily;
  for (long k = first_day; k <= d; k++) daily.push_back(val(k));
  kb_ewma(daily, g.ewma_acute_days, g.ewma_chronic_days, &S->ewma_acute, &S->ewma_chronic);
  std::vector<double> w;
  for (long k = d - 6; k <= d; k++) w.push_back(k >= first_day ? val(k) : 0.0);
  if (first_day <= d - 6) kb_foster(w, &S->monotony, &S->strain);
  int tot = with_long + miss_long;
  char b[160];
  if (first_day > d - g.ewma_chronic_days + 1) { snprintf(b, sizeof(b), "historia menor de %d días", g.ewma_chronic_days); S->reason = b; }
  else if (tot == 0) S->reason = "sin sesiones en la ventana crónica";
  else if (miss_long > g.max_missing_fraction * tot) { snprintf(b, sizeof(b), "faltan datos en %d de %d sesiones de la ventana crónica", miss_long, tot); S->reason = b; }
  else if (!(S->ewma_chronic > 1e-9)) S->reason = "carga crónica nula";
  else S->ratio = S->ewma_acute / S->ewma_chronic;
}

CgStatus cg_evaluate(const std::vector<SessionSummary>& ok, long d, long first_day, const TrainingConfig& c, std::vector<double>* per_session) {
  CgStatus st;
  KbTrimpConfig T = c.cg.trimp;
  st.hr_rest = T.hr_rest; st.hr_rest_origin = T.hr_rest_own ? "CABALLO" : "POR_DEFECTO";
  if (T.hr_max_own) st.hr_max_origin = "CABALLO";
  else {
    // FM1: FC máxima propia = máximo de la FC pico de ≥ N trabajos rápidos con ECG utilizable [I]
    double mx = kNaN; int n = 0;
    for (const auto& s : ok) {
      if (s.day > d || !s.cardio.present || !std::isfinite(s.cardio.hr_peak)) continue;
      if (s.cardio.quality != "BUENA" && s.cardio.quality != "UTILIZABLE") continue;
      if (!cg_fast_session(s, c.kb)) continue;
      n++; if (std::isnan(mx) || s.cardio.hr_peak > mx) mx = s.cardio.hr_peak;
    }
    st.hr_max_sessions = n;
    if (n >= c.cg.hr_max_min_sessions && mx > T.hr_rest + 50) { T.hr_max = mx; T.hr_max_own = true; st.hr_max_origin = "PROPIA_HISTORIA"; }
    else st.hr_max_origin = "POR_DEFECTO";
  }
  st.hr_max = T.hr_max;
  {  // CG1-FB (TRAINING 1.32.0): FC de reposo propia desde la FC basal en pista de las sesiones con ECG utilizable [I]
    std::vector<double> v;
    for (const auto& s : ok) {
      if (s.day > d || d - s.day > c.cg.basal_days || !s.cardio.present || !std::isfinite(s.cardio.hr_basal)) continue;
      if (s.cardio.quality != "BUENA" && s.cardio.quality != "UTILIZABLE") continue;
      v.push_back(s.cardio.hr_basal); st.hr_basal_last = s.cardio.hr_basal;
    }
    st.hr_basal_sessions = (int)v.size();
    if ((int)v.size() >= c.cg.basal_min_sessions) {
      std::sort(v.begin(), v.end());
      size_t n = v.size();
      st.hr_basal = n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
      double rest = std::min(60.0, std::max(20.0, st.hr_basal));
      if (c.cg.use_basal_rest && !T.hr_rest_own && T.hr_max > rest + 50) {
        T.hr_rest = rest; st.hr_rest = rest; st.hr_rest_origin = "PROPIA_BASAL_PISTA"; st.hr_basal_applied = true;
      }
    }
  }
  CgDaily in, ex;
  CgDaily band[KB_CG_BANDS];
  if (per_session) per_session->clear();
  for (const auto& s : ok) {
    double t = cg_session_trimp(s, T);
    if (per_session) per_session->push_back(s.day <= d ? t : kNaN);
    if (s.day > d) continue;
    if (std::isfinite(t)) { in.v[s.day] += t; in.with[s.day]++; } else in.missing[s.day]++;
    if (s.race.present && std::isfinite(s.race.kb_hs_m)) {
      ex.v[s.day] += s.race.kb_hs_m; ex.with[s.day]++;
      for (int k = 0; k < KB_CG_BANDS; k++) if (std::isfinite(s.race.kb_cg_band_m[k])) { band[k].v[s.day] += s.race.kb_cg_band_m[k]; band[k].with[s.day]++; }
      if (st.scale.empty()) st.scale = s.race.kb_cg_scale;
    } else ex.missing[s.day]++;
  }
  cg_series(in, d, first_day, c, &st.internal);
  cg_series(ex, d, first_day, c, &st.external);
  for (int k = 0; k < KB_CG_BANDS; k++) {
    CgSeries b; cg_series(band[k], d, first_day, c, &b);
    st.band_short_m[k] = b.sum_short; st.band_long_m[k] = b.sum_long;
  }
  st.available = !in.with.empty() || !ex.with.empty();
  for (long k = d - c.cg.ewma_chronic_days + 1; k <= d; k++) {
    if (k < first_day) continue;
    auto f = [&](const CgDaily& D) {
      auto w = D.with.find(k); auto m = D.missing.find(k);
      if (w != D.with.end()) return D.v.at(k);
      return m != D.missing.end() ? kNaN : 0.0;
    };
    st.daily.push_back({k, {f(ex), f(in)}});
  }
  char b[260];
  if (st.hr_max_origin == "POR_DEFECTO")
    { snprintf(b, sizeof(b), "FC máxima por defecto (%.0f lpm, no propia; FM1): el TRIMP solo es comparable dentro del mismo caballo", st.hr_max); st.notes.push_back(b); }
  if (st.hr_rest_origin == "POR_DEFECTO")
    { snprintf(b, sizeof(b), "FC de reposo por defecto (%.0f lpm, no propia)", st.hr_rest); st.notes.push_back(b); }
  if (std::isfinite(st.hr_basal) && !st.hr_basal_applied)   // CG1-FB
    { snprintf(b, sizeof(b), "FC basal en pista propia %.0f lpm (mediana de %d sesiones, parado y con montura): informada, no aplicada al TRIMP; sin calibrar",
               st.hr_basal, st.hr_basal_sessions); st.notes.push_back(b); }
  else if (st.hr_basal_applied)
    { snprintf(b, sizeof(b), "TRIMP con la FC basal en pista propia como FC de reposo (%.0f lpm, %d sesiones): incluye la excitación previa al trabajo; sin calibrar",
               st.hr_rest, st.hr_basal_sessions); st.notes.push_back(b); }
  else if (st.hr_basal_sessions > 0 && st.hr_basal_sessions < c.cg.basal_min_sessions)
    { snprintf(b, sizeof(b), "FC basal en pista en %d sesiones: hacen falta %d para la propia", st.hr_basal_sessions, c.cg.basal_min_sessions); st.notes.push_back(b); }
  auto ratio_note = [&](const char* what, const CgSeries& S, const char* unit) {
    if (!std::isfinite(S.ratio)) return;
    snprintf(b, sizeof(b), "%s: media exponencial de %d d %.3g %s/día frente a %.3g de %d d (cociente %.2f); cambio relativo de carga, sin validar en caballos de carreras",
             what, c.cg.ewma_acute_days, S.ewma_acute, unit, S.ewma_chronic, c.cg.ewma_chronic_days, S.ratio);
    st.notes.push_back(b);
  };
  ratio_note("trabajo rápido", st.external, "m");
  ratio_note("carga interna (TRIMP)", st.internal, "UA");
  return st;
}

// A7 y A8 (KB 1.5.0): caída frente a la línea base propia en sesiones comparables (misma superficie).
// A9 (KB 1.27.0): V200 / VHRmax del ECG frente a la línea base propia, misma superficie y mismo método.
// A11 (KB 1.27.0): ectopia del ECG, siempre «candidatos a revisar», nunca un diagnóstico.
// WU3 (KB 1.33.0) [I]: calentamientos comparables si la distancia difiere ≤ pct % de la de la sesión evaluada; sin dato en
// alguna de las dos (análisis anteriores) se mantiene la comparación.
bool kb_warmup_comparable(double ref_m, double other_m, double pct) {
  if (!(pct > 0) || !std::isfinite(ref_m) || !std::isfinite(other_m) || !(ref_m > 0)) return true;
  return std::fabs(other_m - ref_m) <= pct / 100.0 * ref_m;
}

void kb_cardio_flags(const std::vector<SessionSummary>& ok, size_t i, const TrainingConfig& tc, std::vector<KbFlag>* out) {
  const KbRuleConfig& kc = tc.kb;
  const SessionSummary& s = ok[i];
  if (!s.cardio.present) return;
  // TC3 (TRAINING 1.7.0) [I]: con calor, A9 no juzga la sesión (la V200 baja sin pérdida de forma)
  CondInfo ci = training_condition_info(s, tc);
  if (tc.cond.enabled && ci.heat == "CALOR" && (std::isfinite(s.cardio.v200) || std::isfinite(s.cardio.vhrmax))) {
    char hb[360];
    if (std::isfinite(ci.wbgt))
      snprintf(hb, sizeof(hb), "sesión con calor (WBGT %.1f °C, %s): la V200 y la VHRmax de hoy no se comparan con su línea base; el calor sube la "
               "FC a igual velocidad sin pérdida de forma; sin calibrar", ci.wbgt, ci.wbgt_origin == "MEDIDO" ? "medido" : "estimado");
    else snprintf(hb, sizeof(hb), "sesión con calor (%.1f °C): la V200 y la VHRmax de hoy no se comparan con su línea base; sin calibrar", s.temperature_c);
    out->push_back({"A9_NO_COMPARABLE_CALOR", "INFO", "AVISO", hb,
                    "TC3 [I] (estudio 20/11 13:12): FC submáxima ≈ +12 lpm a 7 m/s con calor (Hargreaves 1999 [E-r]), FC de pico sin cambio "
                    "(Ebisuda 2023 [E]); WBGT ≥ 28 °C o ≥ 30 °C con humedad ≥ 70 % [I]"});
  }
  std::string surf = (s.surface.empty() ? "sin anotar" : s.surface) + (s.beach_band.empty() ? "" : " · " + s.beach_band);   // PL5
  if (tc.cond.enabled && tc.cond.slope_strata && !s.slope_profile.empty()) surf += " · " + s.slope_profile;   // PD1
  char b[520];
  auto a9 = [&](const char* what, std::function<double(const SessionSummary&)> get, std::function<std::string(const SessionSummary&)> method) {
    double last = get(s);
    if (std::isnan(last) || method(s).empty()) return;
    if (tc.cond.enabled && ci.heat == "CALOR") return;   // TC3
    std::vector<double> x; std::vector<long> days;
    // TC2/TC3/GO1 (TRAINING 1.7.0): además, temperatura ±5 °C, misma clase de calor y mismo estrato de going
    std::vector<size_t> idx = training_comparables(ok, i, CondUse::FC, [&](const SessionSummary& z) {
      return z.cardio.present && z.surface == s.surface && z.beach_band == s.beach_band && method(z) == method(s) && !std::isnan(get(z)) &&
             kb_warmup_comparable(s.cardio.warmup_m, z.cardio.warmup_m, kc.v200_warmup_match_pct); }, tc, 0, nullptr);
    for (size_t j : idx) { x.push_back(get(ok[j])); days.push_back(ok[j].day); }
    // VT2: salto > 5 % frente a la anterior comparable en ≤ 31 días = posible artefacto o condiciones distintas
    if (x.size() >= 2 && s.day - days[days.size() - 2] <= kc.v200_jump_days) {
      double prev = x[x.size() - 2], rel = 100.0 * (last - prev) / prev;
      if (std::fabs(rel) > kc.v200_jump_pct) {
        snprintf(b, sizeof(b), "%s %.2f m/s, %+.1f %% frente a la sesión comparable anterior (%.2f m/s, %ld días): posible artefacto, otra "
                 "superficie o calentamiento distinto; revisar antes de interpretarlo", what, last, rel, prev, s.day - days[days.size() - 2]);
        out->push_back({"A9_V200_SALTO", "INFO", "AVISO", b, "VT2 [I] (estudio 20/11 14:10): cambio plausible ≤ 2 %/mes en potros (Kobayashi 2000 [E-r])"});
      }
    }
    if (!kc.drift_rules) return;
    int recent = 3, n = (int)x.size();
    if (n <= recent) return;
    int end = n - recent, beg = std::max(0, end - 12);
    std::vector<double> base(x.begin() + beg, x.begin() + end);
    if ((int)base.size() < kc.drift_min_baseline) return;
    std::vector<double> sb = base; std::sort(sb.begin(), sb.end());
    double med = sb.size() % 2 ? sb[sb.size() / 2] : 0.5 * (sb[sb.size() / 2 - 1] + sb[sb.size() / 2]);
    // RB1/TE2 (TRAINING 1.10.0): TE propio de los bloques de la línea base (sin las 3 evaluadas) o el de TE2
    double te_pct = kc.v200_te_pct;
    char tt[200];
    snprintf(tt, sizeof(tt), "TE por defecto del %.1f %% NO VALIDADO", te_pct);
    if (tc.te.enabled && tc.te.use_in_a9) {
      std::vector<TePoint> bp;
      for (int k = beg; k < end; k++) { TePoint p; p.day = ok[idx[k]].day; p.value = x[k]; p.temp_c = ok[idx[k]].temperature_c; bp.push_back(p); }
      TeEstimate e = training_te_blocks(bp, true, tc);
      if (e.own) {
        te_pct = std::max(e.te_pct, tc.te.floor_pct);
        snprintf(tt, sizeof(tt), "TE propio del %.1f %% (%d bloques, %d sesiones; RB1), sin calibrar", te_pct, e.blocks, e.sessions);
      } else {
        bool st = training_te2_standardized(s);
        te_pct = st ? kc.v200_te_pct : tc.te.nonstd_pct;
        snprintf(tt, sizeof(tt), "TE por defecto del %.1f %% (sesión %s, TE2) NO VALIDADO", te_pct, st ? "estandarizada" : "no estandarizada");
      }
    }
    double delta = kb_change_threshold(te_pct / 100.0 * med, (int)base.size(), kc.v200_swc_pct / 100.0 * med);
    KbDriftConfig dc; dc.delta = delta; dc.h = kc.drift_h; dc.warmup = kc.drift_warmup; dc.min_baseline = kc.drift_min_baseline;
    KbDriftResult d = kb_drift_down(x, dc);
    if (!d.delta_alarm && !d.cusum_alarm) return;
    snprintf(b, sizeof(b), "%s %.2f m/s, %.2f m/s por debajo de su línea base (%.2f m/s, %d sesiones en «%s», método %s; umbral %.2f m/s con "
             "%s)%s%s", what, d.last, d.drop, d.baseline, d.baseline_n, surf.c_str(), method(s).c_str(), delta,
             tt, d.delta_alarm ? (", en " + std::to_string(d.hits) + " de las 3 últimas").c_str() : "",
             d.cusum_alarm ? "; deriva confirmada por el CUSUM autoiniciado" : "");
    out->push_back({"A9_PERDIDA_FORMA", d.delta_alarm && d.cusum_alarm ? "VIGILAR" : "INFO", "AVISO", b,
                    "Vermeulen & Evans 2006, Poinsard 2026 [E]; umbral max(2·TE·√(1+1/n), SWC) (Hopkins 2000) con el TE propio de bloques de ≥ 3 "
                    "sesiones (RB1) o el de TE2 (3 % estandarizada, 4,5 % no) [I]; comparar solo misma superficie y método; no es un diagnóstico"});
  };
  a9("V200", [](const SessionSummary& z) { return z.cardio.v200; }, [](const SessionSummary& z) { return z.cardio.v200_method; });
  a9("VHRmax", [](const SessionSummary& z) { return z.cardio.vhrmax; }, [](const SessionSummary& z) { return z.cardio.vhrmax_method; });
  if (s.cardio.ectopy_candidates > 0 && s.cardio.quality != "NO_UTILIZABLE") {
    out->push_back({"A11_ECG", s.cardio.ectopy_level == "VIGILAR" ? "VIGILAR" : "INFO", "AVISO", s.cardio.ectopy_text,
                    "Navas de Solis 2026, van Erck-Westergren 2026 [E]: prematuro ≥ 6 % más corto con FC > 100 lpm, recuento por fase con puerta de "
                    "calidad > 10 % [E]; tolerancia de 5–10 latidos en el máximo [I]; candidatos a revisar, nunca un diagnóstico"});
  }
}

}  // namespace

// Serie de A7/A8 en las sesiones comparables con ok[i] (KB 1.5.0, PC2/GO1 de TRAINING 1.7.0): misma superficie y franja,
// y además peso del jinete ±3 kg, mismo estrato de going y el mismo jinete si hay suficientes.
std::vector<double> training_drift_series(const std::vector<SessionSummary>& ok, size_t i, int metric, const TrainingConfig& tc) {
  std::vector<double> x;
  if (i >= ok.size() || metric < 0 || metric > 2) return x;
  const SessionSummary& s = ok[i];
  if (!s.race.present) return x;
  auto get = [metric](const SessionSummary& z) { return metric < 2 ? z.race.sl_ref[metric] : z.race.v_last_600; };
  if (std::isnan(get(s))) return x;
  int want = tc.kb.drift_min_baseline + std::max(3, tc.persist.min_sessions);
  std::vector<size_t> idx = training_comparables(ok, i, CondUse::MECANICA, [&](const SessionSummary& z) {
    return z.surface == s.surface && z.beach_band == s.beach_band && z.race.present; }, tc, want, nullptr);
  for (size_t j : idx) x.push_back(get(ok[j]));
  return x;
}

namespace {

void kb_drift_flags(const std::vector<SessionSummary>& ok, size_t i, const TrainingConfig& tc, std::vector<KbFlag>* out) {
  const KbRuleConfig& kc = tc.kb;
  if (!kc.enabled) return;
  kb_cardio_flags(ok, i, tc, out);
  if (!kc.drift_rules) return;
  const SessionSummary& s = ok[i];
  if (!s.race.present) return;
  std::string surf = (s.surface.empty() ? "sin anotar" : s.surface) + (s.beach_band.empty() ? "" : " · " + s.beach_band);
  { std::string gs = training_going_stratum(s.going); if (tc.cond.enabled && tc.cond.going_strata && !gs.empty()) surf += " · going " + gs; }
  if (tc.cond.enabled && tc.cond.slope_strata && !s.slope_profile.empty()) surf += " · " + s.slope_profile;   // PD1
  auto drift = [&](const std::vector<double>& x, double delta) {
    KbDriftConfig dc; dc.delta = delta; dc.h = kc.drift_h; dc.warmup = kc.drift_warmup; dc.min_baseline = kc.drift_min_baseline;
    return kb_drift_down(x, dc);
  };
  // NV1 (TRAINING 1.15.0): solo sube a VIGILAR con persistencia en las N últimas comparables seguidas
  const auto& P = tc.persist;
  auto nv1 = [&](const std::vector<double>& x, double delta, bool* persistent) {
    *persistent = true;
    if (!P.enabled) return std::string();
    Nv1Run p = training_nv1_run(x, delta, P.min_sessions, kc.drift_min_baseline);
    *persistent = p.persistent;
    char t[260];
    if (p.persistent) snprintf(t, sizeof(t), "; persistente en las %d últimas sesiones comparables seguidas (NV1)", p.window);
    else snprintf(t, sizeof(t), "; NV1: racha de %d de %d sesiones comparables seguidas bajo el umbral, no sube el estado hasta que persista "
                  "(sin calibrar)", p.streak, p.window);
    return std::string(t);
  };
  char b[640];
  for (int k = 0; k < 2; k++) {
    if (std::isnan(s.race.sl_ref[k])) continue;
    std::vector<double> x = training_drift_series(ok, i, k, tc);
    KbDriftResult d = drift(x, kc.stride_drop_m);
    if (!d.delta_alarm && !d.cusum_alarm) continue;
    bool pers = true; std::string nt = nv1(x, kc.stride_drop_m, &pers);
    snprintf(b, sizeof(b), "zancada a la %s velocidad de referencia %.2f m, %.2f m por debajo de su línea base (%.2f m, %d sesiones en «%s»)%s%s%s",
             k == 0 ? "1.ª" : "2.ª", d.last, d.drop, d.baseline, d.baseline_n, surf.c_str(),
             d.delta_alarm ? (", en " + std::to_string(d.hits) + " de las 3 últimas").c_str() : "",
             d.cusum_alarm ? "; deriva confirmada por el CUSUM autoiniciado" : "", nt.c_str());
    out->push_back({"A7_CAIDA_ZANCADA", pers ? "VIGILAR" : "INFO", "AVISO", b,
                    "Wong 2023: HR 1,11 de lesión por cada 10 cm menos de zancada [E]; umbral de 10 cm en 2 de 3 sesiones y CUSUM "
                    "autoiniciado de Hawkins (h 5) [I]; VIGILAR solo con 3 sesiones comparables seguidas (NV1, Hall 2026 [E-r]/[I]); "
                    "indicador para revisar al caballo, no predicción de lesión"});
  }
  if (!std::isnan(s.race.v_last_600)) {
    std::vector<double> x = training_drift_series(ok, i, 2, tc);
    KbDriftResult d = drift(x, kc.final_speed_drop);
    if (d.delta_alarm || d.cusum_alarm) {
      bool pers = true; std::string nt = nv1(x, kc.final_speed_drop, &pers);
      snprintf(b, sizeof(b), "velocidad en los últimos 600 m del trabajo rápido %.2f m/s, %.2f m/s por debajo de su línea base (%.2f m/s, %d sesiones en «%s»)%s%s%s",
               d.last, d.drop, d.baseline, d.baseline_n, surf.c_str(),
               d.delta_alarm ? (", en " + std::to_string(d.hits) + " de las 3 últimas").c_str() : "",
               d.cusum_alarm ? "; deriva confirmada por el CUSUM autoiniciado" : "", nt.c_str());
      bool both = d.delta_alarm && d.cusum_alarm;
      out->push_back({"A8_CAIDA_VELOCIDAD_FINAL", both && pers ? "VIGILAR" : "INFO", "AVISO", b,
                      "Wong 2023 (la velocidad baja antes de la lesión) y Schrurs 2024 (últimos 600 m) [E]; umbral 0,2 m/s y CUSUM "
                      "autoiniciado [I]; VIGILAR solo con 3 sesiones comparables seguidas (NV1, Hall 2026 [E-r]/[I]); depende de lo que "
                      "pida el jinete: comprobar que el trabajo fue comparable"});
    }
  }
}

// Base del planificador semanal (TRAINING 1.1.0): pautas informativas, nunca suben el estado.
PlannerStatus planner_at(const std::vector<SessionSummary>& ok, const std::vector<KbDay>& kbdays, long at, long first_day, const KbRuleConfig& kc) {
  PlannerStatus p;
  std::vector<long> fast, races;
  for (const auto& d : kbdays) {
    if (d.day > at) break;
    if (!std::isnan(d.bone_pct)) p.available = true;
    if (!std::isnan(d.gallop_m) && d.gallop_m >= kc.gallop_session_min_m && (fast.empty() || fast.back() != d.day)) fast.push_back(d.day);
  }
  for (const auto& s : ok) if (s.day <= at && s.counts_as_race()) races.push_back(s.day);
  if (!races.empty()) p.days_since_last_race = (int)(at - races.back());
  if (!p.available) return p;
  for (long d : fast) if (d >= at - 6) p.fast_days_7d++;
  if (!fast.empty()) p.days_since_fast = (int)(at - fast.back());
  if (fast.size() >= 2) p.days_between_last_fast = (int)(fast[fast.size() - 1] - fast[fast.size() - 2]);
  for (long d : kc.planned_race_days) if (d >= at) { p.next_race_day = d; break; }
  char b[360];
  // P1: 1–2 (2 años) o 2–3 (maduros) trabajos rápidos por semana activa, nunca 0
  bool active_week = false;
  for (const auto& s : ok) if (s.day <= at && s.day >= at - 6) active_week = true;
  if (first_day <= at - 6 && active_week) {
    if (p.fast_days_7d == 0)
      p.notes.push_back({"PLANIFICADOR_P1", "ningún día de trabajo rápido en los últimos 7 días con el caballo trabajando: la pauta es 2–3 por semana (1–2 en potros de 2 años), nunca 0",
                         "práctica de entrenadores y asociaciones (Morrice-West 2020/2021) [E]; forma de la pauta [I]"});
    else if (p.fast_days_7d > 3) {
      snprintf(b, sizeof(b), "%d días de trabajo rápido en los últimos 7 días: más de los 2–3 de la pauta", p.fast_days_7d);
      p.notes.push_back({"PLANIFICADOR_P1", b, "práctica de entrenadores (Morrice-West 2020) [E]; corte [I]"});
    }
  }
  // RT1: ≥ 72 h entre trabajos rápidos
  if (p.days_between_last_fast >= 0 && p.days_between_last_fast < 3) {
    snprintf(b, sizeof(b), "solo %d día(s) entre los dos últimos trabajos rápidos: la pauta es ≥ 72 h (48 h solo como excepción en caballos acondicionados)",
             p.days_between_last_fast);
    p.notes.push_back({"RECUPERACION_RT1", b, "glucógeno muscular 48–72 h tras el trabajo rápido [E-r]; pauta de 72 h [I]"});
  }
  // A4 / P3 / RT3: próxima carrera prevista
  if (p.next_race_day >= 0) {
    p.days_to_next_race = (int)(p.next_race_day - at);
    long from = p.next_race_day - kc.prerace_days, to = std::min(p.next_race_day - 1, at);
    for (long d : fast) if (d >= from && d <= to) p.fast_days_before_race++;
    p.fast_needed = std::max(0, kc.prerace_min_fast_days - p.fast_days_before_race);
    if (p.days_to_next_race <= kc.prerace_days && p.fast_needed > 0) {
      snprintf(b, sizeof(b), "carrera prevista en %d días (%s): faltan %d día(s) de trabajo rápido para el mínimo de %d en los %d días previos",
               p.days_to_next_race, kb_day_text(p.next_race_day).c_str(), p.fast_needed, kc.prerace_min_fast_days, kc.prerace_days);
      p.notes.push_back({"A4_CARGA_BAJA_PRECARRERA", b, "Morrice-West 2025 [E]; corte en sesiones [I]"});
    }
  }
  std::vector<long> all = races;
  for (long d : kc.planned_race_days) if (d >= at) all.push_back(d);
  std::sort(all.begin(), all.end());
  all.erase(std::unique(all.begin(), all.end()), all.end());
  for (size_t i = 1; i < all.size(); i++) {
    long gap = all[i] - all[i - 1];
    if (all[i] < at - 28 || gap >= 14) continue;
    snprintf(b, sizeof(b), "solo %ld días entre las carreras del %s y del %s: la pauta es 17–21 días, aviso con menos de 14",
             gap, kb_day_text(all[i - 1]).c_str(), kb_day_text(all[i]).c_str());
    p.notes.push_back({"PLANIFICADOR_P3", b, "Parkin 2004/2005 y práctica de entrenadores [E-r]; cortes [I]"});
  }
  return p;
}

}  // namespace

TrainingResult analyse_training(std::vector<SessionSummary> sessions, const std::string& reference_date, const TrainingConfig& c) {
  TrainingResult r;
  // Dates, de-duplication (same id: the last one wins), chronological order.
  std::vector<SessionSummary> ok;
  std::map<std::string, size_t> by_id;
  for (auto& s : sessions) {
    if (!training_parse_day(s.date_utc, &s.day)) { r.warnings.push_back("sesión «" + s.id + "» sin fecha válida: no se usa"); continue; }
    if (!s.id.empty() && by_id.count(s.id)) { ok[by_id[s.id]] = s; r.warnings.push_back("sesión «" + s.id + "» repetida: se usa la última"); continue; }
    if (!s.id.empty()) by_id[s.id] = ok.size();
    ok.push_back(s);
  }
  std::stable_sort(ok.begin(), ok.end(), [](const SessionSummary& a, const SessionSummary& b) {
    return a.day != b.day ? a.day < b.day : a.date_utc != b.date_utc ? a.date_utc < b.date_utc : a.id < b.id; });

  if (!reference_date.empty()) {
    if (!training_parse_day(reference_date, &r.reference_day)) { r.warnings.push_back("fecha de referencia no válida: se usa la última sesión"); r.reference_day = ok.empty() ? 0 : ok.back().day; }
  } else r.reference_day = ok.empty() ? 0 : ok.back().day;
  size_t before = ok.size();
  ok.erase(std::remove_if(ok.begin(), ok.end(), [&](const SessionSummary& s) { return s.day > r.reference_day; }), ok.end());
  if (ok.size() < before) r.warnings.push_back(std::to_string(before - ok.size()) + " sesiones posteriores a la fecha de referencia no se usan");
  r.reference_date = training_day_text(r.reference_day);
  if (ok.empty()) { r.warnings.push_back("sin sesiones con fecha"); r.level = "NORMAL"; return r; }
  for (auto& s : ok) if (!s.horse.empty()) { r.horse = s.horse; break; }

  std::map<long, double> loads;
  Series2 rpe, imu;
  for (auto& s : ok) {
    double L = external_load(s, c);
    loads[s.day] += L;
    if (!std::isnan(s.rpe)) rpe.load[s.day] += s.rpe * s.moving_s / 60.0; else rpe.missing[s.day]++;
    if (s.race.present && !std::isnan(s.race.vedba_load_gmin)) imu.load[s.day] += s.race.vedba_load_gmin; else imu.missing[s.day]++;
  }
  const std::vector<MetricSpec> specs = metric_specs();
  long first_day = ok.front().day;
  std::vector<KbDay> kbdays;   // base científica KB-1: una entrada por sesión (NaN si no trae el bloque)
  for (const auto& s : ok) {
    KbDay d; d.day = s.day; d.race = s.counts_as_race();
    if (s.race.present && !std::isnan(s.race.kb_bone_pct)) {
      for (int k = 0; k < KB_BANDS; k++) d.band_m[k] = s.race.kb_band_m[k];
      d.canter_m = s.race.kb_canter_m; d.gallop_m = s.race.kb_gallop_m; d.bone_pct = s.race.kb_bone_pct;
    }
    kbdays.push_back(d);
  }
  auto kb_apply = [&](const KbStatus& st, std::string* level, std::vector<std::string>* reasons) {
    for (const auto& f : st.flags) {
      if (f.level == "VIGILAR") raise(level, "VIGILAR");
      reasons->push_back("base científica (" + f.rule + ", " + f.action + "): " + f.text);
    }
  };

  for (size_t i = 0; i < ok.size(); i++) {
    SessionResult R; R.s = ok[i];
    const SessionSummary& s = ok[i];
    R.load.external = external_load(s, c);
    if (!std::isnan(s.rpe)) R.load.srpe = s.rpe * s.moving_s / 60.0;
    if (s.race.present) R.load.imu = s.race.vedba_load_gmin;
    if (i > 0) R.load.rest_days_before = (int)(s.day - ok[i - 1].day);
    windows_at(s.day, loads, rpe, imu, first_day, c, &R.load, nullptr);
    load_flags(R.load, c, &R.level, &R.reasons);
    if (R.load.rest_days_before > c.rest_watch_days)
      R.reasons.push_back("vuelta al trabajo tras " + std::to_string(R.load.rest_days_before) + " días sin sesiones");

    // Deviations against the horse's own previous sessions.
    for (const auto& m : specs) {
      double x = m.get(s);
      if (std::isnan(x)) continue;
      std::vector<double> hist;
      for (size_t j = 0; j < i; j++)
        if (ok[j].day >= s.day - c.baseline_days) { double y = m.get(ok[j]); if (!std::isnan(y)) hist.push_back(y); }
      if ((int)hist.size() < c.baseline_min_sessions) continue;
      Baseline b = baseline_of(hist);
      double scale = std::max(1.4826 * b.mad, std::max(m.floor_abs, 0.02 * std::fabs(b.med)));
      Deviation d;
      d.metric = m.name;
      d.value = x; d.baseline = b.med; d.mad = b.mad; d.n = b.n; d.z = (x - b.med) / scale;
      d.direction = d.z >= 0 ? "MAYOR" : "MENOR";
      bool worse = m.worse == 0 || (m.worse > 0 && d.z > 0) || (m.worse < 0 && d.z < 0);
      double az = std::fabs(d.z);
      d.level = az >= c.z_review ? "REVISAR" : az >= c.z_watch ? "VIGILAR" : "NORMAL";
      if (d.level != "NORMAL" && m.raises_level && worse) {
        raise(&R.level, d.level);
        char b2[240];
        snprintf(b2, sizeof(b2), "%s %s de lo habitual: %.3g frente a %.3g (z = %.1f, %d sesiones)", d.metric.c_str(),
                 d.z > 0 ? "por encima" : "por debajo", x, b.med, d.z, b.n);
        R.reasons.push_back(b2);
      }
      R.deviations.push_back(d);
    }
    if (s.race.present && s.race.impacts > 0) {
      raise(&R.level, "VIGILAR");
      R.reasons.push_back(std::to_string(s.race.impacts) + " impactos atípicos en la cincha (posible tropiezo o mala pisada)");
    }
    if (s.race.present && s.race.warmup_short) R.reasons.push_back("calentamiento corto antes del trabajo rápido");
    if (s.race.present && s.race.lateral_jolts > 0)
      R.reasons.push_back(std::to_string(s.race.lateral_jolts) + " movimientos laterales bruscos (posible espantada o quiebro)");
    // Trainer's assessment.
    std::string st = upper_ascii(s.state);
    if (st == "COJERA" || st == "COJO" || st == "DOLOR") { raise(&R.level, "REVISAR"); R.reasons.push_back("el entrenador anotó: " + s.state); }
    else if (st == "CANSADO" || st == "RARO" || st == "MAL") { raise(&R.level, "VIGILAR"); R.reasons.push_back("el entrenador anotó: " + s.state); }
    // Incidencia anotada en la ficha de campo (TRAINING 1.1.0): misma escala que la valoración del entrenador.
    if (!s.incident_type.empty() && s.incident_type != "NINGUNA") {
      std::string t = "incidencia anotada: " + s.incident_type + (s.incident_text.empty() ? "" : " (" + s.incident_text + ")");
      if (s.incident_type == "COJERA") raise(&R.level, "REVISAR");
      else if (s.incident_type == "CAIDA") raise(&R.level, "VIGILAR");
      R.reasons.push_back(t);
    }
    if (!std::isnan(s.rpe) && s.rpe >= 9) R.reasons.push_back("esfuerzo percibido muy alto (RPE " + num(s.rpe) + ")");
    R.kb = kb_evaluate(kbdays, s.day, first_day, c.kb);
    kb_drift_flags(ok, i, c, &R.kb.flags);
    kb_apply(R.kb, &R.level, &R.reasons);
    r.sessions.push_back(R);
  }

  // Current state at the reference day.
  windows_at(r.reference_day, loads, rpe, imu, first_day, c, &r.current, &r.warnings);
  r.current.rest_days_before = -1;
  { auto it = loads.find(r.reference_day); r.current.external = it == loads.end() ? 0 : it->second;
    auto is = rpe.load.find(r.reference_day); if (is != rpe.load.end() && !rpe.missing.count(r.reference_day)) r.current.srpe = is->second;
    auto ii = imu.load.find(r.reference_day); if (ii != imu.load.end() && !imu.missing.count(r.reference_day)) r.current.imu = ii->second; }
  r.days_since_last = (int)(r.reference_day - ok.back().day);
  for (long k = r.reference_day - c.chronic_days + 1; k <= r.reference_day; k++) {
    auto it = loads.find(k);
    r.daily_load.push_back({k, it == loads.end() ? 0.0 : it->second});
  }
  load_flags(r.current, c, &r.level, &r.reasons);
  const SessionResult& last = r.sessions.back();
  if (r.days_since_last <= c.acute_days) {
    for (const auto& reason : last.reasons)
      if (reason.compare(0, 18, "base científica (") != 0) r.reasons.push_back("última sesión (" + training_day_text(last.s.day) + "): " + reason);
    raise(&r.level, last.level);
  }
  // base científica a la fecha de referencia (las ventanas avanzan aunque no haya sesión ese día)
  r.kb = kb_evaluate(kbdays, r.reference_day, first_day, c.kb);
  if (r.days_since_last <= c.acute_days) kb_drift_flags(ok, ok.size() - 1, c, &r.kb.flags);
  kb_apply(r.kb, &r.level, &r.reasons);
  r.planner = planner_at(ok, kbdays, r.reference_day, first_day, c.kb);
  r.week = training_plan_week(ok, kbdays, r.reference_day, first_day, r.kb, c);
  if (r.week.available) training_plan_adherence(&r.week, ok, kbdays, r.reference_day, c);   // EX10 (TRAINING 1.35.0)
  r.beach = training_beach_baseline(ok, r.reference_day, c);   // PL2–PL6 (TRAINING 1.5.0)
  r.hrkin = training_hr_kinetics(ok, r.reference_day, c);    // CF2, RC1, FW1, WU3 (TRAINING 1.6.0)
  r.cond = training_conditions(ok, r.reference_day, c);     // TC1–TC4, PC1–PC3, GO1 (TRAINING 1.7.0)
  {
    bool a9 = false;
    for (const auto& f : r.kb.flags) if (f.rule == "A9_PERDIDA_FORMA") a9 = true;
    r.weight = training_body_weight(ok, r.reference_day, a9, c);   // PE1–PE3, SO1 (TRAINING 1.8.0)
  }
  r.fs = training_final_speed(ok, r.reference_day, c);      // VF1–VF3 (TRAINING 1.9.0)
  r.te = training_typical_error(ok, r.reference_day, c);    // RB1, TE2, MV1 (TRAINING 1.10.0)
  r.prior = training_population_prior(ok, r.reference_day, r.te, c);   // ES1, ES3 (TRAINING 1.13.0)
  r.tendon = training_tendon_index(ok, r.reference_day, r.kb, r.fs, c);   // índice tendinoso y TA1/TA2 (TRAINING 1.14.0)
  {
    bool a9 = false;
    for (const auto& f : r.kb.flags) if (f.rule == "A9_PERDIDA_FORMA") a9 = true;
    r.persist = training_persistence(ok, r.reference_day, r.days_since_last, a9, r.weight, c);   // NV1 y SO1 (TRAINING 1.15.0)
  }
  r.going = training_going(ok, r.reference_day, r.days_since_last, c);   // GO2–GO4 (TRAINING 1.17.0)
  r.lead = training_lead_trend(ok, r.reference_day, c);                  // ML1 (TRAINING 1.18.0)
  r.cc = training_cardiac_cost(ok, r.reference_day, c);                  // CC1 (TRAINING 1.19.0)
  r.zt = training_stride_trend(ok, r.reference_day, c);                  // ZT2 (TRAINING 1.24.0)
  r.sat2 = training_saturation_trend(ok, r.reference_day, c);            // SAT2 (TRAINING 1.33.0)
  r.sy1 = training_symmetry_trend(ok, r.reference_day, c);              // SY1 (TRAINING 1.34.0)
  r.pa = training_accel_trend(ok, r.reference_day, c);                   // PA2 (TRAINING 1.25.0)
  r.vd = training_speed_duration(ok, r.reference_day, c);                // VD2 (TRAINING 1.38.0)
  r.zf = training_bone_cadence(ok, r.reference_day, c);                  // ZF2 (TRAINING 1.27.0)
  r.ob = training_bone_b(ok, r.reference_day, c);                        // OB2–OB3 (TRAINING 1.28.0)
  // Activado por el usuario (22/12/2026): ZF2 en el índice óseo oficial y OB2 en el estado del caballo.
  if (c.zf.apply_official && std::isfinite(r.zf.factor) && r.zf.factor > 0 &&
      (r.zf.state == "COMO_EL_MODELO" || r.zf.state == "MAS_CICLOS" || r.zf.state == "MENOS_CICLOS")) {
    if (std::isfinite(r.kb.w7.bone_pct)) r.kb.w7.bone_pct *= r.zf.factor;
    if (std::isfinite(r.kb.bone_weekly_median)) r.kb.bone_weekly_median *= r.zf.factor;
    r.zf.applied = true;
  }
  if (c.ob.apply_status && r.ob.available && r.ob.trend_firm && r.ob.state == "ACUMULA") {
    char ob_b[320];
    snprintf(ob_b, sizeof(ob_b), "modelo del hueso: en los últimos %d días se forma más daño del que se repara (tendencia firme); "
             "valorar más días suaves o descanso", c.ob.trend_days);
    r.kb.flags.push_back({"OB2_ACUMULA", "VIGILAR", "AVISO", ob_b,
                          "Pan 2025; Anwar 2026 (preprint) [E]; activado por el usuario el 22/12/2026, sin calibrar con caballos propios [I]"});
    raise(&r.level, "VIGILAR");
    r.reasons.push_back(ob_b);
    r.ob.applied = true;
  }
  r.coef = training_own_coefficients(ok, r.reference_day, c);            // TC5 y PC4 (TRAINING 1.20.0)
  r.ect = training_ectopy_trend(ok, r.reference_day, c);                 // EC1 (TRAINING 1.21.0)
  if (c.cg.enabled) {
    std::vector<double> per;
    r.cg = cg_evaluate(ok, r.reference_day, first_day, c, &per);
    for (size_t i = 0; i < r.sessions.size() && i < per.size(); i++) r.sessions[i].cg_trimp = per[i];
  }
  r.ff = training_fitness_fatigue(r.sessions, r.reference_day, c);         // FF1 (TRAINING 1.36.0), con el TRIMP de CG1
  if (!std::isnan(r.current.acwr) && r.current.acwr < c.acwr_low)
    r.reasons.push_back("carga reciente baja respecto a la habitual (ACWR " + num(r.current.acwr) + "): descarga o parada");
  if (r.days_since_last > c.rest_watch_days)
    r.reasons.push_back(std::to_string(r.days_since_last) + " días sin sesiones: volver a subir la carga poco a poco");

  // Current baselines.
  for (const auto& m : specs) {
    std::vector<double> hist;
    for (const auto& s : ok) if (s.day >= r.reference_day - c.baseline_days) { double y = m.get(s); if (!std::isnan(y)) hist.push_back(y); }
    if (hist.empty() && m.name.compare(0, 8, "TRABAJO.") == 0) continue;
    if (hist.empty() && m.name.compare(0, 7, "CINCHA.") == 0) continue;
    if (hist.empty() && m.name.compare(0, 10, "RECORRIDO.") == 0) continue;
    Baseline b = baseline_of(hist);
    Deviation d; d.metric = m.name; d.baseline = b.med; d.mad = b.mad; d.n = b.n;
    d.level = b.n >= c.baseline_min_sessions ? "DISPONIBLE" : "INSUFICIENTE";
    r.baselines.push_back(d);
  }

  // Trends (per week) over the trend window.
  auto add_trend = [&](const std::string& name, std::function<double(const SessionSummary&)> f) {
    Trend t; t.metric = name;
    std::vector<std::pair<double, double>> xy;
    std::vector<double> ys;
    for (const auto& s : ok)
      if (s.day > r.reference_day - c.trend_days) { double y = f(s); if (!std::isnan(y)) { xy.push_back({(s.day - r.reference_day) / 7.0, y}); ys.push_back(y); } }
    t.n = (int)xy.size();
    std::set<long> days; for (auto& p : xy) days.insert((long)std::lround(p.first * 7));
    if (t.n < c.trend_min_sessions || days.size() < 3) { t.direction = "SIN_DATOS"; r.trends.push_back(t); return; }
    t.slope_per_week = theil_sen(xy, &t.slope_low, &t.slope_high);
    double med = median(ys);
    if (std::fabs(med) > 1e-9) t.relative_per_week = t.slope_per_week / std::fabs(med);
    t.direction = t.slope_low > 0 ? "SUBE" : t.slope_high < 0 ? "BAJA" : "ESTABLE";
    r.trends.push_back(t);
  };
  bool any_race = false;
  for (const auto& s : ok) if (s.race.present) any_race = true;
  for (const auto& m : specs) {
    bool race_metric = m.name.compare(0, 8, "TRABAJO.") == 0 || m.name.compare(0, 7, "CINCHA.") == 0 || m.name.compare(0, 10, "RECORRIDO.") == 0;
    if (race_metric && !any_race) continue;
    add_trend(m.name, m.get);
  }
  if (any_race) add_trend("carga_vedba", [](const SessionSummary& s) { return s.race.present ? s.race.vedba_load_gmin : kNaN; });
  add_trend("carga_externa", [&](const SessionSummary& s) { return external_load(s, c); });
  add_trend("distancia_m", [](const SessionSummary& s) { return s.distance_m; });

  r.warnings.push_back("carga externa = heurística por aires (" + std::string(TRAINING_LOAD_ALGORITHM) + "), sin validar con datos fisiológicos");
  return r;
}

// ------------------------------------------------------------------ JSON
namespace {
void load_json(std::ostringstream& o, const SessionLoad& L) {
  o << "{\"externa\":" << num(L.external) << ",\"srpe\":" << num(L.srpe) << ",\"aguda\":" << num(L.acute) << ",\"cronica_semanal\":" << num(L.chronic_weekly)
    << ",\"acwr\":" << num(L.acwr) << ",\"aguda_srpe\":" << num(L.acute_srpe) << ",\"cronica_semanal_srpe\":" << num(L.chronic_weekly_srpe)
    << ",\"acwr_srpe\":" << num(L.acwr_srpe) << ",\"vedba\":" << num(L.imu) << ",\"aguda_vedba\":" << num(L.acute_imu)
    << ",\"cronica_semanal_vedba\":" << num(L.chronic_weekly_imu) << ",\"acwr_vedba\":" << num(L.acwr_imu) << ",\"monotonia\":" << num(L.monotony) << ",\"tension\":" << num(L.strain)
    << ",\"dias_desde_anterior\":" << (L.rest_days_before < 0 ? std::string("null") : std::to_string(L.rest_days_before)) << "}";
}
void strs(std::ostringstream& o, const std::vector<std::string>& v) {
  o << "["; for (size_t i = 0; i < v.size(); i++) o << (i ? "," : "") << q(v[i]); o << "]";
}
void cg_series_json(std::ostringstream& o, const CgSeries& S) {
  o << "{\"sesion\":" << num(S.session) << ",\"total_corto\":" << num(S.sum_short) << ",\"total_largo\":" << num(S.sum_long)
    << ",\"ewma_aguda\":" << num(S.ewma_acute) << ",\"ewma_cronica\":" << num(S.ewma_chronic) << ",\"cociente\":" << num(S.ratio)
    << ",\"monotonia\":" << num(S.monotony) << ",\"strain\":" << num(S.strain) << ",\"sesiones_con_dato\":" << S.sessions_long
    << ",\"sesiones_sin_dato\":" << S.missing_long << ",\"motivo\":" << (S.reason.empty() ? std::string("null") : q(S.reason)) << "}";
}
void cg_json(std::ostringstream& o, const CgStatus& g, const TrainingConfig& c) {
  const auto& T = c.cg.trimp;
  o << "{\"reglas\":[\"CG1\",\"CG2\",\"CG3\"],\"disponible\":" << (g.available ? "true" : "false") << ",\"nivel\":\"INFO\",\"validado\":false"
    << ",\"parametros\":{\"dias_ewma_aguda\":" << c.cg.ewma_acute_days << ",\"dias_ewma_cronica\":" << c.cg.ewma_chronic_days
    << ",\"lambda_aguda\":" << num(kb_ewma_lambda(c.cg.ewma_acute_days)) << ",\"lambda_cronica\":" << num(kb_ewma_lambda(c.cg.ewma_chronic_days))
    << ",\"dias_total_corto\":" << c.cg.window_short_days << ",\"dias_total_largo\":" << c.cg.window_long_days
    << ",\"fraccion_max_sin_dato\":" << num(c.cg.max_missing_fraction) << ",\"trimp_b\":" << num(T.b) << ",\"trimp_c\":" << num(T.c)
    << ",\"cobertura_min\":" << num(T.min_coverage) << ",\"min_sesiones_fc_max\":" << c.cg.hr_max_min_sessions
    << ",\"etiquetas\":{\"ewma\":\"E-r\",\"bandas_psi\":\"E\",\"bandas_arabe\":\"I-raza\",\"trimp_forma\":\"E-r\",\"trimp_coeficientes\":\"NV\",\"fc_reposo_defecto\":\"E-r\",\"fc_max_defecto\":\"I\",\"cortes\":\"I\"}}"
    << ",\"fc_referencia\":{\"fc_reposo_lpm\":" << num(g.hr_rest) << ",\"fc_reposo_origen\":" << q(g.hr_rest_origin)
    << ",\"fc_max_lpm\":" << num(g.hr_max) << ",\"fc_max_origen\":" << q(g.hr_max_origin) << ",\"trabajos_rapidos_con_fc\":" << g.hr_max_sessions
    << ",\"fc_basal_pista\":{\"regla\":\"CG1_FB\",\"validado\":false,\"mediana_lpm\":" << num(g.hr_basal) << ",\"sesiones\":" << g.hr_basal_sessions
    << ",\"ultima_lpm\":" << num(g.hr_basal_last) << ",\"aplicada\":" << (g.hr_basal_applied ? "true" : "false")
    << ",\"usar_fc_basal_propia\":" << (c.cg.use_basal_rest ? "true" : "false") << ",\"min_sesiones\":" << c.cg.basal_min_sessions
    << ",\"dias\":" << c.cg.basal_days << ",\"etiqueta\":\"I\"}}"
    << ",\"interna\":"; cg_series_json(o, g.internal);
  o << ",\"externa\":"; cg_series_json(o, g.external);
  double e[KB_CG_BANDS - 1]; kb_cg_edges(false, NAN, e);
  o << ",\"bandas\":{\"escala\":" << (g.scale.empty() ? std::string("null") : q(g.scale)) << ",\"bandas\":[";
  for (int k = 0; k < KB_CG_BANDS; k++)
    o << (k ? "," : "") << "{\"banda\":" << q(kb_cg_band_name(k)) << ",\"v_min_psi\":" << num(k ? e[k - 1] : 0.0) << ",\"v_max_psi\":" << num(k < KB_CG_BANDS - 1 ? e[k] : NAN)
      << ",\"total_corto_m\":" << num(g.band_short_m[k]) << ",\"total_largo_m\":" << num(g.band_long_m[k]) << "}";
  o << "]},\"diaria\":[";
  for (size_t i = 0; i < g.daily.size(); i++)
    o << (i ? "," : "") << "{\"fecha\":" << q(training_day_text(g.daily[i].first)) << ",\"rapido_m\":" << num(g.daily[i].second.first) << ",\"trimp\":" << num(g.daily[i].second.second) << "}";
  o << "],\"notas\":"; strs(o, g.notes);
  o << ",\"nota\":\"carga descriptiva: cambio relativo frente a la propia historia; no es un riesgo ni un semaforo de lesion y no cambia el estado\"}";
}
void dev_json(std::ostringstream& o, const Deviation& d) {
  o << "{\"metrica\":" << q(d.metric) << ",\"valor\":" << num(d.value) << ",\"linea_base\":" << num(d.baseline) << ",\"mad\":" << num(d.mad)
    << ",\"z\":" << num(d.z) << ",\"n\":" << d.n << ",\"nivel\":" << q(d.level);
  if (!d.direction.empty()) o << ",\"direccion\":" << q(d.direction);
  o << "}";
}
}  // namespace

std::string training_to_json(const TrainingResult& r, const TrainingConfig& c) {
  std::ostringstream o;
  o << "{\"formato\":\"avo-training-analysis\",\"version_formato\":1,\"version\":\"" << TRAINING_VERSION << "\",\"algoritmo_carga\":\"" << TRAINING_LOAD_ALGORITHM
    << "\",\"caballo\":" << q(r.horse) << ",\"fecha_referencia\":" << q(r.reference_date) << ",\"sesiones_usadas\":" << r.sessions.size()
    << ",\"parametros\":{\"factor_paso\":" << num(c.factor_walk) << ",\"factor_trote\":" << num(c.factor_trot) << ",\"factor_galope\":" << num(c.factor_canter)
    << ",\"alta_velocidad_m_s\":" << num(c.high_speed_m_s) << ",\"factor_alta_velocidad\":" << num(c.factor_high_speed) << ",\"dias_aguda\":" << c.acute_days
    << ",\"dias_cronica\":" << c.chronic_days << ",\"acwr_alto\":" << num(c.acwr_high) << ",\"acwr_bajo\":" << num(c.acwr_low) << ",\"monotonia_alta\":" << num(c.monotony_high)
    << ",\"dias_linea_base\":" << c.baseline_days << ",\"min_sesiones_linea_base\":" << c.baseline_min_sessions << ",\"z_vigilar\":" << num(c.z_watch)
    << ",\"z_revisar\":" << num(c.z_review) << ",\"min_segundos_aire\":" << num(c.min_gait_seconds) << ",\"dias_tendencia\":" << c.trend_days
    << ",\"min_sesiones_tendencia\":" << c.trend_min_sessions << ",\"dias_descanso_aviso\":" << c.rest_watch_days << "}";
  o << ",\"estado\":{\"nivel\":" << q(r.level) << ",\"motivos\":"; strs(o, r.reasons);
  o << ",\"dias_desde_ultima\":" << (r.days_since_last < 0 ? std::string("null") : std::to_string(r.days_since_last)) << ",\"carga\":"; load_json(o, r.current);
  o << ",\"base_cientifica\":" << kb_status_json(r.kb);
  {
    const PlannerStatus& p = r.planner;
    auto opt = [](int v) { return v < 0 ? std::string("null") : std::to_string(v); };
    o << ",\"planificador\":{\"disponible\":" << (p.available ? "true" : "false") << ",\"dias_rapidos_7d\":" << p.fast_days_7d
      << ",\"dias_desde_rapido\":" << opt(p.days_since_fast) << ",\"dias_entre_ultimos_rapidos\":" << opt(p.days_between_last_fast)
      << ",\"dias_desde_carrera\":" << opt(p.days_since_last_race) << ",\"proxima_carrera\":";
    if (p.next_race_day < 0) o << "null";
    else o << "{\"fecha\":" << q(kb_day_text(p.next_race_day)) << ",\"dias_hasta\":" << p.days_to_next_race
           << ",\"dias_rapidos_28d\":" << p.fast_days_before_race << ",\"faltan_para_minimo\":" << p.fast_needed << "}";
    o << ",\"pautas\":[";
    for (size_t i = 0; i < p.notes.size(); i++)
      o << (i ? "," : "") << "{\"regla\":" << q(p.notes[i].rule) << ",\"texto\":" << q(p.notes[i].text) << ",\"evidencia\":" << q(p.notes[i].evidence) << "}";
    o << "]";
    o << ",\"semana_siguiente\":" << training_week_plan_json(r.week, c);
    o << ",\"nota\":\"pautas informativas de la base científica; no suben el estado ni sustituyen el criterio del entrenador\"}";
  }
  o << ",\"carga_cg\":"; cg_json(o, r.cg, c);
  o << ",\"playa\":" << training_beach_json(r.beach, c);
  o << ",\"cinetica_fc\":" << training_hr_kinetics_json(r.hrkin, c);
  o << ",\"condiciones\":" << training_conditions_json(r.cond, c);
  o << ",\"peso\":" << training_body_weight_json(r.weight, c);
  o << ",\"velocidad_final\":" << training_final_speed_json(r.fs, c);
  o << ",\"error_tipico\":" << training_typical_error_json(r.te, c);
  o << ",\"prior_poblacional\":" << training_population_prior_json(r.prior, c);
  o << ",\"indice_tendinoso\":" << training_tendon_index_json(r.tendon, c);
  o << ",\"persistencia\":" << training_persistence_json(r.persist, c);
  o << ",\"going\":" << training_going_json(r.going, c);
  o << ",\"mano_galope\":" << training_lead_trend_json(r.lead, c);
  o << ",\"coste_cardiaco\":" << training_cardiac_cost_json(r.cc, c);
  o << ",\"respuesta_carga\":" << training_fitness_fatigue_json(r.ff, c);
  o << ",\"zancada_tendencia\":" << training_stride_trend_json(r.zt, c);
  o << ",\"saturacion_cincha\":" << training_saturation_trend_json(r.sat2, c);
  o << ",\"simetria_tendencia\":" << training_symmetry_trend_json(r.sy1, c);
  o << ",\"perfil_aceleracion\":" << training_accel_trend_json(r.pa, c);
  o << ",\"velocidad_critica\":" << training_speed_duration_json(r.vd, c);
  o << ",\"cadencia_osea\":" << training_bone_cadence_json(r.zf, c);
  o << ",\"modelo_oseo_b\":" << training_bone_b_json(r.ob, c);
  o << ",\"coeficientes_propios\":" << training_own_coefficients_json(r.coef, c);
  o << ",\"ectopia\":" << training_ectopy_trend_json(r.ect, c);
  o << ",\"nota\":\"orientativo; no es un diagnóstico veterinario\"}";
  o << ",\"carga_diaria\":[";
  for (size_t i = 0; i < r.daily_load.size(); i++) o << (i ? "," : "") << "{\"fecha\":" << q(training_day_text(r.daily_load[i].first)) << ",\"carga\":" << num(r.daily_load[i].second) << "}";
  o << "],\"lineas_base\":[";
  for (size_t i = 0; i < r.baselines.size(); i++) { if (i) o << ","; const Deviation& d = r.baselines[i];
    o << "{\"metrica\":" << q(d.metric) << ",\"mediana\":" << num(d.baseline) << ",\"mad\":" << num(d.mad) << ",\"n\":" << d.n << ",\"estado\":" << q(d.level) << "}"; }
  o << "],\"tendencias\":[";
  for (size_t i = 0; i < r.trends.size(); i++) { if (i) o << ","; const Trend& t = r.trends[i];
    o << "{\"metrica\":" << q(t.metric) << ",\"pendiente_semana\":" << num(t.slope_per_week) << ",\"pendiente_p10\":" << num(t.slope_low) << ",\"pendiente_p90\":" << num(t.slope_high)
      << ",\"relativa_semana\":" << num(t.relative_per_week) << ",\"n\":" << t.n << ",\"direccion\":" << q(t.direction) << "}"; }
  o << "],\"sesiones\":[";
  for (size_t i = 0; i < r.sessions.size(); i++) {
    const SessionResult& R = r.sessions[i];
    o << (i ? "," : "") << "{\"id\":" << q(R.s.id) << ",\"fecha\":" << q(training_day_text(R.s.day)) << ",\"nivel\":" << q(R.level) << ",\"motivos\":"; strs(o, R.reasons);
    o << ",\"carga\":"; load_json(o, R.load);
    o << ",\"base_cientifica\":" << kb_status_json(R.kb);
    o << ",\"condiciones\":" << training_condition_info_json(training_condition_info(R.s, c));
    o << ",\"carga_cg\":{\"trimp\":" << num(R.cg_trimp) << ",\"rapido_m\":" << num(R.s.race.present ? R.s.race.kb_hs_m : NAN) << "}";
    o << ",\"desvios\":["; for (size_t k = 0; k < R.deviations.size(); k++) { if (k) o << ","; dev_json(o, R.deviations[k]); } o << "]";
    o << ",\"resumen\":" << training_summary_to_json(R.s) << "}";
  }
  o << "],\"avisos\":"; strs(o, r.warnings);
  o << "}";
  return o.str();
}

}  // namespace avoeq
