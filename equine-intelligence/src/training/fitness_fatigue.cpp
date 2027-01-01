// FF1 en la historia (TRAINING 1.36.0, KB 1.65.0, motor 2.0.0-dev78): respuesta PROPIA a la carga con el modelo
// impulso–respuesta de Banister (forma − fatiga), ajustado a la V200 del propio caballo.
//  - Modelo (Banister 1975; forma de Clarke & Skiba 2013 y Scarf 2019 [I-especie]):
//      F(d) = Σ_{j: día_j < d} w_j · e^{−(d − día_j)/τ1}     (forma)
//      G(d) = Σ_{j: día_j < d} w_j · e^{−(d − día_j)/τ2}     (fatiga)
//      V200(d) = p0 + k1·F(d) − k2·G(d)
//    w_j = carga de la sesión j: TRIMP de CG1 (FC del ECG de la cincha) si al menos el 80 % de las sesiones lo tiene, o
//    la carga externa por aires (GNSS) si no. Las sesiones sin TRIMP en el modo TRIMP se rellenan con la carga externa
//    por la mediana propia TRIMP/externa [I]. La V200 de un día solo usa la carga de los días ANTERIORES.
//  - τ1 = 42 d y τ2 = 7 d son valores humanos habituales [I-especie]; en caballos no hay constantes publicadas [NV].
//    Con τ fijas, p0, k1 y k2 salen por mínimos cuadrados lineales (3 parámetros): se exigen ≥ 8 V200 en ≥ 28 d,
//    k1 > 0, k2 > 0 y |r(F, G)| ≤ 0,95 (si no, forma y fatiga no se separan) [I].
//  - Proyección sin carga desde el día de referencia (1..21 días): V200(t) = p0 + k1·F·e^{−t/τ1} − k2·G·e^{−t/τ2} con F
//    y G de hoy; el día con la V200 prevista más alta es el «pico previsto sin carga». Solo orienta el afinamiento.
// FF2 (TRAINING 1.37.0, KB 1.66.0, motor 2.0.0-dev79):
//  - Validación cruzada dejando una fuera (LOO) del ajuste con la fórmula cerrada PRESS = Σ (e_i / (1 − h_ii))², con
//    h_ii = 1/n + (S_GG·ΔF² − 2·S_FG·ΔF·ΔG + S_FF·ΔG²)/det (palanca de la regresión con constante, F y G centrados).
//    RMSE_LOO = √(PRESS/n) se compara con el de la media propia (√(S_yy/n)·n/(n − 1)); el pico previsto solo se da por
//    «validado» si el modelo mejora a la media en ≥ 5 % [I] (Hellard 2006: parámetros muy correlacionados e IC anchos [I-especie]).
//  - τ propias: rejilla τ1 14–84 d (paso 7) × τ2 2–21 d (paso 1), τ2 < τ1, con ≥ 20 V200; se elige el mínimo PRESS entre
//    los ajustes válidos (k1 > 0, k2 > 0, |r| ≤ r_max). Zona casi igual de buena (PRESS ≤ mínimo·1,05) → intervalo de τ.
//    PROPIAS solo si no cae en el borde de la rejilla y mejora el RMSE_LOO de 42/7 en ≥ 5 % [I]. En sombra: solo se
//    aplican con la opción «aplicar».
// Todo INFO y SIN CALIBRAR: nunca cambia el estado ni la propuesta del planificador, y no es una predicción de carrera.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include "avo_eq/json.h"
#include "avo_eq/training.h"

