// KB 1.55.0 (motor 2.0.0-dev67): VC1–VC4 de Verheyen en SOMBRA (knowledge.cpp) y WU3B, intensidad del calentamiento
// (TRAINING 1.26.0, hr_kinetics.cpp). Referencias calculadas a mano en los comentarios.
#include <cmath>
#include <cstdio>
#include <string>
#include "avo_eq/json.h"
#include "avo_eq/knowledge.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

std::vector<KbDay> month(double canter_m_day, double gallop_m_day) {
  std::vector<KbDay> h;
  for (long d = 0; d < 30; d++) {
    KbDay k; k.day = d; k.band_m[0] = canter_m_day; k.band_m[1] = 0; k.band_m[2] = gallop_m_day;
    k.canter_m = canter_m_day; k.gallop_m = gallop_m_day; k.bone_pct = 0.5;
    h.push_back(k);
  }
  return h;
}
const KbFlag* flag(const KbStatus& s, const std::string& rule) {
  for (const auto& f : s.flags) if (f.rule == rule) return &f;
  return nullptr;
}

SessionSummary warm(int i, double v_warm, double warm_m, double tau) {
  SessionSummary s; s.id = "W" + std::to_string(i); s.horse = "H";
  char d[32]; snprintf(d, sizeof(d), "2026-10-%02d", i + 1); s.date_utc = d; s.surface = "arena";
  s.cardio.present = true; s.cardio.cooldown_class = "PASO"; s.cardio.warmup_m = warm_m; s.cardio.warmup_speed = v_warm;
  s.cardio.warmup_hr = 110; s.cardio.tau_s = tau; s.cardio.thr100_s = 150;
  s.moving_s = 1800; s.distance_m = 8000;
  return s;
}

}  // namespace

// VC1 en sombra: los cinco estados, acción vigente frente a propuesta y la marca INFO.
EQ_TEST(vc1, verheyen_combined_shadow_states) {
  KbRuleConfig c;
  c.vc_apply = false;   // sombra (como antes del 22/12/2026)
  // AMBOS_SUPERAN: 1600 m/d de canter = 48 km (48/44 = 1,0909) y 250 m/d de galope = 7,5 km (7,5/6 = 1,25)
  KbStatus s = kb_evaluate(month(1600, 250), 29, 0, c);
  CHECK(s.vc1.evaluated && s.vc1.state == "AMBOS_SUPERAN");
  CHECK_NEAR(s.vc1.canter_km, 48.0, 1e-9);
  CHECK_NEAR(s.vc1.gallop_km, 7.5, 1e-9);
  CHECK_NEAR(s.vc1.canter_frac, 48.0 / 44.0, 1e-9);
  CHECK_NEAR(s.vc1.gallop_frac, 1.25, 1e-9);
  CHECK(s.vc1.a1_now == "LIMITAR" && s.vc1.a2_now == "LIMITAR");
  CHECK(s.vc1.vc1_vc == "LIMITAR" && s.vc1.a1_vc == "AVISO" && s.vc1.a2_vc == "INFO");
  const KbFlag* v = flag(s, "VC1_COMBINADA_30D");
  CHECK(v && v->level == "INFO" && v->action == "AVISO");
  CHECK(v && v->text.find("NO VALIDADA") != std::string::npos);
  // la sombra no cambia A1 ni A2
  const KbFlag* a1 = flag(s, "A1_CANTER_30D"); const KbFlag* a2 = flag(s, "A2_GALOPE_30D");
  CHECK(a1 && a1->level == "VIGILAR" && a1->action == "LIMITAR");
  CHECK(a2 && a2->level == "VIGILAR" && a2->action == "LIMITAR");

  // SOLO_CANTER: 48 km y sin galope; VC1 no salta
  KbStatus sc = kb_evaluate(month(1600, 0), 29, 0, c);
  CHECK(sc.vc1.state == "SOLO_CANTER" && sc.vc1.vc1_vc.empty() && sc.vc1.a1_vc == "AVISO" && sc.vc1.a2_vc.empty());
  CHECK(flag(sc, "VC1_COMBINADA_30D") == nullptr);
  // SOLO_GALOPE: 30 km de canter (sin A1) y 7,5 km de galope; VC3 propondría INFO
  KbStatus sg = kb_evaluate(month(1000, 250), 29, 0, c);
  CHECK(sg.vc1.state == "SOLO_GALOPE" && sg.vc1.a1_now.empty() && sg.vc1.a2_now == "LIMITAR" && sg.vc1.a2_vc == "INFO");
  CHECK(flag(sg, "VC1_COMBINADA_30D") == nullptr);
  // CERCA_AMBOS: 1350 m/d = 40,5 km (0,9205) y 185 m/d = 5,55 km (0,925), ambos ≥ 0,90; A1 vigente AVISO (> 40 km)
  KbStatus sn = kb_evaluate(month(1350, 185), 29, 0, c);
  CHECK(sn.vc1.state == "CERCA_AMBOS" && sn.vc1.a1_now == "AVISO" && sn.vc1.a2_now.empty());
  CHECK_NEAR(sn.vc1.canter_frac, 40.5 / 44.0, 1e-9);
  CHECK(flag(sn, "VC1_COMBINADA_30D") == nullptr);
  // con el corte de cerca al 0,95 ya no está cerca
  KbRuleConfig c95; c95.vc1_near_fraction = 0.95;
  CHECK(kb_evaluate(month(1350, 185), 29, 0, c95).vc1.state == "DENTRO");
  // DENTRO: 30 km y 3 km
  KbStatus sd = kb_evaluate(month(1000, 100), 29, 0, c);
  CHECK(sd.vc1.state == "DENTRO" && sd.vc1.a1_now.empty() && sd.vc1.a2_now.empty() && sd.vc1.a1_vc.empty());
  // justo debajo del límite: 1466 m/d = 43,98 km y 6,0 km exactos no superan (> estricto, como A1/A2)
  KbStatus se = kb_evaluate(month(1466, 200), 29, 0, c);
  CHECK(se.vc1.state == "CERCA_AMBOS");
}

