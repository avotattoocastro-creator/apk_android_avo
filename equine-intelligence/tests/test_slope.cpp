// PD1 (KB 1.39.0, pendiente 1.0.0, TRAINING 1.12.0): pendiente desde la altitud RTK, perfil del trabajo y comparables
// por perfil en la historia. Valores de referencia calculados a mano sobre perfiles sintéticos (simulación, no
// validación física).
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/engine.h"
#include "avo_eq/json.h"
#include "avo_eq/slope.h"
#include "avo_eq/training.h"
#include "eq_test.h"
#include "synth.h"

using namespace avoeq;

namespace {

// 10 Hz a 10 m/s: 1 m por época, distancia = 10·t. Altitud = f(d) (NaN donde mask devuelve false).
GnssResult straight(double secs) {
  GnssResult g;
  for (int i = 0; i <= (int)std::lround(secs * 10); i++) {
    double t = i * 0.1;
    g.t.push_back(t); g.speed.push_back(10.0); g.dist.push_back(10.0 * t); g.usable.push_back(1);
  }
  return g;
}
std::vector<double> alt_of(const GnssResult& g, double (*f)(double)) {
  std::vector<double> h;
  for (double d : g.dist) h.push_back(f(d));
  return h;
}
double up3(double d) { return 100.0 + 0.03 * d + 0.1 * std::sin(2 * synth::PI * d / 5.0); }   // 3 % con oscilación ±0,1 m
double flat(double) { return 50.0; }
double down15(double d) { return 80.0 - 0.015 * d; }
// llano de 600 m con una loma simétrica de 4 m en el centro (subida 100 m al 4 %, bajada 100 m al −4 %)
double bump(double d) { return d < 200 || d > 400 ? 0.0 : d < 300 ? 0.04 * (d - 200) : 4.0 - 0.04 * (d - 300); }

SessionSummary race(int i, double sl, const std::string& profile) {
  SessionSummary s;
  s.id = "P" + std::to_string(i); s.horse = "LUNA"; s.date_utc = training_day_text(20500 + 2 * i);
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480;
  s.moving_s = 1980; s.distance_m = 8000; s.surface = "ARENA";
  s.race.present = true; s.race.breed = "PSI"; s.race.vedba_load_gmin = 20; s.race.sl_ref[0] = sl;
  s.slope_profile = profile; s.slope_auto = true; s.slope_grade_pct = profile == "SUBIDA" ? 3.0 : 0.2;
  return s;
}
bool has_flag(const TrainingResult& r, const char* rule) {
  for (const auto& f : r.sessions.back().kb.flags) if (f.rule == rule) return true;
  return false;
}

}  // namespace

// Regresión altitud–distancia y cortes del perfil (1 % neto, 2 % sostenido; ambos ≥).
EQ_TEST(pendiente, pd1_fit_and_profile_thresholds) {
  std::vector<double> d = {0, 10, 20, 30, 40}, h = {5, 5.2, 5.4, 5.6, 5.8};
  CHECK_NEAR(slope_fit(d, h, 0, 4), 0.02, 1e-12);
  std::vector<double> h2 = {5, NAN, 5.4, 5.6, NAN};   // los NaN no cuentan
  CHECK_NEAR(slope_fit(d, h2, 0, 4), 0.02, 1e-12);
  std::vector<double> h3 = {NAN, NAN, 5.4, NAN, NAN};
  CHECK(std::isnan(slope_fit(d, h3, 0, 4)));           // < 3 puntos
  SlopeConfig c;
  CHECK(slope_profile(1.0, 1.2, c) == "SUBIDA");
  CHECK(slope_profile(0.99, 1.5, c) == "LLANO");
  CHECK(slope_profile(-1.0, -1.2, c) == "BAJADA");
  CHECK(slope_profile(0.2, -2.0, c) == "ONDULADO");
  CHECK(slope_profile(0.2, NAN, c) == "LLANO");
  CHECK(slope_profile(NAN, 3.0, c) == "");
  SlopeConfig c2; c2.flat_pct = 2.0; c2.rolling_pct = 4.0;   // configurables
  CHECK(slope_profile(1.5, 3.0, c2) == "LLANO");
}

