// Índice tendinoso heurístico y orden TA1/TA2 (TRAINING 1.14.0, KB 1.41.0). Bandas por recuento calculadas a mano.
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/training.h"
#include "eq_test.h"

using namespace avoeq;

namespace {

long day_of(const char* iso) { long d = 0; training_parse_day(iso, &d); return d; }

// Sesión con bloque de la base científica; gallop_m ≥ 100 m = sesión rápida.
SessionSummary ses(const std::string& id, long day, double gallop_m, const std::string& breed = "PSI", const std::string& going = "") {
  SessionSummary s;
  s.id = id; s.horse = "TRUENO"; s.day = day; s.date_utc = training_day_text(day) + "T09:00:00Z";
  s.gait[0].duration_s = 900; s.gait[1].duration_s = 600; s.gait[2].duration_s = 480;
  s.moving_s = 1980; s.distance_m = 8000; s.surface = "ARENA"; s.going = going;
  s.race.present = true; s.race.breed = breed;
  for (int k = 0; k < KB_BANDS; k++) s.race.kb_band_m[k] = 500;
  s.race.kb_canter_m = 3000; s.race.kb_gallop_m = gallop_m; s.race.kb_bone_pct = 0.5;
  return s;
}
const TendonComponent* comp(const TendonStatus& t, const std::string& id) {
  for (const auto& k : t.comps) if (k.id == id) return &k;
  return nullptr;
}

}  // namespace

EQ_TEST(tendon, band_by_count) {
  TrainingConfig c;
  CHECK(training_tendon_band(0, 2, c) == "SIN_DATOS_SUFICIENTES");
  CHECK(training_tendon_band(3, 2, c) == "SIN_DATOS_SUFICIENTES");
  CHECK(training_tendon_band(0, 3, c) == "BAJA");
  CHECK(training_tendon_band(1, 3, c) == "MODERADA");
  CHECK(training_tendon_band(2, 7, c) == "MODERADA");
  CHECK(training_tendon_band(3, 3, c) == "ALTA");
  c.tendon.high_count = 4;
  CHECK(training_tendon_band(3, 5, c) == "MODERADA");
}

// PSI de 4 años en diciembre, rápidos cada 3 días durante 69 d, sin going, ecografías, antecedente ni zancada:
// evaluables EDAD (P), REENTRADA (A), VERANO (A) = 3; presentes 1 → MODERADA; 4 sin dato → máxima ALTA. TA2.
EQ_TEST(tendon, psi_minimal_data_moderate_and_ta2) {
  TrainingConfig c; c.planner.age_years = 4;
  long d0 = day_of("2026-10-01");
  std::vector<SessionSummary> h;
  for (int i = 0; i < 24; i++) h.push_back(ses("S" + std::to_string(i), d0 + 3 * i, 600));
  long at = d0 + 69;   // 2026-12-09
  TrainingResult r = analyse_training(h, training_day_text(at), c);
  const TendonStatus& t = r.tendon;
  CHECK(t.breed == "PSI" && t.breed_origin == "SESIONES" && t.age_years == 4);
  CHECK(comp(t, "EDAD")->state == "PRESENTE");
  CHECK_NEAR(comp(t, "EDAD")->value, 4, 1e-12);
  CHECK(comp(t, "REENTRADA")->state == "AUSENTE");
  CHECK(comp(t, "ANTECEDENTE_TFDS")->state == "SIN_DATO");
  CHECK(comp(t, "SUELO_FIRME")->state == "SIN_DATO");
  CHECK(comp(t, "VERANO")->state == "AUSENTE");
  CHECK_NEAR(comp(t, "VERANO")->value, 12, 1e-12);
  CHECK(comp(t, "ECOGRAFIA_CSA")->state == "SIN_DATO");
  CHECK(comp(t, "FATIGA_SESION")->state == "SIN_DATO");
  CHECK(t.present == 1 && t.evaluable == 3 && t.unknown == 4);
  CHECK(t.band == "MODERADA" && t.band_max == "ALTA");
  CHECK(t.order_rule == "TA2" && t.order_origin == "RAZA" && t.order.size() == 2 && t.order[0] == "HUESO");
  // nunca cambia el estado: mismo nivel con el índice desactivado
  TrainingConfig off = c; off.tendon.enabled = false;
  TrainingResult r2 = analyse_training(h, training_day_text(at), off);
  CHECK(r2.level == r.level && r2.reasons.size() == r.reasons.size());
  CHECK(!r2.tendon.enabled && r2.tendon.comps.empty());
}

