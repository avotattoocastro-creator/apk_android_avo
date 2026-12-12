// EC1 (cardio 1.5.0, TRAINING 1.21.0, KB 1.48.0): fiabilidad de la lectura por fase, orden de lectura con la
// recuperación primero y tendencia propia de los candidatos ectópicos. Referencias calculadas a mano (Poisson).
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

struct Step { double to, v, hr; };
// Escalones {hasta_s, velocidad, FC}; «premature» = instantes cerca de los que se adelanta un latido un 15 % del RR
// (pausa compensadora completa); con pair = true se adelantan dos seguidos.
CardioResult run(const std::vector<Step>& st, const std::vector<std::pair<double, bool>>& premature, const CardioConfig& c) {
  auto at = [&](double x) { for (const auto& s : st) if (x < s.to) return s; return st.back(); };
  std::vector<double> gt, gv, tb;
  const double T = st.back().to;
  for (int i = 0; i < (int)(T * 10); i++) { gt.push_back(i * 0.1); gv.push_back(at(i * 0.1 + 1e-6).v); }
  double t = 0;
  while (t < T) { t += 60.0 / at(t).hr; tb.push_back(t); }
  for (const auto& pm : premature) {
    size_t i = 1;
    while (i + 3 < tb.size() && tb[i] < pm.first) i++;
    double rr = tb[i] - tb[i - 1];
    tb[i] = tb[i - 1] + 0.85 * rr;
    if (pm.second) tb[i + 1] = tb[i] + 0.85 * rr;
  }
  std::vector<EcgBeat> b;
  for (double x : tb) { EcgBeat e; e.t = x; b.push_back(e); }
  CardioResult r; analyse_rr(b, gt, gv, {}, 0, T, c, &r);
  r.present = true;
  return r;
}
// Paso, trote 4 m/s a 110 lpm, canter 8 m/s a 160 lpm, galope 16 m/s a 205 lpm y vuelta al trote a 140 lpm.
const std::vector<Step> WORK = {{120, 1.5, 80}, {420, 4, 110}, {720, 8, 160}, {780, 16, 205}, {1080, 4, 140}};

const long D0 = 20500;   // 2026-02-16
// Sesión con el recuento por fase ya hecho: recuperación (0–2 min + tardía) con «rb» latidos y «rc» candidatos.
SessionSummary sess(int i, long day, int rb, int rc, bool with_max = true, int rx = 0, int mb = 200, int mc = 0) {
  SessionSummary s;
  s.id = "E" + std::to_string(i); s.horse = "LUNA"; s.date_utc = training_day_text(D0 + day) + "T09:00:00Z";
  s.day = D0 + day;
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480;
  s.moving_s = 1980; s.distance_m = 8000; s.surface = "ARENA";
  CardioSummary& C = s.cardio;
  C.present = true; C.quality = "BUENA";
  C.ph_beats[PH_WARMUP] = 1500; C.ph_interp[PH_WARMUP] = 1;
  C.ph_beats[PH_MAX] = with_max ? mb : 0; C.ph_cand[PH_MAX] = with_max ? mc : 0; C.ph_interp[PH_MAX] = with_max ? 1 : 0;
  C.ph_beats[PH_REC_EARLY] = rb / 2; C.ph_cand[PH_REC_EARLY] = rc - rc / 2; C.ph_complex[PH_REC_EARLY] = rx; C.ph_interp[PH_REC_EARLY] = 1;
  C.ph_beats[PH_REC_LATE] = rb - rb / 2; C.ph_cand[PH_REC_LATE] = rc / 2; C.ph_interp[PH_REC_LATE] = 1;
  return s;
}
const EctopyGroup& grp(const EctopyTrendStatus& t, const char* g) {
  for (const auto& x : t.groups) if (x.group == g) return x;
  return t.groups.front();
}

}  // namespace

