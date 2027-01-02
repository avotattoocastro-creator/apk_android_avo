// VD1 (velocidad_duracion 1.0.0), VD4 (velocidad_duracion 1.1.0, KB 1.69.0), VD2 (TRAINING 1.38.0, KB 1.67.0) y VD3 (TRAINING 1.39.0, KB 1.68.0): velocidad media máxima por duración y modelo
// velocidad–duración (CS aparente y D′). Valores de referencia calculados a mano sobre datos sintéticos (no validación física).
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/speed_duration.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

// Trayectoria a 1 Hz con velocidad constante por tramos: {duración s, v m/s}. Distancia exacta acumulada.
GnssResult track(const std::vector<std::pair<double, double>>& legs) {
  GnssResult g;
  double t = 0, d = 0;
  g.t.push_back(0); g.dist.push_back(0); g.usable.push_back(1);
  for (const auto& l : legs)
    for (int k = 0; k < (int)l.first; k++) { t += 1; d += l.second; g.t.push_back(t); g.dist.push_back(d); g.usable.push_back(1); }
  return g;
}
const SpeedDurationPoint* at_dur(const SpeedDurationResult& r, double D) {
  for (const auto& p : r.curve) if (p.duration_s == D) return &p;
  return nullptr;
}

const long D0 = 20600;
// Sesión con curva VD1 v(t) = cs + dp/t en las duraciones dadas
SessionSummary sess(int i, long day, double cs, double dp, const std::vector<double>& durs = {10, 20, 30, 45, 60, 90, 120, 180, 240, 300}) {
  SessionSummary s;
  s.id = "V" + std::to_string(i); s.horse = "LUNA"; s.date_utc = training_day_text(D0 + day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[2].duration_s = 300;
  s.moving_s = 1500; s.distance_m = 7000; s.surface = "ARENA";
  for (double D : durs) s.vd.push_back({D, cs + dp / D});
  return s;
}

}  // namespace

// 60 s a 10 m/s, 30 s a 16 m/s y 60 s a 10 m/s:
//  10 y 30 s → 16; 60 s → (30·16 + 30·10)/60 = 13; 90 s → (30·16 + 60·10)/90 = 12; 120 s → (30·16 + 90·10)/120 = 11,5;
//  150 s (toda la sesión) → (480 + 1200)/150 = 11,2; 180 s → sin tramo tan largo (null).
EQ_TEST(velocidad_duracion, vd1_reference_by_hand) {
  SpeedDurationConfig c; c.durations_s = {10, 30, 60, 90, 120, 150, 180};
  SpeedDurationResult r = analyse_speed_duration(track({{60, 10}, {30, 16}, {60, 10}}), c);
  CHECK(r.present && r.reason.empty() && r.windows_rejected == 0);
  CHECK_NEAR(r.longest_segment_s, 150.0, 1e-12);
  CHECK_NEAR(at_dur(r, 10)->v_m_s, 16.0, 1e-9);
  CHECK_NEAR(at_dur(r, 30)->v_m_s, 16.0, 1e-9);
  CHECK_NEAR(at_dur(r, 30)->t0_s, 60.0, 1e-9);
  CHECK_NEAR(at_dur(r, 60)->v_m_s, 13.0, 1e-9);
  CHECK_NEAR(at_dur(r, 60)->distance_m, 780.0, 1e-9);
  CHECK_NEAR(at_dur(r, 90)->v_m_s, 12.0, 1e-9);
  CHECK_NEAR(at_dur(r, 120)->v_m_s, 11.5, 1e-9);
  CHECK_NEAR(at_dur(r, 150)->v_m_s, 11.2, 1e-9);
  CHECK(std::isnan(at_dur(r, 180)->v_m_s));
  json::Value v; std::string err;
  CHECK(json::parse(speed_duration_json(r, c), &v, &err));
  CHECK(v["regla"].str() == "VD1" && v["version"].str() == SPEED_DURATION_VERSION && v["presente"].boolean(false));
  CHECK(v["nivel"].str() == "INFO" && !v["validado"].boolean(true) && !v["cambia_estado"].boolean(true));
  CHECK(v["curva"].a.size() == 7 && v["curva"][6]["v_media_max_m_s"].is_null());
  CHECK_NEAR(v["curva"][2]["v_media_max_m_s"].num(), 13.0, 1e-9);
  CHECK(v["parametros"]["etiquetas"]["duraciones_s"].str() == "I");
}

