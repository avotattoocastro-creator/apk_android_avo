// AVO Race Profile 1.0.0: nota por carrera, ritmo, colocación y perfil por condiciones (datos sintéticos).
#include <cstdlib>
#include <sstream>
#include <string>
#include "avo_eq/avo_eq_c.h"
#include "avo_eq/json.h"
#include "avo_eq/race_profile.h"
#include "eq_test.h"

namespace {

// Una carrera de `n` corredores a 200 m por sector. El corredor `us` (índice) acaba en `place`, `gap` s detrás del
// ganador, con posición `early` en la primera mitad. La cabeza corre `v0` m/s hasta los 600 m finales y `v1` después.
std::string race(const std::string& id, const std::string& date, double dist, int n, int us, int place, double gap,
                 int early, double v0, double v1, const std::string& going, double our600 = NAN) {
  std::ostringstream o;
  o << "{\"id\":\"" << id << "\",\"fecha\":\"" << date << "\",\"nombre\":\"Prix " << id << "\",\"hipodromo\":\"PAU\","
    << "\"distancia_m\":" << dist << ",\"participantes\":" << n << ",\"terreno\":\"" << going << "\",\"corredores\":[";
  const double m600 = dist - 600;
  const double lead600 = m600 / v0, leadEnd = lead600 + 600 / v1;
  int other = 1;
  for (int i = 0; i < n; i++) {
    const bool ours = i == us;
    int pl = ours ? place : (other == place ? ++other : other);
    if (!ours) other++;
    const double extra = ours ? gap : 0.15 * (pl - 1);
    const double t = leadEnd + extra;
    const double l600 = ours && !std::isnan(our600) ? our600 : (t - lead600 - 0.6 * extra / 2);
    o << (i ? "," : "") << "{\"nombre\":\"H" << i << "\",\"nuestro\":" << (ours ? "true" : "false") << ",\"puesto\":" << pl
      << ",\"cuerda\":" << (i + 1) << ",\"tiempo_s\":" << t << ",\"ultimos_600_s\":" << l600 << ",\"sectores\":[";
    bool first = true;
    for (double to = 200; to <= dist + 0.5; to += 200) {
      const double cum = to <= m600 ? to / v0 + extra * to / dist : lead600 + (to - m600) / v1 + extra * to / dist;
      int pos = pl;
      if (ours && to <= dist / 2) pos = early;
      o << (first ? "" : ",") << "{\"desde_m\":" << (to - 200) << ",\"hasta_m\":" << to << ",\"acumulado_s\":" << cum
        << ",\"posicion\":" << pos << "}";
      first = false;
    }
    o << "]}";
  }
  o << "]}";
  return o.str();
}

avoeq::json::Value run(const std::string& input) {
  avoeq::json::Value in, out;
  std::string js, err;
  CHECK(avoeq::json::parse(input, &in, &err));
  avoeq::RaceProfileConfig c;
  CHECK(avoeq::race_profile(in, c, &js, &err));
  CHECK(avoeq::json::parse(js, &out, &err));
  return out;
}

}  // namespace

EQ_TEST(race_profile, grade_winner_high_last_low) {
  std::string in = "{\"caballo\":\"X\",\"carreras\":[" + race("a", "2026-10-01", 2000, 10, 0, 1, 0, 1, 16, 16.4, "BON") + "," +
                   race("b", "2026-10-20", 2000, 10, 0, 10, 4.0, 9, 16, 16.4, "BON") + "]}";
  avoeq::json::Value o = run(in);
  CHECK(o["formato"].str() == "avo-race-profile");
  const avoeq::json::Value& r = o["carreras"];
  CHECK(r.a.size() == 2);
  REPORT("nota ganador %.1f, nota último %.1f\n", r[0]["nota"].num(), r[1]["nota"].num());
  CHECK(r[0]["nota"].num() >= 8.5);
  CHECK(r[1]["nota"].num() <= 3.0);
  CHECK(r[0]["nota"].num() <= 10.0 && r[1]["nota"].num() >= 1.0);
  CHECK(r[0]["colocacion"].str() == "EN_PUNTA");
  CHECK(r[1]["colocacion"].str() == "ATRAS");
}

