// CC1 (cardio 1.4.0, TRAINING 1.19.0, KB 1.46.0): coste cardíaco a velocidad submáxima y V150. Referencias a mano.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include "avo_eq/cardio.h"
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

// Serie RR y velocidad a partir de escalones {hasta_s, velocidad m/s, FC lpm}.
struct Step { double to, v, hr; };
CardioResult run(const std::vector<Step>& st, const CardioConfig& c, bool gnss = true,
                 const std::vector<std::pair<double, double>>& gaps = {}) {
  auto at = [&](double x) { for (const auto& s : st) if (x < s.to) return s; return st.back(); };
  std::vector<double> gt, gv; std::vector<EcgBeat> b; double t = 0;
  const double T = st.back().to;
  if (gnss) for (int i = 0; i < (int)(T * 10); i++) { gt.push_back(i * 0.1); gv.push_back(at(i * 0.1 + 1e-6).v); }
  while (t < T) { t += 60.0 / at(t).hr; EcgBeat e; e.t = t; b.push_back(e); }
  CardioResult r; analyse_rr(b, gt, gv, gaps, 0, T, c, &r);
  r.present = true;
  return r;
}
// Paso, trote 4 m/s a 110 lpm, canter 8 m/s a 160 lpm, galope 16 m/s a 205 lpm y vuelta al trote a 140 lpm.
const std::vector<Step> WORK = {{120, 1.5, 80}, {420, 4, 110}, {720, 8, 160}, {780, 16, 205}, {1080, 4, 140}};

const long D0 = 20500;   // 2026-02-16
SessionSummary sess(int i, long day, double v, double hr, double temp = NAN) {
  SessionSummary s;
  s.id = "C" + std::to_string(i); s.horse = "LUNA"; s.date_utc = training_day_text(D0 + day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480;
  s.moving_s = 1980; s.distance_m = 8000; s.surface = "ARENA"; s.temperature_c = temp;
  s.cardio.present = true; s.cardio.quality = "BUENA"; s.cardio.cc_speed[1] = v; s.cardio.cc_hr[1] = hr;
  return s;
}

}  // namespace

// Útiles: cada tramo de 300 s menos 30 s de descarte = 270 s. Trote 110/(60·4) = 0,458333; canter 160/(60·8) = 0,333333.
// El trote de después del galope (140 lpm) no cuenta; sin épocas entre 10 y 13,3 m/s no hay GALOPE_MEDIO.
EQ_TEST(cardiac_cost, session_bands_by_hand_and_v150) {
  CardioConfig c;
  CardioResult r = run(WORK, c);
  CHECK_NEAR(r.cc[0].beats_per_m, 110.0 / 240.0, 0.002);
  CHECK_NEAR(r.cc[0].useful_s, 270, 5.1);
  CHECK_NEAR(r.cc[0].speed, 4.0, 0.01);
  CHECK(r.cc[0].runs == 1);
  CHECK_NEAR(r.cc[1].beats_per_m, 160.0 / 480.0, 0.002);
  CHECK_NEAR(r.cc[1].useful_s, 270, 5.1);
  CHECK_NEAR(r.cc[1].distance_m, 270 * 8, 41);
  CHECK(std::isnan(r.cc[2].beats_per_m) && !r.cc[2].reason.empty());
  // V150: cruce al entrar en el canter (420 s) a 8 m/s; la V200 no cambia (780 − 60 = 720 s, 16 m/s)
  CHECK_NEAR(r.v150.t_cross, 420, 2.0);
  CHECK_NEAR(r.v150.value, 8.0, 0.3);
  CHECK(r.v150.method == V150_METHOD_CROSSING);
  CHECK_NEAR(r.v200.t_cross, 720, 2.0);
  CHECK_NEAR(r.v200.value, 16.0, 0.3);
  json::Value v; std::string err;
  CHECK(json::parse(cardio_json(r, c, false), &v, &err));
  const json::Value& k = v["coste_cardiaco"];
  CHECK(k["regla"].str() == "CC1" && !k["validado"].boolean(true) && k["bandas"].a.size() == 3);
  CHECK(k["bandas"][1]["banda"].str() == "CANTER");
  CHECK_NEAR(k["bandas"][1]["latidos_por_km"].num(0), 333.33, 2.0);
  CHECK(k["bandas"][2]["latidos_por_m"].type == json::Value::NUL && !k["bandas"][2]["motivo"].str().empty());
  CHECK(v["v150"]["metodo"].str() == "CRUCE_150_10S");
  // lectura del análisis en la historia
  SessionSummary s;
  std::string a = "{\"formato\":\"avo-equine-analysis\",\"cardio\":" + cardio_json(r, c, false) + "}";
  CHECK(json::parse(a, &v, &err));
  CHECK(training_summary_from_analysis(v, TrainingConfig(), &s, &err));
  CHECK_NEAR(s.cardio.cc_hr[1], 160, 1.0);
  CHECK_NEAR(s.cardio.cc_speed[0], 4.0, 0.01);
  CHECK(std::isnan(s.cardio.cc_hr[2]));
  CHECK_NEAR(s.cardio.v150, 8.0, 0.3);
}