// Interpolación entre épocas: muestreo cada 2 s a 12 m/s → la ventana de 5 s termina entre dos épocas: 60/5 = 12.
// Huecos: épocas no utilizables o separadas > 2 s parten los tramos; un salto de posición > 21 m/s se descarta.
EQ_TEST(velocidad_duracion, vd1_gaps_interpolation_and_artifacts) {
  GnssResult g;
  for (int k = 0; k <= 30; k++) { g.t.push_back(2.0 * k); g.dist.push_back(24.0 * k); g.usable.push_back(1); }
  SpeedDurationConfig c; c.durations_s = {5, 60};
  SpeedDurationResult r = analyse_speed_duration(g, c);
  CHECK_NEAR(at_dur(r, 5)->v_m_s, 12.0, 1e-9);
  CHECK_NEAR(at_dur(r, 60)->v_m_s, 12.0, 1e-9);
  // con hueco máximo 1,5 s no hay ningún tramo (las épocas van cada 2 s)
  SpeedDurationConfig c2 = c; c2.max_gap_s = 1.5;
  SpeedDurationResult r2 = analyse_speed_duration(g, c2);
  CHECK(r2.present && std::isnan(at_dur(r2, 5)->v_m_s) && r2.longest_segment_s == 0);
  // 40 s a 10 m/s, 3 épocas no utilizables y 40 s a 10 m/s: ninguna ventana de 60 s; la de 30 s sí
  GnssResult h = track({{40, 10}, {4, 10}, {40, 10}});
  for (int k = 41; k <= 43; k++) h.usable[k] = 0;
  SpeedDurationConfig c3; c3.durations_s = {30, 60};
  SpeedDurationResult r3 = analyse_speed_duration(h, c3);
  CHECK_NEAR(at_dur(r3, 30)->v_m_s, 10.0, 1e-9);
  CHECK(std::isnan(at_dur(r3, 60)->v_m_s));
  CHECK_NEAR(r3.longest_segment_s, 40.0, 1e-12);
  // salto de 60 m en 1 s (artefacto) dentro de 30 s a 10 m/s: la ventana de 1 s se descarta; la de 10 s (15 m/s) no
  GnssResult j = track({{10, 10}, {1, 60}, {20, 10}});
  SpeedDurationConfig c4; c4.durations_s = {1, 10};
  SpeedDurationResult r4 = analyse_speed_duration(j, c4);
  CHECK(r4.windows_rejected == 1);
  CHECK_NEAR(at_dur(r4, 1)->v_m_s, 10.0, 1e-9);
  CHECK_NEAR(at_dur(r4, 10)->v_m_s, 15.0, 1e-9);
  // sin GNSS o desactivada
  CHECK(!analyse_speed_duration(GnssResult(), c).present);
  SpeedDurationConfig off; off.enabled = false;
  SpeedDurationResult r5 = analyse_speed_duration(g, off);
  CHECK(!r5.present && r5.reason == "desactivada por opción");
}

// Envolvente v = 14 + 300/t (dos sesiones: una da las duraciones cortas y otra las largas; una tercera más lenta no cuenta).
// Ajuste en 30–240 s (30, 45, 60, 90, 120, 180, 240) → d = 14·t + 300: CS 14, D′ 300 m, D′/CS 21,43 s, R² 1.
// Ventana anterior: v = 13,3 + 300/t → CS 13,3; cambio (14 − 13,3)/13,3 = +5,263 % → MAYOR y marca INFO VD2.
EQ_TEST(velocidad_duracion, vd2_reference_fit_and_trend) {
  std::vector<SessionSummary> h = {sess(0, 0, 13.3, 300), sess(1, 20, 13.3, 300),
                                   sess(2, 50, 14, 300, {10, 20, 30, 45, 60}), sess(3, 60, 12, 200), sess(4, 70, 14, 300, {90, 120, 180, 240, 300})};
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  const SpeedDurationStatus& t = r.vd;
  CHECK(t.available && t.last_id == "V4");
  CHECK(t.now.state == "VALIDO" && t.now.sessions == 3 && t.now.points == 7);
  CHECK_NEAR(t.now.cs_m_s, 14.0, 1e-9);
  CHECK_NEAR(t.now.d_prime_m, 300.0, 1e-6);
  CHECK_NEAR(t.now.d_prime_s, 300.0 / 14.0, 1e-6);
  CHECK_NEAR(t.now.r2, 1.0, 1e-12);
  CHECK(t.now.envelope.size() == 10);
  for (const auto& e : t.now.envelope) {
    CHECK(e.id != "V3");
    CHECK(e.used == (e.duration_s >= 30 && e.duration_s <= 240));
  }
  CHECK(t.prev.state == "VALIDO" && t.prev.sessions == 2);
  CHECK_NEAR(t.prev.cs_m_s, 13.3, 1e-9);
  CHECK_NEAR(t.change_cs_pct, 0.7 / 13.3 * 100.0, 1e-9);
  CHECK_NEAR(t.change_d_prime_pct, 0.0, 1e-6);
  CHECK(t.trend == "MAYOR" && t.marks.size() == 2 && t.marks[0].rule == "VD2" && t.marks[1].rule == "VD3");  // VD3: V4 gasta el 100 % de D′
  // con un corte del 6 % queda dentro del umbral y sin marca
  TrainingConfig c; c.vd.change_pct = 6;
  TrainingResult r2 = analyse_training(h, "", c);
  CHECK(r2.vd.trend == "DENTRO_DEL_UMBRAL" && r2.vd.marks.size() == 1 && r2.vd.marks[0].rule == "VD3");
  json::Value v; std::string err;
  CHECK(json::parse(training_speed_duration_json(r.vd, TrainingConfig()), &v, &err));
  CHECK(v["regla"].str() == "VD2" && v["estado"].str() == "VALIDO" && v["tendencia"].str() == "MAYOR" && v["nivel"].str() == "INFO");
  CHECK(!v["validado"].boolean(true) && !v["cambia_estado"].boolean(true));
  CHECK_NEAR(v["cs_m_s"].num(), 14.0, 1e-9);
  CHECK_NEAR(v["d_prima_m"].num(), 300.0, 1e-6);
  CHECK(v["ventana"]["envolvente"].a.size() == 10 && v["marcas"].a.size() == 2);
  CHECK(v["parametros"]["etiquetas"]["cs_en_psi_o_arabes"].str() == "NV" && v["contexto"]["cs_m_s"].num() == 14.4);
  json::Value w;
  CHECK(json::parse(training_to_json(r, TrainingConfig()), &w, &err));
  CHECK(w["estado"]["velocidad_critica"]["regla"].str() == "VD2");
}

