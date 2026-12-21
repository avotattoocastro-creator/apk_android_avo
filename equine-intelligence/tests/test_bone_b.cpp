// KB 1.57.0 (motor 2.0.0-dev69): modelo óseo B con adaptación y reparación (OB1–OB3, en sombra). Referencias: cálculo a
// mano de un paso y cifras publicadas de Anwar 2026 (arXiv 2603.22680v1) y Pan 2025 (bioRxiv).
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/bone_b.h"
#include "avo_eq/json.h"
#include "avo_eq/knowledge.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

struct Leg { double v, m; };
BoneBDay day_of(const std::vector<Leg>& w) {
  BoneBDay d;
  for (const auto& l : w) { d.damage0 += bone_b_distance_damage0(l.v, l.m, 90); if (!(d.v_stim >= l.v)) d.v_stim = l.v; }
  return d;
}
// Preparación de 26 semanas de Anwar 2026 reconstruida: 3 semanas de base (6 y 7,5 m/s, 2000 m/día), progresiva (tabla 1),
// carrera (2667 m/semana, 800 a 16,7 m/s) y 6 semanas de reposo. El reparto entre 13,8 y 16,0 m/s es nuestro [I].
std::vector<BoneBDay> preparation(int slow_d, double slow_m, int fast_d, double fast_m, double week_m = 2667, int rest_d = 42, int pre_d = 21) {
  std::vector<BoneBDay> v;
  for (int i = 0; i < pre_d; i++) v.push_back(day_of({{i < (pre_d * 2 + 1) / 3 ? 6.0 : 7.5, 2000}}));
  for (int i = 0; i < slow_d; i++) v.push_back(day_of({{7.5, 2000}, {i < slow_d / 2.0 ? 11.8 : 13.8, slow_m / slow_d}}));
  for (int i = 0; i < fast_d; i++) v.push_back(day_of({{7.5, 2000}, {13.8, fast_m / fast_d / 2}, {16.0, fast_m / fast_d / 2}}));
  const double other = (week_m - 800) / 14;
  while ((int)v.size() < 182 - rest_d) v.push_back(day_of({{7.5, 2000}, {16.7, 800 / 7.0}, {16.0, other}, {13.8, other}}));
  v.resize(182);
  return v;
}
struct Peak { double dmax = 0, dmin = 9, fmax = 0, fmin = 9, f_end = 0; };
Peak cycles(const std::vector<BoneBDay>& prep, int n, BoneBState* s, const BoneBConfig& c) {
  Peak p;
  for (int k = 0; k < n; k++) {
    p = Peak();
    for (const auto& d : prep) {
      bone_b_advance_day(s, d, c);
      p.dmax = std::max(p.dmax, s->damage); p.dmin = std::min(p.dmin, s->damage);
      p.fmax = std::max(p.fmax, s->f); p.fmin = std::min(p.fmin, s->f);
    }
  }
  return p;
}

const long D0 = 20500;
SessionSummary sess(int i, long day, const std::vector<Leg>& w, const char* breed = "PSI") {
  SessionSummary s;
  s.id = "B" + std::to_string(i); s.horse = "LUNA"; s.date_utc = training_day_text(D0 + day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[2].duration_s = 300; s.moving_s = 1500; s.distance_m = 5000; s.surface = "ARENA";
  s.race.present = true; s.race.breed = breed; s.race.kb_race_pace = 16.7; s.race.kb_bone_pct = 0.4;
  if (!w.empty()) { BoneBDay d = day_of(w); s.race.kb_ob_damage0 = d.damage0; s.race.kb_ob_vstim = d.v_stim; }
  return s;
}
// Semana real: canter 4 días, trabajo rápido 2 días y un día libre.
std::vector<SessionSummary> season(int days, double fast_m, const char* breed = "PSI") {
  std::vector<SessionSummary> h;
  for (int i = 0; i < days; i++) {
    const int w = i % 7;
    if (w == 6) continue;
    h.push_back(w == 2 || w == 5 ? sess(i, i, {{7.5, 2000}, {16.0, fast_m}}, breed) : sess(i, i, {{7.5, 2333}}, breed));
  }
  return h;
}

}  // namespace

