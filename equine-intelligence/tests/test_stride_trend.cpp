// ZT2 (TRAINING 1.24.0, KB 1.52.0): tendencia propia de la longitud de zancada por tramos (ZT1). Referencias a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

const long D0 = 20500;   // 2026-02-16
// Sesión con galope por tramos: L m a v m/s, 4 tramos usados, incertidumbre 1,2 %.
SessionSummary sess(int i, long day, double L, double v, int used = 4) {
  SessionSummary s;
  s.id = "Z" + std::to_string(i); s.horse = "LUNA"; s.date_utc = training_day_text(D0 + day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[2].duration_s = 300;
  s.moving_s = 1500; s.distance_m = 7000; s.surface = "ARENA"; s.has_imu = true;
  s.zt[1].used = used; s.zt[1].length_m = L; s.zt[1].speed_m_s = v; s.zt[1].rel_unc = 0.012; s.zt[1].distance_m = 200.0 * used;
  return s;
}

}  // namespace

// Base 6,50, 6,52 y 6,48 m a 15 m/s (mediana 6,50); recientes 6,30, 6,31 y 6,29 (media 6,30 → −3,077 %, −20 cm).
// TE por defecto 2 % (> 1,2 % de ZT1). Límite sostenido 1,96·2·√(1/3 + 1,5708/3) = 3,629 % → no basta; con TE 1,5 %:
// 2,722 % → MAS_CORTA_SOSTENIDA. La última sola frente a la mediana de las 5 anteriores (6,48): −2,932 %, dentro del CMD95
// 1,96·√2·1,5 = 4,158 %.
EQ_TEST(stride_trend, sustained_shortening_by_hand) {
  const double L[] = {6.50, 6.52, 6.48, 6.30, 6.31, 6.29};
  std::vector<SessionSummary> h;
  for (int i = 0; i < 6; i++) h.push_back(sess(i, 10 * i, L[i], 15.0));   // 10 d entre sesiones: sin bloques RB1
  // la segunda se corrió a 16 m/s con 6,879 m: ajustada a 15 m/s = 6,879 − 0,359 = 6,52
  h[1].zt[1].speed_m_s = 16.0; h[1].zt[1].length_m = 6.879;
  // no comparables: velocidad a más del 10 %, otra superficie y un solo tramo
  SessionSummary x = sess(20, 1, 7.5, 17.0), y = sess(21, 2, 6.0, 15.0), z = sess(22, 3, 6.0, 15.0, 1);
  y.surface = "HIERBA";
  h.push_back(x); h.push_back(y); h.push_back(z);
  TrainingConfig c; c.zt.te_default_pct = 1.5;
  TrainingResult r = analyse_training(h, "", c);
  const StrideTrendStatus& t = r.zt;
  CHECK(t.available && t.main_gait == "GALOPE");
  const ZtGait& g = t.gaits[1];
  CHECK(g.last_id == "Z5" && g.comparables == 5);
  CHECK(g.slope_origin == "PUBLICADA");
  CHECK_NEAR(g.slope, 0.359, 1e-9);
  CHECK(!g.te_own);
  CHECK_NEAR(g.te_pct, 1.5, 1e-9);
  CHECK_NEAR(g.mdc_pct, 4.158, 0.001);
  CHECK_NEAR(g.baseline, 6.48, 1e-6);
  CHECK_NEAR(g.change_pct, -2.932, 0.001);   // (6,29 − 6,48) / 6,48
  CHECK(g.sustained_n == 3);
  CHECK_NEAR(g.sustained_baseline, 6.50, 1e-6);
  CHECK_NEAR(g.sustained_pct, -3.077, 0.001);
  CHECK_NEAR(g.sustained_limit_pct, 2.722, 0.001);
  CHECK(g.state == "MAS_CORTA_SOSTENIDA");
  CHECK(t.text.find("acorta") != std::string::npos && t.text.find("Sin calibrar") != std::string::npos);
  CHECK(t.gaits[0].state == "SIN_DATOS" && !t.gaits[0].has_last);
  // con el TE por defecto (2 %), el mismo cambio queda por debajo del límite sostenido (3,629 %)
  TrainingConfig d;
  TrainingResult r2 = analyse_training(h, "", d);
  CHECK_NEAR(r2.zt.gaits[1].sustained_limit_pct, 3.629, 0.001);
  CHECK(r2.zt.gaits[1].state == "DENTRO_DEL_RUIDO");
  // JSON de la historia
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(r, c), &v, &err));
  const json::Value& k = v["estado"]["zancada_tendencia"];
  CHECK(k["regla"].str() == "ZT2" && k["nivel"].str() == "INFO" && !k["validado"].boolean(true) && !k["cambia_estado"].boolean(true));
  CHECK(k["aires"].a.size() == 2 && k["aires"][1]["aire"].str() == "GALOPE");
  CHECK(k["aires"][1]["estado"].str() == "MAS_CORTA_SOSTENIDA");
  CHECK_NEAR(k["aires"][1]["sostenido"]["cambio_cm"].num(0), -20.0, 0.05);
  CHECK(k["aires"][1]["te_origen"].str() == "POR_DEFECTO");
  CHECK(k["aires"][1]["pendiente"]["origen"].str() == "PUBLICADA");
  CHECK(k["aires"][1]["serie"].a.size() == 6);
  CHECK_NEAR(k["aires"][1]["serie"][1]["ajustada_m"].num(0), 6.52, 1e-3);
  CHECK(k["aires"][0]["ultima"].type == json::Value::NUL && k["aires"][0]["te_pct"].type == json::Value::NUL);
  CHECK(k["parametros"]["etiquetas"]["pendiente_galope_m_por_m_s"].str() == "E");
  CHECK(k["parametros"]["etiquetas"]["te_defecto_pct"].str() == "I");
  // el estado del caballo no cambia por ZT2
  TrainingConfig off = c; off.zt.enabled = false;
  TrainingResult r3 = analyse_training(h, "", off);
  CHECK(r3.zt.state == "DESACTIVADO");
  CHECK(r3.level == r.level && r3.reasons == r.reasons);
}

