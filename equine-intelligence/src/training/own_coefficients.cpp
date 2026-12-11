// TC5 y PC4 en la historia (TRAINING 1.20.0, KB 1.47.0, motor 2.0.0-dev57): coeficientes PROPIOS del caballo.
//  - Por qué: TC2/TC3 y PC2 (conditions.cpp) solo FILTRAN comparables; el estudio del 20/11 13:12 dejó el coeficiente de
//    corrección «solo con datos propios de AVO» (modelo por caballo con la temperatura o el WBGT como covariable) porque no
//    hay ningún coeficiente publicado en lpm/°C ni en m/s por kg en PSI ni árabes [NV]. Este módulo lo estima con la
//    historia del propio caballo y lo INFORMA; no corrige nada.
//  - TC5: y = ln(V200) (método y superficie de la última, mismo going y pendiente si se conocen) y y = FC media del
//    canter llevada a la velocidad de referencia (FC' = FC + 6·(v_ref − v), la pendiente de CC1; solo con |v − v_ref| ≤
//    10 %) frente a la temperatura (o al WBGT por opción). Signo esperado: la V200 BAJA y la FC SUBE con el calor húmedo
//    (≈ +12 lpm a 7 m/s, Hargreaves 1999 [E-r]; FC de pico igual, Ebisuda 2023 [E]).
//  - PC4: y = v de los últimos 600 m (A8) y y = longitud de zancada a la velocidad de referencia 1 (A7) frente al peso del
//    jinete con equipo; signo esperado de la v: negativo (Lee & Park 2011 [E], en carrera y confundido con la calidad,
//    Bugislaus 2004 [E]); la zancada no tiene signo esperado (el jinete no la cambia en galope fuerte, Schrurs 2022 [E]).
//    Además, la diferencia de medias entre los dos jinetes con más sesiones (≥ 3 cada uno), con IC de Welch.
//  - Modelo: y = a + b·x + c·t (t = día; la forma cambia con el tiempo y la estación confunde) por mínimos cuadrados,
//    EE de b con la varianza residual, IC 95 % con la t de Student. Solo con n ≥ 6, rango de x ≥ 8 °C (4 kg) y ≥ 3
//    sesiones en cada tercio extremo del rango. |r(x, t)| ≥ 0,8 = aviso de confusión estación–forma.
// Todo INFO y SIN CALIBRAR [I]: nunca se aplica a A7, A8 ni A9 ni cambia el estado del caballo. No es un diagnóstico.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <map>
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
std::string es(double v, int dec) {
  std::string s = num(v, dec);
  if (s == "null") return "—";
  for (auto& ch : s) if (ch == '.') ch = ',';
  return s[0] == '-' ? "−" + s.substr(1) : s;
}
std::string sgn(double v, int dec) {
  std::string m = es(std::fabs(v), dec);
  if (m == "0") return m;
  return (v < 0 ? "−" : "+") + m;
}
std::string surf_of(const SessionSummary& s) { return s.surface + "|" + s.beach_band; }

double median(std::vector<double> v) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

const char* const EV_TC5 = "TC5 [I] (estudios 20/11 13:12 y 28/11): sin coeficiente publicado de V200 ni de FC por °C en PSI ni árabes [NV]; el calor "
                           "húmedo sube la FC submáxima ≈ +12 lpm a 7 m/s (Hargreaves 1999 [E-r]) sin cambiar la FC de pico (Ebisuda 2023 [E]). "
                           "Coeficiente propio por mínimos cuadrados con la fecha como covariable; cortes [I], sin calibrar";
const char* const EV_PC4 = "PC4 [I] (estudios 20/11 13:12 y 28/11): mejores tiempos con peso cargado / peso corporal ≈ 12–12,7 % (Lee & Park 2011 [E]); "
                           "en carrera el peso está confundido con la calidad (Bugislaus 2004 [E]); el jinete no cambia la zancada en galope fuerte "
                           "(Schrurs 2022 [E]). Coeficiente propio y diferencia entre jinetes; cortes [I], sin calibrar";

struct Pt { double x, y, t; std::string id, rider; long day; };

