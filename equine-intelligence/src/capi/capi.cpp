#include <algorithm>
#include "avo_eq/avo_eq_c.h"
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "avo_eq/dsp.h"
#include "avo_eq/engine.h"
#include "avo_eq/ingestion.h"
#include "avo_eq/compare.h"
#include "avo_eq/json.h"
#include "avo_eq/store.h"
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>

static char* dup(const std::string& s) {
  char* p = (char*)std::malloc(s.size() + 1);
  if (p) std::memcpy(p, s.c_str(), s.size() + 1);
  return p;
}
static std::string err_json(const std::string& m) {
  std::string e = "{\"error\":\"";
  for (char c : m) { if (c == '"' || c == '\\') e += '\\'; e += c; }
  return e + "\"}";
}

extern "C" {

AVO_EQ_API const char* avo_eq_version(void) { return avoeq::ENGINE_VERSION; }

static bool load(const char* const* paths, int n, avoeq::Session* s, std::string* err) {
  if (!paths || n <= 0) { *err = "sin ficheros"; return false; }
  std::vector<std::string> v;
  for (int i = 0; i < n; i++) v.push_back(paths[i] ? paths[i] : "");
  return avoeq::ingest_raw(v, s, err);
}

AVO_EQ_API int avo_eq_analyse_files(const char* const* paths, int n, const char* when, int series, char** out) {
  if (!out) return 2;
  try {
    avoeq::Session s; std::string err;
    if (!load(paths, n, &s, &err)) { *out = dup(err_json(err)); return 1; }
    avoeq::EngineConfig c;
    avoeq::Analysis a = avoeq::analyse(s, c, when ? when : "");
    *out = dup(avoeq::to_json(a, s, c, series != 0));
    return 0;
  } catch (const std::exception& e) { *out = dup(err_json(e.what())); return 3; }
}

AVO_EQ_API int avo_eq_export_csv(const char* const* paths, int n, int which, char** out) {
  if (!out) return 2;
  try {
    avoeq::Session s; std::string err;
    if (!load(paths, n, &s, &err)) { *out = dup(err); return 1; }
    avoeq::Analysis a = avoeq::analyse(s);
    *out = dup(which == 0 ? avoeq::gnss_csv(a) : which == 1 ? avoeq::gait_csv(a) : avoeq::cadence_csv(a));
    return 0;
  } catch (const std::exception& e) { *out = dup(e.what()); return 3; }
}

AVO_EQ_API double avo_eq_fundamental(const double* x, int n, double fs, double f_min, double f_max, double* strength) {
  if (!x || n <= 0) return 0;
  std::vector<double> v(x, x + n);
  avoeq::dsp::Fundamental f = avoeq::dsp::fundamental(v, fs, f_min, f_max);
  if (strength) *strength = f.strength;
  return f.freq_hz;
}

AVO_EQ_API void avo_eq_free(char* p) { std::free(p); }

AVO_EQ_API int avo_eq_api_version(void) { return 2; }

}  // extern "C"

