// Going y estado del terreno en la historia: GO2, GO3 y GO4 (TRAINING 1.17.0, KB 1.44.0, motor 2.0.0-dev53).
// GO1 (estrato de going como criterio de comparables) está en conditions.cpp desde TRAINING 1.7.0.
//  GO2  Zancada a la velocidad de referencia (A7, `sl_ref[0]`) con el going como covariable. Sesiones comparables: misma
//       superficie y franja, misma velocidad de referencia, con going (o penetración) anotado, en `window_days`. Modelo:
//       PROPIO = recta de mínimos cuadrados zancada ~ going (índice ordinal 1–6) o ~ penetración medida, con ≥ min_own
//       sesiones y ≥ min_levels niveles; si no, en césped, PRIOR_CESPED = zancadas de más por 200 m a igual velocidad de
//       Morrice-West 2020 (PSI, Tasmania, GPS + acelerómetro [E]) convertidas a metros con L' = 200 / (200 / L + Δn) [I].
//       Se ajusta la zancada de la última sesión y la de cada comparable al going de referencia (mediana de las
//       comparables) y se comparan las medianas. Si la caída bruta llega al umbral de A7 (0,10 m [E/I]) pero la ajustada
//       no, y el going de la sesión es más blando que el de referencia: EXPLICADA_POR_GOING («no indica fatiga»). Si la
//       ajustada también llega: PERSISTE_TRAS_AJUSTE (ver A7 y NV1). Pfau 2024 (tierra) [E]: el suelo cambia la zancada
//       hasta 0,186 m a 16,5 m/s y no siempre en el mismo sentido: fuera del césped solo se usa la pendiente propia.
//  GO3  Fuente del going: la descripción OFICIAL coincide con la deducida del rendimiento solo en el 51 % de las
//       reuniones de llano (Northrop 2024, Ground and Going Study [E]); la cizalla del GoingStick no se correlaciona con la
//       amortiguación y la penetración sí (r = 0,41, Schmitt 2024 [E]). Se avisa si la sesión trae el going oficial sin
//       medida; por opción, el going oficial deja de contar como estrato de GO1.
//  GO4  Si el último trabajo rápido fue en going FIRME (firme o bueno-firme) y sus últimos 600 m mejoran ≥ 0,20 m/s
//       (umbral de A8 [I]) la mediana de los trabajos en going bueno o más blando: la mejora no implica mejor forma y la
//       carga ósea por salida es mayor en firme (Morrice-West 2022: 10,0 % de vida a fatiga por salida en Good 3 frente
//       a 9,5 % en Soft 5 [E]; Rosanowski 2018: fractura distal OR 1,31 en good to firm [E]). Con la carga en firme de
//       30 d. Contexto: NUNCA es una predicción de lesiones.
// Todo SIN CALIBRAR: INFO, nunca cambia el estado.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <sstream>
#include "avo_eq/json.h"
#include "avo_eq/training.h"