// Casos sin datos, pocos puntos, ajuste no válido (D′ < 0), una sola sesión y desactivado.
EQ_TEST(velocidad_duracion, vd2_edge_cases) {
  std::vector<SessionSummary> none = {sess(0, 0, 14, 300, {})};
  TrainingResult r0 = analyse_training(none, "", TrainingConfig());
  CHECK(!r0.vd.available && r0.vd.now.state == "SIN_DATOS" && std::isnan(r0.vd.now.cs_m_s));
  json::Value v; std::string err;
  CHECK(json::parse(training_speed_duration_json(r0.vd, TrainingConfig()), &v, &err));
  CHECK(v["cs_m_s"].is_null() && v["ultima_fecha"].is_null());
  // solo 10, 20, 30 y 45 s → 2 puntos en 30–240 s
  TrainingResult r1 = analyse_training({sess(0, 0, 14, 300, {10, 20, 30, 45})}, "", TrainingConfig());
  CHECK(r1.vd.available && r1.vd.now.state == "POCOS_PUNTOS" && r1.vd.now.points == 2 && std::isnan(r1.vd.now.cs_m_s));
  // v = 14 − 200/t: D′ = −200 → no válido
  TrainingResult r2 = analyse_training({sess(0, 0, 14, -200)}, "", TrainingConfig());
  CHECK(r2.vd.now.state == "AJUSTE_NO_VALIDO");
  CHECK_NEAR(r2.vd.now.d_prime_m, -200.0, 1e-6);
  // puntos por debajo de 8 m/s (trote) no entran: v = 4 + 100/t
  TrainingResult r3 = analyse_training({sess(0, 0, 4, 100)}, "", TrainingConfig());
  CHECK(r3.vd.now.state == "POCOS_PUNTOS" && r3.vd.now.points == 0);
  // una sola sesión válida: nota y sin ventana anterior
  TrainingResult r4 = analyse_training({sess(0, 0, 14, 300)}, "", TrainingConfig());
  CHECK(r4.vd.now.state == "VALIDO" && r4.vd.prev.state == "SIN_DATOS" && r4.vd.trend == "SIN_REFERENCIA");
  for (const auto& m : r4.vd.marks) CHECK(m.rule != "VD2");   // sin marca VD2 (VD3 sí: la sesión es la envolvente, 100 % de D′)
  bool note = false; for (const auto& n : r4.vd.notes) note = note || n.find("una sola sesión") != std::string::npos;
  CHECK(note);
  // la ventana anterior queda fuera: sesión de hace 100 d no cuenta en ninguna de las dos (42 + 42 = 84 d)
  TrainingResult r5 = analyse_training({sess(0, 0, 14, 300), sess(1, 100, 14, 300, {10})}, "", TrainingConfig());
  CHECK(r5.vd.now.state == "POCOS_PUNTOS" && r5.vd.prev.state == "SIN_DATOS");
  TrainingConfig off; off.vd.enabled = false;
  CHECK(!analyse_training({sess(0, 0, 14, 300)}, "", off).vd.available);
  // ajuste lineal expuesto
  double cs, dp, r2v, sd;
  CHECK(!training_vd_fit_line({60}, {900}, &cs, &dp, &r2v, &sd));
  CHECK(training_vd_fit_line({30, 60, 120}, {720, 1140, 1980}, &cs, &dp, &r2v, &sd));
  CHECK_NEAR(cs, 14.0, 1e-9); CHECK_NEAR(dp, 300.0, 1e-9); CHECK_NEAR(r2v, 1.0, 1e-12);
}

