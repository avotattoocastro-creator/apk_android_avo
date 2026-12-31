// VD1 (velocidad_duracion 1.0.0) y VD2 (TRAINING 1.38.0, KB 1.67.0): velocidad media máxima por duración y modelo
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
  CHECK(t.trend == "MAYOR" && t.marks.size() == 1 && t.marks[0].rule == "VD2");
  // con un corte del 6 % queda dentro del umbral y sin marca
  TrainingConfig c; c.vd.change_pct = 6;
  TrainingResult r2 = analyse_training(h, "", c);
  CHECK(r2.vd.trend == "DENTRO_DEL_UMBRAL" && r2.vd.marks.empty());
  json::Value v; std::string err;
  CHECK(json::parse(training_speed_duration_json(r.vd, TrainingConfig()), &v, &err));
  CHECK(v["regla"].str() == "VD2" && v["estado"].str() == "VALIDO" && v["tendencia"].str() == "MAYOR" && v["nivel"].str() == "INFO");
  CHECK(!v["validado"].boolean(true) && !v["cambia_estado"].boolean(true));
  CHECK_NEAR(v["cs_m_s"].num(), 14.0, 1e-9);
  CHECK_NEAR(v["d_prima_m"].num(), 300.0, 1e-6);
  CHECK(v["ventana"]["envolvente"].a.size() == 10 && v["marcas"].a.size() == 1);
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
  CHECK(r4.vd.now.state == "VALIDO" && r4.vd.prev.state == "SIN_DATOS" && r4.vd.trend == "SIN_REFERENCIA" && r4.vd.marks.empty());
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