namespace avoeq {
namespace {

std::string num(double v, int dec = 3) {
  if (!std::isfinite(v)) return "null";
  char b[40]; snprintf(b, sizeof(b), "%.*f", dec, v);
  std::string s = b;
  if (s.find('.') != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
  if (s == "-0") s = "0";
  return s;
}
std::string q(const std::string& s) { return s.empty() ? "null" : "\"" + json::escape(s) + "\""; }
std::string upper(std::string s) { for (auto& ch : s) if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A'); return s; }
std::string fmt2(double v) { char b[32]; snprintf(b, sizeof(b), "%.2f", v); std::string s = b; for (auto& ch : s) if (ch == '.') ch = ','; return s; }

double median(std::vector<double> x) {
  if (x.empty()) return NAN;
  std::sort(x.begin(), x.end());
  size_t m = x.size();
  return m % 2 ? x[m / 2] : 0.5 * (x[m / 2 - 1] + x[m / 2]);
}

const char* const LEVEL_NAMES[6] = {"FIRME", "BUENO_FIRME", "BUENO", "BUENO_BLANDO", "BLANDO", "PESADO"};
const char* const LEVEL_TEXT[6] = {"firme", "bueno-firme", "bueno", "bueno-blando", "blando", "pesado"};
std::string going_text(const std::string& g) {
  for (int i = 0; i < 6; i++) if (g == LEVEL_NAMES[i]) return LEVEL_TEXT[i];
  return g;
}

const char* const EV_GO2 = "GO2 [E/I] (estudio 20/11 21:08): a igual velocidad, más zancadas por 200 m cuanto más blando (Morrice-West 2020, "
                           "PSI en césped, Tasmania, tabla 3 [E]: Firm 2 −0,005, Good 4 +0,047, Soft 5 +0,081, Soft 7 +0,293, Heavy 8 +0,442, "
                           "Heavy 10 +0,642 frente a sintética, −1,134 por m/s); Pfau 2024 en tierra [E]: hasta 0,186 m entre suelos a 16,5 m/s; conversión a metros, modelo lineal "
                           "propio y umbral de 0,10 m (A7) [I], sin calibrar";
const char* const EV_GO3 = "GO3 [E/I] (estudio 20/11 21:08): el going oficial coincide con el deducido del rendimiento solo en el 51 % en "
                           "llano y el GoingStick varía un 14,4 % entre puntos de un hipódromo (Northrop 2024 [E]); la penetración se "
                           "correlaciona con la amortiguación (r = 0,41) y la cizalla no (Schmitt 2024 [E])";
const char* const EV_GO4 = "GO4 [E/I] (estudio 20/11 21:08): firme = más carga ósea por salida (Morrice-West 2022: 10,0 % de vida a fatiga "
                           "subcondral en Good 3 frente a 9,5 % en Soft 5 [E]) y más riesgo poblacional (Rosanowski 2018: fractura distal "
                           "OR 1,31 en good to firm [E]; Morrice-West 2025: OR 1,27 [E]); corte de 0,20 m/s (A8) y ventana de 30 d [I]; "
                           "contexto, nunca una predicción de lesiones";

bool same_ref_speed(const SessionSummary& a, const SessionSummary& b) {
  double x = a.race.ref_speed[0], y = b.race.ref_speed[0];
  if (!std::isfinite(x) || !std::isfinite(y)) return true;
  return std::fabs(x - y) < 0.01;
}
bool firm_stratum(const std::string& g) { return training_going_stratum(g) == "FIRME"; }

}  // namespace

int training_going_index(const std::string& going) {
  for (int i = 0; i < 6; i++) if (going == LEVEL_NAMES[i]) return i + 1;
  return 0;
}

double training_going_prior_shift(double l0, double x, const TrainingConfig& c) {
  if (!(l0 > 0) || !std::isfinite(x)) return NAN;
  x = std::min(6.0, std::max(1.0, x));
  int lo = (int)std::floor(x); int hi = std::min(6, lo + 1);
  double f = x - lo;
  double dn = c.going.prior_strides_200m[lo - 1] * (1 - f) + c.going.prior_strides_200m[hi - 1] * f;
  return 200.0 / (200.0 / l0 + dn) - l0;
}

GoingStatus training_going(const std::vector<SessionSummary>& ok, long at, int days_since_last, const TrainingConfig& c) {
  GoingStatus g;
  const auto& P = c.going;
  g.enabled = P.enabled;
  if (!P.enabled) { g.notes.push_back("GO2–GO4 desactivados por opción"); return g; }
  // última sesión ≤ «at» con datos de carrera, dentro de los días agudos (como A7/A8)
  size_t li = ok.size();
  for (size_t i = ok.size(); i-- > 0;) if (ok[i].day <= at) { li = i; break; }
  if (li >= ok.size() || days_since_last < 0 || days_since_last > c.acute_days || !ok[li].race.present) {
    g.notes.push_back("sin sesión con datos de carrera en los últimos " + std::to_string(c.acute_days) + " días: GO2–GO4 no se evalúan");
    return g;
  }
  const SessionSummary& s = ok[li];
  g.session_id = s.id; g.session_day = s.day; g.surface = s.surface; g.going = s.going; g.stratum = training_going_stratum(s.going);
  g.penetration = s.penetration;
  auto comparable = [&](const SessionSummary& z) {
    return z.day < s.day && z.day > s.day - P.window_days && z.race.present && upper(z.surface) == upper(s.surface) && z.beach_band == s.beach_band;
  };

  // ---------------------------------------------------------------- GO3: fuente del going
  g.go3.source = s.going_source;
  for (size_t i = 0; i < li; i++) {
    const SessionSummary& z = ok[i];
    if (!comparable(z) || z.going.empty()) continue;
    g.go3.pool++;
    if (z.going_source == "OFICIAL") g.go3.official++;
  }
  if (!s.going.empty() && s.going_source == "OFICIAL" && !std::isfinite(s.penetration)) {
    g.go3.warn = true;
    g.go3.text = "going oficial (" + going_text(s.going) + ") sin medida propia: la descripción oficial coincide con el rendimiento solo en ≈ 51 % de las "
                 "reuniones; anota también el going del jinete o mide la penetración (no la cizalla)";
    if (!P.official_in_comparables) g.go3.text += "; por opción, no cuenta como estrato de going en los comparables (GO1)";
  } else if (s.going.empty() && !std::isfinite(s.penetration)) {
    g.go3.text = "sin going ni penetración anotados: GO1, GO2 y GO4 no pueden separar el efecto del terreno";
  }

  // ---------------------------------------------------------------- GO2: zancada con el going como covariable
  GoingGo2& z2 = g.go2;
  z2.v_ref = s.race.ref_speed[0];
  z2.stride = s.race.sl_ref[0];
  if (!std::isfinite(z2.stride)) {
    z2.text = "la última sesión no trae zancada a la velocidad de referencia: GO2 sin dato";
  } else {
    std::vector<const SessionSummary*> pool;
    for (size_t i = 0; i < li; i++) {
      const SessionSummary& z = ok[i];
      if (comparable(z) && std::isfinite(z.race.sl_ref[0]) && same_ref_speed(z, s)) pool.push_back(&z);
    }
    // medianas por estrato de GO1 (descriptivas, todas las comparables con going)
    const char* strata[4] = {"FIRME", "BUENO", "BLANDO", "PESADO"};
    for (const char* st : strata) {
      std::vector<double> v;
      for (const auto* z : pool) if (training_going_stratum(z->going) == st) v.push_back(z->race.sl_ref[0]);
      GoingStratumStat m; m.stratum = st; m.n = (int)v.size(); m.median = median(v);
      z2.strata.push_back(m);
    }
    // covariable: penetración si la sesión la trae y hay bastantes comparables con ella; si no, going ordinal
    int with_pen = 0;
    for (const auto* z : pool) if (std::isfinite(z->penetration)) with_pen++;
    bool use_pen = std::isfinite(s.penetration) && with_pen >= P.min_own;
    z2.covariate = use_pen ? "PENETRACION" : "GOING";
    auto xof = [&](const SessionSummary& z) { return use_pen ? z.penetration : (training_going_index(z.going) > 0 ? (double)training_going_index(z.going) : NAN); };
    z2.x = xof(s);
    std::vector<double> xs, ys;
    for (const auto* z : pool) { double x = xof(*z); if (std::isfinite(x)) { xs.push_back(x); ys.push_back(z->race.sl_ref[0]); } }
    z2.n = (int)xs.size();
    { std::vector<double> u = xs; std::sort(u.begin(), u.end()); u.erase(std::unique(u.begin(), u.end()), u.end()); z2.levels = (int)u.size(); }
    if (!std::isfinite(z2.x)) {
      z2.text = "la última sesión no trae going ni penetración: GO2 sin dato";
    } else if (z2.n < c.kb.drift_min_baseline) {
      z2.text = "solo " + std::to_string(z2.n) + " sesiones comparables con going anotado (mínimo " + std::to_string(c.kb.drift_min_baseline) + "): GO2 sin línea base";
    } else {
      z2.x_ref = median(xs);
      z2.baseline = median(ys);
      std::string su = upper(s.surface);
      bool turf = std::find(P.prior_surfaces.begin(), P.prior_surfaces.end(), su) != P.prior_surfaces.end();
      std::function<double(double)> shift;   // metros de zancada respecto al going de referencia
      if (z2.n >= P.min_own && z2.levels >= P.min_levels) {
        double mx = 0, my = 0;
        for (size_t i = 0; i < xs.size(); i++) { mx += xs[i]; my += ys[i]; }
        mx /= xs.size(); my /= ys.size();
        double sxx = 0, sxy = 0, syy = 0;
        for (size_t i = 0; i < xs.size(); i++) { sxx += (xs[i] - mx) * (xs[i] - mx); sxy += (xs[i] - mx) * (ys[i] - my); syy += (ys[i] - my) * (ys[i] - my); }
        if (sxx > 0) {
          z2.model = "PROPIO";
          z2.slope = sxy / sxx;
          z2.r2 = syy > 0 ? (sxy * sxy) / (sxx * syy) : NAN;
          double b = z2.slope, xr = z2.x_ref;
          shift = [b, xr](double x) { return b * (x - xr); };
        }
      }
      if (z2.model == "SIN_MODELO" && turf && P.prior_turf && !use_pen) {
        z2.model = "PRIOR_CESPED";
        double l0 = z2.baseline, xr = z2.x_ref;
        const TrainingConfig* cc = &c;
        shift = [l0, xr, cc](double x) { return training_going_prior_shift(l0, x, *cc) - training_going_prior_shift(l0, xr, *cc); };
      }
      z2.diff = z2.stride - z2.baseline;
      if (z2.model == "SIN_MODELO") {
        z2.state = "SIN_MODELO";
        z2.text = "sin modelo del going: faltan " + std::to_string(std::max(0, P.min_own - z2.n)) + " sesiones o niveles de going distintos para la "
                  "pendiente propia" + std::string(turf ? "" : " y el prior publicado solo es de césped") + "; la zancada no se ajusta";
      } else {
        std::vector<double> adj;
        for (size_t i = 0; i < xs.size(); i++) adj.push_back(ys[i] - shift(xs[i]));
        z2.baseline_adj = median(adj);
        z2.prior_shift_m = shift(z2.x);
        z2.stride_adj = z2.stride - z2.prior_shift_m;
        z2.diff_adj = z2.stride_adj - z2.baseline_adj;
        const double T = c.kb.stride_drop_m, eps = 1e-9;
        bool raw_drop = -z2.diff >= T - eps, adj_drop = -z2.diff_adj >= T - eps;
        bool softer = z2.x > z2.x_ref + eps;   // más blando (índice o penetración mayor)
        std::string rf = use_pen ? "penetración " + num(z2.x_ref, 2) : "going " + std::string(LEVEL_TEXT[std::min(5, std::max(0, (int)std::lround(z2.x_ref) - 1))]);
        if (raw_drop && !adj_drop && softer) {
          z2.state = "EXPLICADA_POR_GOING";
          z2.text = "zancada " + fmt2(-z2.diff) + " m más corta que su línea base, pero a igual terreno (" + rf + ") la diferencia es de " + fmt2(-z2.diff_adj) +
                    " m: la explica el suelo más blando y no indica fatiga (GO2, sin calibrar)";
        } else if (adj_drop) {
          z2.state = "PERSISTE_TRAS_AJUSTE";
          z2.text = "zancada " + fmt2(-z2.diff_adj) + " m más corta que su línea base aun a igual terreno (" + rf + "): el going no la explica; ver A7 y su "
                    "persistencia (NV1) (GO2, sin calibrar)";
        } else {
          z2.state = "SIN_CAIDA";
          z2.text = "zancada dentro de su línea base una vez ajustado el terreno (" + rf + ")";
        }
        if (z2.model == "PROPIO" && z2.slope > 0 && !use_pen)
          z2.text += "; la pendiente propia sale positiva (más zancada en blando), al revés de lo publicado en césped: revisar las anotaciones de going";
      }
    }
  }

  // ---------------------------------------------------------------- GO4: mejora en firme y carga en firme de 30 d
  GoingGo4& z4 = g.go4;
  for (size_t i = 0; i <= li; i++) {
    const SessionSummary& z = ok[i];
    if (z.day > s.day || z.day <= s.day - P.go4_days || !z.race.present || z.race.fast_efforts <= 0) continue;
    z4.fast_30d++;
    if (firm_stratum(z.going)) {
      z4.fast_firm_30d++;
      double m = std::isfinite(z.race.kb_hs_m) ? z.race.kb_hs_m : z.race.dist_fast_m;
      if (std::isfinite(m)) z4.firm_m_30d = (std::isfinite(z4.firm_m_30d) ? z4.firm_m_30d : 0) + m;
    }
  }
  if (z4.fast_30d > 0) z4.firm_fraction = (double)z4.fast_firm_30d / z4.fast_30d;
  z4.v600 = s.race.v_last_600;
  if (!std::isfinite(z4.v600) || s.race.fast_efforts <= 0) {
    z4.text = "la última sesión no trae trabajo rápido con últimos 600 m: GO4 sin dato";
  } else if (s.going.empty()) {
    z4.text = "sin going anotado en el último trabajo rápido: GO4 no se evalúa";
  } else if (!firm_stratum(s.going)) {
    z4.state = "NO_FIRME";
    z4.text = "último trabajo rápido en going " + going_text(s.going) + ": GO4 solo se aplica en firme o bueno-firme";
  } else {
    std::vector<double> v;
    for (size_t i = 0; i < li; i++) {
      const SessionSummary& z = ok[i];
      if (!comparable(z) || !std::isfinite(z.race.v_last_600) || z.race.fast_efforts <= 0) continue;
      std::string st = training_going_stratum(z.going);
      if (st == "BUENO" || st == "BLANDO" || st == "PESADO") v.push_back(z.race.v_last_600);
    }
    z4.n = (int)v.size();
    if (z4.n < P.go4_min_comparables) {
      z4.state = "SIN_COMPARABLES";
      z4.text = "solo " + std::to_string(z4.n) + " trabajos rápidos en going bueno o más blando para comparar (mínimo " + std::to_string(P.go4_min_comparables) + ")";
    } else {
      z4.baseline = median(v);
      z4.gain = z4.v600 - z4.baseline;
      if (z4.gain >= c.kb.final_speed_drop - 1e-9) {
        z4.state = "MEJORA_EN_FIRME";
        z4.text = "últimos 600 m " + fmt2(z4.gain) + " m/s más rápidos que en sus trabajos en going bueno o blando, pero en suelo firme: la mejora no "
                  "implica mejor forma y la carga ósea por trabajo es mayor (GO4, sin calibrar; no es una predicción de lesiones)";
      } else {
        z4.state = "SIN_MEJORA";
        z4.text = "en firme, sin mejora de los últimos 600 m frente a sus trabajos en going bueno o blando";
      }
    }
  }
  if (z4.fast_firm_30d > 0)
    z4.text += "; " + std::to_string(z4.fast_firm_30d) + " de " + std::to_string(z4.fast_30d) + " trabajos rápidos de " + std::to_string(P.go4_days) + " d en firme";
  return g;
}

std::string training_going_json(const GoingStatus& g, const TrainingConfig& c) {
  const auto& P = c.going;
  std::ostringstream o;
  o << "{\"reglas\":[\"GO2\",\"GO3\",\"GO4\"],\"activa\":" << (P.enabled ? "true" : "false")
    << ",\"nivel\":\"INFO\",\"validado\":false,\"cambia_estado\":false"
    << ",\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"min_propias\":" << P.min_own << ",\"min_niveles\":" << P.min_levels
    << ",\"prior_cesped\":" << (P.prior_turf ? "true" : "false") << ",\"prior_zancadas_200m\":{";
  for (int i = 0; i < 6; i++) o << (i ? "," : "") << "\"" << LEVEL_NAMES[i] << "\":" << num(P.prior_strides_200m[i]);
  o << "},\"superficies_prior\":[";
  for (size_t i = 0; i < P.prior_surfaces.size(); i++) o << (i ? "," : "") << q(P.prior_surfaces[i]);
  o << "],\"caida_zancada_m\":" << num(c.kb.stride_drop_m) << ",\"mejora_firme_m_s\":" << num(c.kb.final_speed_drop)
    << ",\"oficial_en_comparables\":" << (P.official_in_comparables ? "true" : "false") << ",\"dias_firme\":" << P.go4_days
    << ",\"min_comparables_firme\":" << P.go4_min_comparables
    << ",\"etiquetas\":{\"dias_ventana\":\"I\",\"min_propias\":\"I\",\"min_niveles\":\"I\",\"prior_zancadas_200m\":\"E (Morrice-West 2020, tabla 3; BUENO_FIRME NV → punto medio I)\","
       "\"conversion_a_metros\":\"I\",\"caida_zancada_m\":\"E/I\",\"mejora_firme_m_s\":\"I\",\"oficial_51_pct\":\"E\",\"dias_firme\":\"I\",\"min_comparables_firme\":\"I\"}}";
  o << ",\"sesion\":" << q(g.session_id) << ",\"fecha\":" << (g.session_day < 0 ? std::string("null") : q(training_day_text(g.session_day)))
    << ",\"superficie\":" << q(g.surface) << ",\"going\":" << q(g.going) << ",\"estrato\":" << q(g.stratum) << ",\"penetracion\":" << num(g.penetration);
  const GoingGo2& a = g.go2;
  o << ",\"go2\":{\"estado\":" << q(a.state) << ",\"covariable\":" << q(a.covariate) << ",\"modelo\":" << q(a.model)
    << ",\"pendiente_m\":" << num(a.slope, 4) << ",\"r2\":" << num(a.r2) << ",\"n\":" << a.n << ",\"niveles\":" << a.levels
    << ",\"v_referencia\":" << num(a.v_ref) << ",\"zancada_m\":" << num(a.stride) << ",\"x\":" << num(a.x) << ",\"x_referencia\":" << num(a.x_ref)
    << ",\"linea_base_m\":" << num(a.baseline) << ",\"diferencia_m\":" << num(a.diff) << ",\"efecto_going_m\":" << num(a.prior_shift_m)
    << ",\"zancada_ajustada_m\":" << num(a.stride_adj) << ",\"linea_base_ajustada_m\":" << num(a.baseline_adj) << ",\"diferencia_ajustada_m\":" << num(a.diff_adj)
    << ",\"por_estrato\":[";
  for (size_t i = 0; i < a.strata.size(); i++)
    o << (i ? "," : "") << "{\"estrato\":" << q(a.strata[i].stratum) << ",\"mediana_m\":" << num(a.strata[i].median) << ",\"n\":" << a.strata[i].n << "}";
  o << "],\"texto\":" << q(a.text) << ",\"evidencia\":" << q(EV_GO2) << "}";
  const GoingGo3& b = g.go3;
  o << ",\"go3\":{\"fuente\":" << q(b.source) << ",\"aviso\":" << (b.warn ? "true" : "false") << ",\"nivel\":" << (b.warn ? "\"INFO\"" : "null")
    << ",\"comparables_con_going\":" << b.pool << ",\"comparables_oficiales\":" << b.official
    << ",\"oficiales_pct\":" << (b.pool > 0 ? num(100.0 * b.official / b.pool, 1) : std::string("null"))
    << ",\"texto\":" << q(b.text) << ",\"evidencia\":" << q(EV_GO3) << "}";
  const GoingGo4& d = g.go4;
  o << ",\"go4\":{\"estado\":" << q(d.state) << ",\"nivel\":" << (d.state == "MEJORA_EN_FIRME" ? "\"INFO\"" : "null")
    << ",\"v_ultimos_600m\":" << num(d.v600) << ",\"linea_base_no_firme\":" << num(d.baseline) << ",\"n\":" << d.n << ",\"mejora_m_s\":" << num(d.gain)
    << ",\"carga_firme\":{\"dias\":" << P.go4_days << ",\"rapidos\":" << d.fast_30d << ",\"en_firme\":" << d.fast_firm_30d
    << ",\"metros_rapidos_firme\":" << num(d.firm_m_30d, 1) << ",\"fraccion_firme\":" << num(d.firm_fraction) << "}"
    << ",\"texto\":" << q(d.text) << ",\"evidencia\":" << q(EV_GO4) << "}";
  o << ",\"notas\":[";
  for (size_t i = 0; i < g.notes.size(); i++) o << (i ? "," : "") << q(g.notes[i]);
  o << "],\"nota\":\"going y terreno sin calibrar: informativo, no cambia el estado ni es una predicción de lesiones\"}";
  return o.str();
}

}  // namespace avoeq