namespace avoeq {
namespace {

std::string num(double v, int dec = 4) {
  if (!std::isfinite(v)) return "null";
  char b[40]; snprintf(b, sizeof(b), "%.*f", dec, v);
  std::string s = b;
  if (s.find('.') != std::string::npos) { while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); }
  if (s == "-0") s = "0";
  return s;
}
std::string q(const std::string& s) { return s.empty() ? "null" : "\"" + json::escape(s) + "\""; }
std::string es(double v, int dec) { std::string s = num(v, dec); for (auto& ch : s) if (ch == '.') ch = ','; return s == "null" ? "—" : s; }

double median(std::vector<double> v) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

const char* const EV_FF1 = "FF1: modelo impulso–respuesta de Banister (forma − fatiga; Clarke & Skiba 2013, Scarf 2019 [I-especie]); "
                           "τ1 42 d y τ2 7 d humanas por defecto [I-especie]; constantes en caballos sin publicar [NV]; mínimos y cortes [I], sin calibrar";

const char* const EV_FF2 = "FF2: validación cruzada dejando una fuera (PRESS, fórmula cerrada) [I]; τ individuales muy variables en humanos "
                           "(Scarf 2019: forma 16–201 d; Hellard 2006: IC al 95 % anchos y parámetros correlacionados) [I-especie]; rejilla, mínimos y mejora [I], sin calibrar";

bool v200_ok(const SessionSummary& s) {
  const auto& C = s.cardio;
  return C.present && (C.quality == "BUENA" || C.quality == "UTILIZABLE") && std::isfinite(C.v200) && C.v200 > 0;
}

}  // namespace