EQ_TEST(race_profile, pace_classes) {
  std::string in = "{\"caballo\":\"X\",\"carreras\":[" + race("lento", "2026-09-01", 2000, 8, 0, 2, 0.3, 3, 15.5, 17.0, "BON") + "," +
                   race("rapido", "2026-09-20", 2000, 8, 0, 2, 0.3, 3, 17.0, 16.0, "BON") + "," +
                   race("normal", "2026-10-10", 2000, 8, 0, 2, 0.3, 3, 16.5, 16.7, "BON") + "]}";
  avoeq::json::Value o = run(in);
  const avoeq::json::Value& r = o["carreras"];
  REPORT("cocientes %.3f %.3f %.3f\n", r[0]["ritmo_cociente"].num(), r[1]["ritmo_cociente"].num(), r[2]["ritmo_cociente"].num());
  CHECK(r[0]["ritmo"].str() == "LENTO");
  CHECK(r[1]["ritmo"].str() == "RAPIDO");
  CHECK(r[2]["ritmo"].str() == "NORMAL");
  CHECK_NEAR(r[1]["descanso_dias"].num(), 19, 0.01);
  CHECK(r[1]["descanso_grupo"].str() == "CORTO");
}

EQ_TEST(race_profile, going_preference_and_training) {
  // Gana en blando y pierde en bueno: el perfil debe preferir BLANDO.
  std::string in = "{\"caballo\":\"X\",\"carreras\":[" +
      race("s1", "2026-06-01", 1600, 10, 2, 1, 0, 2, 16.5, 16.8, "SOUPLE") + "," +
      race("g1", "2026-07-01", 1600, 10, 2, 8, 2.5, 6, 16.5, 16.8, "BON") + "," +
      race("s2", "2026-08-01", 1600, 10, 2, 2, 0.2, 2, 16.5, 16.8, "LOURD") + "," +
      race("g2", "2026-09-01", 1600, 10, 2, 7, 2.0, 6, 16.5, 16.8, "BON_SOUPLE") + "]," +
      "\"entrenamientos\":[{\"fecha_utc\":\"2026-08-27T08:00:00Z\",\"distancia_km\":6.1,\"vmax_kmh\":58.0,\"mejor_200_s\":11.8},"
      "{\"fecha_utc\":\"2026-08-30T08:00:00Z\",\"distancia_km\":4.0,\"vmax_kmh\":30.0}]}";
  avoeq::json::Value o = run(in);
  const avoeq::json::Value* going = nullptr;
  for (const auto& f : o["factores"].a) if (f["clave"].str() == "terreno") going = &f;
  CHECK(going != nullptr);
  if (going) {
    REPORT("terreno: %s (%s)\n", going->operator[]("lectura").str().c_str(), going->operator[]("confianza").str().c_str());
    CHECK((*going)["preferencia"].str() == "BLANDO" || (*going)["preferencia"].str() == "PESADO");
  }
  const avoeq::json::Value& g2 = o["carreras"][3];
  CHECK(g2["id"].str() == "g2");
  CHECK_NEAR(g2["preparacion"]["dias_ultimo_rapido"].num(), 5, 0.01);
  CHECK(g2["preparacion"]["grupo"].str() == "RAPIDO_7D");
  CHECK_NEAR(g2["preparacion"]["km_14d"].num(), 10.1, 1e-6);
  CHECK_NEAR(g2["preparacion"]["mejor_200_30d_s"].num(), 11.8, 1e-6);
  CHECK(o["carreras"][0]["preparacion"]["grupo"].str() == "SIN_DATO");
  CHECK(o["resumen"]["con_nota"].num() == 4);
  CHECK(o["resumen"]["conclusiones"].a.size() >= 2);
}

EQ_TEST(race_profile, capi_and_missing_horse) {
  std::string in = "{\"caballo\":\"X\",\"carreras\":[{\"id\":\"z\",\"fecha\":\"2026-01-01\",\"distancia_m\":1600,"
                   "\"corredores\":[{\"nombre\":\"A\",\"puesto\":1,\"tiempo_s\":98}]}]}";
  char* out = nullptr;
  int rc = avo_eq_race_profile(in.c_str(), "{\"diferencia_nota\":1.5}", &out);
  CHECK(rc == 0);
  avoeq::json::Value o;
  CHECK(out && avoeq::json::parse(out, &o));
  CHECK(o["carreras"][0]["nota"].is_null());
  CHECK(o["avisos"].a.size() >= 1);
  CHECK_NEAR(o["metodo"]["diferencia_nota"].num(), 1.5, 1e-9);
  avo_eq_free(out);
  out = nullptr;
  CHECK(avo_eq_race_profile("no es json", nullptr, &out) == 2);
  avo_eq_free(out);
}