// Grupo de comparables de la última sesión con la métrica: superficie y franja, y going y pendiente si las dos los tienen.
bool same_ground(const SessionSummary& ref, const SessionSummary& z) {
  if (surf_of(ref) != surf_of(z)) return false;
  std::string ga = training_going_stratum(ref.going), gb = training_going_stratum(z.going);
  if (!ga.empty() && !gb.empty() && ga != gb) return false;
  if (!ref.slope_profile.empty() && !z.slope_profile.empty() && ref.slope_profile != z.slope_profile) return false;
  return true;
}

std::string group_text(const SessionSummary& s, const std::string& extra) {
  std::string g = s.surface.empty() ? "superficie sin anotar" : s.surface;
  if (!s.beach_band.empty()) g += " · " + s.beach_band;
  std::string gs = training_going_stratum(s.going);
  if (!gs.empty()) g += " · going " + gs;
  if (!s.slope_profile.empty()) g += " · " + s.slope_profile;
  if (!extra.empty()) g += " · " + extra;
  return g;
}

void fit(OwnFit* f, const std::vector<Pt>& pts, double min_range, const TrainingConfig& c) {
  const auto& P = c.coef;
  f->n = (int)pts.size();
  if (f->n == 0) { f->state = "SIN_DATOS"; f->reason = "ninguna sesión con la métrica y la covariable en la ventana"; return; }
  double mn = pts[0].x, mx = pts[0].x;
  for (const auto& p : pts) { mn = std::min(mn, p.x); mx = std::max(mx, p.x); }
  f->x_min = mn; f->x_max = mx;
  double third = (mx - mn) / 3.0;
  for (const auto& p : pts) { if (p.x <= mn + third + 1e-9) f->n_low++; if (p.x >= mx - third - 1e-9) f->n_high++; }
  char b[240];
  if (f->n < P.min_sessions) {
    f->state = "SIN_DATOS";
    snprintf(b, sizeof(b), "%d sesiones con la métrica y la covariable; hacen falta %d", f->n, P.min_sessions);
    f->reason = b; return;
  }
  if (mx - mn < min_range || f->n_low < P.min_per_end || f->n_high < P.min_per_end) {
    f->state = "RANGO_INSUFICIENTE";
    snprintf(b, sizeof(b), "rango %s–%s %s (hace falta ≥ %s) con %d y %d sesiones en los extremos (≥ %d en cada uno)", es(mn, 1).c_str(),
             es(mx, 1).c_str(), f->covariate == "PESO_JINETE" ? "kg" : "°C", es(min_range, 1).c_str(), f->n_low, f->n_high, P.min_per_end);
    f->reason = b; return;
  }
  std::vector<double> x, y, t;
  for (const auto& p : pts) { x.push_back(p.x); y.push_back(p.y); t.push_back(p.t); }
  if (!training_ols(x, y, t, P.time_trend, &f->slope, &f->se, &f->df, &f->r2, &f->slope_time, &f->r_x_time)) {
    f->state = "SIN_DATOS"; f->reason = "sin grados de libertad o covariables sin variación"; f->slope = f->se = NAN; return;
  }
  f->state = "ESTIMADO";
  double tc = training_t975(f->df);
  f->lo = f->slope - tc * f->se; f->hi = f->slope + tc * f->se;
  f->clear = f->lo > 0 || f->hi < 0;
  f->collinear = std::isfinite(f->r_x_time) && std::fabs(f->r_x_time) >= P.collinear_r;
  if (f->expected == "NEGATIVO") f->coherent = f->slope < 0 ? 1 : 0;
  else if (f->expected == "POSITIVO") f->coherent = f->slope > 0 ? 1 : 0;
}