// A mano, a 16 m/s: F = 2,778 + 2,1376·16 − 0,0535·256 = 23,2836 N/kg → σ = 90·23,2836/24,13 = 86,8431 MPa;
// ε̇ = 0,01548·16 + 0,0004955·256 = 0,374528 1/s; daño por zancada = 10^((86,8431 − 139)/14,1) = 1,99997·10⁻⁴;
// 600 m = 600·(1,7052 + 0,488 + 0,1024)/16 = 86,085 zancadas.
EQ_TEST(bone_b, inputs_by_hand) {
  CHECK_NEAR(bone_b_stress_mpa(16.0, 90), 86.8431, 1e-3);
  CHECK_NEAR(bone_b_strain_rate(16.0), 0.374528, 1e-9);
  const double d = std::pow(10.0, (90 * 23.2836 / 24.13 - 139.0) / 14.1);
  CHECK_NEAR(bone_b_stride_damage0(16.0, 90), d, 1e-12);
  CHECK_NEAR(bone_b_distance_damage0(16.0, 600, 90), 86.085 * d, 1e-9);
  CHECK(bone_b_distance_damage0(NAN, 600, 90) == 0 && bone_b_distance_damage0(16, 0, 90) == 0);
}

// Un paso de 1 día a mano desde f = 0,8 y D = 0,5 con 2000 m a 7,5 m/s y 600 m a 16 m/s:
//   E = 2500·0,374528^0,06·0,512; ψ = σ²/2E; A_OBL y A_OCL por Hill; S_v = 11,42·√0,2·(1 + 0,02·0,2).
EQ_TEST(bone_b, one_step_by_hand) {
  BoneBConfig c; c.steps_per_day = 1;
  BoneBState s; s.f = 0.8; s.damage = 0.5;
  BoneBDay d = day_of({{7.5, 2000}, {16.0, 600}});
  const double E = 2500 * std::pow(0.374528, 0.06) * 0.512, sg = 90 * 23.2836 / 24.13, psi = sg * sg / (2 * E);
  const double obl = 0.001094 + (0.00603 - 0.001094) * psi / (7 + psi), ocl = 0.001 + (0.00358 - 0.001) / (1 + psi * psi);
  const double sv = 11.42 * std::sqrt(0.2) * 1.004;
  CHECK_NEAR(psi, 3.1248, 1e-3);
  BoneBFlow w = bone_b_advance_day(&s, d, c);
  CHECK_NEAR(w.formed, d.damage0 * 1714.1 / E, 1e-12);
  CHECK_NEAR(w.repaired, (obl + 4 * ocl) * 0.19 * sv * 0.5 / 0.8, 1e-12);
  CHECK_NEAR(w.formed, 0.026003, 1e-5);
  CHECK_NEAR(w.repaired, 0.004613, 1e-5);
  CHECK_NEAR(s.f, 0.8 + (obl - ocl) * 0.19 * sv, 1e-12);
  CHECK_NEAR(s.damage, 0.5 + w.formed - w.repaired, 1e-12);
  // σ0 configurable: con 124,9 (139 − 14,1) el daño formado es 10 veces mayor
  BoneBConfig k = c; k.sigma0_mpa = 124.9;
  BoneBState s2; s2.f = 0.8; s2.damage = 0.5;
  CHECK_NEAR(bone_b_advance_day(&s2, d, k).formed, 10 * w.formed, 1e-9);
  // reposo: no se forma daño, el hueso pierde fracción y el daño baja
  BoneBState r; r.f = 0.9; r.damage = 0.8;
  BoneBFlow z = bone_b_advance_day(&r, BoneBDay(), c);
  CHECK(z.formed == 0 && z.repaired > 0 && r.f < 0.9 && r.damage < 0.8 && r.damage > 0.75);
}

// El paso de integración no publicado no condiciona las cifras: 1, 10 y 100 pasos por día dan lo mismo (< 1 %).
EQ_TEST(bone_b, step_convergence) {
  auto prep = preparation(26, 5170, 43, 11400);
  double d[3]; int n[3] = {1, 10, 100};
  for (int i = 0; i < 3; i++) { BoneBConfig c; c.steps_per_day = n[i]; BoneBState s; d[i] = cycles(prep, 2, &s, c).dmax; }
  CHECK(std::fabs(d[0] / d[2] - 1) < 0.01);
  CHECK(std::fabs(d[1] / d[2] - 1) < 0.001);
}