// Lectura del bloque velocidad_duracion del análisis, ida y vuelta del resumen y opciones de la historia.
EQ_TEST(velocidad_duracion, vd2_summary_roundtrip_and_options) {
  const std::string a = "{\"formato\":\"avo-equine-analysis\",\"velocidad_duracion\":{\"regla\":\"VD1\",\"presente\":true,\"curva\":["
                        "{\"duracion_s\":30,\"v_media_max_m_s\":16.2},{\"duracion_s\":60,\"v_media_max_m_s\":15.1},{\"duracion_s\":300,\"v_media_max_m_s\":null}]}}";
  json::Value v; std::string err;
  CHECK(json::parse(a, &v, &err));
  SessionSummary s;
  CHECK(training_summary_from_analysis(v, TrainingConfig(), &s, &err));
  CHECK(s.vd.size() == 2);
  CHECK_NEAR(s.vd[0].first, 30.0, 1e-12); CHECK_NEAR(s.vd[1].second, 15.1, 1e-12);
  json::Value w; SessionSummary s2;
  CHECK(json::parse(training_summary_to_json(s), &w, &err));
  CHECK(training_summary_from_json(w, &s2, &err));
  CHECK(s2.vd.size() == 2);
  CHECK_NEAR(s2.vd[0].second, 16.2, 1e-12); CHECK_NEAR(s2.vd[1].first, 60.0, 1e-12);
  // sin bloque: no se escribe
  SessionSummary s3;
  CHECK(json::parse("{\"formato\":\"avo-equine-analysis\"}", &v, &err));
  CHECK(training_summary_from_analysis(v, TrainingConfig(), &s3, &err));
  CHECK(s3.vd.empty() && training_summary_to_json(s3).find("velocidad_duracion") == std::string::npos);
  TrainingConfig o;
  CHECK(json::parse("{\"velocidad_critica\":{\"dias_ventana\":28,\"ajuste_min_s\":45,\"ajuste_max_s\":180,\"min_puntos\":4,\"cambio_pct\":3}}", &v, &err));
  CHECK(training_config_from_json(v, &o, &err));
  CHECK(o.vd.window_days == 28 && o.vd.min_points == 4);
  CHECK_NEAR(o.vd.fit_min_s, 45.0, 1e-12); CHECK_NEAR(o.vd.fit_max_s, 180.0, 1e-12); CHECK_NEAR(o.vd.change_pct, 3.0, 1e-12);
  CHECK(json::parse("{\"velocidad_critica\":{\"ajuste_min_s\":200,\"ajuste_max_s\":100}}", &v, &err));
  CHECK(!training_config_from_json(v, &o, &err));
  CHECK(json::parse("{\"velocidad_critica\":{\"dias_ventana\":3}}", &v, &err));
  CHECK(!training_config_from_json(v, &o, &err) && err.find("velocidad_critica.dias_ventana") != std::string::npos);
  CHECK(json::parse("{\"velocidad_critica\":false}", &v, &err));
  TrainingConfig o2; CHECK(training_config_from_json(v, &o2, &err) && !o2.vd.enabled);
  CHECK(json::parse("{\"velocidad_critica\":\"si\"}", &v, &err));
  CHECK(!training_config_from_json(v, &o2, &err));
}

