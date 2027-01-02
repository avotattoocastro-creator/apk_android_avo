// Persistence, C API v2 (the same entry points used by JNI, P/Invoke and ctypes) and robustness:
// incomplete sessions, GNSS without IMU, IMU without GNSS, irregular timestamps, long sessions, cancellation.
#include "eq_test.h"
#include "avo_core.h"
#include "avo_eq/avo_eq_c.h"
#include "avo_eq/engine.h"
#include "avo_eq/ingestion.h"
#include "avo_eq/json.h"
#include "avo_eq/store.h"
#include "synth.h"
#include <chrono>
#include <cstring>
#include <filesystem>
#include <fstream>

using namespace avoeq;

#include "raw_writer.h"

static double f095(double) { return 0.95; }
static double a280(double) { return 280; }
static double a600(double) { return 600; }

static Session full_session(double secs, const char* id) {
  Session s; s.session_id = id;
  s.gnss = synth::track({{secs + 4, 1.5, 0}}, 8, nullptr, nullptr, 0.03);
  synth::ImuSpec sp; sp.offset_s = 5.0;   // girth clock is unsigned in the RAW format
  s.imu = synth::imu_shape(secs, f095, a280, a600, sp, 0, 3, 30);
  return s;
}

EQ_TEST(store, raw_untouched_cache_hit_and_invalidation) {
  namespace fs = std::filesystem;
  const char* raw = "eq_store_session.avo";
  std::string dir = "eq_store_dir";
  fs::remove_all(dir); remove(raw);
  CHECK(eqfix::write_raw(raw, full_session(40, "S_STORE")));
  std::string err, fp0 = fingerprint_files({raw}, &err);
  CacheResult r1, r2, r3;
  EngineConfig c;
  CHECK(analyse_cached({raw}, dir, c, "2026-10-24T00:00:00Z", false, &r1, &err));
  CHECK(r1.state == "CALCULADO");
  CHECK(analyse_cached({raw}, dir, c, "2026-10-24T01:00:00Z", false, &r2, &err));
  CHECK(r2.state == "ACIERTO" && r2.json == r1.json);             // same stored analysis, no recomputation
  CHECK(fingerprint_files({raw}, &err) == fp0);                     // RAW file never modified
  EngineConfig c2; c2.cadence.window_s = 8;                          // different parameters: another analysis
  CHECK(analyse_cached({raw}, dir, c2, "x", false, &r3, &err));
  CHECK(r3.state == "CALCULADO" && r3.path != r1.path);
  CHECK(analyse_cached({raw}, dir, c, "y", true, &r3, &err) && r3.state == "RECALCULADO" && r3.path == r1.path);   // forced: replaced, not duplicated
  size_t files = 0; for (auto& e : fs::directory_iterator(dir)) { (void)e; files++; }
  CHECK(files == 2);
  // an analysis from another engine version is detected and removed
  { std::string t = r2.json; size_t p = t.find(ENGINE_VERSION); t.replace(p, strlen(ENGINE_VERSION), "0.9.0"); std::ofstream(dir + "/analisis_viejo_x.json") << t; }
  auto list = cache_list(dir);
  int invalid = 0; for (auto& e : list) if (!e.valid) invalid++;
  CHECK(invalid == 1);
  CHECK(cache_invalidate(dir) == 1);
  CHECK(fingerprint_files({raw}, &err) == fp0);
  fs::remove_all(dir); remove(raw);
}