EQ_TEST(cardiac_cost, session_limits_and_missing_data) {
  CardioConfig c;
  // 85 s de canter: 55 s útiles < 60 → sin dato; con 95 s sí
  CardioResult a = run({{120, 1.5, 80}, {205, 8, 150}, {400, 1.5, 90}}, c);
  CHECK(std::isnan(a.cc[1].beats_per_m) && a.cc[1].reason.find("mínimo") != std::string::npos);
  CardioResult b = run({{120, 1.5, 80}, {215, 8, 150}, {400, 1.5, 90}}, c);
  CHECK_NEAR(b.cc[1].beats_per_m, 150.0 / 480.0, 0.003);
  // excitación: 160 lpm al paso → sin V150
  CardioResult e = run({{60, 1.5, 80}, {120, 1.5, 160}, {420, 8, 165}}, c);
  CHECK(std::isnan(e.v150.value) && e.v150.reason.find("paso") != std::string::npos);
  // sin GNSS: todo sin dato y con motivo
  CardioResult g = run(WORK, c, false);
  for (int k = 0; k < CC_BANDS; k++) CHECK(std::isnan(g.cc[k].beats_per_m) && !g.cc[k].reason.empty());
  CHECK(std::isnan(g.v150.value));
  // artefacto de 60 s dentro del canter: no suma esos segundos y no corta el tramo
  CardioResult h = run(WORK, c, true, {{500.0, 560.0}});
  CHECK(h.cc[1].runs == 1);
  CHECK_NEAR(h.cc[1].useful_s, 210, 10.1);
  CHECK_NEAR(h.cc[1].beats_per_m, 160.0 / 480.0, 0.003);
  // canter que oscila cada 5 s entre 9,4 y 10,2 m/s (cruza el borde de 10): un solo tramo a 9,8 m/s de media, banda CANTER
  std::vector<Step> osc = {{120, 1.5, 80}};
  for (int i = 0; i < 48; i++) osc.push_back({125.0 + 5 * i, i % 2 ? 10.2 : 9.4, 165});
  osc.push_back({600, 1.5, 90});
  CardioResult w = run(osc, c);
  CHECK(w.cc[1].runs == 1 && std::isnan(w.cc[2].beats_per_m));
  CHECK_NEAR(w.cc[1].speed, 9.8, 0.05);
  CHECK_NEAR(w.cc[1].useful_s, 210, 5.1);
  CHECK_NEAR(w.cc[1].beats_per_m, 165.0 / (60 * 9.8), 0.003);
  // trote tras un canter: 8 > 1,25·4 → no cuenta y lo dice; trote tras otro trote algo más rápido (4,6 ≤ 1,25·4) sí
  CardioResult q = run({{120, 1.5, 80}, {300, 8, 150}, {480, 4.6, 120}, {700, 8, 150}, {760, 16, 200}, {900, 1.5, 90}}, c);
  CHECK(std::isnan(q.cc[0].beats_per_m) && q.cc[0].reason.find("más rápido") != std::string::npos);
  CardioResult q2 = run({{120, 1.5, 80}, {300, 4.8, 116}, {480, 4, 110}, {700, 8, 150}, {900, 1.5, 90}}, c);
  CHECK(q2.cc[0].runs == 2);
  CHECK_NEAR(q2.cc[0].useful_s, 300, 10.1);
  // desactivado
  CardioConfig off; off.cc_enabled = false;
  CardioResult o = run(WORK, off);
  CHECK(std::isnan(o.cc[0].beats_per_m) && std::isnan(o.v150.value));
  CHECK_NEAR(o.v200.value, 16.0, 0.3);
}