// VD3: uso de la D′ aparente por sesión y distancias modeladas. CS 14 m/s y D′ 300 m (envolvente v = 14 + 300/t).
//  Sesión B: 16 m/s en 30 s, 15 en 60 s, 14,5 en 120 s, 12 en 240 s → (v − 14)·D = 60, 60, 60, −480 → D′ usada 60 m (el
//  primer máximo, 30 s), 20 % → SUAVE; esfuerzo relativo = máx v/(14 + 300/D): 16/24 = 66,67 %, 15/19 = 78,95 %,
//  14,5/16,5 = 87,88 %, 12/15,25 = 78,69 % → 87,88 %.
//  Sesión C: 18 m/s en 60 s → (18 − 14)·60 = 240 m, 80 % → FUERTE.
//  Distancias: 200 m ≤ D′ → MENOR_QUE_D_PRIMA; 600 m → 300/14 = 21,43 s < 30 s → FUERA_DEL_AJUSTE; 1000 m → 700/14 = 50 s,
//  20 m/s; 1600 m → 1300/14 = 92,857 s, 17,231 m/s; 4000 m → 3700/14 = 264,3 s > 240 s → FUERA_DEL_AJUSTE;
//  800 m → 35,71 s pero 22,4 m/s > 21 m/s → VELOCIDAD_NO_FISICA.
EQ_TEST(velocidad_duracion, vd3_d_prime_use_reference) {
  TrainingConfig c;
  SpeedDurationStatus::DUse b = training_vd_d_use({{30, 16}, {60, 15}, {120, 14.5}, {240, 12}}, 14, 300, c);
  CHECK_NEAR(b.d_used_m, 60.0, 1e-9);
  CHECK_NEAR(b.d_used_pct, 20.0, 1e-9);
  CHECK_NEAR(b.duration_s, 30.0, 1e-12);
  CHECK_NEAR(b.v_m_s, 16.0, 1e-12);
  CHECK_NEAR(b.effort_pct, 14.5 / 16.5 * 100.0, 1e-9);
  CHECK(b.cls == "SUAVE");
  SpeedDurationStatus::DUse cc = training_vd_d_use({{60, 18}}, 14, 300, c);
  CHECK_NEAR(cc.d_used_pct, 80.0, 1e-9); CHECK(cc.cls == "FUERTE");
  CHECK(training_vd_d_use({{60, 15.5}}, 14, 300, c).cls == "MODERADO");           // 90 m = 30 %
  CHECK(training_vd_d_use({{60, 18.5}}, 14, 300, c).cls == "CERCA_DEL_MAXIMO");   // 270 m = 90 %
  // todo por debajo de la CS: 0 m, SUAVE; esfuerzo relativo sin puntos ≥ 8 m/s en el rango → null
  SpeedDurationStatus::DUse slow = training_vd_d_use({{60, 6}, {120, 5}}, 14, 300, c);
  CHECK_NEAR(slow.d_used_m, 0.0, 1e-12); CHECK(slow.cls == "SUAVE" && std::isnan(slow.effort_pct) && std::isnan(slow.duration_s));
  // sin curva o sin modelo: sin clase
  CHECK(training_vd_d_use({}, 14, 300, c).cls.empty());
  CHECK(training_vd_d_use({{60, 18}}, 14, 0, c).cls.empty());
  // distancias
  CHECK(training_vd_distance(200, 14, 300, 30, 240, c).state == "MENOR_QUE_D_PRIMA");
  SpeedDurationStatus::DistanceModel m600 = training_vd_distance(600, 14, 300, 30, 240, c);
  CHECK(m600.state == "FUERA_DEL_AJUSTE" && std::isnan(m600.time_s) && std::isnan(m600.v_m_s));
  SpeedDurationStatus::DistanceModel m1000 = training_vd_distance(1000, 14, 300, 30, 240, c);
  CHECK(m1000.state == "DENTRO_DEL_AJUSTE"); CHECK_NEAR(m1000.time_s, 50.0, 1e-9); CHECK_NEAR(m1000.v_m_s, 20.0, 1e-9);
  SpeedDurationStatus::DistanceModel m1600 = training_vd_distance(1600, 14, 300, 30, 240, c);
  CHECK_NEAR(m1600.time_s, 1300.0 / 14.0, 1e-9); CHECK_NEAR(m1600.v_m_s, 1600.0 / (1300.0 / 14.0), 1e-9);
  CHECK(training_vd_distance(4000, 14, 300, 30, 240, c).state == "FUERA_DEL_AJUSTE");
  CHECK(training_vd_distance(1000, NAN, 300, 30, 240, c).state == "SIN_MODELO");
  // 800 m → 500/14 = 35,71 s → 22,4 m/s > 21 m/s → VELOCIDAD_NO_FISICA; con solo 60–240 s en el ajuste, 1000 m (50 s) queda fuera
  CHECK(training_vd_distance(800, 14, 300, 30, 240, c).state == "VELOCIDAD_NO_FISICA");
  CHECK(training_vd_distance(1000, 14, 300, 60, 240, c).state == "FUERA_DEL_AJUSTE");
  CHECK(training_vd_distance(1000, 14, 300, NAN, NAN, c).state == "SIN_MODELO");
}