// Sin contadores de Verheyen (raza sin v_carrera) o con la sombra apagada: no se evalúa; JSON null.
EQ_TEST(vc1, verheyen_combined_missing_and_json) {
  KbRuleConfig c;
  std::vector<KbDay> h = month(1600, 250);
  for (auto& k : h) { k.canter_m = NAN; k.gallop_m = NAN; }
  KbStatus s = kb_evaluate(h, 29, 0, c);
  CHECK(!s.vc1.evaluated && flag(s, "VC1_COMBINADA_30D") == nullptr);
  json::Value v; std::string err;
  CHECK(json::parse(kb_status_json(s), &v, &err));
  CHECK(v["verheyen_combinada"].type == json::Value::NUL);
  KbRuleConfig off; off.vc1_shadow = false;
  KbStatus so = kb_evaluate(month(1600, 250), 29, 0, off);
  CHECK(!so.vc1.evaluated && flag(so, "VC1_COMBINADA_30D") == nullptr && flag(so, "A1_CANTER_30D") != nullptr);
  // JSON del caso AMBOS_SUPERAN
  KbStatus sa = kb_evaluate(month(1600, 250), 29, 0, c);
  json::Value va; CHECK(json::parse(kb_status_json(sa), &va, &err));
  const json::Value& b = va["verheyen_combinada"];
  CHECK(b["regla"].str() == "VC1" && b["modo"].str() == "ACTIVA" && !b["validado"].boolean(true));
  CHECK(b["estado"].str() == "AMBOS_SUPERAN");
  CHECK_NEAR(b["canter_km"].num(), 48, 1e-9);
  CHECK(b["accion_vigente"]["A1"].str() == "LIMITAR" && b["accion_propuesta"]["A2"].str() == "INFO");
  CHECK(b["accion_propuesta"]["VC1"].str() == "LIMITAR");
  CHECK(b["etiquetas"]["interaccion"].str() == "NV" && b["etiquetas"]["umbrales"].str() == "E-r");
  KbStatus sd = kb_evaluate(month(1000, 100), 29, 0, c);
  json::Value vd; CHECK(json::parse(kb_status_json(sd), &vd, &err));
  CHECK(vd["verheyen_combinada"]["accion_vigente"]["A1"].type == json::Value::NUL);
  CHECK(vd["verheyen_combinada"]["accion_propuesta"]["VC1"].type == json::Value::NUL);
  // opciones
  json::Value opt; CHECK(json::parse("{\"base_cientifica\":{\"vc1_combinada\":false,\"vc1_fraccion_cerca\":0.8}}", &opt, &err));
  TrainingConfig tc; CHECK(training_config_from_json(opt, &tc, &err));
  CHECK(!tc.kb.vc1_shadow);
  CHECK_NEAR(tc.kb.vc1_near_fraction, 0.8, 1e-12);
  json::Value bad; CHECK(json::parse("{\"base_cientifica\":{\"vc1_fraccion_cerca\":0.3}}", &bad, &err));
  TrainingConfig tb; CHECK(!training_config_from_json(bad, &tb, &err));
}