EQ_TEST(capi, analyse_compare_errors_and_cancel) {
  const char* raw = "eq_capi_a.avo"; const char* raw2 = "eq_capi_b.avo";
  CHECK(eqfix::write_raw(raw, full_session(40, "S_CAPI_A")));
  CHECK(eqfix::write_raw(raw2, full_session(40, "S_CAPI_B")));
  CHECK(avo_eq_api_version() == 2);
  const char* p[] = {raw};
  char* out = nullptr;
  CHECK(avo_eq_analyse_ex(p, 1, "{\"series\":true,\"modo\":\"OFFLINE\",\"clasificador_rendimiento\":\"V2\"}", nullptr, &out) == 0);
  json::Value v; std::string err;
  CHECK(json::parse(out, &v, &err));
  CHECK(v["version_formato"].num() == 2 && v["motor"].str() == ENGINE_VERSION);
  CHECK(v["rendimiento"]["clasificador"].str() == "GAIT_CLASSIFIER_V2");
  CHECK(v["series"]["t"].a.size() == v["series"]["velocidad"].a.size());
  CHECK(!v["series_cincha"]["cadencia_hz"].a.empty());
  CHECK(v["procedencia"]["huella_entrada"].str().size() == 16);
  CHECK(v["unidades_series"]["velocidad"].str() == "m/s");
  avo_eq_free(out);
  // invalid options and missing files: error code and JSON error, never a crash
  CHECK(avo_eq_analyse_ex(p, 1, "{\"modo\":\"MAGIA\"}", nullptr, &out) == 5); CHECK(json::parse(out, &v) && !v["error"].str().empty()); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{no json", nullptr, &out) == 5); avo_eq_free(out);
  // GN1 (KB 1.38.0): opción calidad_velocidad (objeto o booleano; fuera de rango = error)
  CHECK(avo_eq_analyse_ex(p, 1, "{\"calidad_velocidad\":{\"aceleracion_max_m_s2\":0.8,\"excluir_mesetas_v200\":true}}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["calidad_velocidad"]["parametros"]["aceleracion_max_m_s2"].num() == 0.8 &&
        v["calidad_velocidad"]["parametros"]["excluir_mesetas_v200"].boolean(false)); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"calidad_velocidad\":false}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["calidad_velocidad"]["presente"].boolean(true) == false); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"calidad_velocidad\":{\"radio_max_m\":5}}", nullptr, &out) == 5); avo_eq_free(out);
  // ZT1 (KB 1.50.0): opción zancada_tramos (objeto o booleano; fuera de rango = error)
  CHECK(avo_eq_analyse_ex(p, 1, "{\"zancada_tramos\":{\"distancia_min_m\":150,\"incluir_reducida\":true}}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["zancada_tramos"]["parametros"]["distancia_min_m"].num() == 150 &&
        v["zancada_tramos"]["parametros"]["incluir_reducida"].boolean(false)); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"zancada_tramos\":false}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["zancada_tramos"]["presente"].boolean(true) == false && v["zancada_tramos"]["motivo"].str() == "desactivado"); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"zancada_tramos\":{\"distancia_min_m\":50}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"zancada_tramos\":{\"rango_min_m\":9,\"rango_max_m\":8}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"calidad_velocidad\":7}", nullptr, &out) == 5); avo_eq_free(out);
  // RI1 (KB 1.53.0): opción relleno_imu (objeto o booleano; fuera de rango = error)
  CHECK(avo_eq_analyse_ex(p, 1, "{\"relleno_imu\":{\"hueco_max_s\":5,\"dv_max_rel\":0.2}}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["relleno_imu"]["parametros"]["hueco_max_s"].num() == 5 && v["relleno_imu"]["parametros"]["dv_max_rel"].num() == 0.2 &&
        v["relleno_imu"]["regla"].str() == "RI1" && !v["relleno_imu"]["parametros"]["calibrado"].boolean(true)); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"relleno_imu\":false}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["relleno_imu"]["presente"].boolean(true) == false && v["relleno_imu"]["motivo"].str() == "desactivado"); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"relleno_imu\":{\"hueco_max_s\":60}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"relleno_imu\":{\"hueco_min_s\":3,\"hueco_max_s\":2}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"relleno_imu\":\"si\"}", nullptr, &out) == 5); avo_eq_free(out);
  // PA1 (KB 1.54.0): opción perfil_aceleracion (objeto o booleano; fuera de rango = error)
  CHECK(avo_eq_analyse_ex(p, 1, "{\"perfil_aceleracion\":{\"banda_m_s\":0.25,\"puntos_por_banda\":3}}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["perfil_aceleracion"]["parametros"]["banda_m_s"].num() == 0.25 && v["perfil_aceleracion"]["parametros"]["puntos_por_banda"].num() == 3 &&
        v["perfil_aceleracion"]["regla"].str() == "PA1" && !v["perfil_aceleracion"]["parametros"]["calibrado"].boolean(true)); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"perfil_aceleracion\":false}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["perfil_aceleracion"]["presente"].boolean(true) == false && v["perfil_aceleracion"]["motivo"].str() == "desactivado"); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"perfil_aceleracion\":{\"puntos_por_banda\":0}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"perfil_aceleracion\":7}", nullptr, &out) == 5); avo_eq_free(out);
  // VD1 (KB 1.67.0): opción velocidad_duracion (objeto o booleano; fuera de rango = error)
  CHECK(avo_eq_analyse_ex(p, 1, "{\"velocidad_duracion\":{\"duraciones_s\":[60,30,30],\"hueco_max_s\":3}}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["velocidad_duracion"]["regla"].str() == "VD1" && v["velocidad_duracion"]["parametros"]["hueco_max_s"].num() == 3 &&
        v["velocidad_duracion"]["parametros"]["duraciones_s"].a.size() == 2 && v["velocidad_duracion"]["curva"].a.size() == 2 &&
        v["velocidad_duracion"]["curva"][0]["duracion_s"].num() == 30); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"velocidad_duracion\":false}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["velocidad_duracion"]["presente"].boolean(true) == false); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"velocidad_duracion\":{\"duraciones_s\":[0]}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"velocidad_duracion\":{\"duraciones_s\":[]}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"velocidad_duracion\":{\"v_fisica_max_m_s\":2}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"velocidad_duracion\":7}", nullptr, &out) == 5); avo_eq_free(out);
  // VD4 (KB 1.69.0): CS y D′ propias por opción; sin ellas, balance ausente con motivo; cortes desordenados = error
  CHECK(avo_eq_analyse_ex(p, 1, "{}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["velocidad_duracion"]["balance_d_prima"]["regla"].str() == "VD4" &&
        !v["velocidad_duracion"]["balance_d_prima"]["presente"].boolean(true) && v["velocidad_duracion"]["balance_d_prima"]["cs_m_s"].type == json::Value::NUL &&
        v["velocidad_duracion"]["balance_d_prima"]["clase"].type == json::Value::NUL); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"velocidad_duracion\":{\"cs_m_s\":14,\"d_prima_m\":300,\"tramo_min_s\":5}}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["velocidad_duracion"]["balance_d_prima"]["cs_m_s"].num() == 14 && v["velocidad_duracion"]["balance_d_prima"]["d_prima_m"].num() == 300 &&
        v["velocidad_duracion"]["balance_d_prima"]["parametros"]["tramo_min_s"].num() == 5 &&
        !v["velocidad_duracion"]["balance_d_prima"]["validado"].boolean(true)); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"velocidad_duracion\":{\"cs_m_s\":1}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"velocidad_duracion\":{\"d_prima_m\":0}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"velocidad_duracion\":{\"corte_fuerte_pct\":20}}", nullptr, &out) == 5); avo_eq_free(out);
  // SAT1 (KB 1.51.0): opción sat1 (objeto o booleano; fuera de rango = error)
  CHECK(avo_eq_analyse_ex(p, 1, "{\"sat1\":{\"umbral_g\":7.5,\"limite_tramo_pct\":0.5}}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["trabajo_pista"]["cincha"]["saturacion_galope"]["limite_tramo_pct"].num() == 0.5 &&
        v["trabajo_pista"]["cincha"]["saturacion_galope"]["activa"].boolean(false)); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"sat1\":false}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["trabajo_pista"]["cincha"]["saturacion_galope"]["activa"].boolean(true) == false); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"sat1\":{\"umbral_g\":9}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"sat1\":3}", nullptr, &out) == 5); avo_eq_free(out);
  // PD1 (KB 1.39.0): opción pendiente (objeto o booleano; fuera de rango o llano > ondulado = error)
  CHECK(avo_eq_analyse_ex(p, 1, "{\"pendiente\":{\"llano_pct\":1.5,\"solo_fix\":false}}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["pendiente"]["parametros"]["llano_pct"].num() == 1.5 &&
        v["pendiente"]["parametros"]["solo_fix"].boolean(true) == false); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"pendiente\":false}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["pendiente"]["presente"].boolean(true) == false); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"pendiente\":{\"vacc_max_m\":9}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"pendiente\":{\"llano_pct\":3,\"ondulado_pct\":2}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"pendiente\":\"si\"}", nullptr, &out) == 5); avo_eq_free(out);
  // CC1 (KB 1.46.0): opción coste_cardiaco (objeto o booleano; bordes no crecientes o fuera de rango = error)
  CHECK(avo_eq_analyse_ex(p, 1, "{\"coste_cardiaco\":{\"descarte_s\":45,\"bordes_m_s\":[3,5.5,9,13]}}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v)); std::string hash_cc = v["procedencia"]["hash_parametros"].str(); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"coste_cardiaco\":false}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && !hash_cc.empty() && v["procedencia"]["hash_parametros"].str() != hash_cc); avo_eq_free(out);   // la huella de parámetros cambia con la opción
  CHECK(avo_eq_analyse_ex(p, 1, "{\"coste_cardiaco\":{\"bordes_m_s\":[3,9,6,13]}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"coste_cardiaco\":{\"min_utiles_s\":1}}", nullptr, &out) == 5); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(p, 1, "{\"coste_cardiaco\":3}", nullptr, &out) == 5); avo_eq_free(out);
  const char* missing[] = {"no_existe.avo"};
  CHECK(avo_eq_analyse_ex(missing, 1, nullptr, nullptr, &out) == 1); avo_eq_free(out);
  CHECK(avo_eq_analyse_ex(nullptr, 0, nullptr, nullptr, &out) == 2); avo_eq_free(out);
  // cancellation requested before start: stops at the first stage
  volatile int cancel = 1;
  CHECK(avo_eq_analyse_ex(p, 1, nullptr, &cancel, &out) == 4); CHECK(json::parse(out, &v) && v["cancelado"].boolean()); avo_eq_free(out);
  // comparison through the C API
  const char* q[] = {raw2};
  CHECK(avo_eq_compare_ex(p, 1, q, 1, "{\"mismo_recorrido\":true,\"seleccion_a\":{\"tipo\":\"TIEMPO\",\"a\":5,\"b\":30},\"seleccion_b\":{\"tipo\":\"TIEMPO\",\"a\":5,\"b\":30}}", nullptr, &out) == 0);
  CHECK(json::parse(out, &v) && v["formato"].str() == "avo-equine-comparison");
  CHECK(v["recorrido"]["comparable"].boolean());
  avo_eq_free(out);
  remove(raw); remove(raw2);
}