// VD3 en la historia: envolvente de V0 (v = 14 + 300/t, día 0) y dos sesiones posteriores: V1 (día 3, SUAVE, 20 %) y
// V2 (día 5, FUERTE, 80 %). Referencia = día 5: 7 d → V0 (hace 5 d, CERCA_DEL_MAXIMO) y V2 FUERTE cuentan → 2.
// Última clase FUERTE → sin marca VD3 (solo CERCA_DEL_MAXIMO la da).
EQ_TEST(velocidad_duracion, vd3_history_and_json) {
  SessionSummary v1 = sess(1, 3, 14, 300, {}); v1.vd = {{30, 16}, {60, 15}, {120, 14.5}, {240, 12}};
  SessionSummary v2 = sess(2, 5, 14, 300, {}); v2.vd = {{60, 18}};
  std::vector<SessionSummary> h = {sess(0, 0, 14, 300), v1, v2};
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  const SpeedDurationStatus& t = r.vd;
  CHECK(t.now.state == "VALIDO");
  CHECK_NEAR(t.now.cs_m_s, 14.0, 1e-9);
  CHECK(t.use_available && t.uses.size() == 3);
  CHECK(t.uses[0].cls == "CERCA_DEL_MAXIMO" && t.uses[1].cls == "SUAVE" && t.uses[2].cls == "FUERTE");
  CHECK_NEAR(t.uses[0].d_used_pct, 100.0, 1e-6);
  CHECK(t.last_use_class == "FUERTE" && t.strong_recent == 2);
  bool vd3 = false; for (const auto& m : t.marks) vd3 = vd3 || m.rule == "VD3";
  CHECK(!vd3);
  CHECK(t.distances.size() == 7);                // 400, 600, 800, 1000, 1200, 1600, 2000
  CHECK(t.distances[0].state == "FUERA_DEL_AJUSTE");  // 100/14 = 7,1 s
  CHECK_NEAR(t.distances[3].time_s, 50.0, 1e-6);
  json::Value v; std::string err;
  CHECK(json::parse(training_speed_duration_json(t, TrainingConfig()), &v, &err));
  const json::Value& u = v["uso_d_prima"];
  CHECK(u["regla"].str() == "VD3" && u["disponible"].boolean(false) && u["nivel"].str() == "INFO" && !u["cambia_estado"].boolean(true));
  CHECK(u["ultima_clase"].str() == "FUERTE" && u["sesiones_fuertes_recientes"].num() == 2);
  CHECK(u["sesiones"].a.size() == 3 && u["sesiones"][1]["clase"].str() == "SUAVE");
  CHECK_NEAR(u["sesiones"][1]["d_prima_usada_m"].num(), 60.0, 1e-9);
  CHECK(u["distancias_modeladas"][0]["tiempo_s"].is_null() && u["distancias_modeladas"][0]["estado"].str() == "FUERA_DEL_AJUSTE");
  CHECK_NEAR(u["distancias_modeladas"][3]["v_media_m_s"].num(), 20.0, 1e-6);
  CHECK(u["parametros"]["etiquetas"]["d_prima_usada"].str() == "E-r" && u["parametros"]["etiquetas"]["corte_fuerte_pct"].str() == "I");
  // una sesión posterior cercana al máximo → marca INFO VD3
  SessionSummary v3 = sess(3, 6, 14, 300, {}); v3.vd = {{60, 19}};   // 300 m = 100 %
  h.push_back(v3);
  TrainingResult r2 = analyse_training(h, "", TrainingConfig());
  vd3 = false; for (const auto& m : r2.vd.marks) vd3 = vd3 || m.rule == "VD3";
  CHECK(vd3 && r2.vd.last_use_class == "CERCA_DEL_MAXIMO" && r2.vd.strong_recent == 3);
  // sin modelo válido: no disponible, JSON con nulls
  TrainingResult r3 = analyse_training({sess(0, 0, 14, 300, {10, 20, 30, 45})}, "", TrainingConfig());
  CHECK(!r3.vd.use_available && r3.vd.uses.empty() && r3.vd.strong_recent == -1);
  CHECK(json::parse(training_speed_duration_json(r3.vd, TrainingConfig()), &v, &err));
  CHECK(!v["uso_d_prima"]["disponible"].boolean(true) && v["uso_d_prima"]["ultima_clase"].is_null() && v["uso_d_prima"]["sesiones_fuertes_recientes"].is_null());
  // desactivado por opción
  TrainingConfig off; off.vd.d_use_enabled = false;
  TrainingResult r4 = analyse_training(h, "", off);
  CHECK(!r4.vd.use_available && r4.vd.uses.empty());
  CHECK(json::parse(training_speed_duration_json(r4.vd, off), &v, &err));
  CHECK(!v["uso_d_prima"]["activa"].boolean(true));
}

// Opciones JSON de VD3
EQ_TEST(velocidad_duracion, vd3_options) {
  json::Value v; std::string err; TrainingConfig o;
  CHECK(json::parse("{\"velocidad_critica\":{\"uso_d_prima\":true,\"corte_moderado_pct\":20,\"corte_fuerte_pct\":50,\"corte_maximo_pct\":85,"
                    "\"dias_fuertes\":10,\"distancias_m\":[1000,1400],\"v_max_modelada_m_s\":20}}", &v, &err));
  CHECK(training_config_from_json(v, &o, &err));
  CHECK(o.vd.d_use_enabled && o.vd.strong_days == 10 && o.vd.distances_m.size() == 2);
  CHECK_NEAR(o.vd.model_v_max_m_s, 20.0, 1e-12);
  CHECK_NEAR(o.vd.d_use_strong_pct, 50.0, 1e-12); CHECK_NEAR(o.vd.distances_m[1], 1400.0, 1e-12);
  TrainingConfig o2;
  CHECK(json::parse("{\"velocidad_critica\":{\"corte_moderado_pct\":70}}", &v, &err));   // 70 ≥ 60
  CHECK(!training_config_from_json(v, &o2, &err));
  TrainingConfig o3;
  CHECK(json::parse("{\"velocidad_critica\":{\"distancias_m\":[10]}}", &v, &err));
  CHECK(!training_config_from_json(v, &o3, &err) && err.find("distancias_m") != std::string::npos);
  CHECK(json::parse("{\"velocidad_critica\":{\"uso_d_prima\":1}}", &v, &err));
  CHECK(!training_config_from_json(v, &o2, &err));
  CHECK(json::parse("{\"velocidad_critica\":{\"dias_fuertes\":0}}", &v, &err));
  CHECK(!training_config_from_json(v, &o2, &err));
}