// Árabe de 3 años en julio: vuelta tras 100 d sin rápido (A6), 2 de 3 rápidos en going FIRME (0,667 ≥ 0,5),
// antecedente anotado, CSA 80 → 90 mm² en 60 d (+12,5 % ≥ 10 %), velocidad final sin alarma (pocas sesiones):
// presentes 6 de 7 → ALTA; TA1 (tendón primero).
EQ_TEST(tendon, arabe_all_components_high_and_ta1) {
  TrainingConfig c; c.planner.age_years = 3;
  c.tendon.prior_injury = 1;
  long at = day_of("2026-07-15");
  c.tendon.csa = {{at - 70, 80.0, "AI"}, {at - 10, 90.0, "AI"}};
  std::vector<SessionSummary> h = {ses("S0", at - 106, 600, "ARABE")};
  const char* goings[] = {"FIRME", "BUENO_FIRME", "BUENO"};
  for (int i = 0; i < 3; i++) {
    SessionSummary s = ses("R" + std::to_string(i), at - 6 + 3 * i, 600, "ARABE", goings[i]);
    s.race.v_last_600 = 15.0;
    h.push_back(s);
  }
  TrainingResult r = analyse_training(h, training_day_text(at), c);
  const TendonStatus& t = r.tendon;
  CHECK(t.breed == "ARABE" && t.age_years == 3);
  CHECK(comp(t, "EDAD")->state == "PRESENTE");
  CHECK(comp(t, "EDAD")->text.find("grupo de edad") != std::string::npos);
  CHECK(comp(t, "REENTRADA")->state == "PRESENTE");
  CHECK(comp(t, "REENTRADA")->text.find("A6_VUELTA_TENDON") != std::string::npos);
  CHECK(comp(t, "ANTECEDENTE_TFDS")->state == "PRESENTE");
  CHECK(comp(t, "SUELO_FIRME")->state == "PRESENTE");
  CHECK_NEAR(comp(t, "SUELO_FIRME")->value, 2.0 / 3.0, 1e-12);
  CHECK(comp(t, "VERANO")->state == "PRESENTE");
  CHECK(comp(t, "ECOGRAFIA_CSA")->state == "PRESENTE");
  CHECK_NEAR(comp(t, "ECOGRAFIA_CSA")->value, 12.5, 1e-9);
  CHECK(comp(t, "FATIGA_SESION")->state == "AUSENTE");
  CHECK(t.present == 6 && t.evaluable == 7 && t.unknown == 0);
  CHECK(t.band == "ALTA" && t.band_max == "ALTA");
  CHECK(t.order_rule == "TA1" && t.order[0] == "TENDON" && t.order[1] == "HUESO");
  std::string js = training_to_json(r, c);
  json::Value v; std::string err;
  CHECK(json::parse(js, &v, &err));
  const json::Value& it = v["estado"]["indice_tendinoso"];
  CHECK(it["banda"].str() == "ALTA" && it["nivel"].str() == "INFO" && !it["validado"].boolean(true));
  CHECK(it["componentes"].a.size() == 7 && it["orden_presentacion"]["orden"].a[0].str() == "TENDON");
  CHECK(it["parametros"]["etiquetas"]["fatiga_sesion"].str() == "I");
}

// Ecografías: +9 % → AUSENTE; dos extremidades → la mayor subida; última > 60 d → SIN_DATO; pareja fuera de 28–90 d → SIN_DATO.
EQ_TEST(tendon, csa_pairs_limbs_and_staleness) {
  long at = day_of("2026-03-01");
  std::vector<SessionSummary> h = {ses("S0", at - 5, 600)};
  KbStatus kb; FinalSpeedStatus fs;
  TrainingConfig c;
  c.tendon.csa = {{at - 65, 100.0, "AI"}, {at - 5, 109.0, "AI"}};
  CHECK(comp(training_tendon_index(h, at, kb, fs, c), "ECOGRAFIA_CSA")->state == "AUSENTE");
  CHECK_NEAR(comp(training_tendon_index(h, at, kb, fs, c), "ECOGRAFIA_CSA")->value, 9.0, 1e-9);
  // base más cercana a 60 d: con medidas a −95 (fuera), −70 y −40 d se elige −70 (|60 − 65| = 5 frente a |35 − 60| = 25)
  c.tendon.csa = {{at - 95, 50.0, "AD"}, {at - 70, 100.0, "AD"}, {at - 40, 104.0, "AD"}, {at - 5, 111.0, "AD"},
                  {at - 65, 100.0, "AI"}, {at - 5, 105.0, "AI"}};
  TendonStatus t = training_tendon_index(h, at, kb, fs, c);
  CHECK(comp(t, "ECOGRAFIA_CSA")->state == "PRESENTE");
  CHECK_NEAR(comp(t, "ECOGRAFIA_CSA")->value, 11.0, 1e-9);
  CHECK(comp(t, "ECOGRAFIA_CSA")->text.find("AD") != std::string::npos);
  c.tendon.csa = {{at - 140, 100.0, "AI"}, {at - 80, 120.0, "AI"}};
  t = training_tendon_index(h, at, kb, fs, c);
  CHECK(comp(t, "ECOGRAFIA_CSA")->state == "SIN_DATO" && comp(t, "ECOGRAFIA_CSA")->text.find("60") != std::string::npos);
  c.tendon.csa = {{at - 20, 100.0, "AI"}, {at - 5, 120.0, "AI"}};
  t = training_tendon_index(h, at, kb, fs, c);
  CHECK(comp(t, "ECOGRAFIA_CSA")->state == "SIN_DATO");
  // ecografías posteriores a la fecha de referencia no cuentan
  c.tendon.csa = {{at - 60, 100.0, "AI"}, {at + 1, 130.0, "AI"}};
  CHECK(comp(training_tendon_index(h, at, kb, fs, c), "ECOGRAFIA_CSA")->state == "SIN_DATO");
}