// WU3B: velocidad media del calentamiento frente a la mediana de las comparables (misma distancia ±20 %).
EQ_TEST(wu3b, warmup_intensity_inform_and_filter) {
  std::vector<SessionSummary> h;
  // base: 3,0 · 3,2 · 3,4 · 3,2 m/s (mediana 3,2) con 2000 m; τ 90
  const double vw[] = {3.0, 3.2, 3.4, 3.2};
  for (int i = 0; i < 4; i++) h.push_back(warm(i, vw[i], 2000, 90));
  // última: 4,1 m/s con 2100 m → (4,1 − 3,2)/3,2 = +28,125 % → MAS_INTENSA
  h.push_back(warm(4, 4.1, 2100, 90));
  TrainingConfig c;
  TrainingResult r = analyse_training(h, "2026-10-05", c);
  const auto& W = r.hrkin.intensity;
  CHECK(W.state == "MAS_INTENSA" && W.n == 4);
  CHECK_NEAR(W.baseline, 3.2, 1e-12);
  CHECK_NEAR(W.change_pct, 28.125, 1e-9);
  CHECK_NEAR(W.hr, 110, 1e-12);
  // CF2: las 4 siguen dentro (sin filtro) y 3 tienen intensidad distinta: |3,0−4,1| 1,1; |3,2−4,1| 0,9 (×2) > 0,82; 3,4: 0,7
  CHECK(r.hrkin.metrics[0].n == 4 && r.hrkin.metrics[0].n_intensity_diff == 3 && r.hrkin.metrics[0].n_intensity_excluded == 0);
  int wu = 0; for (const auto& m : r.hrkin.marks) if (m.rule == "WU3B") wu++;
  CHECK(wu == 1);
  CHECK(r.level == "NORMAL");   // nunca sube el estado
  // con filtro: solo queda la de 3,4 m/s → n 1 < 3, sin línea base
  TrainingConfig cf; cf.hrkin.warmup_intensity_filter = true;
  TrainingResult rf = analyse_training(h, "2026-10-05", cf);
  CHECK(rf.hrkin.metrics[0].n == 1 && rf.hrkin.metrics[0].n_intensity_excluded == 3 && std::isnan(rf.hrkin.metrics[0].baseline));
  // parecida: 3,3 m/s → +3,125 %
  std::vector<SessionSummary> hp = h; hp[4].cardio.warmup_speed = 3.3;
  TrainingResult rp = analyse_training(hp, "2026-10-05", c);
  CHECK(rp.hrkin.intensity.state == "PARECIDA");
  CHECK_NEAR(rp.hrkin.intensity.change_pct, 3.125, 1e-9);
  // más suave: 2,4 m/s → −25 %
  hp[4].cardio.warmup_speed = 2.4;
  CHECK(analyse_training(hp, "2026-10-05", c).hrkin.intensity.state == "MENOS_INTENSA");
  // sin dato de velocidad: SIN_DATO; sin bastantes comparables: SIN_BASE
  hp[4].cardio.warmup_speed = NAN;
  CHECK(analyse_training(hp, "2026-10-05", c).hrkin.intensity.state == "SIN_DATO");
  std::vector<SessionSummary> hs(h.begin() + 2, h.end());
  TrainingResult rs = analyse_training(hs, "2026-10-05", c);
  CHECK(rs.hrkin.intensity.state == "SIN_BASE" && rs.hrkin.intensity.n == 2 && std::isnan(rs.hrkin.intensity.change_pct));
  // otro calentamiento (3000 m, +50 %): no es comparable por distancia
  std::vector<SessionSummary> hd = h; hd[4].cardio.warmup_m = 3000;
  CHECK(analyse_training(hd, "2026-10-05", c).hrkin.intensity.state == "SIN_BASE");
}