// VD4: CS 14 m/s, D′ 300 m; 60 s a 10, 20 s a 17 y 60 s a 10 m/s.
//  gasto 20·(17 − 14) = 60 m → mínimo 240 m (80 %) en t = 80 s; D′ usada 20 % → SUAVE.
//  recuperación 60 s a 10 m/s: D′ − bal = 60·exp(−(14 − 10)·60/300) = 60·e^(−0,8) = 26,9597 m → final 273,040 m (91,01 %).
//  tiempo sobre la CS 20 s, distancia 340 m, un tramo de 20 s.
EQ_TEST(velocidad_duracion, vd4_balance_reference_by_hand) {
  SpeedDurationConfig c; c.cs_m_s = 14; c.d_prime_m = 300;
  SpeedDurationResult r = analyse_speed_duration(track({{60, 10}, {20, 17}, {60, 10}}), c);
  const DPrimeBalance& b = r.balance;
  CHECK(b.present && b.reason.empty());
  CHECK_NEAR(b.min_m, 240.0, 1e-9);
  CHECK_NEAR(b.min_pct, 80.0, 1e-9);
  CHECK_NEAR(b.t_min_s, 80.0, 1e-12);
  CHECK_NEAR(b.used_max_pct, 20.0, 1e-9);
  CHECK_NEAR(b.end_m, 300.0 - 60.0 * std::exp(-0.8), 1e-9);
  CHECK_NEAR(b.end_m, 273.0403, 1e-3);
  CHECK_NEAR(b.time_above_s, 20.0, 1e-12);
  CHECK_NEAR(b.dist_above_m, 340.0, 1e-9);
  CHECK(b.excursions == 1 && b.longest_excursion_s == 20.0 && !b.exceeded && b.cls == "SUAVE");
  // el paso de integración no cambia la recuperación (solución exacta): a 0,5 Hz sale lo mismo
  GnssResult g = track({{60, 10}, {20, 17}, {60, 10}});
  GnssResult h; for (size_t i = 0; i < g.t.size(); i += 2) { h.t.push_back(g.t[i]); h.dist.push_back(g.dist[i]); h.usable.push_back(1); }
  SpeedDurationResult r2 = analyse_speed_duration(h, c);
  CHECK_NEAR(r2.balance.end_m, b.end_m, 1e-9);
  CHECK_NEAR(r2.balance.min_m, 240.0, 1e-9);
  json::Value v; std::string err;
  CHECK(json::parse(speed_duration_json(r, c), &v, &err));
  const json::Value& j = v["velocidad_duracion"].type == json::Value::OBJ ? v["velocidad_duracion"] : v;
  const json::Value& bj = j["balance_d_prima"];
  CHECK(bj["regla"].str() == "VD4" && bj["presente"].boolean(false) && bj["nivel"].str() == "INFO" && !bj["validado"].boolean(true) &&
        !bj["cambia_estado"].boolean(true) && bj["clase"].str() == "SUAVE" && bj["minimo_m"].num() == 240 && bj["final_pct"].num() == 91 &&
        bj["tramos_sobre_cs"].num() == 1 && bj["modelo"].str() == "SKIBA_DIFERENCIAL_VELOCIDAD" && !bj["superado"].boolean(true));
}

// Clases y límites: FUERTE (usa 180 m = 60 %), CERCA_DEL_MAXIMO (285 m = 95 %) y SUPERADO (360 m > D′).
EQ_TEST(velocidad_duracion, vd4_classes_and_exceeded) {
  SpeedDurationConfig c; c.cs_m_s = 14; c.d_prime_m = 300;
  auto cls = [&](double secs, double v) { return analyse_speed_duration(track({{30, 10}, {secs, v}, {30, 10}}), c).balance; };
  DPrimeBalance f = cls(30, 20);                 // 30·6 = 180 m
  CHECK_NEAR(f.used_max_pct, 60.0, 1e-9); CHECK(f.cls == "FUERTE");
  DPrimeBalance m = cls(57, 19);                 // 57·5 = 285 m
  CHECK_NEAR(m.used_max_pct, 95.0, 1e-9); CHECK(m.cls == "CERCA_DEL_MAXIMO" && !m.exceeded);
  DPrimeBalance x = cls(60, 20);                 // 360 m → −60 m
  CHECK_NEAR(x.min_m, -60.0, 1e-9); CHECK(x.exceeded && x.cls == "SUPERADO");
  // por debajo del corte moderado (25 %): 24 %
  DPrimeBalance s = cls(24, 17);                 // 72 m
  CHECK_NEAR(s.used_max_pct, 24.0, 1e-9); CHECK(s.cls == "SUAVE");
  // dos tramos sobre la CS; el de 2 s no cuenta (< 3 s), pero sí gasta
  DPrimeBalance t = analyse_speed_duration(track({{10, 10}, {10, 16}, {20, 10}, {2, 16}, {10, 10}}), c).balance;
  CHECK(t.excursions == 1 && t.longest_excursion_s == 10.0);
  CHECK_NEAR(t.time_above_s, 12.0, 1e-12);
}