namespace {

// Ajuste de y = p0 + k1·F − k2·G con τ dadas sobre los puntos de V200; incluye el PRESS de dejar una fuera.
struct FfFit {
  bool solvable = false, loo_ok = false;
  double p0 = NAN, k1 = NAN, k2 = NAN, corr = NAN, sse = NAN, syy = NAN, se_k1 = NAN, se_k2 = NAN, press = NAN;
  std::vector<double> F, G;
};

FfFit ff_fit(const std::vector<std::pair<long, double>>& W, const std::vector<FfPoint>& pts, long at, double t1, double t2) {
  FfFit f;
  size_t n = pts.size();
  f.F.assign(n, 0); f.G.assign(n, 0);
  for (size_t i = 0; i < n; i++)
    for (const auto& x : W)
      if (x.first < pts[i].day && x.first <= at) {
        double dt = (double)(pts[i].day - x.first);
        f.F[i] += x.second * std::exp(-dt / t1);
        f.G[i] += x.second * std::exp(-dt / t2);
      }
  if (n < 4) return f;
  double mF = 0, mG = 0, mY = 0;
  for (size_t i = 0; i < n; i++) { mF += f.F[i]; mG += f.G[i]; mY += pts[i].v200; }
  mF /= n; mG /= n; mY /= n;
  double sff = 0, sgg = 0, sfg = 0, sfy = 0, sgy = 0, syy = 0;
  for (size_t i = 0; i < n; i++) {
    double df = f.F[i] - mF, dg = f.G[i] - mG, dy = pts[i].v200 - mY;
    sff += df * df; sgg += dg * dg; sfg += df * dg; sfy += df * dy; sgy += dg * dy; syy += dy * dy;
  }
  f.syy = syy;
  double det = sff * sgg - sfg * sfg;
  if (!(sff > 0) || !(sgg > 0) || !(det > 1e-12 * sff * sgg)) return f;
  f.solvable = true;
  f.corr = sfg / std::sqrt(sff * sgg);
  double a = (sgg * sfy - sfg * sgy) / det, bb = (sff * sgy - sfg * sfy) / det;
  f.k1 = a; f.k2 = -bb; f.p0 = mY - a * mF - bb * mG;
  double sse = 0, press = 0;
  f.loo_ok = true;
  for (size_t i = 0; i < n; i++) {
    double df = f.F[i] - mF, dg = f.G[i] - mG;
    double e = pts[i].v200 - (f.p0 + f.k1 * f.F[i] - f.k2 * f.G[i]);
    sse += e * e;
    double h = 1.0 / n + (sgg * df * df - 2 * sfg * df * dg + sff * dg * dg) / det;
    if (!(h < 1.0 - 1e-9)) { f.loo_ok = false; continue; }
    press += (e / (1.0 - h)) * (e / (1.0 - h));
  }
  f.sse = sse;
  if (f.loo_ok) f.press = press;
  double s2 = n > 3 ? sse / (double)(n - 3) : NAN;
  f.se_k1 = std::sqrt(s2 * sgg / det); f.se_k2 = std::sqrt(s2 * sff / det);
  return f;
}

bool ff_valid(const FfFit& f, double max_corr) {
  return f.solvable && f.loo_ok && f.k1 > 0 && f.k2 > 0 && std::fabs(f.corr) <= max_corr;
}

// FF2: rejilla de τ con validación cruzada.
FfOwnTau ff_own_tau(const std::vector<std::pair<long, double>>& W, const std::vector<FfPoint>& pts, long at, const TrainingConfig& c) {
  const auto& P = c.ff;
  FfOwnTau o;
  o.enabled = P.own_tau;
  if (!P.own_tau) { o.state = "DESACTIVADO"; return o; }
  int n = (int)pts.size();
  if (n < P.own_min_points) {
    o.state = "POCOS_DATOS";
    o.text = "τ propias (FF2): " + std::to_string(n) + " V200; hacen falta " + std::to_string(P.own_min_points);
    return o;
  }
  FfFit def = ff_fit(W, pts, at, P.tau_fitness_d, P.tau_fatigue_d);
  if (def.solvable && def.loo_ok) o.loo_rmse_default = std::sqrt(def.press / n);
  struct Cand { double t1, t2, press; FfFit fit; };
  std::vector<Cand> ok;
  for (double t1 = P.tau1_min_d; t1 <= P.tau1_max_d + 1e-9; t1 += P.tau1_step_d)
    for (double t2 = P.tau2_min_d; t2 <= P.tau2_max_d + 1e-9; t2 += P.tau2_step_d) {
      if (!(t2 < t1)) continue;
      o.combos++;
      FfFit f = ff_fit(W, pts, at, t1, t2);
      if (!ff_valid(f, P.max_corr)) continue;
      ok.push_back({t1, t2, f.press, std::move(f)});
    }
  o.valid = (int)ok.size();
  if (ok.empty()) {
    o.state = "SIN_AJUSTE";
    o.text = "τ propias (FF2): ninguna pareja de la rejilla da forma y fatiga positivas y separables";
    return o;
  }
  size_t bi = 0;
  for (size_t i = 1; i < ok.size(); i++) if (ok[i].press < ok[bi].press - 1e-15) bi = i;
  const Cand& b = ok[bi];
  o.tau1 = b.t1; o.tau2 = b.t2; o.p0 = b.fit.p0; o.k1 = b.fit.k1; o.k2 = b.fit.k2;
  o.loo_rmse = std::sqrt(b.press / n);
  double lim = b.press * (1.0 + P.near_pct / 100.0) + 1e-15;
  o.tau1_lo = o.tau1_hi = b.t1; o.tau2_lo = o.tau2_hi = b.t2;
  for (const auto& x : ok)
    if (x.press <= lim) {
      o.near++;
      o.tau1_lo = std::min(o.tau1_lo, x.t1); o.tau1_hi = std::max(o.tau1_hi, x.t1);
      o.tau2_lo = std::min(o.tau2_lo, x.t2); o.tau2_hi = std::max(o.tau2_hi, x.t2);
    }
  auto at_edge = [](double v, double lo, double hi, double st) { return v <= lo + 1e-9 || v + st > hi + 1e-9; };
  o.on_edge = at_edge(b.t1, P.tau1_min_d, P.tau1_max_d, P.tau1_step_d) || at_edge(b.t2, P.tau2_min_d, P.tau2_max_d, P.tau2_step_d);
  if (std::isfinite(o.loo_rmse_default) && o.loo_rmse_default > 1e-12)
    o.improvement_pct = 100.0 * (o.loo_rmse_default - o.loo_rmse) / o.loo_rmse_default;
  char buf[420];
  if (o.on_edge) {
    o.state = "EN_BORDE";
    snprintf(buf, sizeof(buf), "τ propias (FF2, sin calibrar): el mejor ajuste cae en el borde de la rejilla (forma %s d, fatiga %s d); no se fija ninguna",
             es(o.tau1, 0).c_str(), es(o.tau2, 0).c_str());
  } else if (!(o.improvement_pct >= P.min_improvement_pct)) {
    o.state = "SIN_MEJORA";
    snprintf(buf, sizeof(buf), "τ propias (FF2, sin calibrar): forma %s d y fatiga %s d no predicen mejor que %s/%s d (validación cruzada %s m/s frente a %s); se mantienen las de por defecto",
             es(o.tau1, 0).c_str(), es(o.tau2, 0).c_str(), es(P.tau_fitness_d, 0).c_str(), es(P.tau_fatigue_d, 0).c_str(),
             es(o.loo_rmse, 3).c_str(), es(o.loo_rmse_default, 3).c_str());
  } else {
    o.state = "PROPIAS";
    snprintf(buf, sizeof(buf), "τ propias (FF2, sin calibrar): forma %s d (%s–%s) y fatiga %s d (%s–%s); validación cruzada %s m/s frente a %s con %s/%s d (−%s %%)%s",
             es(o.tau1, 0).c_str(), es(o.tau1_lo, 0).c_str(), es(o.tau1_hi, 0).c_str(), es(o.tau2, 0).c_str(), es(o.tau2_lo, 0).c_str(),
             es(o.tau2_hi, 0).c_str(), es(o.loo_rmse, 3).c_str(), es(o.loo_rmse_default, 3).c_str(), es(P.tau_fitness_d, 0).c_str(),
             es(P.tau_fatigue_d, 0).c_str(), es(o.improvement_pct, 1).c_str(), P.apply_own_tau ? "; aplicadas al ajuste" : "; no se aplican (en sombra)");
  }
  o.text = buf;
  return o;
}

}  // namespace