// Pendiente propia: 8 sesiones con L = 2,6 + 0,30·v exacto (v de 13 a 16,5 m/s, DE ≥ 0,5) → b = 0,30, R² = 1; la última,
// a 14 m/s, 6,80 m; comparables a ±10 % (12,6–15,4 m/s) ajustadas a 14 m/s = 6,80 → cambio 0, DENTRO_DEL_RUIDO.
EQ_TEST(stride_trend, own_slope_and_single_session) {
  const double v[] = {13.0, 16.5, 13.5, 16.0, 14.5, 15.0, 15.5, 14.0};
  std::vector<SessionSummary> h;
  for (int i = 0; i < 8; i++) h.push_back(sess(i, 3 * i, 2.6 + 0.30 * v[i], v[i]));
  TrainingConfig c;
  TrainingResult r = analyse_training(h, "", c);
  const ZtGait& g = r.zt.gaits[1];
  CHECK(g.slope_origin == "PROPIA" && g.slope_n == 8);
  CHECK_NEAR(g.slope, 0.30, 1e-9);
  CHECK_NEAR(g.slope_r2, 1.0, 1e-9);
  CHECK(g.comparables == 4);   // 13,0; 13,5; 14,5 y 15,0 (16,5, 16,0 y 15,5 > 15,4)
  CHECK_NEAR(g.change_pct, 0.0, 1e-9);
  CHECK(g.state == "DENTRO_DEL_RUIDO");
  // una sola sesión 30 cm más corta: 5 sesiones a 14 m/s con 6,80 m (cada 10 d, sin bloques RB1) y la última 6,50 m
  // (−4,412 %); TE = max(1 %, 1,2 % de ZT1) = 1,2 % → CMD95 3,326 % → MAS_CORTA (las 3 recientes no van todas por debajo)
  std::vector<SessionSummary> h2;
  for (int i = 0; i < 5; i++) h2.push_back(sess(i, 10 * i, 6.80, 14.0));
  h2.push_back(sess(9, 50, 6.50, 14.0));
  TrainingConfig c1; c1.zt.te_default_pct = 1.0;
  TrainingResult r2 = analyse_training(h2, "", c1);
  CHECK_NEAR(r2.zt.gaits[1].te_pct, 1.2, 1e-9);
  CHECK_NEAR(r2.zt.gaits[1].mdc_pct, 3.326, 0.001);
  CHECK_NEAR(r2.zt.gaits[1].change_pct, -4.412, 0.001);
  CHECK_NEAR(r2.zt.gaits[1].change_m, -0.30, 1e-9);
  CHECK(r2.zt.gaits[1].state == "MAS_CORTA");
  // pendiente propia negativa (confusión) → se descarta y se usa la publicada
  std::vector<SessionSummary> h3;
  for (int i = 0; i < 8; i++) h3.push_back(sess(i, 3 * i, 7.0 - 0.1 * v[i], v[i]));
  TrainingResult r3 = analyse_training(h3, "", c);
  CHECK(r3.zt.gaits[1].slope_origin == "PUBLICADA");
}