// Subida del 3 % en 600 m con oscilación del jinete ±0,1 m: pendiente 3 %, desnivel neto 18 m, positivo ≈ 18 m.
EQ_TEST(pendiente, pd1_segment_uphill_flat_down_and_rolling) {
  GnssResult g = straight(60);   // 600 m
  SlopeConfig c;
  SlopeSegment u = slope_segment(g, alt_of(g, up3), 0, 60, c);
  CHECK(u.present && u.profile == "SUBIDA");
  CHECK_NEAR(u.distance_m, 600.0, 1e-6);
  CHECK_NEAR(u.coverage, 1.0, 1e-9);
  CHECK_NEAR(u.grade_pct, 3.0, 0.01);
  CHECK_NEAR(u.net_m, 18.0, 0.1);
  CHECK_NEAR(u.gain_m, 18.0, 1.0);
  CHECK(u.loss_m < 0.6);
  CHECK_NEAR(u.max_window_pct, 3.0, 0.05);
  SlopeSegment f = slope_segment(g, alt_of(g, flat), 0, 60, c);
  CHECK(f.profile == "LLANO" && std::fabs(f.grade_pct) < 1e-9 && f.gain_m == 0 && f.loss_m == 0);
  SlopeSegment dn = slope_segment(g, alt_of(g, down15), 0, 60, c);
  CHECK(dn.profile == "BAJADA");
  CHECK_NEAR(dn.grade_pct, -1.5, 1e-6);
  CHECK_NEAR(dn.loss_m, 9.0, 1.0);
  // loma simétrica: pendiente neta ≈ 0 pero un tramo de 100 m al 4 % → ONDULADO; desnivel ±4 m
  SlopeSegment b = slope_segment(g, alt_of(g, bump), 0, 60, c);
  CHECK(b.profile == "ONDULADO");
  CHECK(std::fabs(b.grade_pct) < 0.05);
  CHECK_NEAR(std::fabs(b.max_window_pct), 4.0, 0.1);
  CHECK_NEAR(b.gain_m, 4.0, 1.0);
  CHECK_NEAR(b.loss_m, 4.0, 1.0);
}

// Sin datos suficientes: tramo corto, cobertura de altitud < 70 %, tramo vacío.
EQ_TEST(pendiente, pd1_segment_without_enough_data) {
  GnssResult g = straight(60);
  SlopeConfig c;
  std::vector<double> h = alt_of(g, up3);
  SlopeSegment s = slope_segment(g, h, 0, 15, c);       // 150 m < 200 m
  CHECK(s.present && s.profile.empty() && s.reason == "tramo corto");
  CHECK_NEAR(s.grade_pct, 3.0, 0.05);                   // la pendiente sí se calcula
  for (size_t i = 0; i < h.size(); i++) if (g.dist[i] >= 300 && g.dist[i] < 550) h[i] = NAN;   // 250 m sin altitud
  SlopeSegment z = slope_segment(g, h, 0, 60, c);
  CHECK(z.profile.empty() && z.reason == "altitud RTK insuficiente en el tramo");
  CHECK(z.coverage < 0.7 && z.coverage > 0.55);
  SlopeConfig c2; c2.min_coverage = 0.5;
  CHECK(slope_segment(g, h, 0, 60, c2).profile == "SUBIDA");
  CHECK(!slope_segment(g, h, 70, 80, c).present);
  CHECK(!slope_segment(g, h, 10, 10, c).present);
  CHECK(!slope_segment(GnssResult(), {}, 0, 10, c).present);
}

// Filtro de épocas: RTK FIXED y vAcc ≤ 0,10 m (FLOAT solo con solo_fix = false).
EQ_TEST(pendiente, pd1_altitude_filter) {
  Session s;
  GnssResult g;
  const uint8_t FIX = 0x01 | 0x02 | (2 << 6), FLT = 0x01 | 0x02 | (1 << 6), SPP = 0x01;
  const uint8_t fl[5] = {FIX, FLT, FIX, SPP, FIX};
  const double va[5] = {0.03, 0.05, 0.2, 0.03, 0.03};
  for (int i = 0; i < 5; i++) {
    GnssEpoch e; e.fix_type = 3; e.flags = fl[i]; e.vacc_m = va[i]; e.hmsl_m = 10 + i;
    s.gnss.push_back(e); g.t.push_back(i); g.usable.push_back(i == 4 ? 0 : 1);
  }
  SlopeConfig c;
  std::vector<double> h = slope_altitudes(s, g, c);
  CHECK(h[0] == 10 && std::isnan(h[1]) && std::isnan(h[2]) && std::isnan(h[3]) && std::isnan(h[4]));
  SlopeConfig c2; c2.fixed_only = false;
  std::vector<double> h2 = slope_altitudes(s, g, c2);
  CHECK(h2[0] == 10 && h2[1] == 11 && std::isnan(h2[2]) && std::isnan(h2[3]));
}