EQ_TEST(ectopy_trend, poisson_tail_by_hand) {
  CHECK_NEAR(poisson_upper_tail(0, 3.0), 1.0, 1e-12);
  CHECK_NEAR(poisson_upper_tail(1, 0.5), 1 - std::exp(-0.5), 1e-9);              // 0,393469
  CHECK_NEAR(poisson_upper_tail(3, 1.0), 1 - std::exp(-1.0) * 2.5, 1e-9);         // 0,080301
  CHECK_NEAR(poisson_upper_tail(9, 6.5 / 3.0), 0.000421412, 1e-8);
  CHECK_NEAR(poisson_upper_tail(8, 3.875), 0.0440373, 1e-6);
  CHECK(poisson_upper_tail(2, 0.0) == 0.0);
  CHECK(poisson_upper_tail(5, 2000.0) > 0.999999);                                // μ grande sin desbordar
}

// Análisis: un prematuro aislado en el galope (750 s), una pareja en la recuperación de 0–2 min (820 s) y uno aislado en
// la recuperación tardía (950 s). Se comparan los recuentos con el mismo trabajo sin prematuros.
EQ_TEST(ectopy_trend, analysis_phase_reliability_and_order) {
  CardioConfig c;
  CardioResult base = run(WORK, {}, c);
  CardioResult r = run(WORK, {{750, false}, {820, true}, {950, false}}, c);
  CHECK(r.phases[PH_MAX].duration_s > 0 && r.phases[PH_REC_EARLY].interpretable && r.phases[PH_REC_LATE].interpretable);
  CHECK(r.phases[PH_MAX].candidates - base.phases[PH_MAX].candidates == 1);
  CHECK(r.phases[PH_REC_EARLY].candidates - base.phases[PH_REC_EARLY].candidates == 2);
  CHECK(r.phases[PH_REC_EARLY].complex - base.phases[PH_REC_EARLY].complex == 1);
  CHECK(r.phases[PH_REC_LATE].candidates - base.phases[PH_REC_LATE].candidates == 1);
  CHECK(r.phases[PH_REC_LATE].complex == base.phases[PH_REC_LATE].complex);
  CHECK(r.ectopy_level == base.ectopy_level);   // EC1 no cambia el nivel de A11 (una pareja no es triplete)
  CHECK(std::string(cardio_phase_reliability(PH_MAX)) == "BAJA" && std::string(cardio_phase_reliability(PH_REC_LATE)) == "MEDIA_ALTA");
  json::Value v; std::string err;
  CHECK(json::parse(cardio_json(r, c, false), &v, &err));
  const json::Value& f = v["fases"];
  CHECK(f["MAXIMA"]["fiabilidad_lectura"].str() == "BAJA");
  CHECK(f["RECUPERACION_0_2MIN"]["fiabilidad_lectura"].str() == "MEDIA");
  CHECK(f["RECUPERACION_TARDIA"]["fiabilidad_lectura"].str() == "MEDIA_ALTA");
  CHECK(f["RECUPERACION_0_2MIN"]["complejos"].num(-1) >= 1);
  int rb = r.phases[PH_REC_EARLY].beats + r.phases[PH_REC_LATE].beats, rc = r.phases[PH_REC_EARLY].candidates + r.phases[PH_REC_LATE].candidates;
  CHECK_NEAR(f["RECUPERACION_TARDIA"]["candidatos_por_1000_latidos"].num(-1), 1000.0 * r.phases[PH_REC_LATE].candidates / r.phases[PH_REC_LATE].beats, 0.01);
  const json::Value& e = v["ectopia"]["ec1"];
  CHECK(e["regla"].str() == "EC1" && !e["validado"].boolean(true) && !e["cambia_nivel"].boolean(true));
  CHECK(e["orden_lectura"].a.size() == 4 && e["orden_lectura"][0].str() == "RECUPERACION_0_2MIN" && e["orden_lectura"][3].str() == "MAXIMA");
  CHECK(e["fase_prioritaria"].str() == "RECUPERACION_0_2MIN");
  CHECK((int)e["candidatos_recuperacion"].num(-1) == rc && (int)e["latidos_recuperacion"].num(-1) == rb);
  CHECK((int)e["candidatos_maxima"].num(-1) == r.phases[PH_MAX].candidates);
  CHECK(!e["solo_en_galope"].boolean(true));
  CHECK(e["texto"].str().find("veterinario") != std::string::npos && e["texto"].str().find("No es un diagnóstico") != std::string::npos);
  CHECK(e["etiquetas"]["fiabilidad_MAXIMA"].str() == "E-r/I-raza");
  // solo un prematuro en el galope sobre un trabajo limpio → solo_en_galope (si el trabajo base no tiene candidatos)
  if (base.candidates == 0) {
    CardioResult g = run(WORK, {{750, false}}, c);
    CHECK(json::parse(cardio_json(g, c, false), &v, &err));
    CHECK(v["ectopia"]["ec1"]["solo_en_galope"].boolean(false));
    CHECK(v["ectopia"]["ec1"]["texto"].str().find("poco fiable") != std::string::npos);
  }
  // lectura del análisis en la historia y vuelta por el resumen avo-training-session
  SessionSummary s, s2;
  std::string a = "{\"formato\":\"avo-equine-analysis\",\"cardio\":" + cardio_json(r, c, false) + "}";
  CHECK(json::parse(a, &v, &err));
  CHECK(training_summary_from_analysis(v, TrainingConfig(), &s, &err));
  CHECK(s.cardio.ph_beats[PH_REC_EARLY] == r.phases[PH_REC_EARLY].beats && s.cardio.ph_cand[PH_MAX] == r.phases[PH_MAX].candidates);
  CHECK(s.cardio.ph_complex[PH_REC_EARLY] == r.phases[PH_REC_EARLY].complex && s.cardio.ph_interp[PH_REC_LATE] == 1);
  CHECK(json::parse(training_summary_to_json(s), &v, &err));
  CHECK(training_summary_from_json(v, &s2, &err));
  for (int p = 0; p < PH_COUNT; p++)
    CHECK(s2.cardio.ph_beats[p] == s.cardio.ph_beats[p] && s2.cardio.ph_cand[p] == s.cardio.ph_cand[p] &&
          s2.cardio.ph_complex[p] == s.cardio.ph_complex[p] && s2.cardio.ph_interp[p] == s.cardio.ph_interp[p]);
}