void describe(OwnFit* f, const TrainingConfig& c) {
  char b[520];
  const char* what = f->metric == "V200" ? "la V200" : f->metric == "FC_CANTER" ? "la FC del canter a la misma velocidad"
                   : f->metric == "V_ULTIMOS_600" ? "la velocidad de los últimos 600 m" : "la zancada a la velocidad de referencia";
  const char* per = f->covariate == "PESO_JINETE" ? "kg de jinete" : f->covariate == "WBGT" ? "°C de WBGT" : "°C";
  if (f->state != "ESTIMADO") {
    snprintf(b, sizeof(b), "%s: todavía no hay datos para estimar su coeficiente propio (%s).", f->rule.c_str(), f->reason.c_str());
    f->text = b; return;
  }
  std::string val, ci;
  if (f->metric == "V200") { val = sgn(f->slope_pct, 2) + " %"; ci = es(f->lo_pct, 2) + " a " + es(f->hi_pct, 2) + " %"; }
  else if (f->metric == "FC_CANTER") { val = sgn(f->slope, 2) + " lpm"; ci = es(f->lo, 2) + " a " + es(f->hi, 2) + " lpm"; }
  else if (f->metric == "V_ULTIMOS_600") { val = sgn(f->slope, 3) + " m/s"; ci = es(f->lo, 3) + " a " + es(f->hi, 3) + " m/s"; }
  else { val = sgn(100 * f->slope, 2) + " cm"; ci = es(100 * f->lo, 2) + " a " + es(100 * f->hi, 2) + " cm"; }
  std::string tail;
  if (!f->clear) tail = " Con sus datos el efecto todavía no se distingue de cero.";
  else if (f->coherent == 0) tail = " El signo es el contrario del esperado: revisar las fichas de campo antes de usarlo.";
  if (f->collinear) tail += " La covariable va muy unida a la fecha (estación y forma confundidas): tomar con cautela.";
  snprintf(b, sizeof(b), "%s: con %d sesiones propias, %s cambia %s por %s (IC 95 %% %s). Coeficiente propio sin calibrar: se informa y no "
           "corrige A7, A8 ni A9.%s", f->rule.c_str(), f->n, what, val.c_str(), per, ci.c_str(), tail.c_str());
  f->text = b;
  (void)c;
}

}  // namespace

double training_t975(double df) {
  static const double T[] = {NAN, 12.706, 4.303, 3.182, 2.776, 2.571, 2.447, 2.365, 2.306, 2.262, 2.228, 2.201, 2.179, 2.160, 2.145, 2.131,
                             2.120, 2.110, 2.101, 2.093, 2.086, 2.080, 2.074, 2.069, 2.064, 2.060, 2.056, 2.052, 2.048, 2.045, 2.042};
  if (!(df >= 1)) return NAN;
  if (df <= 30) {
    int k = (int)std::floor(df);
    double fr = df - k;
    if (k >= 30) return T[30];
    return T[k] + fr * (T[k + 1] - T[k]);   // interpolación lineal para los gl no enteros de Welch
  }
  if (df <= 60) return 2.042 + (df - 30) / 30.0 * (2.000 - 2.042);
  if (df <= 120) return 2.000 + (df - 60) / 60.0 * (1.980 - 2.000);
  return 1.96;
}

bool training_ols(const std::vector<double>& x, const std::vector<double>& y, const std::vector<double>& t, bool use_t,
                  double* slope, double* se, int* df, double* r2, double* slope_t, double* r_xt) {
  size_t n = x.size();
  if (n != y.size() || (use_t && t.size() != n)) return false;
  int p = use_t ? 3 : 2;
  if ((int)n - p < 1) return false;
  double mx = 0, my = 0, mt = 0;
  for (size_t i = 0; i < n; i++) { mx += x[i]; my += y[i]; if (use_t) mt += t[i]; }
  mx /= n; my /= n; mt /= n;
  double sxx = 0, stt = 0, sxt = 0, sxy = 0, sty = 0, syy = 0;
  for (size_t i = 0; i < n; i++) {
    double dx = x[i] - mx, dy = y[i] - my, dt = use_t ? t[i] - mt : 0;
    sxx += dx * dx; stt += dt * dt; sxt += dx * dt; sxy += dx * dy; sty += dt * dy; syy += dy * dy;
  }
  if (!(sxx > 0)) return false;
  double b, c = NAN, inv11;
  if (use_t) {
    double det = sxx * stt - sxt * sxt;
    if (!(stt > 0) || !(det > 1e-12 * sxx * stt)) return false;
    b = (stt * sxy - sxt * sty) / det;
    c = (sxx * sty - sxt * sxy) / det;
    inv11 = stt / det;
  } else {
    b = sxy / sxx;
    inv11 = 1.0 / sxx;
  }
  double sse = 0;
  for (size_t i = 0; i < n; i++) {
    double fit = my + b * (x[i] - mx) + (use_t ? c * (t[i] - mt) : 0);
    sse += (y[i] - fit) * (y[i] - fit);
  }
  int d = (int)n - p;
  *slope = b;
  *se = std::sqrt(std::max(0.0, sse / d * inv11));
  *df = d;
  *r2 = syy > 0 ? 1.0 - sse / syy : NAN;
  *slope_t = c;
  *r_xt = use_t && stt > 0 ? sxt / std::sqrt(sxx * stt) : NAN;
  return true;
}