// Base 150, 152 y 148 lpm a 8 m/s (mediana 150 → 312,5 latidos/km); recientes 136, 137 y 135 (media 136 → −9,333 %, −14 lpm).
// Límite con TE 4,4 % y n = 3: 1,96·4,4·√(1/3 + 1,5708/3) = 7,983 % → MEJORA_SOSTENIDA. En cambio, la última sola frente a
// la mediana de las 5 anteriores (148) es −8,78 %, dentro del CMD95 de 12,20 %.
EQ_TEST(cardiac_cost, history_sustained_improvement_by_hand) {
  const double hr[] = {150, 152, 148, 136, 137, 135};
  std::vector<SessionSummary> h;
  for (int i = 0; i < 6; i++) h.push_back(sess(i, 4 * i, 8.0, hr[i]));
  // la segunda se corrió a 8,5 m/s con 155 lpm: ajustada a 8 m/s = 155 − 6·0,5 = 152
  h[1].cardio.cc_speed[1] = 8.5; h[1].cardio.cc_hr[1] = 155;
  // no comparables: velocidad a más del 10 %, otra superficie y ECG no utilizable
  SessionSummary x = sess(20, 1, 9.0, 120), y = sess(21, 2, 8.0, 120), z = sess(22, 3, 8.0, 120);
  y.surface = "HIERBA"; z.cardio.quality = "NO_UTILIZABLE";
  h.push_back(x); h.push_back(y); h.push_back(z);
  TrainingConfig c;
  TrainingResult r = analyse_training(h, "", c);
  const CardiacCostStatus& t = r.cc;
  CHECK(t.available && t.main_band == "CANTER");
  const CcBand& b = t.bands[1];
  CHECK(b.comparables == 5 && b.last_id == "C5");
  CHECK_NEAR(b.last, 135.0 / 480.0, 1e-12);
  CHECK_NEAR(b.change_pct, 100.0 * (135.0 - 148.0) / 148.0, 1e-9);
  CHECK_NEAR(b.mdc_pct, 1.96 * std::sqrt(2.0) * 4.4, 1e-9);
  CHECK_NEAR(b.sustained_baseline, 0.3125, 1e-12);
  CHECK_NEAR(b.sustained_pct, -100.0 * 14.0 / 150.0, 1e-9);
  CHECK_NEAR(b.sustained_bpm, -14.0, 1e-9);
  CHECK_NEAR(b.sustained_limit_pct, 7.983, 0.001);
  CHECK(!b.te_own && b.state == "MEJORA_SOSTENIDA" && t.state == "MEJORA_SOSTENIDA");
  CHECK(t.text.find("menos latidos") != std::string::npos && t.text.find("Sin calibrar") != std::string::npos);
  CHECK(t.bands[0].state == "SIN_DATOS" && !t.bands[0].has_last);
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(r, c), &v, &err));
  const json::Value& k = v["estado"]["coste_cardiaco"];
  CHECK(k["regla"].str() == "CC1" && k["nivel"].str() == "INFO" && !k["cambia_estado"].boolean(true));
  CHECK(k["bandas"][1]["serie"].a.size() == 6);
  CHECK_NEAR(k["bandas"][1]["serie"][1]["ajustado_latidos_por_km"].num(0), 1000.0 * 152 / 480.0, 0.06);
  CHECK(k["bandas"][1]["te_origen"].str() == "POR_DEFECTO_TROTONES");
  CHECK(k["bandas"][0]["ultima"].type == json::Value::NUL && k["bandas"][0]["te_pct"].type == json::Value::NUL);
}

// Subida de una sola sesión (170 lpm frente a 150: +13,33 % ≥ 12,20 %) → SUBE; con las tres últimas arriba → SUBE_SOSTENIDO.
// El estado del caballo es el mismo con CC1 activado y desactivado.
EQ_TEST(cardiac_cost, history_rise_never_changes_level) {
  std::vector<SessionSummary> h;
  const double hr[] = {150, 150, 150, 150, 150, 170};
  for (int i = 0; i < 6; i++) h.push_back(sess(i, 4 * i, 8.0, hr[i]));
  TrainingConfig c, off; off.cc.enabled = false;
  TrainingResult r = analyse_training(h, "", c), r0 = analyse_training(h, "", off);
  CHECK(r.cc.bands[1].state == "SUBE");
  CHECK_NEAR(r.cc.bands[1].change_bpm, 20.0, 1e-9);
  CHECK(r0.cc.state == "DESACTIVADO" && !r0.cc.available);
  CHECK(r.level == r0.level && r.reasons == r0.reasons);
  h[3].cardio.cc_hr[1] = 168; h[4].cardio.cc_hr[1] = 166;
  TrainingResult r3 = analyse_training(h, "", c);
  CHECK(r3.cc.bands[1].state == "SUBE_SOSTENIDO");
  CHECK(r3.level == r0.level);
  // dos sesiones anteriores: sin línea base
  std::vector<SessionSummary> few(h.begin(), h.begin() + 3);
  TrainingResult rf = analyse_training(few, "", c);
  CHECK(rf.cc.state == "SIN_LINEA_BASE" && std::isnan(rf.cc.bands[1].change_pct));
  // nada de ECG
  std::vector<SessionSummary> none = {sess(0, 0, 8, 150)}; none[0].cardio = CardioSummary();
  TrainingResult rn = analyse_training(none, "", c);
  CHECK(rn.cc.state == "SIN_DATOS" && !rn.cc.available && !rn.cc.text.empty());
}