EQ_TEST(wu3b, warmup_intensity_json_options_roundtrip) {
  std::vector<SessionSummary> h;
  const double vw[] = {3.0, 3.2, 3.4, 3.2};
  for (int i = 0; i < 4; i++) h.push_back(warm(i, vw[i], 2000, 90));
  h.push_back(warm(4, 4.1, 2100, 90));
  TrainingConfig c;
  TrainingResult r = analyse_training(h, "2026-10-05", c);
  json::Value v; std::string err;
  CHECK(json::parse(training_to_json(r, c), &v, &err));
  const json::Value& k = v["estado"]["cinetica_fc"];
  const json::Value& w = k["ultima"]["calentamiento_intensidad"];
  CHECK(w["regla"].str() == "WU3B" && !w["validado"].boolean(true) && w["estado"].str() == "MAS_INTENSA");
  CHECK_NEAR(w["velocidad_media_m_s"].num(), 4.1, 1e-9);
  CHECK_NEAR(w["mediana_comparables_m_s"].num(), 3.2, 1e-9);
  CHECK_NEAR(w["cambio_pct"].num(), 28.1, 1e-9);
  CHECK(k["ultima"]["metricas"][0]["comparables_intensidad_distinta"].num() == 3);
  CHECK_NEAR(k["parametros"]["calentamiento_dif_intensidad_pct"].num(), 20, 1e-12);
  CHECK(!k["parametros"]["filtrar_intensidad_calentamiento"].boolean(true));
  CHECK(k["parametros"]["etiquetas"]["calentamiento_dif_intensidad"].str() == "I");
  bool found = false;
  for (const auto& m : k["marcas"].a) if (m["regla"].str() == "WU3B") { found = true; CHECK(m["nivel"].str() == "INFO"); CHECK(m["texto"].str().find("no validado") != std::string::npos); }
  CHECK(found);
  // sin dato: nulls
  std::vector<SessionSummary> hn = h; for (auto& s : hn) s.cardio.warmup_speed = NAN;
  TrainingResult rn = analyse_training(hn, "2026-10-05", c);
  json::Value vn; CHECK(json::parse(training_to_json(rn, c), &vn, &err));
  const json::Value& wn = vn["estado"]["cinetica_fc"]["ultima"]["calentamiento_intensidad"];
  CHECK(wn["velocidad_media_m_s"].type == json::Value::NUL && wn["cambio_pct"].type == json::Value::NUL && wn["estado"].str() == "SIN_DATO");
  // opciones
  json::Value opt; CHECK(json::parse("{\"cinetica_fc\":{\"calentamiento_dif_intensidad_pct\":15,\"filtrar_intensidad_calentamiento\":true}}", &opt, &err));
  TrainingConfig c2; CHECK(training_config_from_json(opt, &c2, &err));
  CHECK_NEAR(c2.hrkin.warmup_intensity_pct, 15, 1e-12);
  CHECK(c2.hrkin.warmup_intensity_filter);
  json::Value bad; CHECK(json::parse("{\"cinetica_fc\":{\"calentamiento_dif_intensidad_pct\":0}}", &bad, &err));
  TrainingConfig c3; CHECK(!training_config_from_json(bad, &c3, &err));
  // resumen ida y vuelta conserva la velocidad del calentamiento
  json::Value back; CHECK(json::parse(training_summary_to_json(h[4]), &back, &err));
  SessionSummary s2; CHECK(training_summary_from_json(back, &s2, &err));
  CHECK_NEAR(s2.cardio.warmup_speed, 4.1, 1e-9);
}

// VC1–VC3 ACTIVADAS (22/12/2026, decisión del usuario): combinada LIMITAR; A1 aislada solo AVISO; A2 aislada INFO.
EQ_TEST(vc1, verheyen_combined_active) {
  KbRuleConfig c;   // por defecto vc_apply = true
  KbStatus both = kb_evaluate(month(1600, 250), 29, 0, c);
  const KbFlag* v = flag(both, "VC1_COMBINADA_30D");
  CHECK(both.vc1.applied && v && v->level == "VIGILAR" && v->action == "LIMITAR");
  const KbFlag* a1 = flag(both, "A1_CANTER_30D"); const KbFlag* a2 = flag(both, "A2_GALOPE_30D");
  CHECK(a1 && a1->level == "VIGILAR" && a1->action == "AVISO");
  CHECK(a2 && a2->level == "INFO" && a2->action == "AVISO");
  // solo canter por encima: A1 avisa, nada limita
  KbStatus sc = kb_evaluate(month(1600, 0), 29, 0, c);
  const KbFlag* a1c = flag(sc, "A1_CANTER_30D");
  CHECK(a1c && a1c->action == "AVISO" && !flag(sc, "VC1_COMBINADA_30D"));
  // solo galope por encima: A2 INFO, nada limita
  KbStatus sg = kb_evaluate(month(0, 250), 29, 0, c);
  const KbFlag* a2g = flag(sg, "A2_GALOPE_30D");
  CHECK(a2g && a2g->level == "INFO" && a2g->action == "AVISO" && !flag(sg, "VC1_COMBINADA_30D"));
  for (const auto& f : sg.flags) CHECK(f.action != "LIMITAR" || f.rule == "A3_RAMPA");
}