// Motor completo: 120 s rectos a 10 m/s con altitud +2 % → bloque «pendiente» SUBIDA, FC orientativa 2·5 = 10 lpm
// (8–12); sin altitud RTK FIXED → presente false y perfil null. La historia lee el perfil AUTO del análisis.
namespace {
double v10(double) { return 10.0; }
double w0(double) { return 0.0; }
}  // namespace
EQ_TEST(pendiente, pd1_engine_block_and_summary) {
  Session s; s.gnss = synth::track_fn(120, 10, v10, w0, 0.0);
  for (size_t i = 0; i < s.gnss.size(); i++) s.gnss[i].hmsl_m = 30.0 + 0.02 * 10.0 * (s.gnss[i].itow_ms - 345600000) / 1000.0;
  EngineConfig c;
  Analysis a = analyse(s, c);
  CHECK(a.slope.present);
  CHECK(a.slope.profile == "SUBIDA");
  CHECK_NEAR(a.slope.grade_pct, 2.0, 0.1);
  CHECK_NEAR(a.slope.hr_extra_bpm, 10.0, 0.5);
  CHECK_NEAR(a.slope.hr_extra_lo, 8.0, 0.5);
  CHECK(!a.slope.split_grade_pct.empty());
  for (double x : a.slope.split_grade_pct) if (std::isfinite(x)) CHECK_NEAR(x, 2.0, 0.1);
  std::string js = to_json(a, s, c);
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  CHECK(v["pendiente"]["presente"].boolean(false) && v["pendiente"]["perfil"].str() == "SUBIDA" && v["pendiente"]["regla"].str() == "PD1");
  CHECK(v["pendiente"]["parametros"]["calibrado"].boolean(true) == false);
  CHECK(v["pendiente"]["nivel"].str() == "INFO");
  SessionSummary sum;
  CHECK(training_summary_from_analysis(v, TrainingConfig(), &sum, &err));
  CHECK(sum.slope_profile == "SUBIDA" && sum.slope_auto);
  CHECK_NEAR(sum.slope_grade_pct, 2.0, 0.1);
  // parámetros en el hash
  EngineConfig c2; c2.slope.flat_pct = 1.5;
  CHECK(params_hash(c) != params_hash(c2));
  // FLOAT con vAcc de decímetros: sin perfil
  Session f = s; for (auto& e : f.gnss) { e.flags = 0x01 | 0x02 | (1 << 6); e.vacc_m = 0.3; }
  Analysis af = analyse(f, c);
  CHECK(!af.slope.present && af.slope.profile.empty());
  json::Value vf; CHECK(json::parse(to_json(af, f, c), &vf, &err));
  CHECK(vf["pendiente"]["perfil"].is_null() && !vf["pendiente"]["motivo"].str().empty());
}