FitnessFatigueStatus training_fitness_fatigue(const std::vector<SessionResult>& sessions, long at, const TrainingConfig& c) {
  const auto& P = c.ff;
  FitnessFatigueStatus t;
  t.enabled = P.enabled;
  t.own.enabled = P.own_tau;
  if (!P.enabled) { t.state = "DESACTIVADO"; t.own.state = "DESACTIVADO"; return t; }
  if (!P.own_tau) t.own.state = "DESACTIVADO";
  t.tau1_used = P.tau_fitness_d; t.tau2_used = P.tau_fatigue_d;
  // Carga por sesión (solo hasta la fecha de referencia y dentro de la ventana de carga).
  std::vector<const SessionResult*> S;
  for (const auto& r : sessions) if (r.s.day <= at && r.s.day > at - P.load_days) S.push_back(&r);
  if (S.empty()) { t.text = "sin sesiones"; return t; }
  int with_trimp = 0;
  std::vector<double> ratio;
  for (const auto* r : S)
    if (std::isfinite(r->cg_trimp) && r->cg_trimp >= 0) {
      with_trimp++;
      if (r->load.external > 0) ratio.push_back(r->cg_trimp / r->load.external);
    }
  double frac = (double)with_trimp / S.size();
  bool use_trimp = P.load_source == "TRIMP" || (P.load_source == "AUTO" && frac >= P.min_trimp_fraction);
  if (P.load_source == "EXTERNA") use_trimp = false;
  double rmed = median(ratio);
  if (use_trimp && !(rmed > 0) && with_trimp < (int)S.size()) use_trimp = false;   // no se puede rellenar
  t.load_source = use_trimp ? "TRIMP" : "CARGA_EXTERNA";
  std::vector<std::pair<long, double>> W;   // día, carga
  for (const auto* r : S) {
    double w;
    if (use_trimp) {
      if (std::isfinite(r->cg_trimp) && r->cg_trimp >= 0) w = r->cg_trimp;
      else { w = r->load.external * rmed; t.trimp_filled++; }
    } else w = r->load.external;
    if (!std::isfinite(w) || w < 0) w = 0;
    W.push_back({r->s.day, w});
  }
  // Puntos de rendimiento (V200 propia).
  for (const auto* r : S) {
    if (r->s.day <= at - P.fit_days || !v200_ok(r->s)) continue;
    FfPoint p; p.day = r->s.day; p.id = r->s.id; p.v200 = r->s.cardio.v200;
    t.series.push_back(p);
  }
  t.points = (int)t.series.size();
  auto fill_fg = [&](double t1, double t2) {
    FfFit f = ff_fit(W, t.series, at, t1, t2);
    for (size_t i = 0; i < t.series.size(); i++) { t.series[i].fitness = f.F[i]; t.series[i].fatigue = f.G[i]; }
    return f;
  };
  if (t.points == 0) { t.text = "sin V200 utilizables del ECG de la cincha"; return t; }
  t.v200_last = t.series.back().v200;
  t.span_days = (int)(t.series.back().day - t.series.front().day);
  if (t.points < P.min_points || t.span_days < P.min_span_days) {
    fill_fg(t.tau1_used, t.tau2_used);
    t.state = "POCOS_DATOS";
    if (P.own_tau) { t.own.state = "POCOS_DATOS"; }
    char b[200]; snprintf(b, sizeof(b), "respuesta a la carga (FF1): %d V200 en %d días; hacen falta %d en ≥ %d días", t.points, t.span_days, P.min_points, P.min_span_days);
    t.text = b;
    return t;
  }
  // FF2: τ propias (antes del ajuste principal, por si se aplican).
  t.own = ff_own_tau(W, t.series, at, c);
  if (P.apply_own_tau && t.own.state == "PROPIAS") {
    t.tau1_used = t.own.tau1; t.tau2_used = t.own.tau2; t.tau_source = "PROPIAS"; t.own.applied = true;
  }
  const double T1 = t.tau1_used, T2 = t.tau2_used;
  FfFit f = fill_fg(T1, T2);
  size_t n = t.series.size();
  if (!f.solvable) {
    t.state = "NO_IDENTIFICABLE";
    t.text = "respuesta a la carga (FF1): la carga no varía lo bastante para separar forma y fatiga";
    return t;
  }
  t.corr_fg = f.corr;
  t.k1 = f.k1; t.k2 = f.k2; t.p0 = f.p0;
  for (auto& p : t.series) p.fitted = t.p0 + t.k1 * p.fitness - t.k2 * p.fatigue;
  t.se_k1 = f.se_k1; t.se_k2 = f.se_k2;
  t.r2 = f.syy > 0 ? 1.0 - f.sse / f.syy : NAN;
  t.rmse = std::sqrt(f.sse / n);
  // FF2: validación cruzada del ajuste frente a la media propia.
  if (f.loo_ok) t.loo_rmse = std::sqrt(f.press / n);
  t.loo_rmse_mean = std::sqrt(f.syy / n) * (double)n / (double)(n - 1);
  if (std::isfinite(t.loo_rmse) && t.loo_rmse_mean > 1e-12) t.cv_improvement_pct = 100.0 * (t.loo_rmse_mean - t.loo_rmse) / t.loo_rmse_mean;
  t.fitness_now = 0; t.fatigue_now = 0;
  for (const auto& x : W) {
    double dt = (double)(at + 1 - x.first);
    t.fitness_now += x.second * std::exp(-dt / T1);
    t.fatigue_now += x.second * std::exp(-dt / T2);
  }
  if (!(t.k1 > 0) || !(t.k2 > 0) || std::fabs(t.corr_fg) > P.max_corr) {
    t.state = "NO_IDENTIFICABLE";
    char b[260];
    if (std::fabs(t.corr_fg) > P.max_corr)
      snprintf(b, sizeof(b), "respuesta a la carga (FF1): forma y fatiga van juntas (r = %s > %s); hace falta variar más la carga entre semanas", es(t.corr_fg, 3).c_str(), es(P.max_corr, 2).c_str());
    else
      snprintf(b, sizeof(b), "respuesta a la carga (FF1): el ajuste no da forma y fatiga positivas (k1 %s, k2 %s); sin interpretación", es(t.k1, 5).c_str(), es(t.k2, 5).c_str());
    t.text = b;
    return t;
  }
  t.available = true;
  t.state = "AJUSTADO";
  t.peak_validated = std::isfinite(t.cv_improvement_pct) && t.cv_improvement_pct >= P.min_improvement_pct;
  t.net_now = t.k1 * t.fitness_now - t.k2 * t.fatigue_now;
  t.v200_now = t.p0 + t.net_now;
  double best = -1e300; int bt = 0;
  for (int d = 1; d <= P.horizon_days; d++) {
    double v = t.p0 + t.k1 * t.fitness_now * std::exp(-(d - 1) / T1) - t.k2 * t.fatigue_now * std::exp(-(d - 1) / T2);
    t.projection.push_back({d, v});
    if (v > best + 1e-12) { best = v; bt = d; }
  }
  t.peak_day_offset = bt; t.v200_peak = best; t.peak_gain = best - t.v200_now;
  char b[520];
  snprintf(b, sizeof(b), "respuesta a la carga (FF1, sin calibrar): V200 prevista mañana %s m/s (última medida %s); sin carga, la más alta "
           "sería dentro de %d días (%s m/s, %s%s m/s). Modelo humano, no validado en caballos%s",
           es(t.v200_now, 2).c_str(), es(t.v200_last, 2).c_str(), t.peak_day_offset, es(t.v200_peak, 2).c_str(),
           t.peak_gain < 0 ? "−" : "+", es(std::fabs(t.peak_gain), 2).c_str(),
           t.peak_validated ? "" : "; el pico no pasa la validación cruzada (no predice mejor que la media propia)");
  t.text = b;
  if (t.trimp_filled > 0) t.notes.push_back(std::to_string(t.trimp_filled) + " sesiones sin TRIMP rellenadas con la carga externa por la razón propia TRIMP/externa [I]");
  if (std::isfinite(t.r2) && t.r2 < 0.5) t.notes.push_back("ajuste débil (R² < 0,5): la V200 depende de más cosas que la carga");
  if (t.own.applied) t.notes.push_back("ajuste con τ propias (FF2): forma " + es(T1, 0) + " d, fatiga " + es(T2, 0) + " d");
  return t;
}