// Última a 10,1 m/s (GALOPE_MEDIO) y las anteriores a 9,9 m/s (CANTER): son comparables aunque cambie la banda.
EQ_TEST(cardiac_cost, history_compares_across_band_edge) {
  std::vector<SessionSummary> h;
  for (int i = 0; i < 4; i++) h.push_back(sess(i, 4 * i, 9.9, 170));
  SessionSummary l = sess(4, 16, NAN, NAN); l.cardio.cc_speed[2] = 10.1; l.cardio.cc_hr[2] = 171.2;   // 170 + 6·0,2
  h.push_back(l);
  TrainingConfig c;
  const CardiacCostStatus t = analyse_training(h, "", c).cc;
  CHECK(t.bands[2].comparables == 4);
  CHECK_NEAR(t.bands[2].change_pct, 0.0, 1e-9);
  CHECK(t.bands[2].state == "DENTRO_DEL_RUIDO");
}

// Con temperatura anotada, el TE sale de las sesiones anteriores a las 3 recientes (150, 152, 148 lpm en un bloque de 8 d).
EQ_TEST(cardiac_cost, history_own_typical_error) {
  const double hr[] = {150, 152, 148, 146, 145, 144};
  std::vector<SessionSummary> h;
  for (int i = 0; i < 6; i++) h.push_back(sess(i, 4 * i, 8.0, hr[i], 15));
  double m = (std::log(150.0) + std::log(152.0) + std::log(148.0)) / 3, ss = 0;
  for (int i = 0; i < 3; i++) ss += (std::log(hr[i]) - m) * (std::log(hr[i]) - m);
  double te = 100.0 * (std::exp(std::sqrt(ss / 2)) - 1);   // ≈ 1,34 %
  TrainingConfig c;
  const CcBand b = analyse_training(h, "", c).cc.bands[1];
  CHECK(b.te_own);
  CHECK_NEAR(b.te_pct, te, 1e-9);
  // −3,33 % (media 145 frente a 150) supera 1,96·1,34·0,9257 = 2,43 %: sostenida con el ruido propio, no con el de trotones
  CHECK(b.state == "MEJORA_SOSTENIDA");
  for (auto& s : h) s.temperature_c = NAN;
  CHECK(analyse_training(h, "", c).cc.bands[1].state == "DENTRO_DEL_RUIDO");
}

EQ_TEST(cardiac_cost, summary_roundtrip_options_and_v150_te) {
  SessionSummary s = sess(0, 0, 8.25, 151.5);
  s.cardio.v150 = 7.9;
  json::Value v; std::string err;
  CHECK(json::parse(training_summary_to_json(s), &v, &err));
  SessionSummary b;
  CHECK(training_summary_from_json(v, &b, &err));
  CHECK(b.cardio.cc_hr[1] == 151.5 && b.cardio.cc_speed[1] == 8.25 && std::isnan(b.cardio.cc_hr[0]) && b.cardio.v150 == 7.9);
  // RB1 con la V150: 3 sesiones en 8 d con temperatura → TE propio
  std::vector<SessionSummary> h;
  const double v150[] = {7.8, 8.0, 8.2};
  for (int i = 0; i < 3; i++) { h.push_back(sess(i, 4 * i, 8, 150, 15)); h.back().cardio.v150 = v150[i]; }
  TrainingConfig c;
  bool found = false;
  for (const auto& m : analyse_training(h, "", c).te.metrics)
    if (m.metric == "V150") { found = true; CHECK(m.origin == "PROPIO" && m.est.sessions == 3); CHECK_NEAR(m.est.te_abs, 0.2, 1e-9); }
  CHECK(found);
  // opciones
  TrainingConfig o;
  CHECK(json::parse("{\"coste_cardiaco\":{\"dif_velocidad_pct\":5,\"min_comparables\":4,\"te_defecto_pct\":3}}", &v, &err));
  CHECK(training_config_from_json(v, &o, &err) && o.cc.speed_match_pct == 5 && o.cc.min_baseline == 4 && o.cc.te_default_pct == 3);
  for (const char* bad : {"{\"coste_cardiaco\":{\"sesiones_recientes\":1}}", "{\"coste_cardiaco\":\"si\"}", "{\"coste_cardiaco\":{\"min_comparables\":12}}"}) {
    TrainingConfig x; CHECK(json::parse(bad, &v, &err)); CHECK(!training_config_from_json(v, &x, &err));
  }
  TrainingConfig f; CHECK(json::parse("{\"coste_cardiaco\":false}", &v, &err)); CHECK(training_config_from_json(v, &f, &err) && !f.cc.enabled);
}