namespace {
int fail(char** out, int code, const std::string& m) {
  std::string e = "{\"error\":\"" + avoeq::json::escape(m) + "\",\"codigo\":" + std::to_string(code) + (code == 4 ? ",\"cancelado\":true}" : "}");
  *out = dup(e); return code;
}
struct Opts {
  avoeq::EngineConfig cfg;
  std::unique_ptr<avoeq::GaitModel> model;
  bool series = false, force = false;
  std::string when, cache_dir;
  avoeq::json::Value raw;
};
bool point(const avoeq::json::Value& p, avoeq::GeoPoint* g) {
  if (p.type == avoeq::json::Value::ARR && p.a.size() == 2) { g->lat = p[0].num(NAN); g->lon = p[1].num(NAN); }
  else if (p.type == avoeq::json::Value::OBJ) { g->lat = p.has("Lat") ? p["Lat"].num(NAN) : p["lat"].num(NAN); g->lon = p.has("Lon") ? p["Lon"].num(NAN) : p["lon"].num(NAN); }
  else return false;
  return g->lat >= -90 && g->lat <= 90 && g->lon >= -180 && g->lon <= 180;
}
int direction(const std::string& s) {
  if (s == "IZQ_A_DCHA" || s == "LeftToRight") return 1;
  if (s == "DCHA_A_IZQ" || s == "RightToLeft") return -1;
  return 0;
}
bool course_from_options(const avoeq::json::Value& v, avoeq::CourseConfig* c, std::string* err) {
  auto gate = [&](const avoeq::json::Value& x, avoeq::Gate* g, const char* what) {
    if (x.is_null()) return true;
    if (!point(x["a"], &g->a) || !point(x["b"], &g->b)) { *err = std::string("línea «") + what + "»: faltan los extremos a y b [lat, lon]"; return false; }
    std::string s = x["sentido"].str("AMBOS");
    if (s != "AMBOS" && s != "IZQ_A_DCHA" && s != "DCHA_A_IZQ") { *err = std::string("línea «") + what + "»: sentido AMBOS, IZQ_A_DCHA o DCHA_A_IZQ"; return false; }
    g->direction = direction(s); g->enabled = true; g->name = x["nombre"].str(what);
    return true;
  };
  const avoeq::json::Value& r = v["recorrido"];
  if (!r.is_null()) {
    if (r.type != avoeq::json::Value::OBJ) { *err = "«recorrido» debe ser un objeto"; return false; }
    c->name = r["nombre"].str("");
    if (!gate(r["salida"], &c->start, "salida") || !gate(r["meta"], &c->finish, "meta") || !gate(r["salida_meta"], &c->start_finish, "salida_meta")) return false;
    for (const auto& p : r["geocerca"].a) { avoeq::GeoPoint g; if (!point(p, &g)) { *err = "geocerca: vértice no válido"; return false; } c->fence.push_back(g); }
  }
  const avoeq::json::Value& plan = v["plan_geocercas"];
  if (!plan.is_null()) {
    for (const auto& L : plan["Lines"].a) {
      if (!L["Enabled"].boolean(false)) continue;
      avoeq::Gate g; g.enabled = true; g.name = L["Name"].str("");
      if (!point(L["A"], &g.a) || !point(L["B"], &g.b)) continue;
      g.direction = direction(L["Direction"].str("Both"));
      std::string role = L["Role"].str("StartFinish");
      if (role == "Start") c->start = g; else if (role == "Finish") c->finish = g; else if (role == "StartFinish") c->start_finish = g;
    }
    for (const auto& F : plan["Fences"].a) {
      if (F.is_null() || !F["Active"].boolean(true) || F["Type"].str("") != "Polygon" || !c->fence.empty()) continue;
      for (const auto& p : F["Vertices"].a) { avoeq::GeoPoint g; if (point(p, &g)) c->fence.push_back(g); }
      if (c->name.empty()) c->name = F["Name"].str("");
    }
  }
  return true;
}
bool parse_opts(const char* text, Opts* o, std::string* err) {
  if (text && *text) { if (!avoeq::json::parse(text, &o->raw, err)) return false; if (o->raw.type != avoeq::json::Value::OBJ) { *err = "las opciones deben ser un objeto JSON"; return false; } }
  const auto& v = o->raw;
  std::string mode = v["modo"].str("OFFLINE");
  if (mode == "TIEMPO_REAL" || mode == "REALTIME_ANALYSIS") o->cfg.fusion.mode = avoeq::AnalysisMode::REALTIME_ANALYSIS;
  else if (mode != "OFFLINE" && mode != "OFFLINE_ANALYSIS") { *err = "modo desconocido: " + mode; return false; }
  o->series = v["series"].boolean(false);
  o->force = v["forzar"].boolean(false);
  o->when = v["procesado_utc"].str("");
  o->cache_dir = v["cache_dir"].str("");
  // PPK aplicado 1.0.0 (dev60): "ppk_fichero" = resultado avo-ppk (con épocas) de esta sesión; sus posiciones sustituyen a
  // las del receptor. Un fichero que no se puede leer o no es un avo-ppk es un error (la app solo lo pasa si existe).
  if (v.has("ppk_fichero") && !v["ppk_fichero"].str("").empty()) {
    std::ifstream f(v["ppk_fichero"].str(""), std::ios::binary);
    if (!f) { *err = "no se puede leer ppk_fichero"; return false; }
    std::string text((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    if (!avoeq::ppk_parse_result(text, &o->cfg.ppk, err)) return false;
  }
  // AVO-ASSIGN-1: "asignacion" is the block of the .avo manifest, passed verbatim by the apps
  const auto& asg = v["asignacion"];
  if (asg.type == avoeq::json::Value::OBJ) {
    o->cfg.identity.horse_code = asg["horseCode"].str(""); o->cfg.identity.horse_name = asg["horseName"].str("");
    o->cfg.identity.rider_code = asg["riderCode"].str(""); o->cfg.identity.rider_name = asg["riderName"].str("");
  } else if (v.has("asignacion") && asg.type != avoeq::json::Value::NUL) { *err = "«asignacion» debe ser un objeto"; return false; }
  std::string cl = v["clasificador_rendimiento"].str("V1");
  if (cl == "V2") o->cfg.performance_uses_v2 = true; else if (cl != "V1") { *err = "clasificador desconocido: " + cl; return false; }
  o->cfg.symmetry.sensors_calibrated = v["sensores_calibrados"].boolean(false);
  // AVO Racing: breed profile and options
  std::string raza = v["raza"].str("GENERICO");
  if (!avoeq::breed_profile(raza, &o->cfg.racing.breed)) { *err = "raza desconocida: " + raza + " (GENERICO, PSI o ARABE)"; return false; }
  if (v.has("parcial_m")) {
    double d = v["parcial_m"].num(-1);
    if (!(d >= 50 && d <= 1000)) { *err = "parcial_m fuera de rango (50–1000)"; return false; }
    o->cfg.racing.split_m = d;
  }
  // Base científica KB-1: ritmo de carrera propio del caballo y parámetros del modelo óseo
  if (v.has("v_carrera_m_s")) {
    double vc = v["v_carrera_m_s"].num(-1);
    if (!(vc >= 8 && vc <= 20)) { *err = "v_carrera_m_s fuera de rango (8–20)"; return false; }
    o->cfg.racing.race_pace_override = vc;
  }
  if (v.has("sigma_max_mpa")) {
    double sm = v["sigma_max_mpa"].num(-1);
    if (!(sm >= 30 && sm <= 120)) { *err = "sigma_max_mpa fuera de rango (30–120)"; return false; }
    o->cfg.racing.bone.sigma_max_mpa = sm;
  }
  if (v.has("sigma0_mpa")) {
    double s0 = v["sigma0_mpa"].num(-1);
    if (!(s0 >= 100 && s0 <= 180)) { *err = "sigma0_mpa fuera de rango (100–180)"; return false; }
    o->cfg.racing.bone.sn_a_mpa = s0;
  }
  // CG1 (KB 1.30.0): FC de reposo y máxima propias del caballo para la carga interna (TRIMP)
  if (v.has("fc_reposo_lpm")) {
    double x = v["fc_reposo_lpm"].num(-1);
    if (!(x >= 20 && x <= 60)) { *err = "fc_reposo_lpm fuera de rango (20–60)"; return false; }
    o->cfg.cardio.trimp.hr_rest = x; o->cfg.cardio.trimp.hr_rest_own = true;
  }
  if (v.has("fc_max_lpm")) {
    double x = v["fc_max_lpm"].num(-1);
    if (!(x >= 150 && x <= 260)) { *err = "fc_max_lpm fuera de rango (150–260)"; return false; }
    o->cfg.cardio.trimp.hr_max = x; o->cfg.cardio.trimp.hr_max_own = true;
  }
  if (v.has("signo_mano")) {
    double sm = v["signo_mano"].num(0);
    if (sm != 1 && sm != -1 && sm != 0) { *err = "signo_mano debe ser 1, -1 o 0"; return false; }
    o->cfg.racing.lead_sign = sm;
  }
  // ML1 (KB 1.45.0): "sentido_pista": "ANTIHORARIO" | "HORARIO" | "" (deducir de los giros en galope)
  if (v.has("sentido_pista")) {
    std::string sp = v["sentido_pista"].str();
    for (auto& ch : sp) if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (!sp.empty() && sp != "ANTIHORARIO" && sp != "HORARIO") { *err = "sentido_pista debe ser ANTIHORARIO, HORARIO o vacío"; return false; }
    o->cfg.racing.track_direction = sp;
  }
  // CC1 (KB 1.46.0): "coste_cardiaco": false | {"activo", "descarte_s", "min_utiles_s", "tolerancia_tramo_pct",
  // "factor_mas_rapido", "tramo_mas_rapido_s", "bordes_m_s": [4]}.
  if (v.has("coste_cardiaco")) {
    const auto& k = v["coste_cardiaco"];
    auto& p = o->cfg.cardio;
    if (k.type == avoeq::json::Value::BOOL) p.cc_enabled = k.b;
    else if (k.type == avoeq::json::Value::OBJ) {
      p.cc_enabled = k["activo"].boolean(true);
      struct D { const char* k; double* p; double lo, hi; };
      double tol = 100.0 * p.cc_run_tol;
      const D kd[] = {{"tolerancia_tramo_pct", &tol, 2, 50}, {"factor_mas_rapido", &p.cc_faster_factor, 1, 5}, {"descarte_s", &p.cc_discard_s, 0, 300}, {"min_utiles_s", &p.cc_min_useful_s, 10, 1800}, {"tramo_mas_rapido_s", &p.cc_faster_hold_s, 5, 120}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const auto& x = k[d.k];
        if (x.type != avoeq::json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { *err = std::string("opción fuera de rango: coste_cardiaco.") + d.k; return false; }
        *d.p = x.n;
      }
      p.cc_run_tol = tol / 100.0;
      if (k.has("bordes_m_s")) {
        const auto& e = k["bordes_m_s"];
        bool ok = e.type == avoeq::json::Value::ARR && e.a.size() == (size_t)avoeq::CC_BANDS + 1;
        for (size_t i = 0; ok && i < e.a.size(); i++)
          ok = e.a[i].type == avoeq::json::Value::NUM && e.a[i].n >= 1 && e.a[i].n <= 20 && (i == 0 || e.a[i].n > e.a[i - 1].n);
        if (!ok) { *err = "coste_cardiaco.bordes_m_s debe ser una lista creciente de 4 velocidades (1–20 m/s)"; return false; }
        for (size_t i = 0; i < e.a.size(); i++) p.cc_band_edges[i] = e.a[i].n;
      }
    } else { *err = "«coste_cardiaco» debe ser true/false o un objeto"; return false; }
  }
  // GN1 (KB 1.38.0): "calidad_velocidad": false | {"activa", "radio_max_m", "k_sigma_curvatura", "aceleracion_max_m_s2",
  // "v_min_m_s", "fraccion_rapida", "fraccion_recta_max", "fraccion_curva_min", "fraccion_meseta_baja_confianza",
  // "excluir_mesetas_v200"}. Umbrales de diseño [I] sin calibrar.
  if (v.has("calidad_velocidad")) {
    const auto& k = v["calidad_velocidad"];
    auto& q = o->cfg.racing.speed_quality;
    if (k.type == avoeq::json::Value::BOOL) q.enabled = k.b;
    else if (k.type == avoeq::json::Value::OBJ) {
      q.enabled = k["activa"].boolean(true);
      q.exclude_v200_plateaus = k["excluir_mesetas_v200"].boolean(q.exclude_v200_plateaus);
      struct D { const char* k; double* p; double lo, hi; };
      const D kd[] = {{"radio_max_m", &q.radius_max_m, 30, 1000}, {"k_sigma_curvatura", &q.kappa_k_sigma, 0, 10},
                      {"aceleracion_max_m_s2", &q.accel_max_m_s2, 0.05, 5}, {"v_min_m_s", &q.min_speed_m_s, 0.5, 10},
                      {"fraccion_rapida", &q.fast_fraction, 0.1, 1}, {"fraccion_recta_max", &q.straight_max_fraction, 0, 1},
                      {"fraccion_curva_min", &q.curve_min_fraction, 0, 1}, {"fraccion_meseta_baja_confianza", &q.plateau_low_fraction, 0.05, 1}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const auto& x = k[d.k];
        if (x.type != avoeq::json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { *err = std::string("opción fuera de rango: calidad_velocidad.") + d.k; return false; }
        *d.p = x.n;
      }
      if (!(q.straight_max_fraction <= q.curve_min_fraction)) { *err = "calidad_velocidad: fraccion_recta_max debe ser ≤ fraccion_curva_min"; return false; }
    } else { *err = "«calidad_velocidad» debe ser true/false o un objeto"; return false; }
  }
  // SAT1 (KB 1.51.0): "sat1": false | {"activa", "umbral_g" (7–8), "limite_tramo_pct" (0–10)}. [I] sin calibrar.
  if (v.has("sat1")) {
    const auto& k = v["sat1"];
    auto& r = o->cfg.racing;
    if (k.type == avoeq::json::Value::BOOL) r.sat1 = k.b;
    else if (k.type == avoeq::json::Value::OBJ) {
      r.sat1 = k["activa"].boolean(true);
      struct D { const char* k; double* p; double lo, hi; };
      const D kd[] = {{"umbral_g", &r.sat_axis_g, 7, 8}, {"limite_tramo_pct", &r.sat_gallop_max_pct, 0, 10}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const auto& x = k[d.k];
        if (x.type != avoeq::json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { *err = std::string("opción fuera de rango: sat1.") + d.k; return false; }
        *d.p = x.n;
      }
    } else { *err = "«sat1» debe ser true/false o un objeto"; return false; }
  }
  // ZF1 (KB 1.56.0): "zancada_medida_osea": false | {"activa", "min_zancadas" (5–500), "cobertura_min" (0–1), "aviso_pct" (1–30)}. [I].
  if (v.has("zancada_medida_osea")) {
    const auto& k = v["zancada_medida_osea"];
    auto& z = o->cfg.racing.zf1;
    if (k.type == avoeq::json::Value::BOOL) z.enabled = k.b;
    else if (k.type == avoeq::json::Value::OBJ) {
      z.enabled = k["activa"].boolean(true);
      struct D { const char* k; double* p; double lo, hi; };
      const D kd[] = {{"cobertura_min", &z.min_coverage, 0, 1}, {"aviso_pct", &z.note_pct, 1, 30}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const auto& x = k[d.k];
        if (x.type != avoeq::json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { *err = std::string("opción fuera de rango: zancada_medida_osea.") + d.k; return false; }
        *d.p = x.n;
      }
      if (k.has("min_zancadas")) {
        const auto& x = k["min_zancadas"];
        if (x.type != avoeq::json::Value::NUM || x.n != std::floor(x.n) || x.n < 5 || x.n > 500) { *err = "opción fuera de rango: zancada_medida_osea.min_zancadas"; return false; }
        z.min_strides = (int)x.n;
      }
    } else { *err = "«zancada_medida_osea» debe ser true/false o un objeto"; return false; }
  }
  // OB1 (KB 1.57.0): "modelo_oseo_b": false | {"activo", "metros_estimulo" (20–1000)}. [I].
  if (v.has("modelo_oseo_b")) {
    const auto& k = v["modelo_oseo_b"];
    auto& z = o->cfg.racing.ob1;
    if (k.type == avoeq::json::Value::BOOL) z.enabled = k.b;
    else if (k.type == avoeq::json::Value::OBJ) {
      z.enabled = k["activo"].boolean(true);
      if (k.has("metros_estimulo")) {
        const auto& x = k["metros_estimulo"];
        if (x.type != avoeq::json::Value::NUM || !(x.n >= 20 && x.n <= 1000)) { *err = "opción fuera de rango: modelo_oseo_b.metros_estimulo"; return false; }
        z.stim_min_m = x.n;
      }
    } else { *err = "«modelo_oseo_b» debe ser true/false o un objeto"; return false; }
  }
  // ZT1 (KB 1.50.0): "zancada_tramos": false | {"activa", "distancia_min_m", "hueco_max_s", "v_min_m_s", "error_velocidad_rel",
  // "rango_min_m", "rango_max_m", "rango_v_min_m_s", "incluir_reducida", "cobertura_marcas_min"}. distancia_min y errores [I]; rango plausible [E].
  if (v.has("zancada_tramos")) {
    const auto& k = v["zancada_tramos"];
    auto& z = o->cfg.stride_segments;
    if (k.type == avoeq::json::Value::BOOL) z.enabled = k.b;
    else if (k.type == avoeq::json::Value::OBJ) {
      z.enabled = k["activa"].boolean(true);
      z.include_reduced = k["incluir_reducida"].boolean(z.include_reduced);
      struct D { const char* k; double* p; double lo, hi; };
      const D kd[] = {{"distancia_min_m", &z.min_distance_m, 100, 1000}, {"hueco_max_s", &z.max_gap_s, 0.5, 10},
                      {"v_min_m_s", &z.min_speed_m_s, 1, 15}, {"error_velocidad_rel", &z.speed_rel_error, 0, 0.1},
                      {"rango_min_m", &z.plaus_min_m, 1, 10}, {"rango_max_m", &z.plaus_max_m, 2, 12}, {"rango_v_min_m_s", &z.plaus_min_speed_m_s, 5, 25},
                      {"cobertura_marcas_min", &z.marks_min_coverage, 0.5, 1}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const auto& x = k[d.k];
        if (x.type != avoeq::json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { *err = std::string("opción fuera de rango: zancada_tramos.") + d.k; return false; }
        *d.p = x.n;
      }
      if (!(z.plaus_min_m < z.plaus_max_m)) { *err = "zancada_tramos: rango_min_m debe ser < rango_max_m"; return false; }
    } else { *err = "«zancada_tramos» debe ser true/false o un objeto"; return false; }
  }
  // RI1 (KB 1.53.0): "relleno_imu": false | {"activa", "hueco_min_s", "hueco_max_s", "v_min_m_s", "dv_max_m_s", "dv_max_rel",
  // "a_max_m_s2", "dl_max_rel", "ventana_borde_s", "cadencia_hueco_max_s", "error_velocidad_rel", "rango_min_m", "rango_max_m",
  // "rango_v_min_m_s"}. Todos [I] salvo el rango plausible [E]; solo informativo.
  if (v.has("relleno_imu")) {
    const auto& k = v["relleno_imu"];
    auto& z = o->cfg.imu_gap_fill;
    if (k.type == avoeq::json::Value::BOOL) z.enabled = k.b;
    else if (k.type == avoeq::json::Value::OBJ) {
      z.enabled = k["activa"].boolean(true);
      struct D { const char* k; double* p; double lo, hi; };
      const D kd[] = {{"hueco_min_s", &z.min_gap_s, 0.1, 5}, {"hueco_max_s", &z.max_gap_s, 0.5, 30}, {"v_min_m_s", &z.min_speed_m_s, 0.5, 15},
                      {"dv_max_m_s", &z.max_dv_m_s, 0, 5}, {"dv_max_rel", &z.max_dv_rel, 0, 0.5}, {"a_max_m_s2", &z.max_accel_m_s2, 0, 5},
                      {"dl_max_rel", &z.max_dl_rel, 0, 0.5}, {"ventana_borde_s", &z.edge_window_s, 0, 5}, {"cadencia_hueco_max_s", &z.cadence_max_gap_s, 0.5, 10},
                      {"error_velocidad_rel", &z.speed_rel_error, 0, 0.1}, {"rango_min_m", &z.plaus_min_m, 1, 10}, {"rango_max_m", &z.plaus_max_m, 2, 12},
                      {"rango_v_min_m_s", &z.plaus_min_speed_m_s, 5, 25}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const auto& x = k[d.k];
        if (x.type != avoeq::json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { *err = std::string("opción fuera de rango: relleno_imu.") + d.k; return false; }
        *d.p = x.n;
      }
      if (!(z.min_gap_s < z.max_gap_s)) { *err = "relleno_imu: hueco_min_s debe ser < hueco_max_s"; return false; }
      if (!(z.plaus_min_m < z.plaus_max_m)) { *err = "relleno_imu: rango_min_m debe ser < rango_max_m"; return false; }
    } else { *err = "«relleno_imu» debe ser true/false o un objeto"; return false; }
  }
  // PA1 (KB 1.54.0): "perfil_aceleracion": false | {"activa", "v_min_m_s", "banda_m_s", "puntos_por_banda", "separacion_min_s",
  // "sigma_max_m_s2", "a_fisica_max_m_s2", "z_residuos", "v_potencia_m_s", "bandas_min", "rango_min_m_s", "r2_aviso"}. [I]/[I-raza], solo informativo.
  if (v.has("perfil_aceleracion")) {
    const auto& k = v["perfil_aceleracion"];
    auto& z = o->cfg.accel_profile;
    if (k.type == avoeq::json::Value::BOOL) z.enabled = k.b;
    else if (k.type == avoeq::json::Value::OBJ) {
      z.enabled = k["activa"].boolean(true);
      double per_bin = z.per_bin, min_bins = z.min_bins;
      struct D { const char* k; double* p; double lo, hi; };
      const D kd[] = {{"v_min_m_s", &z.min_speed_m_s, 0.5, 15}, {"banda_m_s", &z.bin_m_s, 0.05, 3}, {"puntos_por_banda", &per_bin, 1, 10},
                      {"separacion_min_s", &z.min_sep_s, 0, 10}, {"sigma_max_m_s2", &z.sigma_max_m_s2, 0.01, 5}, {"a_fisica_max_m_s2", &z.physical_max_m_s2, 1, 30},
                      {"z_residuos", &z.outlier_z, 0.5, 5}, {"v_potencia_m_s", &z.power_min_speed_m_s, 0, 20}, {"bandas_min", &min_bins, 2, 60},
                      {"rango_min_m_s", &z.min_span_m_s, 0, 20}, {"r2_aviso", &z.r2_warn, 0, 1}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const auto& x = k[d.k];
        if (x.type != avoeq::json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { *err = std::string("opción fuera de rango: perfil_aceleracion.") + d.k; return false; }
        *d.p = x.n;
      }
      z.per_bin = (int)std::lround(per_bin); z.min_bins = (int)std::lround(min_bins);
    } else { *err = "«perfil_aceleracion» debe ser true/false o un objeto"; return false; }
  }
  // VD1 (KB 1.67.0): "velocidad_duracion": false | {"activa", "duraciones_s": [s…], "hueco_max_s", "v_fisica_max_m_s"}. [I], solo informativo.
  if (v.has("velocidad_duracion")) {
    const auto& k = v["velocidad_duracion"];
    auto& z = o->cfg.speed_duration;
    if (k.type == avoeq::json::Value::BOOL) z.enabled = k.b;
    else if (k.type == avoeq::json::Value::OBJ) {
      z.enabled = k["activa"].boolean(true);
      struct D { const char* k; double* p; double lo, hi; };
      // VD4 (KB 1.69.0): "cs_m_s" y "d_prima_m" propios (estado.velocidad_critica de la historia), "balance_d_prima": bool,
      // "tramo_min_s", "corte_moderado_pct", "corte_fuerte_pct", "corte_maximo_pct" [I]
      z.balance_enabled = k["balance_d_prima"].boolean(true);
      const D kd[] = {{"hueco_max_s", &z.max_gap_s, 0.1, 30}, {"v_fisica_max_m_s", &z.physical_max_m_s, 5, 30},
                      {"cs_m_s", &z.cs_m_s, 3, 21}, {"d_prima_m", &z.d_prime_m, 5, 3000}, {"tramo_min_s", &z.min_excursion_s, 0, 60},
                      {"corte_moderado_pct", &z.cut_moderate_pct, 1, 99}, {"corte_fuerte_pct", &z.cut_strong_pct, 1, 99},
                      {"corte_maximo_pct", &z.cut_max_pct, 1, 100}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const auto& x = k[d.k];
        if (x.type != avoeq::json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { *err = std::string("opción fuera de rango: velocidad_duracion.") + d.k; return false; }
        *d.p = x.n;
      }
      if (k.has("duraciones_s")) {
        const auto& a = k["duraciones_s"];
        if (a.type != avoeq::json::Value::ARR || a.a.empty() || a.a.size() > 30) { *err = "velocidad_duracion.duraciones_s debe ser una lista de 1 a 30 duraciones"; return false; }
        std::vector<double> ds;
        for (const auto& x : a.a) {
          if (x.type != avoeq::json::Value::NUM || !(x.n >= 1 && x.n <= 3600)) { *err = "opción fuera de rango: velocidad_duracion.duraciones_s (1–3600 s)"; return false; }
          ds.push_back(x.n);
        }
        std::sort(ds.begin(), ds.end()); ds.erase(std::unique(ds.begin(), ds.end()), ds.end());
        z.durations_s = ds;
      }
      if (!(z.cut_moderate_pct < z.cut_strong_pct && z.cut_strong_pct < z.cut_max_pct)) { *err = "velocidad_duracion: los cortes deben ser moderado < fuerte < máximo"; return false; }
    } else { *err = "«velocidad_duracion» debe ser true/false o un objeto"; return false; }
  }
  // PD1 (KB 1.39.0): "pendiente": false | {"activa", "solo_fix", "vacc_max_m", "llano_pct", "ondulado_pct", "ventana_m",
  // "distancia_min_m", "cobertura_min", "histeresis_m", "suavizado_m", "fc_lpm_por_pct", "v_movimiento_m_s"}. [I] sin calibrar.
  if (v.has("pendiente")) {
    const auto& k = v["pendiente"];
    auto& p = o->cfg.slope;
    if (k.type == avoeq::json::Value::BOOL) p.enabled = k.b;
    else if (k.type == avoeq::json::Value::OBJ) {
      p.enabled = k["activa"].boolean(true);
      p.fixed_only = k["solo_fix"].boolean(p.fixed_only);
      struct D { const char* k; double* p; double lo, hi; };
      const D kd[] = {{"vacc_max_m", &p.vacc_max_m, 0.005, 2}, {"llano_pct", &p.flat_pct, 0.1, 10}, {"ondulado_pct", &p.rolling_pct, 0.2, 20},
                      {"ventana_m", &p.window_m, 20, 1000}, {"distancia_min_m", &p.min_distance_m, 50, 5000}, {"cobertura_min", &p.min_coverage, 0.1, 1},
                      {"histeresis_m", &p.gain_hysteresis_m, 0, 10}, {"suavizado_m", &p.smooth_m, 0, 100}, {"fc_lpm_por_pct", &p.hr_bpm_per_pct, 0, 20},
                      {"v_movimiento_m_s", &p.moving_min_m_s, 0.5, 15}};
      for (const auto& d : kd) {
        if (!k.has(d.k)) continue;
        const auto& x = k[d.k];
        if (x.type != avoeq::json::Value::NUM || !(x.n >= d.lo && x.n <= d.hi)) { *err = std::string("opción fuera de rango: pendiente.") + d.k; return false; }
        *d.p = x.n;
      }
      if (!(p.flat_pct <= p.rolling_pct)) { *err = "pendiente: llano_pct debe ser ≤ ondulado_pct"; return false; }
    } else { *err = "«pendiente» debe ser true/false o un objeto"; return false; }
  }
  // training course: "recorrido" {salida, meta, salida_meta: {a:[lat,lon], b:[lat,lon], sentido}, geocerca:[[lat,lon],…], nombre}
  // or "plan_geocercas": the geocercas.json object written by AVO Windows / iPad (Lines with Role/Direction, Fences)
  if (!course_from_options(v, &o->cfg.racing.course, err)) return false;
  // AVO BEACH 1.0.0 (25/11/2026): "marea": {"curva": [[unix_s, altura_m], …], "fuente"} y
  // "playa": {"linea_seca": {"a","b"}, "linea_bajamar": {"a","b"}, "altura_seca_m", "altura_bajamar_m", "orilla_m"}
  if (v.has("marea")) {
    const auto& m = v["marea"];
    if (m.type != avoeq::json::Value::OBJ) { *err = "«marea» debe ser un objeto"; return false; }
    for (const auto& p : m["curva"].a) {
      double t = p[0].num(NAN), h = p[1].num(NAN);
      if (std::isnan(t) || std::isnan(h) || h < -5 || h > 15) { *err = "marea: punto no válido (se espera [unix_s, altura_m])"; return false; }
      o->cfg.beach.tide.push_back({t, h});
    }
    std::sort(o->cfg.beach.tide.begin(), o->cfg.beach.tide.end());
    o->cfg.beach.tide_source = m["fuente"].str("");
  }
  if (v.has("playa")) {
    const auto& pl = v["playa"];
    if (pl.type != avoeq::json::Value::OBJ) { *err = "«playa» debe ser un objeto"; return false; }
    auto line = [&](const avoeq::json::Value& x, avoeq::BeachLine* L, const char* what) {
      if (x.is_null()) return true;
      avoeq::GeoPoint a, b;
      if (!point(x["a"], &a) || !point(x["b"], &b)) { *err = std::string("playa: «") + what + "» necesita a y b [lat, lon]"; return false; }
      L->set = true; L->a_lat = a.lat; L->a_lon = a.lon; L->b_lat = b.lat; L->b_lon = b.lon;
      return true;
    };
    if (!line(pl["linea_seca"], &o->cfg.beach.dry, "linea_seca") || !line(pl["linea_bajamar"], &o->cfg.beach.low, "linea_bajamar")) return false;
    o->cfg.beach.h_dry = pl["altura_seca_m"].num(o->cfg.beach.h_dry);
    o->cfg.beach.h_low = pl["altura_bajamar_m"].num(o->cfg.beach.h_low);
    o->cfg.beach.shore_m = pl["orilla_m"].num(o->cfg.beach.shore_m);
    if (!(o->cfg.beach.h_dry - o->cfg.beach.h_low >= 0.5) || o->cfg.beach.h_dry > 12 || o->cfg.beach.h_low < -3 ||
        !(o->cfg.beach.shore_m >= 5 && o->cfg.beach.shore_m <= 300)) { *err = "playa: alturas u orilla_m fuera de rango"; return false; }
  }
  // manual corrections (absolute GPS time, iTOW ms): "trabajos_manuales": [{"itow0_ms","itow1_ms"}, …] (empty = none),
  // "fases_manuales": {"inicio_trabajo_itow_ms", "fin_trabajo_itow_ms"} (either may be missing)
  if (v.has("trabajos_manuales")) {
    const auto& L = v["trabajos_manuales"];
    if (L.type != avoeq::json::Value::ARR) { *err = "«trabajos_manuales» debe ser una lista"; return false; }
    o->cfg.racing.manual_efforts_set = true;
    for (const auto& e : L.a) {
      double a = e["itow0_ms"].num(NAN), b = e["itow1_ms"].num(NAN);
      if (std::isnan(a) || std::isnan(b) || b <= a) { *err = "trabajo manual: itow0_ms < itow1_ms"; return false; }
      o->cfg.racing.manual_efforts_itow.push_back({a, b});
    }
  }
  if (v.has("fases_manuales")) {
    const auto& f = v["fases_manuales"];
    o->cfg.racing.manual_work_start_itow = f["inicio_trabajo_itow_ms"].num(NAN);
    o->cfg.racing.manual_work_end_itow = f["fin_trabajo_itow_ms"].num(NAN);
  }
  std::string mp = v["modelo_aires"].str("");
  if (!mp.empty()) {
    std::ifstream f(mp, std::ios::binary); if (!f) { *err = "no se puede leer el modelo " + mp; return false; }
    std::ostringstream ss; ss << f.rdbuf();
    o->model = avoeq::load_centroid_model(ss.str(), err);
    if (!o->model) return false;
    o->cfg.gait_model = o->model.get();
  }
  return true;
}
std::vector<std::string> paths_of(const char* const* p, int n) { std::vector<std::string> v; for (int i = 0; i < n; i++) v.push_back(p[i] ? p[i] : ""); return v; }
bool selection(const avoeq::json::Value& v, avoeq::Selection* s, std::string* err) {
  if (v.is_null()) return true;
  std::string t = v["tipo"].str("SESION");
  using K = avoeq::Selection;
  if (t == "SESION") s->kind = K::ALL; else if (t == "TIEMPO") s->kind = K::TIME; else if (t == "DISTANCIA") s->kind = K::DISTANCE;
  else if (t == "AIRE") s->kind = K::GAIT; else if (t == "EVENTO") s->kind = K::EVENT; else if (t == "POSICION") s->kind = K::POSITION;
  else { *err = "tipo de selección desconocido: " + t; return false; }
  s->a = v["a"].num(0); s->b = v["b"].num(0); s->event_id = v["evento"].str(""); s->lat = v["lat"].num(0); s->lon = v["lon"].num(0); s->radius_m = v["radio_m"].num(0);
  std::string g = v["aire"].str("");
  for (int k = 0; k <= 6; k++) if (g == avoeq::gait_code((avoeq::Gait)k) || g == avoeq::gait_name((avoeq::Gait)k)) s->gait = (avoeq::Gait)k;
  if (s->kind == K::GAIT && g.empty()) { *err = "selección por aire sin aire"; return false; }
  return true;
}
}  // namespace

extern "C" {

AVO_EQ_API int avo_eq_analyse_ex(const char* const* paths, int n, const char* options, const volatile int* cancel, char** out) {
  if (!out) return 2;
  *out = nullptr;
  if (!paths || n <= 0) return fail(out, 2, "sin ficheros");
  try {
    Opts o; std::string err;
    if (!parse_opts(options, &o, &err)) return fail(out, 5, err);
    o.cfg.cancel = cancel;
    std::vector<std::string> v = paths_of(paths, n);
    if (!o.cache_dir.empty()) {
      avoeq::CacheResult cr;
      if (!avoeq::analyse_cached(v, o.cache_dir, o.cfg, o.when, o.force, &cr, &err)) return fail(out, 1, err);
      // insert the cache state as the first key
      std::string js = cr.json;
      js.insert(1, "\"cache\":\"" + cr.state + "\",\"fichero_resultado\":\"" + avoeq::json::escape(cr.path) + "\",");
      *out = dup(js);
      return 0;
    }
    avoeq::Session s;
    avoeq::PpkApplyStats ppk;
    if (!avoeq::ingest_prepared(v, o.cfg, &s, &ppk, &err)) return fail(out, 1, err);
    std::string fp = avoeq::fingerprint_files(v, &err);
    avoeq::Analysis a = avoeq::analyse(s, o.cfg, o.when);
    a.ppk = ppk;
    a.input_fingerprint = fp;
    *out = dup(avoeq::to_json(a, s, o.cfg, o.series));
    return 0;
  } catch (const avoeq::Cancelled&) { return fail(out, 4, "análisis cancelado");
  } catch (const std::exception& e) { return fail(out, 3, e.what()); }
}

AVO_EQ_API int avo_eq_compare_ex(const char* const* pa, int na, const char* const* pb, int nb, const char* options, const volatile int* cancel, char** out) {
  if (!out) return 2;
  *out = nullptr;
  if (!pa || na <= 0 || !pb || nb <= 0) return fail(out, 2, "faltan ficheros de alguna sesión");
  try {
    Opts o; std::string err;
    if (!parse_opts(options, &o, &err)) return fail(out, 5, err);
    o.cfg.cancel = cancel;
    avoeq::Selection sa, sb;
    if (!selection(o.raw["seleccion_a"], &sa, &err) || !selection(o.raw["seleccion_b"], &sb, &err)) return fail(out, 5, err);
    avoeq::Session A, B;
    if (!avoeq::ingest_raw(paths_of(pa, na), &A, &err)) return fail(out, 1, err);
    if (!avoeq::ingest_raw(paths_of(pb, nb), &B, &err)) return fail(out, 1, err);
    avoeq::Analysis xa = avoeq::analyse(A, o.cfg, o.when), xb = avoeq::analyse(B, o.cfg, o.when);
    *out = dup(avoeq::comparison_json(avoeq::compare_sessions(xa, xb, sa, sb, o.raw["mismo_recorrido"].boolean(false))));
    return 0;
  } catch (const avoeq::Cancelled&) { return fail(out, 4, "comparación cancelada");
  } catch (const std::exception& e) { return fail(out, 3, e.what()); }
}

AVO_EQ_API int avo_eq_cache_invalidate(const char* dir) {
  if (!dir) return -1;
  try { return avoeq::cache_invalidate(dir); } catch (...) { return -1; }
}

}  // extern "C"