std::string training_fitness_fatigue_json(const FitnessFatigueStatus& t, const TrainingConfig& c) {
  const auto& P = c.ff;
  std::ostringstream o;
  o << "{\"regla\":\"FF1\",\"activo\":" << (t.enabled ? "true" : "false") << ",\"disponible\":" << (t.available ? "true" : "false")
    << ",\"estado\":" << q(t.state) << ",\"fuente_carga\":" << q(t.load_source) << ",\"v200_puntos\":" << t.points
    << ",\"dias_cubiertos\":" << t.span_days << ",\"sesiones_trimp_rellenadas\":" << t.trimp_filled
    << ",\"p0_m_s\":" << num(t.p0) << ",\"k1\":" << num(t.k1, 7) << ",\"k2\":" << num(t.k2, 7)
    << ",\"ee_k1\":" << num(t.se_k1, 7) << ",\"ee_k2\":" << num(t.se_k2, 7) << ",\"r2\":" << num(t.r2) << ",\"rmse_m_s\":" << num(t.rmse)
    << ",\"r_forma_fatiga\":" << num(t.corr_fg) << ",\"forma_hoy\":" << num(t.fitness_now, 3) << ",\"fatiga_hoy\":" << num(t.fatigue_now, 3)
    << ",\"efecto_neto_m_s\":" << num(t.net_now) << ",\"v200_prevista_m_s\":" << num(t.v200_now) << ",\"v200_ultima_m_s\":" << num(t.v200_last)
    << ",\"pico_sin_carga\":{\"dias\":" << (t.peak_day_offset >= 0 ? std::to_string(t.peak_day_offset) : "null")
    << ",\"v200_m_s\":" << num(t.v200_peak) << ",\"ganancia_m_s\":" << num(t.peak_gain) << "},\"proyeccion\":[";
  for (size_t i = 0; i < t.projection.size(); i++)
    o << (i ? "," : "") << "{\"dias\":" << t.projection[i].day_offset << ",\"v200_m_s\":" << num(t.projection[i].v200) << "}";
  o << "],\"serie\":[";
  for (size_t i = 0; i < t.series.size(); i++) {
    const FfPoint& p = t.series[i];
    o << (i ? "," : "") << "{\"fecha\":" << q(training_day_text(p.day)) << ",\"id\":" << q(p.id) << ",\"v200_m_s\":" << num(p.v200)
      << ",\"forma\":" << num(p.fitness, 3) << ",\"fatiga\":" << num(p.fatigue, 3) << ",\"ajustada_m_s\":" << num(p.fitted) << "}";
  }
  const FfOwnTau& w = t.own;
  o << "],\"tau_usadas\":{\"forma_d\":" << num(t.tau1_used) << ",\"fatiga_d\":" << num(t.tau2_used) << ",\"origen\":" << q(t.tau_source) << "}"
    << ",\"validacion_cruzada\":{\"metodo\":\"DEJAR_UNA_FUERA\",\"rmse_loo_m_s\":" << num(t.loo_rmse) << ",\"rmse_loo_media_m_s\":" << num(t.loo_rmse_mean)
    << ",\"mejora_frente_media_pct\":" << num(t.cv_improvement_pct, 2) << ",\"pico_validado\":" << (t.peak_validated ? "true" : "false")
    << ",\"mejora_minima_pct\":" << num(P.min_improvement_pct) << ",\"etiqueta\":\"I\"}"
    << ",\"tau_propias\":{\"regla\":\"FF2\",\"activo\":" << (w.enabled ? "true" : "false") << ",\"estado\":" << q(w.state)
    << ",\"aplicadas\":" << (w.applied ? "true" : "false") << ",\"en_borde\":" << (w.on_edge ? "true" : "false")
    << ",\"parejas_probadas\":" << w.combos << ",\"parejas_validas\":" << w.valid << ",\"parejas_zona\":" << w.near
    << ",\"tau_forma_d\":" << num(w.tau1) << ",\"tau_fatiga_d\":" << num(w.tau2)
    << ",\"intervalo_forma_d\":" << (std::isfinite(w.tau1_lo) ? "[" + num(w.tau1_lo) + "," + num(w.tau1_hi) + "]" : std::string("null"))
    << ",\"intervalo_fatiga_d\":" << (std::isfinite(w.tau2_lo) ? "[" + num(w.tau2_lo) + "," + num(w.tau2_hi) + "]" : std::string("null"))
    << ",\"p0_m_s\":" << num(w.p0) << ",\"k1\":" << num(w.k1, 7) << ",\"k2\":" << num(w.k2, 7)
    << ",\"rmse_loo_m_s\":" << num(w.loo_rmse) << ",\"rmse_loo_defecto_m_s\":" << num(w.loo_rmse_default)
    << ",\"mejora_pct\":" << num(w.improvement_pct, 2) << ",\"texto\":" << q(w.text)
    << ",\"parametros\":{\"min_v200\":" << P.own_min_points << ",\"forma_d\":[" << num(P.tau1_min_d) << "," << num(P.tau1_max_d) << "," << num(P.tau1_step_d)
    << "],\"fatiga_d\":[" << num(P.tau2_min_d) << "," << num(P.tau2_max_d) << "," << num(P.tau2_step_d) << "],\"mejora_minima_pct\":" << num(P.min_improvement_pct)
    << ",\"zona_pct\":" << num(P.near_pct) << ",\"aplicar\":" << (P.apply_own_tau ? "true" : "false")
    << ",\"etiquetas\":{\"rejilla\":\"I-especie\",\"minimos\":\"I\",\"mejora\":\"I\",\"caballos\":\"NV\"}}"
    << ",\"evidencia\":" << q(EV_FF2) << ",\"nota\":\"en sombra y sin calibrar: solo cambia el ajuste con la opción aplicar\"}";
  o << ",\"texto\":" << q(t.text) << ",\"notas\":[";
  for (size_t i = 0; i < t.notes.size(); i++) o << (i ? "," : "") << q(t.notes[i]);
  o << "],\"parametros\":{\"tau_forma_d\":" << num(P.tau_fitness_d) << ",\"tau_fatiga_d\":" << num(P.tau_fatigue_d)
    << ",\"dias_ajuste\":" << P.fit_days << ",\"dias_carga\":" << P.load_days << ",\"min_v200\":" << P.min_points
    << ",\"min_dias\":" << P.min_span_days << ",\"r_max\":" << num(P.max_corr) << ",\"horizonte_dias\":" << P.horizon_days
    << ",\"min_fraccion_trimp\":" << num(P.min_trimp_fraction) << ",\"fuente\":" << q(P.load_source)
    << ",\"etiquetas\":{\"modelo\":\"I-especie\",\"tau\":\"I-especie\",\"minimos\":\"I\",\"caballos\":\"NV\"}}"
    << ",\"evidencia\":" << q(EV_FF1)
    << ",\"nota\":\"informativo y sin calibrar; no cambia el estado ni el plan, y no es una predicción de carrera\"}";
  return o.str();
}

}  // namespace avoeq