// Tabla 4 de Anwar 2026, cuarta preparación: D máx 0,813 / 0,913 / 1,016; f máx 0,926 / 0,931 / 0,935. Con el calendario
// reconstruido se exige ≤ 5 % en D y ≤ 0,02 en f. Pan 2025: f ≈ 0,85 y D ≈ 0,90 al final de la primera preparación.
EQ_TEST(bone_b, reproduces_published_programs) {
  BoneBConfig c;
  const std::vector<BoneBDay> p[3] = {preparation(30, 3614, 33, 5300), preparation(26, 5170, 43, 11400), preparation(25, 7305, 48, 18700)};
  const double dmax[3] = {0.813, 0.913, 1.016}, fmax[3] = {0.926, 0.931, 0.935};
  double prev = 0;
  for (int i = 0; i < 3; i++) {
    BoneBState s; Peak k = cycles(p[i], 4, &s, c);
    CHECK(std::fabs(k.dmax / dmax[i] - 1) < 0.05);
    CHECK(std::fabs(k.fmax - fmax[i]) < 0.02);
    CHECK(k.dmax > prev); prev = k.dmax;
  }
  BoneBState s; Peak first = cycles(p[1], 1, &s, c);
  CHECK_NEAR(first.fmax, 0.85, 0.02);
  CHECK_NEAR(first.dmax, 0.90, 0.05);
  // Volumen en carrera (tabla 2): D máx 0,753 / 0,893 / 1,077 / 1,196 con 1733 / 2667 / 3787 / 4720 m por semana
  const double wk[4] = {1733, 2667, 3787, 4720}, pub[4] = {0.753, 0.893, 1.077, 1.196};
  for (int i = 0; i < 4; i++) {
    BoneBState z; CHECK(std::fabs(cycles(preparation(25, 5170, 41, 11400, wk[i], 42, 28), 4, &z, c).dmax / pub[i] - 1) < 0.05);
  }
  // Más descanso, menos pico: 0,992 / 0,833 / 0,713 con 4 / 6 / 8 semanas; aquí ≤ 10 %
  const int rest[3] = {28, 42, 56}; const double rp[3] = {0.992, 0.833, 0.713};
  for (int i = 0; i < 3; i++) {
    BoneBState z; CHECK(std::fabs(cycles(preparation(25, 5170, 41, 11400, 2667, rest[i], 28), 4, &z, c).dmax / rp[i] - 1) < 0.10);
  }
}

// OB1: 10 s a 16 m/s (160 m) y 100 s a 8 m/s (800 m). Los 100 m más rápidos quedan en la clase 16,0–16,5: el corte es
// 16,5 − 0,5·100/160 = 16,1875. Con 200 m hay que bajar 40 m a la clase 8,0–8,5: 8,5 − 0,5·40/800 = 8,475.
EQ_TEST(bone_b, session_input_and_stimulus_speed) {
  KbSessionLoad L; SpeedBandConfig b; b.race_pace = 16.7; BoneModelConfig m;
  for (int i = 0; i < 10; i++) L.add(1, 16, 16.0, b, m);
  for (int i = 0; i < 100; i++) L.add(1, 8, 8.0, b, m);
  L.add(1, 3, 3.0, b, m); L.add(1, 30, 30.0, b, m); L.add(1, NAN, NAN, b, m);   // paso, pico imposible y hueco: no cuentan
  CHECK_NEAR(L.bone_b.distance_m, 960, 1e-9);
  CHECK_NEAR(L.bone_b.damage0, bone_b_distance_damage0(16, 160, 90) + bone_b_distance_damage0(8, 800, 90), 1e-12);
  CHECK_NEAR(bone_b_stimulus_speed(L.bone_b, 100), 16.1875, 1e-9);
  CHECK_NEAR(bone_b_stimulus_speed(L.bone_b, 200), 8.475, 1e-9);
  CHECK(std::isnan(bone_b_stimulus_speed(L.bone_b, 2000)));
  json::Value v; std::string err; BoneBSessionConfig c;
  CHECK(json::parse(bone_b_session_json(L.bone_b, 90, c, true), &v, &err));
  CHECK(v["regla"].str() == "OB1" && v["en_sombra"].boolean(false) && !v["cambia_estado"].boolean(true) && !v["parametros"]["calibrado"].boolean(true));
  CHECK_NEAR(v["v_estimulo_m_s"].num(), 16.1875, 1e-4);
  CHECK(json::parse(bone_b_session_json(BoneBSession(), 90, c, false), &v, &err));
  CHECK(v["dano_base"].type == json::Value::NUL && v["v_estimulo_m_s"].type == json::Value::NUL);
  CHECK(v["parametros"]["etiqueta_constantes"].str() == "I-raza");
  // solo paso: hay dato y es cero (no null), sin velocidad de estímulo
  KbSessionLoad W; for (int i = 0; i < 60; i++) W.add(1, 1.6, 1.6, b, m);
  CHECK(json::parse(bone_b_session_json(W.bone_b, 90, c, true), &v, &err));
  CHECK(v["dano_base"].type == json::Value::NUL ? false : v["dano_base"].num(-1) == 0);
  CHECK(v["v_estimulo_m_s"].type == json::Value::NUL);
}