// Ficha de campo: «cuesta» manda sobre el perfil automático; el resumen conserva perfil, pendiente y origen.
EQ_TEST(pendiente, pd1_field_sheet_and_roundtrip) {
  SessionSummary s; s.id = "X"; s.date_utc = "2026-12-01";
  s.slope_profile = "SUBIDA"; s.slope_auto = true; s.slope_grade_pct = 3.0;
  json::Value x; std::string err;
  CHECK(json::parse("{\"pista\":{\"cuesta\":\"llano\"}}", &x, &err));
  SessionSummary m = s; training_read_field_sheet(x, &m);
  CHECK(m.slope_profile == "LLANO" && !m.slope_auto && std::isnan(m.slope_grade_pct));
  CHECK(json::parse("{\"pista\":{\"cuesta\":\"SUBIDA\"}}", &x, &err));
  SessionSummary k = s; training_read_field_sheet(x, &k);
  CHECK(k.slope_profile == "SUBIDA" && !k.slope_auto && k.slope_grade_pct == 3.0);   // confirma: conserva la medida
  CHECK(json::parse("{\"pista\":{\"cuesta\":\"MONTAÑA\"}}", &x, &err));
  SessionSummary w = s; training_read_field_sheet(x, &w);
  CHECK(w.slope_profile == "SUBIDA" && w.slope_auto && !w.warnings.empty());
  json::Value j;
  CHECK(json::parse(training_summary_to_json(m), &j, &err));
  CHECK(j["pista"]["pendiente"]["perfil"].str() == "LLANO" && j["pista"]["pendiente"]["origen"].str() == "MANUAL");
  SessionSummary back;
  CHECK(training_summary_from_json(j, &back, &err));
  CHECK(back.slope_profile == "LLANO" && !back.slope_auto);
  CHECK(json::parse(training_summary_to_json(s), &j, &err));
  CHECK(training_summary_from_json(j, &back, &err));
  CHECK(back.slope_profile == "SUBIDA" && back.slope_auto && back.slope_grade_pct == 3.0);
  SessionSummary none; none.id = "N"; none.date_utc = "2026-12-01";
  CHECK(json::parse(training_summary_to_json(none), &j, &err));
  CHECK(j["pista"]["pendiente"]["perfil"].is_null());
}

// A7 con PD1: 9 sesiones en llano (zancada 6,40 m) y 3 en subida (6,20 m) → no se comparan, sin A7; sin perfil o con la
// opción estrato_pendiente = false, la caída sí se ve. Marca PD1 INFO con la FC orientativa (3 %: 12–18 lpm).
EQ_TEST(pendiente, pd1_comparables_in_history) {
  std::vector<SessionSummary> h;
  for (int i = 0; i < 12; i++) h.push_back(race(i, i < 9 ? 6.40 : 6.20, i < 9 ? "LLANO" : "SUBIDA"));
  TrainingConfig c;
  TrainingResult r = analyse_training(h, "", c);
  CHECK(!has_flag(r, "A7_CAIDA_ZANCADA"));
  CHECK(r.level == "NORMAL");
  bool cnt = false;
  for (const auto& x : r.cond.rules) if (x.rule == "A7") { cnt = true; CHECK(x.count.base == 12 && x.count.kept == 3 && x.count.slope == 9); }
  CHECK(cnt);
  int pd1 = 0; bool lpm = false;
  for (const auto& m : r.cond.marks) if (m.rule == "PD1") { pd1++; if (m.text.find("12–18 lpm") != std::string::npos) lpm = true; }
  CHECK(pd1 == 3 && lpm);
  CHECK(r.cond.slope_profile == "SUBIDA");
  std::string js = training_conditions_json(r.cond, c);
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  CHECK(v["ultima"]["pendiente"]["perfil"].str() == "SUBIDA" && v["ultima"]["pendiente"]["origen"].str() == "AUTO");
  CHECK(v["parametros"]["estrato_pendiente"].boolean(false));
  bool a7 = false;
  for (const auto& x : v["ultima"]["comparables"].a) if (x["regla"].str() == "A7") { a7 = true; CHECK(x["excluidas"]["pendiente"].num(-1) == 9); }
  CHECK(a7);
  // sin perfil (análisis anteriores): la caída se ve y hay nota PD1
  std::vector<SessionSummary> n = h; for (auto& s : n) s.slope_profile.clear();
  TrainingResult rn = analyse_training(n, "", c);
  CHECK(has_flag(rn, "A7_CAIDA_ZANCADA"));
  bool note = false; for (const auto& x : rn.cond.notes) if (x.find("PD1") != std::string::npos) note = true;
  CHECK(note);
  // una sesión sin perfil se compara con todas (se mantiene la comparación)
  std::vector<SessionSummary> m = h; m[3].slope_profile.clear();
  for (const auto& x : analyse_training(m, "", c).cond.rules) if (x.rule == "A7") CHECK(x.count.kept == 4 && x.count.slope == 8);
  // opción estrato_pendiente false
  json::Value opt;
  CHECK(json::parse("{\"condiciones\":{\"estrato_pendiente\":false}}", &opt, &err));
  TrainingConfig c2; CHECK(training_config_from_json(opt, &c2, &err));
  CHECK(has_flag(analyse_training(h, "", c2), "A7_CAIDA_ZANCADA"));
}