EQ_TEST(robustness, incomplete_session_without_clean_close) {
  const char* raw = "eq_incomplete.avo";
  CHECK(eqfix::write_raw(raw, full_session(30, "S_INCOMPLETE"), false));    // recording interrupted: no closing block
  Session s; std::string err;
  CHECK(ingest_raw({raw}, &s, &err));
  CHECK(!s.clean_close);
  auto a = analyse(s);
  bool flagged = false; for (auto& q : a.quality) if (q.domain == "INTEGRIDAD") for (auto& r : q.reasons) flagged |= r.find("sin cierre limpio") != std::string::npos;
  CHECK(flagged);
  CHECK(!a.gnss.t.empty());
  remove(raw);
}

EQ_TEST(robustness, gnss_only_imu_only_and_irregular_timestamps) {
  Session g; g.gnss = synth::track({{60, 3.0, 0}}, 8, nullptr);
  for (size_t i = 0; i < g.gnss.size(); i += 7) g.gnss[i].itow_ms += 37;    // jittered epochs
  g.gnss.erase(g.gnss.begin() + 100, g.gnss.begin() + 130);              // 3.75 s hole
  auto a = analyse(g);
  CHECK(!a.has_imu);
  bool w = false; for (auto& x : a.warnings) w |= x == "SIN DATOS DE CINCHA";
  CHECK(w);
  CHECK(!a.performance.segments.empty());
  for (auto& p : a.performance.segments) CHECK(std::isnan(p.cadence_mean_hz));
  bool gap_event = false; for (auto& e : a.events) gap_event |= e.type == "PERDIDA_CALIDAD_GNSS";
  CHECK(gap_event);
  Session i; synth::ImuSpec sp; i.imu = synth::imu_shape(60, f095, a280, a600, sp);
  auto b = analyse(i);
  CHECK(!b.has_gnss && b.has_imu);
  CHECK(!b.cadence.empty() && !b.cadence[0].metrics.empty());        // cadence still computed on the girth clock
  for (auto& s : b.performance.segments) CHECK(s.gait == Gait::INSUFFICIENT_DATA || s.gait == Gait::UNKNOWN);
}