// Historia con 2 días rápidos por semana: el estímulo semanal hace que se parezca a repartir los mismos metros cada día.
EQ_TEST(bone_b, history_trend_and_projection) {
  auto h = season(182, 700);
  TrainingResult r = analyse_training(h, "", TrainingConfig());
  const BoneBStatus& t = r.ob;
  CHECK(t.available && t.sessions == (int)h.size() && t.days == 181);
  BoneBConfig c; BoneBState s = bone_b_start_state(1);
  for (int i = 0; i < 181; i++) bone_b_advance_day(&s, day_of({{7.5, 2000}, {16.0, 200}}), c);
  CHECK(std::fabs(t.index / s.damage - 1) < 0.05);
  CHECK_NEAR(t.bone_fraction, s.f, 0.01);
  CHECK(t.index_min < t.index && t.index < t.index_max);
  CHECK(t.series.size() == 26 && t.series.back().day == D0 + 180);
  CHECK_NEAR(t.series.back().index, t.index, 1e-12);
  CHECK_NEAR(t.ratio, t.formed / t.repaired, 1e-12);
  // el triple de trabajo rápido acumula; el descanso repara y cuanto más largo, más
  TrainingResult hard = analyse_training(season(84, 2100), "", TrainingConfig());
  CHECK(hard.ob.state == "ACUMULA" && hard.ob.trend_firm);
  const auto& e = hard.ob.scenarios;
  CHECK(e.size() == 5 && e[0].name == "SEGUIR_IGUAL" && e[1].name == "SOLO_CANTER" && e[4].name == "DESCANSO" && e[4].days == 42);
  CHECK(e[0].index > hard.ob.index && e[1].index < hard.ob.index);
  CHECK(e[2].index > e[3].index && e[3].index > e[4].index && e[4].change_pct < e[2].change_pct && e[2].change_pct < 0);
  CHECK(e[1].bone_fraction > e[3].bone_fraction);   // el canter conserva más hueso que el reposo completo
  // tras 28 días sin sesiones: repara (la referencia es una sesión suave al final)
  auto rest = season(84, 700); rest.push_back(sess(999, 125, {{7.5, 500}}));
  CHECK(analyse_training(rest, "", TrainingConfig()).ob.state == "REPARA");
  // en sombra: el estado del caballo es el mismo con y sin el modelo
  // con el estado en sombra (apply_status = false), el estado del caballo es el mismo con y sin el modelo
  TrainingConfig sh; sh.ob.apply_status = false;
  TrainingResult rs = analyse_training(season(84, 2100), "", sh);
  TrainingConfig off; off.ob.enabled = false;
  TrainingResult ro = analyse_training(season(84, 2100), "", off);
  CHECK(ro.level == rs.level && ro.reasons == rs.reasons && ro.ob.state == "DESACTIVADO" && !ro.ob.available);
  // ACTIVADO (22/12/2026): ACUMULA con tendencia firme pone VIGILAR (AVISO) y añade el motivo
  if (hard.ob.state == "ACUMULA" && hard.ob.trend_firm) {
    CHECK(hard.ob.applied && hard.level != "NORMAL");
    bool f = false; for (const auto& x : hard.kb.flags) if (x.rule == "OB2_ACUMULA" && x.level == "VIGILAR" && x.action == "AVISO") f = true;
    CHECK(f);
  } else CHECK(!hard.ob.applied);
}