OwnCoefStatus training_own_coefficients(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c) {
  OwnCoefStatus st;
  const auto& P = c.coef;
  st.enabled = P.enabled;
  if (!P.enabled) { st.state = "DESACTIVADO"; return st; }
  std::vector<size_t> win;
  for (size_t i = 0; i < ok.size(); i++) if (ok[i].day <= at && at - ok[i].day <= P.window_days) win.push_back(i);
  if (win.empty()) { st.notes.push_back("ninguna sesión en la ventana"); return st; }
  st.available = true;
  auto covx = [&](const SessionSummary& z) {
    if (!P.wbgt) return z.temperature_c;
    return training_condition_info(z, c).wbgt;
  };
  const std::string tcov = P.wbgt ? "WBGT" : "TEMPERATURA";
  auto last_with = [&](const std::function<bool(const SessionSummary&)>& has) -> long {
    for (size_t k = win.size(); k-- > 0;) if (has(ok[win[k]])) return (long)win[k];
    return -1;
  };
  // ---- TC5: V200 ----
  {
    OwnFit f; f.rule = "TC5"; f.metric = "V200"; f.covariate = tcov; f.unit = "ln(m/s) por °C"; f.expected = "NEGATIVO";
    auto has = [&](const SessionSummary& z) {
      return z.cardio.present && z.cardio.quality != "NO_UTILIZABLE" && std::isfinite(z.cardio.v200) && z.cardio.v200 > 0 && !z.cardio.v200_method.empty();
    };
    long li = last_with(has);
    if (li < 0) { f.reason = "sin V200 en la ventana"; }
    else {
      const SessionSummary& s = ok[li];
      f.group = group_text(s, s.cardio.v200_method);
      std::vector<Pt> pts;
      for (size_t k : win) {
        const SessionSummary& z = ok[k];
        if (!has(z) || z.cardio.v200_method != s.cardio.v200_method || !same_ground(s, z)) continue;
        double x = covx(z);
        if (!std::isfinite(x)) continue;
        pts.push_back({x, std::log(z.cardio.v200), (double)z.day, z.id, z.rider, z.day});
      }
      fit(&f, pts, P.temp_range_c, c);
      f.last_id = s.id; f.last = s.cardio.v200; f.last_x = covx(s);
      if (f.state == "ESTIMADO") {
        f.slope_pct = 100.0 * (std::exp(f.slope) - 1); f.lo_pct = 100.0 * (std::exp(f.lo) - 1); f.hi_pct = 100.0 * (std::exp(f.hi) - 1);
        if (std::isfinite(f.last_x)) f.last_at_ref = f.last * std::exp(f.slope * (P.ref_temp_c - f.last_x));
      }
    }
    describe(&f, c);
    st.fits.push_back(f);
  }
  // ---- TC5: FC del canter a la velocidad de referencia ----
  {
    OwnFit f; f.rule = "TC5"; f.metric = "FC_CANTER"; f.covariate = tcov; f.unit = "lpm por °C"; f.expected = "POSITIVO";
    auto has = [&](const SessionSummary& z) {
      const auto& C = z.cardio;
      return C.present && C.quality != "NO_UTILIZABLE" && std::isfinite(C.cc_hr[1]) && std::isfinite(C.cc_speed[1]) && C.cc_speed[1] > 0;
    };
    long li = last_with(has);
    if (li < 0) { f.reason = "sin FC del canter (CC1) en la ventana"; }
    else {
      const SessionSummary& s = ok[li];
      std::vector<double> vs;
      for (size_t k : win) if (has(ok[k]) && same_ground(s, ok[k])) vs.push_back(ok[k].cardio.cc_speed[1]);
      f.ref = median(vs);
      f.group = group_text(s, "canter a " + es(f.ref, 2) + " m/s");
      std::vector<Pt> pts;
      for (size_t k : win) {
        const SessionSummary& z = ok[k];
        if (!has(z) || !same_ground(s, z)) continue;
        double v = z.cardio.cc_speed[1];
        if (std::fabs(v - f.ref) > c.cc.speed_match_pct / 100.0 * f.ref) continue;
        double x = covx(z);
        if (!std::isfinite(x)) continue;
        pts.push_back({x, z.cardio.cc_hr[1] + c.cc.hr_slope * (f.ref - v), (double)z.day, z.id, z.rider, z.day});
      }
      fit(&f, pts, P.temp_range_c, c);
      f.last_id = s.id; f.last_x = covx(s);
      if (std::fabs(s.cardio.cc_speed[1] - f.ref) <= c.cc.speed_match_pct / 100.0 * f.ref)
        f.last = s.cardio.cc_hr[1] + c.cc.hr_slope * (f.ref - s.cardio.cc_speed[1]);
    }
    describe(&f, c);
    st.fits.push_back(f);
  }
  // ---- PC4: v de los últimos 600 m y zancada a la velocidad de referencia 1 ----
  for (int m = 0; m < 2; m++) {
    OwnFit f; f.rule = "PC4"; f.covariate = "PESO_JINETE";
    f.metric = m == 0 ? "V_ULTIMOS_600" : "ZANCADA_V_REF_1";
    f.unit = m == 0 ? "m/s por kg" : "m por kg";
    f.expected = m == 0 ? "NEGATIVO" : "NINGUNO";
    auto val = [&](const SessionSummary& z) { return !z.race.present ? NAN : m == 0 ? z.race.v_last_600 : z.race.sl_ref[0]; };
    auto has = [&](const SessionSummary& z) { return std::isfinite(val(z)); };
    long li = last_with(has);
    std::vector<Pt> all;
    if (li < 0) { f.reason = m == 0 ? "sin v de los últimos 600 m en la ventana" : "sin zancada a la velocidad de referencia en la ventana"; }
    else {
      const SessionSummary& s = ok[li];
      f.group = group_text(s, "");
      std::vector<Pt> pts;
      for (size_t k : win) {
        const SessionSummary& z = ok[k];
        if (!has(z) || !same_ground(s, z)) continue;
        all.push_back({z.rider_kg, val(z), (double)z.day, z.id, z.rider, z.day});
        if (std::isfinite(z.rider_kg)) pts.push_back(all.back());
      }
      fit(&f, pts, P.weight_range_kg, c);
      f.last_id = s.id; f.last = val(s); f.last_x = s.rider_kg;
    }
    describe(&f, c);
    st.fits.push_back(f);
    // diferencia entre jinetes (con o sin peso anotado)
    std::map<std::string, std::vector<const Pt*>> by;
    for (const auto& p : all) if (!p.rider.empty()) by[p.rider].push_back(&p);
    std::vector<std::pair<int, std::string>> cnt;
    for (const auto& kv : by) if ((int)kv.second.size() >= P.rider_min_sessions) cnt.push_back({-(int)kv.second.size(), kv.first});
    std::sort(cnt.begin(), cnt.end());
    if (cnt.size() >= 2) {
      RiderDiff d; d.metric = f.metric;
      // el jinete de la última sesión primero, si tiene sesiones suficientes
      std::string lr = li >= 0 ? ok[li].rider : "";
      d.rider_a = cnt[0].second; d.rider_b = cnt[1].second;
      if (!lr.empty() && d.rider_b == lr) std::swap(d.rider_a, d.rider_b);
      else if (!lr.empty() && d.rider_a != lr && by.count(lr) && (int)by[lr].size() >= P.rider_min_sessions) { d.rider_b = d.rider_a; d.rider_a = lr; }
      auto stats = [&](const std::string& r, int* n, double* mean, double* var, double* kg) {
        const auto& v = by[r];
        *n = (int)v.size();
        double s = 0, ss = 0, k = 0; int nk = 0;
        for (const Pt* p : v) { s += p->y; if (std::isfinite(p->x)) { k += p->x; nk++; } }
        *mean = s / *n;
        for (const Pt* p : v) ss += (p->y - *mean) * (p->y - *mean);
        *var = *n > 1 ? ss / (*n - 1) : NAN;
        *kg = nk ? k / nk : NAN;
      };
      double va, vb;
      stats(d.rider_a, &d.n_a, &d.mean_a, &va, &d.kg_a);
      stats(d.rider_b, &d.n_b, &d.mean_b, &vb, &d.kg_b);
      d.diff = d.mean_a - d.mean_b;
      double ea = va / d.n_a, eb = vb / d.n_b, se = std::sqrt(ea + eb);
      if (se > 0) {
        d.df = (ea + eb) * (ea + eb) / (ea * ea / (d.n_a - 1) + eb * eb / (d.n_b - 1));
        double tc = training_t975(d.df);
        d.lo = d.diff - tc * se; d.hi = d.diff + tc * se;
        d.clear = d.lo > 0 || d.hi < 0;
      }
      st.riders.push_back(d);
    }
  }
  int est = 0;
  for (const auto& f : st.fits) if (f.state == "ESTIMADO") est++;
  st.state = est ? "ESTIMADO" : "SIN_DATOS";
  bool any_t = false, any_w = false;
  for (size_t k : win) { if (std::isfinite(covx(ok[k]))) any_t = true; if (std::isfinite(ok[k].rider_kg)) any_w = true; }
  if (!any_t) st.notes.push_back(P.wbgt ? "ninguna sesión con WBGT (medido o estimado con temperatura y humedad): TC5 no se puede estimar"
                                        : "ninguna sesión con temperatura en la ficha de campo: TC5 no se puede estimar (TC1)");
  if (!any_w) st.notes.push_back("ninguna sesión con el peso del jinete con equipo: PC4 no se puede estimar (PC1)");
  return st;
}