// Línea base de 3 sesiones con 1000 latidos de recuperación y 2 candidatos: λ = (6 + 0,5)/3000 = 2,1667 por 1000.
// 4.ª sesión con 9: esperados 2,17, P(X ≥ 9) = 0,000421 < 0,01 → POR_ENCIMA, razón 4,15.
// 5.ª con 8: línea base (2, 2, 2, 9) → λ = 15,5/4000 = 3,875 por 1000, P(X ≥ 8) = 0,044 → HABITUAL (1 de 3 por encima).
EQ_TEST(ectopy_trend, history_above_own_baseline_by_hand) {
  TrainingConfig c;
  std::vector<SessionSummary> ok = {sess(1, 0, 1000, 2), sess(2, 7, 1000, 2), sess(3, 14, 1000, 2), sess(4, 21, 1000, 9, true, 1)};
  EctopyTrendStatus t = training_ectopy_trend(ok, D0 + 21, c);
  const EctopyGroup& g = grp(t, "RECUPERACION");
  CHECK(t.available && t.state == "POR_ENCIMA" && g.state == "POR_ENCIMA");
  CHECK(g.baseline_n == 3 && g.baseline_beats == 3000 && g.baseline_cand == 6);
  CHECK_NEAR(g.baseline_rate, 2.16667, 1e-4);
  CHECK_NEAR(g.expected, 2.16667, 1e-4);
  CHECK_NEAR(g.p, 0.000421412, 1e-8);
  CHECK_NEAR(g.ratio, 4.15385, 1e-4);
  CHECK(g.recent_n == 3 && g.recent_above == 1 && g.recent_complex == 1);
  CHECK(t.text.find("por encima") != std::string::npos && t.text.find("No es un diagnóstico") != std::string::npos);
  CHECK(grp(t, "MAXIMA").state == "HABITUAL");   // 0 candidatos en el galope
  ok.push_back(sess(5, 28, 1000, 8));
  t = training_ectopy_trend(ok, D0 + 28, c);
  const EctopyGroup& h = grp(t, "RECUPERACION");
  CHECK(h.state == "HABITUAL" && h.baseline_n == 4);
  CHECK_NEAR(h.baseline_rate, 3.875, 1e-6);
  CHECK_NEAR(h.p, 0.0440373, 1e-6);
  CHECK(h.recent_above == 1);
  CHECK(h.series.size() == 5 && h.series[0].state == "SIN_LINEA_BASE" && h.series[3].state == "POR_ENCIMA");
  // JSON
  json::Value v; std::string err;
  CHECK(json::parse(training_ectopy_trend_json(t, c), &v, &err));
  CHECK(v["regla"].str() == "EC1" && v["nivel"].str() == "INFO" && !v["cambia_estado"].boolean(true) && !v["diagnostico"].boolean(true));
  CHECK(v["grupos"][0]["grupo"].str() == "RECUPERACION" && v["grupos"][0]["fiabilidad_lectura"].str() == "MEDIA_ALTA");
  CHECK(v["grupos"][1]["fiabilidad_lectura"].str() == "BAJA");
  CHECK_NEAR(v["grupos"][0]["linea_base"]["por_1000_latidos"].num(0), 3.88, 0.006);
  CHECK(v["parametros"]["etiquetas"]["poisson"].str() == "I");
}