EQ_TEST(bone_b, history_no_data_json_and_options) {
  // sin OB1 (análisis antiguos): null, nunca inventado
  std::vector<SessionSummary> old = {sess(0, 0, {}), sess(1, 3, {})};
  TrainingResult a = analyse_training(old, "", TrainingConfig());
  CHECK(!a.ob.available && a.ob.state == "SIN_DATOS" && a.ob.sessions_without == 2 && std::isnan(a.ob.index));
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(a, TrainingConfig()), &v, &err));
  CHECK(v["estado"]["modelo_oseo_b"]["indice"].type == json::Value::NUL && v["estado"]["modelo_oseo_b"]["desde"].type == json::Value::NUL);
  // historia corta: sin tendencia ni SEGUIR_IGUAL
  TrainingResult b = analyse_training(season(10, 700, "ARABE"), "", TrainingConfig());
  CHECK(b.ob.state == "INICIANDO" && std::isnan(b.ob.ratio) && b.ob.scenarios.size() == 4 && !b.ob.start_forgotten);
  CHECK(json::parse(training_to_json(b, TrainingConfig()), &v, &err));
  const json::Value& j = v["estado"]["modelo_oseo_b"];
  CHECK(j["regla"].str() == "OB2" && j["nivel"].str() == "INFO" && !j["en_sombra"].boolean(true) && j["activado"].boolean(false) && !j["cambia_estado"].boolean(true) && !j["validado"].boolean(true));
  CHECK(j["parametros"]["etiqueta_constantes"].str() == "I-raza" && j["ventana"]["razon"].type == json::Value::NUL);
  CHECK(j["proyeccion"]["escenarios"].a.size() == 4 && j["texto"].str().find("28") != std::string::npos);
  // dos sesiones el mismo día: suman daño y manda la más rápida
  std::vector<SessionSummary> two = {sess(0, 0, {{7.5, 2000}}), sess(1, 0, {{16.0, 600}})}, one = {sess(0, 0, {{7.5, 2000}, {16.0, 600}})};
  CHECK_NEAR(analyse_training(two, "", TrainingConfig()).ob.index, analyse_training(one, "", TrainingConfig()).ob.index, 1e-12);
  // ida y vuelta del resumen
  SessionSummary s = sess(0, 0, {{7.5, 2000}, {16.0, 600}}), back; s.day = D0;
  CHECK(json::parse(training_summary_to_json(s), &v, &err) && training_summary_from_json(v, &back, &err));
  CHECK_NEAR(back.race.kb_ob_damage0 / s.race.kb_ob_damage0, 1, 1e-5);
  CHECK_NEAR(back.race.kb_ob_vstim, 16.0, 1e-9);
  // opciones
  json::Value o; TrainingConfig c;
  CHECK(json::parse("{\"modelo_oseo_b\":{\"sigma0_mpa\":134.2,\"dias_estimulo\":3,\"indice_inicial\":0,\"fraccion_osea_inicial\":0.61}}", &o, &err));
  CHECK(training_config_from_json(o, &c, &err) && c.ob.model.sigma0_mpa == 134.2 && c.ob.stim_days == 3);
  CHECK_NEAR(analyse_training(season(10, 700), "", c).ob.index, analyse_training(season(10, 700), "", c).ob.index_min, 1e-12);
  for (const char* bad : {"{\"modelo_oseo_b\":{\"sigma0_mpa\":10}}", "{\"modelo_oseo_b\":{\"pasos_dia\":0}}", "{\"modelo_oseo_b\":3}"}) {
    TrainingConfig x; CHECK(json::parse(bad, &o, &err)); CHECK(!training_config_from_json(o, &x, &err));
  }
}