std::string training_own_coefficients_json(const OwnCoefStatus& t, const TrainingConfig& c) {
  const auto& P = c.coef;
  std::ostringstream o;
  o << "{\"reglas\":[\"TC5\",\"PC4\"],\"activa\":" << (P.enabled ? "true" : "false") << ",\"disponible\":" << (t.available ? "true" : "false")
    << ",\"estado\":" << q(t.state) << ",\"nivel\":\"INFO\",\"validado\":false,\"aplicado\":false,\"cambia_estado\":false"
    << ",\"parametros\":{\"dias_ventana\":" << P.window_days << ",\"min_sesiones\":" << P.min_sessions << ",\"min_por_extremo\":" << P.min_per_end
    << ",\"rango_temperatura_c\":" << num(P.temp_range_c) << ",\"rango_peso_kg\":" << num(P.weight_range_kg)
    << ",\"tendencia_temporal\":" << (P.time_trend ? "true" : "false") << ",\"temperatura_ref_c\":" << num(P.ref_temp_c)
    << ",\"covariable\":" << q(P.wbgt ? "WBGT" : "TEMPERATURA") << ",\"min_sesiones_jinete\":" << P.rider_min_sessions
    << ",\"colinealidad_r\":" << num(P.collinear_r) << ",\"pendiente_fc_lpm_por_m_s\":" << num(c.cc.hr_slope)
    << ",\"etiquetas\":{\"dias_ventana\":\"I\",\"min_sesiones\":\"I\",\"min_por_extremo\":\"I\",\"rango_temperatura\":\"I\",\"rango_peso\":\"I\","
       "\"tendencia_temporal\":\"I\",\"temperatura_ref\":\"I\",\"min_sesiones_jinete\":\"I\",\"colinealidad\":\"I\",\"pendiente_fc\":\"E/I\","
       "\"signo_v200_fc\":\"E-r/E\",\"signo_v600\":\"E\",\"zancada_sin_signo\":\"E\"}}"
    << ",\"coeficientes\":[";
  for (size_t i = 0; i < t.fits.size(); i++) {
    const OwnFit& f = t.fits[i];
    bool e = f.state == "ESTIMADO";
    o << (i ? "," : "") << "{\"regla\":" << q(f.rule) << ",\"metrica\":" << q(f.metric) << ",\"covariable\":" << q(f.covariate)
      << ",\"unidad\":" << q(f.unit) << ",\"grupo\":" << q(f.group) << ",\"estado\":" << q(f.state) << ",\"motivo\":" << q(e ? "" : f.reason)
      << ",\"n\":" << f.n << ",\"n_extremo_bajo\":" << f.n_low << ",\"n_extremo_alto\":" << f.n_high
      << ",\"rango\":" << (std::isfinite(f.x_min) ? "[" + num(f.x_min, 1) + "," + num(f.x_max, 1) + "]" : std::string("null"))
      << ",\"velocidad_ref_m_s\":" << num(f.ref, 2)
      << ",\"pendiente\":" << num(e ? f.slope : NAN, 5) << ",\"ee\":" << num(e ? f.se : NAN, 5)
      << ",\"ic95\":" << (e ? "[" + num(f.lo, 5) + "," + num(f.hi, 5) + "]" : std::string("null"))
      << ",\"pendiente_pct\":" << num(f.slope_pct, 3)
      << ",\"ic95_pct\":" << (std::isfinite(f.lo_pct) ? "[" + num(f.lo_pct, 3) + "," + num(f.hi_pct, 3) + "]" : std::string("null"))
      << ",\"gl\":" << (e ? std::to_string(f.df) : std::string("null")) << ",\"r2\":" << num(e ? f.r2 : NAN, 3)
      << ",\"pendiente_tiempo_por_dia\":" << num(e ? f.slope_time : NAN, 6) << ",\"r_covariable_fecha\":" << num(e ? f.r_x_time : NAN, 3)
      << ",\"efecto_claro\":" << (e ? (f.clear ? "true" : "false") : "null") << ",\"confusion_fecha\":" << (e ? (f.collinear ? "true" : "false") : "null")
      << ",\"signo_esperado\":" << q(f.expected)
      << ",\"signo_coherente\":" << (f.coherent < 0 ? "null" : f.coherent ? "true" : "false")
      << ",\"ultima\":";
    if (f.last_id.empty()) o << "null";
    else {
      o << "{\"id\":" << q(f.last_id) << ",\"valor\":" << num(f.last, 3) << ",\"covariable\":" << num(f.last_x, 1);
      if (f.metric == "V200") o << ",\"v200_a_temperatura_ref\":" << num(f.last_at_ref, 3);
      o << "}";
    }
    o << ",\"texto\":" << q(f.text) << ",\"evidencia\":" << q(f.rule == "TC5" ? EV_TC5 : EV_PC4) << "}";
  }
  o << "],\"jinetes\":[";
  for (size_t i = 0; i < t.riders.size(); i++) {
    const RiderDiff& d = t.riders[i];
    o << (i ? "," : "") << "{\"regla\":\"PC4\",\"metrica\":" << q(d.metric) << ",\"jinete_a\":" << q(d.rider_a) << ",\"n_a\":" << d.n_a
      << ",\"media_a\":" << num(d.mean_a, 3) << ",\"peso_a_kg\":" << num(d.kg_a, 1) << ",\"jinete_b\":" << q(d.rider_b) << ",\"n_b\":" << d.n_b
      << ",\"media_b\":" << num(d.mean_b, 3) << ",\"peso_b_kg\":" << num(d.kg_b, 1) << ",\"diferencia\":" << num(d.diff, 4)
      << ",\"ic95\":" << (std::isfinite(d.lo) ? "[" + num(d.lo, 4) + "," + num(d.hi, 4) + "]" : std::string("null"))
      << ",\"gl\":" << num(d.df, 1) << ",\"efecto_claro\":" << (std::isfinite(d.lo) ? (d.clear ? "true" : "false") : "null") << "}";
  }
  o << "],\"notas\":[";
  for (size_t i = 0; i < t.notes.size(); i++) o << (i ? "," : "") << q(t.notes[i]);
  o << "],\"nota\":\"coeficientes propios del caballo por mínimos cuadrados con la fecha como covariable; informativos y sin calibrar: no "
       "corrigen A7, A8 ni A9, no suben el estado y no son un diagnóstico\"}";
  return o.str();
}

}  // namespace avoeq