// REPETIDO: línea base (1, 1, 1) → 4.ª con 8 por encima; 5.ª con 8 frente a (1, 1, 1, 8): λ = 11,5/4000 = 2,875 por 1000,
// P(X ≥ 8) = 0,00942 < 0,01 → por encima; 2 de las 3 últimas → REPETIDO.
EQ_TEST(ectopy_trend, history_repeated_and_strata) {
  TrainingConfig c;
  std::vector<SessionSummary> ok = {sess(1, 0, 1000, 1), sess(2, 7, 1000, 1), sess(3, 14, 1000, 1), sess(4, 21, 1000, 8), sess(5, 28, 1000, 8)};
  EctopyTrendStatus t = training_ectopy_trend(ok, D0 + 28, c);
  const EctopyGroup& g = grp(t, "RECUPERACION");
  CHECK_NEAR(g.p, 0.00942197, 1e-7);
  CHECK(g.recent_above == 2 && t.state == "REPETIDO");
  CHECK(t.text.find("2 de las 3 últimas") != std::string::npos);
  // con p_valor 0,005 la 5.ª ya no está por encima → POR_ENCIMA no; queda 1 de 3 → HABITUAL
  TrainingConfig c2; c2.ect.p_value = 0.005;
  CHECK(training_ectopy_trend(ok, D0 + 28, c2).state == "HABITUAL");
  // estratos: las 3 sesiones sin fase MAXIMA no sirven de línea base para una con galope
  std::vector<SessionSummary> mix = {sess(1, 0, 1000, 1, false), sess(2, 7, 1000, 1, false), sess(3, 14, 1000, 1, false), sess(4, 21, 1000, 8)};
  t = training_ectopy_trend(mix, D0 + 21, c);
  CHECK(grp(t, "RECUPERACION").state == "SIN_LINEA_BASE" && grp(t, "RECUPERACION").baseline_n == 0);
  CHECK(t.text.find("faltan sesiones anteriores") != std::string::npos);
  // ventana: línea base de hace más de 120 días no cuenta
  std::vector<SessionSummary> far = {sess(1, 0, 1000, 1), sess(2, 1, 1000, 1), sess(3, 2, 1000, 1), sess(4, 200, 1000, 8)};
  CHECK(grp(training_ectopy_trend(far, D0 + 200, c), "RECUPERACION").state == "SIN_LINEA_BASE");
  // pocos candidatos: 2 con línea base 0 → nunca POR_ENCIMA (mínimo 3)
  std::vector<SessionSummary> few = {sess(1, 0, 1000, 0), sess(2, 7, 1000, 0), sess(3, 14, 1000, 0), sess(4, 21, 1000, 2)};
  CHECK(grp(training_ectopy_trend(few, D0 + 21, c), "RECUPERACION").state == "HABITUAL");
}