// Sin datos, línea base insuficiente, trote con su pendiente, lectura del análisis, ida y vuelta del resumen y opciones.
EQ_TEST(stride_trend, missing_data_trot_parse_and_options) {
  TrainingConfig c;
  // sin tramos
  std::vector<SessionSummary> e = {sess(0, 0, NAN, NAN, 0)};
  TrainingResult r0 = analyse_training(e, "", c);
  CHECK(!r0.zt.available && r0.zt.state == "SIN_DATOS" && r0.zt.text.find("zancada_tramos") != std::string::npos);
  // dos sesiones: SIN_LINEA_BASE
  std::vector<SessionSummary> h = {sess(0, 0, 6.5, 15), sess(1, 3, 6.4, 15)};
  TrainingResult r1 = analyse_training(h, "", c);
  CHECK(r1.zt.available && r1.zt.state == "SIN_LINEA_BASE" && r1.zt.gaits[1].comparables == 1);
  CHECK(std::isnan(r1.zt.gaits[1].change_pct));
  // trote: pendiente publicada 0,46; incertidumbre de ZT1 (2,5 %) por encima del TE por defecto → TE 2,5 %
  std::vector<SessionSummary> t;
  for (int i = 0; i < 4; i++) {
    SessionSummary s = sess(i, 2 * i, NAN, NAN, 0);
    s.zt[0].used = 3; s.zt[0].length_m = 2.70; s.zt[0].speed_m_s = 4.0; s.zt[0].rel_unc = 0.025;
    t.push_back(s);
  }
  t[3].zt[0].speed_m_s = 4.2; t[3].zt[0].length_m = 2.70 + 0.46 * 0.2;
  TrainingResult r2 = analyse_training(t, "", c);
  const ZtGait& g = r2.zt.gaits[0];
  CHECK(r2.zt.main_gait == "TROTE" && g.slope_origin == "PUBLICADA");
  CHECK_NEAR(g.slope, 0.46, 1e-9);
  CHECK_NEAR(g.te_pct, 2.5, 1e-9);
  CHECK_NEAR(g.change_pct, 0.0, 1e-9);   // las anteriores llevadas a 4,2 m/s = 2,792 = la última
  // lectura del análisis (bloque zancada_tramos de ZT1) e ida y vuelta del resumen
  const std::string a = "{\"formato\":\"avo-equine-analysis\",\"zancada_tramos\":{\"presente\":true,\"por_aire\":[{\"aire\":\"GALOPE\",\"tramos\":5,"
                        "\"tramos_usados\":4,\"distancia_m\":820.5,\"longitud_zancada_m\":6.612,\"velocidad_m_s\":15.31,\"incertidumbre_rel\":0.0118}]}}";
  json::Value v; std::string err;
  CHECK(json::parse(a, &v, &err));
  SessionSummary s;
  CHECK(training_summary_from_analysis(v, c, &s, &err));
  CHECK(s.zt[1].used == 4);
  CHECK_NEAR(s.zt[1].length_m, 6.612, 1e-9);
  CHECK_NEAR(s.zt[1].speed_m_s, 15.31, 1e-9);
  CHECK(s.zt[0].used == 0 && std::isnan(s.zt[0].length_m));
  json::Value w; SessionSummary s2;
  CHECK(json::parse(training_summary_to_json(s), &w, &err));
  CHECK(training_summary_from_json(w, &s2, &err));
  CHECK(s2.zt[1].used == 4);
  CHECK_NEAR(s2.zt[1].rel_unc, 0.0118, 1e-9);
  CHECK_NEAR(s2.zt[1].distance_m, 820.5, 1e-9);
  // un resumen sin tramos no escribe el campo
  CHECK(training_summary_to_json(sess(0, 0, NAN, NAN, 0)).find("zancada_tramos") == std::string::npos);
  // opciones
  TrainingConfig o;
  CHECK(json::parse("{\"zancada_tendencia\":{\"te_defecto_pct\":3,\"pendiente_galope_m_por_m_s\":0.28,\"min_tramos\":3}}", &v, &err));
  CHECK(training_config_from_json(v, &o, &err));
  CHECK_NEAR(o.zt.te_default_pct, 3.0, 1e-12);
  CHECK_NEAR(o.zt.slope_gallop, 0.28, 1e-12);
  CHECK(o.zt.min_segments == 3);
  CHECK(json::parse("{\"zancada_tendencia\":{\"te_defecto_pct\":0}}", &v, &err));
  CHECK(!training_config_from_json(v, &o, &err) && err.find("zancada_tendencia.te_defecto_pct") != std::string::npos);
  CHECK(json::parse("{\"zancada_tendencia\":{\"min_comparables\":8,\"max_comparables\":5}}", &v, &err));
  CHECK(!training_config_from_json(v, &o, &err));
  CHECK(json::parse("{\"zancada_tendencia\":false}", &v, &err));
  TrainingConfig o2;
  CHECK(training_config_from_json(v, &o2, &err) && !o2.zt.enabled);
}