// Sin sesiones ni edad: solo VERANO evaluable → SIN_DATOS_SUFICIENTES; raza desconocida → TA2 por defecto.
// Suelo: nota DURO cuenta como firme; 1 de 3 (0,33) → AUSENTE. Hemisferio sur con meses_verano por opción.
EQ_TEST(tendon, no_data_ground_note_and_options) {
  TrainingConfig c; KbStatus kb; FinalSpeedStatus fs;
  long at = day_of("2026-01-20");
  std::vector<SessionSummary> none;
  TendonStatus t = training_tendon_index(none, at, kb, fs, c);
  CHECK(t.evaluable == 1 && t.present == 0 && t.band == "SIN_DATOS_SUFICIENTES");
  CHECK(t.order_rule == "TA2" && t.order_origin == "POR_DEFECTO" && t.breed.empty());
  std::vector<SessionSummary> h = {ses("A", at - 20, 600, "PSI", "BUENO"), ses("B", at - 10, 600, "PSI", "BLANDO"), ses("C", at - 2, 600)};
  h[2].ground_note = "DURO";
  h.push_back(ses("D", at - 1, 0, "PSI", "FIRME"));   // no es rápida: no cuenta
  t = training_tendon_index(h, at, kb, fs, c);
  CHECK(comp(t, "SUELO_FIRME")->state == "AUSENTE");
  CHECK_NEAR(comp(t, "SUELO_FIRME")->value, 1.0 / 3.0, 1e-12);

  json::Value o; std::string err;
  CHECK(json::parse("{\"edad_anos\":5,\"indice_tendinoso\":{\"raza\":\"ARABE\",\"antecedente_tfds\":false,\"meses_verano\":[12,1,2,3],"
                    "\"fraccion_suelo_firme\":0.3,\"ecografias_tfds\":[{\"fecha\":\"2025-11-20\",\"csa_mm2\":70,\"extremidad\":\"AI\"},"
                    "{\"fecha\":\"2026-01-15\",\"csa_mm2\":76,\"extremidad\":\"AI\"}]}}", &o, &err));
  TrainingConfig k;
  CHECK(training_config_from_json(o, &k, &err));
  CHECK(k.tendon.breed == "ARABE" && k.tendon.prior_injury == 0 && k.tendon.summer_months.size() == 4 && k.tendon.csa.size() == 2);
  t = training_tendon_index(h, at, kb, fs, k);
  CHECK(t.breed == "ARABE" && t.breed_origin == "OPCION" && t.order_rule == "TA1");
  CHECK(comp(t, "VERANO")->state == "PRESENTE");
  CHECK(comp(t, "SUELO_FIRME")->state == "PRESENTE");               // 0,33 ≥ 0,3
  CHECK(comp(t, "ANTECEDENTE_TFDS")->state == "AUSENTE");
  CHECK_NEAR(comp(t, "ECOGRAFIA_CSA")->value, 100.0 * (76.0 / 70.0 - 1.0), 1e-9);   // +8,57 % en 56 d → AUSENTE
  CHECK(comp(t, "ECOGRAFIA_CSA")->state == "AUSENTE");
  // errores de opción
  const char* bad[] = {"{\"indice_tendinoso\":3}", "{\"indice_tendinoso\":{\"antecedente_tfds\":\"si\"}}",
                       "{\"indice_tendinoso\":{\"meses_verano\":[13]}}", "{\"indice_tendinoso\":{\"ecografias_tfds\":[{\"fecha\":\"x\",\"csa_mm2\":80}]}}",
                       "{\"indice_tendinoso\":{\"ecografias_tfds\":[{\"fecha\":\"2026-01-01\",\"csa_mm2\":5}]}}",
                       "{\"indice_tendinoso\":{\"csa_dias_min\":100,\"csa_dias_max\":50}}", "{\"indice_tendinoso\":{\"raza\":\"POTRO\"}}"};
  for (const char* b : bad) {
    json::Value x; TrainingConfig y; std::string e;
    CHECK(json::parse(b, &x, &e));
    CHECK(!training_config_from_json(x, &y, &e) && e.find("indice_tendinoso") != std::string::npos);
  }
  json::Value f; TrainingConfig g;
  CHECK(json::parse("{\"indice_tendinoso\":false}", &f, &err) && training_config_from_json(f, &g, &err) && !g.tendon.enabled);
}