// Sin CS/D′, desactivado, huecos y artefactos.
EQ_TEST(velocidad_duracion, vd4_edge_cases) {
  SpeedDurationConfig c;
  SpeedDurationResult r = analyse_speed_duration(track({{60, 16}}), c);
  CHECK(r.present && !r.balance.present && !r.balance.reason.empty() && std::isnan(r.balance.min_m));
  json::Value v; std::string err;
  CHECK(json::parse(speed_duration_json(r, c), &v, &err));
  CHECK(v["balance_d_prima"]["minimo_m"].type == json::Value::NUL && v["balance_d_prima"]["clase"].type == json::Value::NUL &&
        v["balance_d_prima"]["cs_m_s"].type == json::Value::NUL);
  c.cs_m_s = 14; c.d_prime_m = 300; c.balance_enabled = false;
  CHECK(!analyse_speed_duration(track({{60, 16}}), c).balance.present);
  c.balance_enabled = true;
  CHECK(!analyse_speed_duration(GnssResult{}, c).balance.present);
  // hueco de 10 s (> 2 s) en mitad de un tramo a 17 m/s: el hueco no gasta ni recupera
  GnssResult g = track({{10, 17}, {10, 17}});
  GnssResult h; for (size_t i = 0; i < g.t.size(); i++) if (i <= 5 || i >= 15) { h.t.push_back(g.t[i]); h.dist.push_back(g.dist[i]); h.usable.push_back(1); }
  DPrimeBalance b = analyse_speed_duration(h, c).balance;
  CHECK_NEAR(b.gap_s, 10.0, 1e-12);
  CHECK_NEAR(b.min_m, 300.0 - 10 * 3.0, 1e-9);    // 5 + 5 s con datos
  CHECK(b.excursions == 2);
  // intervalo no físico (> 21 m/s): descartado, sin gasto
  GnssResult a = track({{5, 10}, {1, 40}, {5, 10}});
  DPrimeBalance ba = analyse_speed_duration(a, c).balance;
  CHECK(ba.intervals_rejected == 1 && ba.min_m == 300.0 && ba.cls == "SUAVE");
}

// VD4 en la historia (TRAINING 1.40.0): el balance del análisis pasa al resumen (ida y vuelta) y a uso_d_prima.sesiones.
EQ_TEST(velocidad_duracion, vd4_summary_and_history) {
  const std::string a = "{\"formato\":\"avo-equine-analysis\",\"velocidad_duracion\":{\"regla\":\"VD1\",\"presente\":true,\"curva\":["
                        "{\"duracion_s\":30,\"v_media_max_m_s\":16}],\"balance_d_prima\":{\"regla\":\"VD4\",\"presente\":true,\"cs_m_s\":14,"
                        "\"d_prima_m\":300,\"minimo_m\":120,\"d_prima_usada_max_pct\":60,\"clase\":\"FUERTE\"}}}";
  json::Value v; std::string err;
  CHECK(json::parse(a, &v, &err));
  SessionSummary s;
  CHECK(training_summary_from_analysis(v, TrainingConfig(), &s, &err));
  CHECK(s.vd_bal_cls == "FUERTE");
  CHECK_NEAR(s.vd_bal_used_pct, 60.0, 1e-12); CHECK_NEAR(s.vd_bal_min_m, 120.0, 1e-12);
  CHECK_NEAR(s.vd_bal_cs, 14.0, 1e-12); CHECK_NEAR(s.vd_bal_dp, 300.0, 1e-12);
  json::Value w; SessionSummary s2;
  CHECK(json::parse(training_summary_to_json(s), &w, &err));
  CHECK(training_summary_from_json(w, &s2, &err));
  CHECK(s2.vd_bal_cls == "FUERTE");
  CHECK_NEAR(s2.vd_bal_used_pct, 60.0, 1e-12); CHECK_NEAR(s2.vd_bal_dp, 300.0, 1e-12);
  // balance ausente (sin CS/D′): no se escribe
  const std::string b = "{\"formato\":\"avo-equine-analysis\",\"velocidad_duracion\":{\"presente\":true,\"curva\":[],"
                        "\"balance_d_prima\":{\"presente\":false,\"clase\":null}}}";
  SessionSummary s3;
  CHECK(json::parse(b, &v, &err) && training_summary_from_analysis(v, TrainingConfig(), &s3, &err));
  CHECK(s3.vd_bal_cls.empty() && training_summary_to_json(s3).find("balance_d_prima") == std::string::npos);
  // en la historia: la última sesión lleva el balance, las demás null
  SessionSummary v2 = sess(2, 5, 14, 300, {}); v2.vd = {{60, 18}};
  v2.vd_bal_used_pct = 85; v2.vd_bal_min_m = 45; v2.vd_bal_cs = 14; v2.vd_bal_dp = 300; v2.vd_bal_cls = "FUERTE";
  std::vector<SessionSummary> h = {sess(0, 0, 14, 300), v2};
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  CHECK(r.vd.use_available && r.vd.uses.size() == 2);
  CHECK(r.vd.uses[0].bal_cls.empty() && std::isnan(r.vd.uses[0].bal_used_pct));
  CHECK(r.vd.uses[1].bal_cls == "FUERTE"); CHECK_NEAR(r.vd.uses[1].bal_used_pct, 85.0, 1e-12);
  CHECK(json::parse(training_to_json(r, TrainingConfig()), &w, &err));
  const json::Value& ss = w["estado"]["velocidad_critica"]["uso_d_prima"]["sesiones"];
  CHECK(ss.a.size() == 2);
  CHECK(ss[0]["balance_clase"].type == json::Value::NUL && ss[0]["balance_d_prima_usada_pct"].type == json::Value::NUL);
  CHECK(ss[1]["balance_clase"].str() == "FUERTE" && ss[1]["balance_d_prima_usada_pct"].num() == 85 && ss[1]["balance_cs_m_s"].num() == 14);
}