EQ_TEST(robustness, long_session_three_imus) {
  const double secs = 1800;   // 30 min, 3 IMUs at 100 Hz, GNSS 8 Hz
  Session s;
  s.gnss = synth::track({{secs + 4, 3.0, 0}}, 8, nullptr, nullptr, 0.03);
  synth::ImuSpec sp; sp.fs = 100; sp.batch = 10;
  for (uint8_t id = 0; id < 3; id++) { auto v = synth::imu_shape(secs, f095, a280, a600, sp, id, 10 + id, 30); s.imu.insert(s.imu.end(), v.begin(), v.end()); }
  auto t0 = std::chrono::steady_clock::now();
  auto a = analyse(s);
  double el = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  REPORT("sesión de 30 min: %zu épocas GNSS, %zu muestras IMU, análisis en %.1f s (con sanitizadores si están activos)\n", s.gnss.size(), s.imu.size(), el);
  CHECK(a.cadence.size() == 3);
  CHECK(a.fusion.windows_total > 2000);
  std::string js = to_json(a, s, EngineConfig(), true);
  json::Value v; CHECK(json::parse(js, &v));
  CHECK(el < 300);
}

// PPK aplicado 1.0.0 (dev60): "ppk_fichero" en avo_eq_analyse_ex → posiciones del PPK, bloque "ppk" y caché distinta.
EQ_TEST(store, capi_ppk_fichero_applies_and_changes_cache) {
  namespace fs = std::filesystem;
  const char* raw = "eq_store_ppk.avo";
  std::string dir = "eq_store_ppk_dir";
  fs::remove_all(dir); remove(raw);
  Session s = full_session(30, "S_PPK");
  for (GnssEpoch& g : s.gnss) g.flags = 0x01 | 0x02;   // receptor en DGNSS, sin RTK en tiempo real
  CHECK(eqfix::write_raw(raw, s));
  // PPK FIX en cada segundo entero, 0,8 m al norte de lo que da el receptor
  PpkResult r;
  r.base_name = "LARE"; r.baseline_km = 3.1;
  for (const GnssEpoch& g : s.gnss) {
    if (g.itow_ms % 1000 != 0) continue;
    PpkEpoch p; p.week = 2400; p.tow_s = g.itow_ms / 1000.0;
    p.lat_deg = g.lat_deg + 0.8 / 111320.0; p.lon_deg = g.lon_deg; p.h_m = g.height_m; p.q = 1; p.sdn = 0.01; p.sde = 0.01;
    r.epochs.push_back(p); r.fix++;
  }
  CHECK(r.epochs.size() > 20);
  const std::string ppk = "eq_store_ppk.ppk.json";
  { std::ofstream(ppk) << ppk_result_json(r, true); }
  const char* paths[] = {raw};
  char* out = nullptr;
  std::string base = "{\"cache_dir\":\"" + dir + "\",\"procesado_utc\":\"2026-12-13T00:00:00Z\"";
  CHECK(avo_eq_analyse_ex(paths, 1, (base + "}").c_str(), nullptr, &out) == 0);
  std::string plain = out ? out : ""; avo_eq_free(out); out = nullptr;
  CHECK(avo_eq_analyse_ex(paths, 1, (base + ",\"ppk_fichero\":\"" + ppk + "\"}").c_str(), nullptr, &out) == 0);
  std::string with = out ? out : ""; avo_eq_free(out); out = nullptr;
  json::Value a, b;
  CHECK(json::parse(plain, &a) && json::parse(with, &b));
  CHECK(!a["ppk"]["aplicado"].boolean(true));
  CHECK(b["ppk"]["aplicado"].boolean(false));
  CHECK(b["ppk"]["base"].str() == "LARE");
  CHECK(b["ppk"]["epocas_corregidas"].num(0) > 100);
  CHECK(a["rtk"]["fix_s"].num(1) == 0);
  CHECK(b["rtk"]["fix_s"].num(0) > 20);
  CHECK(b["ppk"]["tiempo_real"]["dgnss"].num(0) > 100);
  CHECK(a["fichero_resultado"].str() != b["fichero_resultado"].str());   // otra entrada de la caché
  // fichero que no existe o no es un PPK: error de opciones (código 5)
  CHECK(avo_eq_analyse_ex(paths, 1, (base + ",\"ppk_fichero\":\"no_existe.ppk.json\"}").c_str(), nullptr, &out) == 5);
  avo_eq_free(out); out = nullptr;
  fs::remove_all(dir); remove(raw); remove(ppk.c_str());
}