EQ_TEST(ectopy_trend, history_missing_data_and_options) {
  TrainingConfig c;
  // sin sesiones / ECG no utilizable / pocos latidos
  CHECK(training_ectopy_trend({}, D0, c).state == "SIN_DATOS" && !training_ectopy_trend({}, D0, c).available);
  SessionSummary bad = sess(1, 0, 1000, 2); bad.cardio.quality = "NO_UTILIZABLE";
  SessionSummary small = sess(2, 1, 60, 0, false);
  small.cardio.ph_interp[PH_MAX] = 0;
  EctopyTrendStatus t = training_ectopy_trend({bad, small}, D0 + 1, c);
  CHECK(t.state == "SIN_DATOS" && t.text.find("Sin tendencia") != std::string::npos);
  // recuperación no interpretable, galope sí → SIN_RECUPERACION
  SessionSummary nr = sess(3, 2, 1000, 2, true, 0, 300, 4);
  nr.cardio.ph_interp[PH_REC_EARLY] = 0; nr.cardio.ph_interp[PH_REC_LATE] = 0;
  t = training_ectopy_trend({nr}, D0 + 2, c);
  CHECK(t.available && t.state == "SIN_RECUPERACION" && grp(t, "MAXIMA").has_last && grp(t, "MAXIMA").last.cand == 4);
  // análisis anteriores sin recuento por fase → nota
  SessionSummary old = sess(4, 3, 1000, 2);
  for (int p = 0; p < PH_COUNT; p++) old.cardio.ph_interp[p] = -1;
  t = training_ectopy_trend({old}, D0 + 3, c);
  CHECK(!t.available && !t.notes.empty() && t.notes[0].find("reanalizarlas") != std::string::npos);
  // JSON sin datos: campos null
  json::Value v; std::string err;
  CHECK(json::parse(training_ectopy_trend_json(t, c), &v, &err));
  CHECK(v["grupos"][0]["ultima"].type == json::Value::NUL && v["grupos"][0]["p_valor"].type == json::Value::NUL);
  // opciones
  TrainingConfig o;
  CHECK(json::parse("{\"ectopia_tendencia\":{\"p_valor\":0.05,\"min_linea_base\":4,\"min_candidatos\":5}}", &v, &err));
  CHECK(training_config_from_json(v, &o, &err));
  CHECK_NEAR(o.ect.p_value, 0.05, 1e-12); CHECK(o.ect.min_baseline == 4 && o.ect.min_candidates == 5);
  CHECK(json::parse("{\"ectopia_tendencia\":{\"p_valor\":0.5}}", &v, &err));
  CHECK(!training_config_from_json(v, &o, &err) && err.find("ectopia_tendencia.p_valor") != std::string::npos);
  CHECK(json::parse("{\"ectopia_tendencia\":{\"sesiones_recientes\":2,\"min_repetidas\":3}}", &v, &err));
  CHECK(!training_config_from_json(v, &o, &err));
  CHECK(json::parse("{\"ectopia_tendencia\":false}", &v, &err));
  TrainingConfig off; CHECK(training_config_from_json(v, &off, &err) && !off.ect.enabled);
  CHECK(training_ectopy_trend({sess(1, 0, 1000, 2)}, D0, off).state == "DESACTIVADO");
}
