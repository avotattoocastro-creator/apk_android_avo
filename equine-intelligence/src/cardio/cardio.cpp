// AVO Cardio 1.0.0: ECG de la cincha PROTOTIPO 0.5.x → latidos, RR, FC por épocas, fases, V200, VHRmax, recuperación
// y candidatos a ectopia. Descripción y fuentes en include/avo_eq/cardio.h y docs/algoritmos/15_ECG_V200.md.
#include "avo_eq/cardio.h"
#include <algorithm>
#include <cstdio>
#include <sstream>
#include "avo_eq/dsp.h"
#include "avo_eq/session_sync.h"

namespace avoeq {

namespace {
const double kNaN = NAN;

double median_v(std::vector<double> x) {
  if (x.empty()) return kNaN;
  size_t m = x.size() / 2;
  std::nth_element(x.begin(), x.begin() + m, x.end());
  double hi = x[m];
  if (x.size() % 2) return hi;
  double lo = *std::max_element(x.begin(), x.begin() + m);
  return 0.5 * (lo + hi);
}

double quantile_v(std::vector<double> x, double q) {
  if (x.empty()) return kNaN;
  size_t k = (size_t)std::min<double>((double)x.size() - 1, std::max(0.0, q * (double)(x.size() - 1)));
  std::nth_element(x.begin(), x.begin() + k, x.end());
  return x[k];
}

// Solape de [a, b) con una lista de intervalos ordenados (pueden solaparse entre sí; se suman sin unir: la lista que
// se pasa aquí se construye sin solapes).
double overlap(const std::vector<std::pair<double, double>>& iv, double a, double b) {
  double s = 0;
  for (const auto& p : iv) {
    if (p.second <= a) continue;
    if (p.first >= b) break;
    s += std::min(b, p.second) - std::max(a, p.first);
  }
  return s;
}

std::vector<std::pair<double, double>> merge_intervals(std::vector<std::pair<double, double>> v) {
  std::sort(v.begin(), v.end());
  std::vector<std::pair<double, double>> out;
  for (const auto& p : v) {
    if (!(p.second > p.first)) continue;
    if (!out.empty() && p.first <= out.back().second) out.back().second = std::max(out.back().second, p.second);
    else out.push_back(p);
  }
  return out;
}

// Media de y en [a, b] sobre una serie temporal ordenada; *coverage = fracción de muestras finitas.
double window_mean(const std::vector<double>& t, const std::vector<double>& y, double a, double b, double* coverage = nullptr) {
  auto lo = std::lower_bound(t.begin(), t.end(), a);
  double s = 0; int n = 0, all = 0;
  for (auto it = lo; it != t.end() && *it <= b; ++it) {
    size_t i = (size_t)(it - t.begin());
    all++;
    if (std::isfinite(y[i])) { s += y[i]; n++; }
  }
  if (coverage) *coverage = all ? (double)n / all : 0.0;
  return n ? s / n : kNaN;
}

std::string num(double v) {
  if (std::isnan(v) || std::isinf(v)) return "null";
  char b[40]; snprintf(b, sizeof(b), "%.10g", v); return b;
}
std::string esc(const std::string& s) {
  std::string o;
  for (char ch : s) {
    if (ch == '"' || ch == '\\') { o += '\\'; o += ch; }
    else if (ch == '\n') o += "\\n";
    else if ((unsigned char)ch < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", ch); o += b; }
    else o += ch;
  }
  return o;
}
}  // namespace

const char* cardio_phase_name(int p) {
  static const char* n[PH_COUNT] = {"CALENTAMIENTO", "MAXIMA", "RECUPERACION_0_2MIN", "RECUPERACION_TARDIA"};
  return p >= 0 && p < PH_COUNT ? n[p] : "SIN_FASE";
}
const char* cardio_phase_reliability(int p) {
  static const char* n[PH_COUNT] = {"MEDIA", "BAJA", "MEDIA", "MEDIA_ALTA"};
  return p >= 0 && p < PH_COUNT ? n[p] : "NO_INTERPRETABLE";
}
const int EC1_READ_ORDER[PH_COUNT] = {PH_REC_EARLY, PH_REC_LATE, PH_WARMUP, PH_MAX};

// ------------------------------------------------------------------ detector anclado en S
std::vector<EcgBeat> detect_beats(const std::vector<double>& mv_in, double fs, const CardioConfig& c, int* polarity_out) {
  std::vector<EcgBeat> beats;
  const size_t n = mv_in.size();
  if (polarity_out) *polarity_out = 0;
  if (n < (size_t)(fs * 1.0) || !(fs > 0)) return beats;
  std::vector<double> x(mv_in);
  for (auto& v : x) if (!std::isfinite(v)) v = 0;
  std::vector<double> bp = dsp::bandpass_zero_phase(dsp::detrend_mean(x), c.band_lo_hz, c.band_hi_hz, fs);
  // energía de pendiente: derivada centrada al cuadrado, media móvil centrada de energy_window_s
  std::vector<double> d2(n, 0.0), e(n, 0.0);
  for (size_t i = 1; i + 1 < n; i++) { double d = (bp[i + 1] - bp[i - 1]) * fs * 0.5; d2[i] = d * d; }
  const size_t w = std::max<size_t>(1, (size_t)std::lround(c.energy_window_s * fs));
  {
    double acc = 0; size_t h = w / 2;
    std::vector<double> cs(n + 1, 0.0);
    for (size_t i = 0; i < n; i++) { acc += d2[i]; cs[i + 1] = acc; }
    for (size_t i = 0; i < n; i++) {
      size_t a = i >= h ? i - h : 0, b = std::min(n, i + h + 1);
      e[i] = (cs[b] - cs[a]) / (double)(b - a);
    }
  }
  // máximos locales de la energía separados ≥ 80 ms (barrido lineal: el mayor de cada grupo)
  const size_t sep = (size_t)std::lround(0.08 * fs);
  std::vector<size_t> pk;
  for (size_t i = 1; i + 1 < n; i++) {
    if (!(e[i] > e[i - 1] && e[i] >= e[i + 1])) continue;
    if (!pk.empty() && i - pk.back() < sep) { if (e[i] > e[pk.back()]) pk.back() = i; continue; }
    pk.push_back(i);
  }
  if (pk.empty()) return beats;
  const size_t sw = (size_t)std::lround(c.search_s * fs);
  auto extreme = [&](size_t p, int pol, size_t* at) {
    size_t a = p > sw ? p - sw : 0, b = std::min(n - 1, p + sw);
    double best = -1e300; size_t bi = p;
    for (size_t i = a; i <= b; i++) { double v = pol * bp[i]; if (v > best) { best = v; bi = i; } }
    *at = bi; return best;
  };
  // polaridad de la S: signo con la mayor deflexión mediana en los picos de energía altos
  double thr_global = c.threshold_fraction * quantile_v(e, 0.98);
  std::vector<double> pos, neg;
  for (size_t p : pk) if (e[p] >= thr_global) { size_t at; pos.push_back(extreme(p, +1, &at)); neg.push_back(extreme(p, -1, &at)); }
  int pol = median_v(neg) > median_v(pos) ? -1 : +1;
  if (polarity_out) *polarity_out = pol;

  auto local_thr = [&](size_t center) {
    size_t span = (size_t)std::lround(3.0 * fs);
    size_t a = center > span / 3 ? center - span / 3 : 0, b = std::min(n, a + span);
    std::vector<double> sub(e.begin() + a, e.begin() + b);
    return c.threshold_fraction * quantile_v(sub, 0.98);
  };
  double thr = local_thr(0);
  std::vector<double> hist_e, hist_rr;
  double last_t = -1e9, last_e = 0;
  for (size_t p : pk) {
    double tp = p / fs;
    double rr_med = hist_rr.size() >= 3 ? median_v(hist_rr) : kNaN;
    double reset_after = std::max(c.no_beat_reset_s, std::isfinite(rr_med) ? 1.6 * rr_med : 0.0);
    if (tp - last_t > reset_after) {      // sin ceguera: tras 2 s (o 1,6 RR) sin latidos el umbral se recalcula aquí
      double lt = local_thr(p);
      if (std::isfinite(lt)) thr = std::min(thr, lt);
      hist_e.clear();
    }
    if (!(e[p] >= thr)) continue;
    double dt = tp - last_t;
    if (dt < c.refractory_s) continue;
    size_t at;
    double amp = extreme(p, pol, &at);
    if (!(amp > 0)) continue;                                      // sin S de la polaridad dominante
    size_t at_op; double amp_op = extreme(p, -pol, &at_op);
    bool t_like = std::isfinite(rr_med) && dt < c.t_wave_rr_fraction * rr_med &&
                  (e[p] < c.t_wave_energy_fraction * last_e || amp_op > amp);
    if (t_like) continue;                                          // onda T (o artefacto lento) dentro del RR
    double off = (at > 0 && at + 1 < n) ? dsp::parabolic_offset(pol * bp[at - 1], pol * bp[at], pol * bp[at + 1]) : 0.0;
    EcgBeat b;
    b.t_girth = (at + off) / fs;
    b.amp_mv = amp;
    if (!beats.empty()) {
      double rr = b.t_girth - beats.back().t_girth;
      if (rr < c.refractory_s) continue;
      hist_rr.push_back(rr); if (hist_rr.size() > 8) hist_rr.erase(hist_rr.begin());
    }
    beats.push_back(b);
    double med_e = hist_e.empty() ? e[p] : median_v(hist_e);
    hist_e.push_back(std::min(e[p], 3.0 * med_e));                // un artefacto enorme no ciega al detector
    if (hist_e.size() > 8) hist_e.erase(hist_e.begin());
    thr = c.threshold_fraction * median_v(hist_e);
    last_t = b.t_girth; last_e = e[p];
  }
  return beats;
}

// ------------------------------------------------------------------ análisis sobre la serie RR
CardioResult::TauFit fit_hr_recovery(const std::vector<double>& t, const std::vector<double>& hr, double tau_min, double tau_max) {
  CardioResult::TauFit f;
  const size_t n = std::min(t.size(), hr.size());
  f.points = (int)n;
  if (n < 6) { f.reason = "menos de 6 épocas válidas en la recuperación"; return f; }
  double my = 0; for (size_t i = 0; i < n; i++) my += hr[i]; my /= n;
  double sst = 0; for (size_t i = 0; i < n; i++) sst += (hr[i] - my) * (hr[i] - my);
  if (!(sst > 0)) { f.reason = "FC constante en la recuperación"; return f; }
  // para un τ dado, A y B salen por regresión lineal de FC sobre x = e^(−t/τ)
  auto solve = [&](double tau, double* A, double* B) {
    double sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (size_t i = 0; i < n; i++) { double x = std::exp(-t[i] / tau); sx += x; sy += hr[i]; sxx += x * x; sxy += x * hr[i]; }
    double den = n * sxx - sx * sx;
    if (!(den > 1e-12)) return (double)INFINITY;
    *B = (n * sxy - sx * sy) / den; *A = (sy - *B * sx) / n;
    double sse = 0; for (size_t i = 0; i < n; i++) { double e = hr[i] - (*A + *B * std::exp(-t[i] / tau)); sse += e * e; }
    return sse;
  };
  // búsqueda logarítmica gruesa y refinado por sección áurea
  double best = INFINITY, bt = NAN;
  const int K = 400;
  for (int k = 0; k <= K; k++) {
    double tau = tau_min * std::pow(tau_max / tau_min, (double)k / K), A, B;
    double e = solve(tau, &A, &B);
    if (e < best) { best = e; bt = tau; }
  }
  if (!std::isfinite(bt)) { f.reason = "ajuste exponencial no resoluble"; return f; }
  double step = std::pow(tau_max / tau_min, 1.0 / K);
  double lo = std::max(tau_min, bt / step), hi = std::min(tau_max, bt * step);
  const double g = 0.5 * (std::sqrt(5.0) - 1.0);
  for (int it = 0; it < 60; it++) {
    double a = hi - g * (hi - lo), b = lo + g * (hi - lo), A, B;
    if (solve(a, &A, &B) < solve(b, &A, &B)) hi = b; else lo = a;
  }
  double tau = 0.5 * (lo + hi), A, B;
  double sse = solve(tau, &A, &B);
  f.tau_s = tau; f.asymptote = A; f.amplitude = B; f.r2 = 1.0 - sse / sst;
  if (!(B > 0)) { f.reason = "la FC no baja en la recuperación"; f.tau_s = NAN; }
  else if (tau <= tau_min * 1.01 || tau >= tau_max * 0.99) { f.reason = "τ en el límite de la búsqueda (sin meseta final o caída demasiado rápida)"; f.tau_s = NAN; }
  return f;
}

void analyse_rr(std::vector<EcgBeat> beats, const std::vector<double>& gt, const std::vector<double>& gv,
                const std::vector<std::pair<double, double>>& gaps_in, double t_begin, double t_end, const CardioConfig& c,
                CardioResult* r, const std::vector<uint8_t>* gnss_low, double gn1_low_fraction, bool gn1_exclude) {
  // GN1 (KB 1.38.0): fracción de épocas GNSS de baja confianza en [a, b]; NaN sin máscara
  auto gn1_low = [&](double a, double b) {
    if (!gnss_low || gnss_low->size() != gt.size()) return std::nan("");
    int k = 0, m = 0;
    for (size_t q = 0; q < gt.size(); q++) if (gt[q] >= a - 1e-9 && gt[q] <= b + 1e-9) { k++; if ((*gnss_low)[q]) m++; }
    return k ? (double)m / k : std::nan("");
  };
  std::sort(beats.begin(), beats.end(), [](const EcgBeat& a, const EcgBeat& b) { return a.t < b.t; });
  std::vector<std::pair<double, double>> gaps = merge_intervals(gaps_in);
  const bool have_speed = !gt.empty() && gt.size() == gv.size();
  // 1. RR válidos
  for (size_t i = 1; i < beats.size(); i++) {
    double rr = beats[i].t - beats[i - 1].t;
    beats[i].rr = rr;
    beats[i].rr_valid = rr >= c.rr_min_s && rr <= c.rr_max_s && overlap(gaps, beats[i - 1].t, beats[i].t) <= 0;
  }
  for (size_t i = 1; i < beats.size(); i++) {
    if (!beats[i].rr_valid) continue;
    std::vector<double> nb;
    for (size_t j = (i > 4 ? i - 4 : 1); j < std::min(beats.size(), i + 5); j++) if (j != i && beats[j].rr_valid) nb.push_back(beats[j].rr);
    if (nb.size() < 3) continue;
    double m = median_v(nb);
    if (beats[i].rr < c.rr_local_lo * m || beats[i].rr > c.rr_local_hi * m) beats[i].rr_valid = false;
  }
  // intervalos de artefacto: huecos + RR no válidos
  std::vector<std::pair<double, double>> art = gaps;
  for (size_t i = 1; i < beats.size(); i++) if (!beats[i].rr_valid) art.push_back({beats[i - 1].t, beats[i].t});
  if (!beats.empty()) { art.push_back({t_begin, beats.front().t}); art.push_back({beats.back().t, t_end}); }
  art = merge_intervals(art);
  // los intervalos de borde no deben contar como artefacto si son cortos (< 1 RR máximo)
  for (auto& p : art) {
    if (!beats.empty() && p.second == beats.front().t && p.first == t_begin && p.second - p.first <= c.rr_max_s) p.second = p.first;
    if (!beats.empty() && p.first == beats.back().t && p.second == t_end && p.second - p.first <= c.rr_max_s) p.first = p.second;
  }
  art = merge_intervals(art);
  const double span = std::max(0.0, t_end - t_begin);
  r->duration_s = span;
  r->artifact = span > 0 ? std::min(1.0, overlap(art, t_begin, t_end) / span) : kNaN;

  // 2. ectopia: candidatos a revisar
  {
    std::vector<double> ref;   // RR válidos y no candidatos recientes
    for (size_t i = 1; i < beats.size();) {
      if (!beats[i].rr_valid) { ref.clear(); i++; continue; }
      if ((int)ref.size() >= c.premature_min_ref) {
        double m = median_v(std::vector<double>(ref.end() - std::min<size_t>(ref.size(), (size_t)c.premature_ref_beats), ref.end()));
        double hr_ref = 60.0 / m;
        double thr = (hr_ref > 100 ? c.premature_pct : hr_ref >= 60 ? c.premature_pct_60_100 : c.premature_pct_below_60) / 100.0;
        auto is_short = [&](size_t k) { return k < beats.size() && beats[k].rr_valid && 1.0 - beats[k].rr / m >= thr && 1.0 - beats[k].rr / m < 0.5; };
        if (is_short(i)) {
          size_t L = 0;
          while ((int)L < c.premature_return_beats && is_short(i + L)) L++;
          size_t ret = i + L;
          bool returns = ret < beats.size() && beats[ret].rr_valid && beats[ret].rr >= (1.0 - thr / 2) * m;
          if (returns) {
            for (size_t k = i; k < ret; k++) { beats[k].candidate = true; beats[k].run = (int)L; beats[k].ref_rr = m; }
            beats[ret].after_run = true;
            i = ret + 1;   // la pausa compensadora no entra en la referencia
            continue;
          }
        }
      }
      ref.push_back(beats[i].rr);
      if (ref.size() > 32) ref.erase(ref.begin());
      i++;
    }
  }
  // FC instantánea sin candidatos ni pausas: (t, lpm)
  std::vector<double> ht, hv;
  for (const auto& b : beats) if (b.rr_valid && !b.candidate && !b.after_run) { ht.push_back(b.t); hv.push_back(60.0 / b.rr); }
  {
    std::vector<double> rr;
    double s = 0; int k = 0;
    for (const auto& b : beats) if (b.rr_valid && !b.candidate && !b.after_run) rr.push_back(b.rr);
    for (const auto& b : beats) if (b.rr_valid) { s += b.rr; k++; }
    if (k) r->hr_mean = 60.0 * k / s;
    if (rr.size() >= 5) {
      std::sort(rr.begin(), rr.end());
      r->hr_peak = 60.0 / ((rr[0] + rr[1] + rr[2] + rr[3] + rr[4]) / 5.0);   // Navas de Solis 2026 [E]
    }
  }
  // FC suavizada (mediana de 5 latidos centrada)
  std::vector<double> hs(hv.size(), kNaN);
  {
    int h = c.hr_smooth_beats / 2;
    for (size_t i = 0; i < hv.size(); i++) {
      std::vector<double> w;
      for (long j = (long)i - h; j <= (long)i + h; j++) if (j >= 0 && j < (long)hv.size() && std::fabs(ht[j] - ht[i]) < 3.0) w.push_back(hv[j]);
      hs[i] = median_v(w);
    }
  }

  // 3. épocas de 5 s alineadas con el tiempo GNSS
  if (span > 0) {
    long k0 = (long)std::floor(t_begin / c.epoch_s), k1 = (long)std::ceil(t_end / c.epoch_s);
    size_t bi = 0;
    for (long k = k0; k < k1; k++) {
      HrEpoch ep; ep.t0 = k * c.epoch_s;
      double a = std::max(ep.t0, t_begin), b = std::min(ep.t0 + c.epoch_s, t_end);
      double s = 0; int cnt = 0;
      while (bi < beats.size() && beats[bi].t < ep.t0) bi++;
      for (size_t j = bi; j < beats.size() && beats[j].t < ep.t0 + c.epoch_s; j++) if (beats[j].rr_valid) { s += beats[j].rr; cnt++; }
      ep.rr = cnt;
      if (cnt) ep.hr = 60.0 * cnt / s;
      ep.artifact = b > a ? std::min(1.0, (overlap(art, a, b) + (c.epoch_s - (b - a))) / c.epoch_s) : 1.0;
      if (have_speed) { double cov; ep.speed = window_mean(gt, gv, ep.t0, ep.t0 + c.epoch_s, &cov); if (cov < 0.5) ep.speed = kNaN; }
      r->epochs.push_back(ep);
    }
  }
  auto epoch_ok = [&](const HrEpoch& e) { return e.rr >= 2 && e.artifact <= c.epoch_max_artifact && std::isfinite(e.hr); };
  for (const auto& e : r->epochs) if (epoch_ok(e) && (std::isnan(r->hr_epoch_max) || e.hr > r->hr_epoch_max)) r->hr_epoch_max = e.hr;
  // CG1 carga interna (KB 1.30.0): cada época válida pesa su duración dentro de [t_begin, t_end]
  if (span > 0) {
    double ok_s = 0;
    for (const auto& e : r->epochs) {
      if (!epoch_ok(e)) continue;
      double dt = std::min(e.t0 + c.epoch_s, t_end) - std::max(e.t0, t_begin);
      if (dt <= 0) continue;
      kb_trimp_add(&r->trimp, dt, e.hr, c.trimp, &r->hr_hist);
      ok_s += dt;
    }
    r->trimp_coverage = std::min(1.0, ok_s / span);
  }

  // 4. fin del esfuerzo y fases
  double vmax = kNaN; size_t imax = 0;
  for (size_t i = 0; i < r->epochs.size(); i++) if (std::isfinite(r->epochs[i].speed) && (std::isnan(vmax) || r->epochs[i].speed > vmax)) { vmax = r->epochs[i].speed; imax = i; }
  double t_end_effort = kNaN;
  if (std::isfinite(vmax) && vmax >= 3.0) {
    for (size_t i = imax + 1; i < r->epochs.size(); i++)
      if (std::isfinite(r->epochs[i].speed) && r->epochs[i].speed < c.effort_end_fraction * vmax) { t_end_effort = r->epochs[i].t0; break; }
  }
  // CG1-FB (cardio 1.6.0): FC basal en pista, la media más baja de basal_window_s seguidos de épocas válidas y paradas
  {
    const int need = std::max(2, (int)std::lround(c.basal_window_s / c.epoch_s));
    int run = 0; double best = kNaN, best_t0 = kNaN;
    for (size_t i = 0; i < r->epochs.size(); i++) {
      const HrEpoch& e = r->epochs[i];
      bool still = epoch_ok(e) && std::isfinite(e.speed) && e.speed < c.basal_still_m_s;
      run = still ? run + 1 : 0;
      if (run < need) continue;
      double s = 0; for (size_t k = i + 1 - need; k <= i; k++) s += r->epochs[k].hr;
      s /= need;
      if (std::isnan(best) || s < best) { best = s; best_t0 = r->epochs[i + 1 - need].t0; }
    }
    if (std::isfinite(best)) {
      r->basal.hr = best; r->basal.t0 = best_t0;
      r->basal.phase = std::isnan(t_end_effort) ? "SIN_ESFUERZO" : best_t0 < t_end_effort ? "ANTES" : "DESPUES";
    }
  }
  double t_hi_first = kNaN, t_hi_last = kNaN, t_hrmax_end = kNaN, hrmax_e = -1;
  for (const auto& e : r->epochs) {
    if (!epoch_ok(e)) continue;
    if (e.hr > c.max_phase_bpm) { if (std::isnan(t_hi_first)) t_hi_first = e.t0; t_hi_last = e.t0 + c.epoch_s; }
    if (e.hr > hrmax_e) { hrmax_e = e.hr; t_hrmax_end = e.t0 + c.epoch_s; }
  }
  if (std::isnan(t_end_effort)) t_end_effort = std::isfinite(t_hi_last) ? t_hi_last : t_hrmax_end;
  r->effort_end_t = t_end_effort;
  double bounds[PH_COUNT][2];
  for (auto& b : bounds) { b[0] = kNaN; b[1] = kNaN; }
  if (std::isfinite(t_end_effort) && span > 0) {
    double te = std::min(std::max(t_end_effort, t_begin), t_end);
    if (std::isfinite(t_hi_first) && t_hi_first < te) { bounds[PH_WARMUP][0] = t_begin; bounds[PH_WARMUP][1] = std::max(t_begin, t_hi_first); bounds[PH_MAX][0] = std::max(t_begin, t_hi_first); bounds[PH_MAX][1] = te; }
    else { bounds[PH_WARMUP][0] = t_begin; bounds[PH_WARMUP][1] = te; }
    bounds[PH_REC_EARLY][0] = te; bounds[PH_REC_EARLY][1] = std::min(t_end, te + c.early_recovery_s);
    bounds[PH_REC_LATE][0] = std::min(t_end, te + c.early_recovery_s); bounds[PH_REC_LATE][1] = t_end;
  } else if (span > 0) { bounds[PH_WARMUP][0] = t_begin; bounds[PH_WARMUP][1] = t_end; }
  for (int p = 0; p < PH_COUNT; p++) {
    CardioPhaseStats& ps = r->phases[p];
    ps.t0 = bounds[p][0]; ps.t1 = bounds[p][1];
    ps.duration_s = std::isfinite(ps.t0) && std::isfinite(ps.t1) ? std::max(0.0, ps.t1 - ps.t0) : 0.0;
  }
  for (auto& b : beats) {
    for (int p = PH_COUNT - 1; p >= 0; p--) {
      const CardioPhaseStats& ps = r->phases[p];
      if (ps.duration_s > 0 && b.t >= ps.t0 && b.t < ps.t1 + (p == PH_REC_LATE ? 1e-9 : 0)) { b.phase = p; break; }
    }
  }
  for (int p = 0; p < PH_COUNT; p++) {
    CardioPhaseStats& ps = r->phases[p];
    if (ps.duration_s <= 0) continue;
    ps.artifact = std::min(1.0, overlap(art, ps.t0, ps.t1) / ps.duration_s);
    for (const auto& b : beats) if (b.phase == p) { ps.beats++; if (b.candidate) { ps.candidates++; if (60.0 / b.ref_rr > 100) ps.candidates_hr100++; } }
    ps.interpretable = ps.artifact <= c.phase_artifact_gate && ps.beats >= 5;
  }
  if (std::isfinite(t_end_effort)) {
    for (size_t i = 0; i < ht.size(); i++) if (ht[i] >= t_end_effort && hs[i] < c.recovery_bpm) { r->below_120_after_s = ht[i] - t_end_effort; break; }
  }
  // recuperación a 1, 2, 4, 5, 10 y 15 min (KB recuperacion_fc_ventanas_min)
  for (double m : {1.0, 2.0, 4.0, 5.0, 10.0, 15.0}) {
    CardioResult::Recovery rc; rc.minute = m;
    if (std::isfinite(t_end_effort)) {
      double t = t_end_effort + 60.0 * m;
      if (t + 5.0 <= t_end + 1e-9 && overlap(art, t - 5, t + 5) <= 0.2 * 10.0) {
        double s = 0; int k = 0;
        for (size_t i = 0; i < ht.size(); i++) if (ht[i] >= t - 5 && ht[i] <= t + 5) { s += hv[i]; k++; }
        if (k >= 3) { rc.hr = s / k; rc.drop = r->hr_peak - rc.hr; }
      }
    }
    r->recovery.push_back(rc);
  }
  if (have_speed && std::isfinite(t_end_effort)) {
    double cov, v = window_mean(gt, gv, t_end_effort, t_end_effort + 600.0, &cov);
    if (std::isfinite(v) && cov >= 0.5) r->cooldown_class = v < 0.5 ? "PARADO" : v < 2.0 ? "PASO" : "TROTE";
  }
  // RC1: THR100 (tiempo hasta FC < 100 lpm tras el fin del esfuerzo), solo tendencia propia
  if (std::isfinite(t_end_effort)) {
    for (size_t i = 0; i < ht.size(); i++) if (ht[i] >= t_end_effort && hs[i] < c.thr100_bpm) { r->thr100_s = ht[i] - t_end_effort; break; }
  }
  // CF2: τ de recuperación por ajuste monoexponencial sobre las épocas válidas de 60 a 600 s tras el fin del esfuerzo
  if (std::isfinite(t_end_effort)) {
    std::vector<double> tt, hh;
    for (const auto& e : r->epochs) {
      double tc = e.t0 + 0.5 * c.epoch_s - t_end_effort;
      if (tc >= c.tau_from_s && tc <= c.tau_to_s && e.t0 + c.epoch_s <= t_end + 1e-9 && epoch_ok(e)) { tt.push_back(tc); hh.push_back(e.hr); }
    }
    const double expected = std::max(1.0, (c.tau_to_s - c.tau_from_s) / c.epoch_s);
    double cov = std::min(1.0, tt.size() / expected);
    if (t_end - t_end_effort < c.tau_from_s + 0.5 * (c.tau_to_s - c.tau_from_s)) { r->tau.reason = "grabación demasiado corta tras el esfuerzo (< 5,5 min)"; r->tau.coverage = cov; r->tau.points = (int)tt.size(); }
    else if (cov < c.tau_min_coverage) { r->tau.reason = "menos del 60 % de épocas válidas en la recuperación"; r->tau.coverage = cov; r->tau.points = (int)tt.size(); }
    else {
      r->tau = fit_hr_recovery(tt, hh, c.tau_min_s, c.tau_max_s);
      r->tau.coverage = cov;
      if (std::isfinite(r->tau.tau_s) && !(r->tau.r2 >= c.tau_r2_min)) { r->tau.reason = "R² del ajuste exponencial < 0,80"; r->tau.tau_s = kNaN; }
    }
  } else r->tau.reason = "sin fin del esfuerzo";
  // WU2: calentamiento hasta la primera época rápida (≥ 60 % de la velocidad máxima) o, sin GNSS, hasta la fase MAXIMA
  {
    CardioResult::Warmup& w = r->warmup;
    double t1 = kNaN;
    if (std::isfinite(vmax) && vmax >= 3.0) {
      for (const auto& e : r->epochs) if (std::isfinite(e.speed) && e.speed >= c.wu_fast_fraction * vmax) { t1 = e.t0; break; }
      if (std::isfinite(t1)) w.origin = "VELOCIDAD";
    } else if (std::isfinite(t_hi_first)) { t1 = t_hi_first; w.origin = "FC"; }
    if (std::isfinite(t1) && t1 > t_begin) {
      w.t0 = t_begin; w.t1 = t1; w.duration_s = t1 - t_begin;
      double hsum = 0, hn = 0, still = 0;
      for (const auto& e : r->epochs) {
        if (e.t0 < t_begin - 1e-9 || e.t0 + c.epoch_s > t1 + 1e-9 || !epoch_ok(e)) continue;
        hsum += e.hr; hn++;
        if (std::isfinite(e.speed) && e.speed < c.wu_low_speed_m_s && e.hr >= c.wu_high_hr_bpm) still += c.epoch_s;
      }
      if (hn > 0) w.hr_mean = hsum / hn;
      if (have_speed) {
        double d = 0, cov; 
        for (size_t i = 1; i < gt.size(); i++) {
          if (gt[i] <= t_begin || gt[i - 1] >= t1) continue;
          if (std::isfinite(gv[i]) && std::isfinite(gv[i - 1])) d += 0.5 * (gv[i] + gv[i - 1]) * (std::min(gt[i], t1) - std::max(gt[i - 1], t_begin));
        }
        w.distance_m = d; w.high_hr_still_s = still;
        double vm = window_mean(gt, gv, t_begin, t1, &cov);
        if (std::isfinite(vm) && cov >= 0.5) w.speed_mean = vm;
      }
      w.sufficient = w.duration_s >= c.warmup_min_s || (std::isfinite(w.distance_m) && w.distance_m >= c.warmup_min_m);
      // FW1: últimos fw_window_s seguidos de épocas válidas al trote estable dentro del calentamiento
      const int need = std::max(2, (int)std::lround(c.fw_window_s / c.epoch_s));
      int run = 0;
      for (size_t i = 0; i < r->epochs.size(); i++) {
        const HrEpoch& e = r->epochs[i];
        bool in = e.t0 >= t_begin - 1e-9 && e.t0 + c.epoch_s <= t1 + 1e-9 && epoch_ok(e) && std::isfinite(e.speed) && e.speed >= c.fw_v_lo && e.speed <= c.fw_v_hi;
        run = in ? run + 1 : 0;
        if (run >= need) {
          double sv = 0, sv2 = 0, sh = 0;
          for (size_t k = i + 1 - need; k <= i; k++) { sv += r->epochs[k].speed; sv2 += r->epochs[k].speed * r->epochs[k].speed; sh += r->epochs[k].hr; }
          double m = sv / need, cv = std::sqrt(std::max(0.0, sv2 / need - m * m)) / m;
          if (cv <= c.fw_cv) { auto& F = r->fixed_warmup; F.t0 = r->epochs[i + 1 - need].t0; F.duration_s = need * c.epoch_s; F.hr = sh / need; F.speed = m; F.cv = cv; }
        }
      }
    }
  }

  // 5. V200 por el cruce de 200 lpm mantenido 10 s (Poinsard 2026)
  auto warmup_before = [&](double t) {
    if (!(t > t_begin)) return false;
    if (t - t_begin >= c.warmup_min_s) return true;
    if (!have_speed) return false;
    double d = 0;
    for (size_t i = 1; i < gt.size() && gt[i] <= t; i++) if (std::isfinite(gv[i]) && std::isfinite(gv[i - 1])) d += 0.5 * (gv[i] + gv[i - 1]) * (gt[i] - gt[i - 1]);
    return d >= c.warmup_min_m;
  };
  auto crossing = [&](double bpm, V200Result& v, int* gn1_flag) {   // primer cruce de bpm mantenido v200_hold_s
    double found = kNaN;
    for (size_t i = 0; i < hs.size() && std::isnan(found); i++) {
      if (!(hs[i] >= bpm)) continue;
      bool ok = true; double last = ht[i];
      size_t j = i + 1;
      for (; j < hs.size() && ht[j] <= ht[i] + c.v200_hold_s; j++) {
        if (!(hs[j] >= bpm) || ht[j] - ht[j - 1] > 1.0) { ok = false; break; }
        last = ht[j];
      }
      if (ok && last >= ht[i] + c.v200_hold_s - 0.5) found = ht[i];
    }
    if (std::isnan(found)) { char m[80]; snprintf(m, sizeof(m), "la FC no llega a %.0f lpm mantenida 10 s", bpm); v.reason = m; return; }
    v.t_cross = found;
    v.warmup_ok = warmup_before(found);
    if (!have_speed) { v.reason = "sin velocidad GNSS alineada"; return; }
    double cov, sp = window_mean(gt, gv, found, found + c.v200_hold_s, &cov);
    if (std::isfinite(sp) && cov >= 0.5) v.value = sp; else v.reason = "velocidad GNSS no utilizable en el cruce";
    double lf = gn1_low(found, found + c.v200_hold_s);
    if (gn1_flag && std::isfinite(lf)) *gn1_flag = lf >= gn1_low_fraction ? 1 : 0;
  };
  r->v200.method = V200_METHOD_CROSSING;
  crossing(c.v200_bpm, r->v200, &r->gn1_cross_low);
  if (c.cc_enabled) {
    r->v150.method = V150_METHOD_CROSSING;
    crossing(c.v150_bpm, r->v150, nullptr);
    if (std::isfinite(r->v150.value) && r->v150.value < c.v150_min_speed_m_s) {
      r->v150.value = kNaN; r->v150.reason = "cruce de 150 lpm al paso o parado (excitación o artefacto): no es un esfuerzo";
    }
  } else r->v150.reason = "desactivada por opción";
  // CC1 coste cardíaco (latidos/m) por banda submáxima: tramos estables asignados a la banda de su velocidad media
  if (!c.cc_enabled || !have_speed) {
    for (auto& C : r->cc) C.reason = !c.cc_enabled ? "desactivado por opción" : "sin velocidad GNSS alineada";
  } else {
    const size_t hold = (size_t)std::max(1, (int)std::lround(c.cc_faster_hold_s / c.epoch_s));
    const int skip = (int)std::ceil(c.cc_discard_s / c.epoch_s - 1e-9);
    const double limit = std::isfinite(t_end_effort) ? t_end_effort : t_end;
    const auto& E = r->epochs;
    double sh[CC_BANDS] = {0}, sv[CC_BANDS] = {0}, sv2[CC_BANDS] = {0}; int n[CC_BANDS] = {0}; bool after_fast[CC_BANDS] = {false};
    auto usable = [&](const HrEpoch& e) {
      return e.t0 >= t_begin - 1e-9 && e.t0 + c.epoch_s <= limit + 1e-9 && std::isfinite(e.speed) && e.speed >= c.cc_band_edges[0];
    };
    double prev_fast = 0;   // mayor velocidad mantenida ≥ cc_faster_hold_s antes del tramo
    size_t done = 0;        // épocas ya miradas para prev_fast
    for (size_t i0 = 0; i0 < E.size();) {
      if (!usable(E[i0])) { i0++; continue; }
      double sum = 0; size_t i1 = i0;
      for (; i1 < E.size() && usable(E[i1]); i1++) {
        double m = i1 > i0 ? sum / (double)(i1 - i0) : E[i1].speed;
        if (std::fabs(E[i1].speed - m) > c.cc_run_tol * m) break;
        sum += E[i1].speed;
      }
      for (; done < i0; done++) {
        if (done + 1 < hold) continue;
        double lo = INFINITY;
        for (size_t k = done + 1 - hold; k <= done; k++) lo = std::isfinite(E[k].speed) ? std::min(lo, E[k].speed) : -1.0;
        prev_fast = std::max(prev_fast, lo);
      }
      double h = 0, v = 0, v2 = 0; int m = 0;
      for (size_t k = i0 + skip; k < i1; k++)
        if (epoch_ok(E[k])) { h += E[k].hr; v += E[k].speed; v2 += E[k].speed * E[k].speed; m++; }   // una época con artefacto no suma ni corta
      i0 = i1;
      if (m == 0) continue;
      int b = -1;
      for (int k = 0; k < CC_BANDS; k++) if (v / m >= c.cc_band_edges[k] && v / m < c.cc_band_edges[k + 1]) b = k;
      if (b < 0) continue;
      if (prev_fast > c.cc_faster_factor * v / m) { after_fast[b] = true; continue; }
      sh[b] += h; sv[b] += v; sv2[b] += v2; n[b] += m; r->cc[b].runs++;
    }
    for (int k = 0; k < CC_BANDS; k++) {
      CardioResult::CardiacCost& C = r->cc[k];
      C.useful_s = n[k] * c.epoch_s;
      if (C.useful_s < c.cc_min_useful_s - 1e-9) {
        C.reason = n[k] > 0 ? "menos segundos útiles que el mínimo en la banda" :
                   after_fast[k] ? "solo hay tramos posteriores a otro más rápido (la FC arrastra ese esfuerzo)" : "sin tramos estables en la banda antes del fin del esfuerzo";
        continue;
      }
      C.hr = sh[k] / n[k]; C.speed = sv[k] / n[k]; C.distance_m = sv[k] * c.epoch_s;
      C.cv = std::sqrt(std::max(0.0, sv2[k] / n[k] - C.speed * C.speed)) / C.speed;
      C.beats_per_m = C.hr / (60.0 * C.speed);
    }
  }
  // regresión FC–velocidad sobre mesetas
  {
    V200Result& v = r->v200_regression; v.method = V200_METHOD_REGRESSION;
    std::vector<std::pair<double, double>> pts;   // (v, FC)
    std::vector<double> pt_t;
    if (have_speed) {
      double vtop = kNaN; for (double x : gv) if (std::isfinite(x) && (std::isnan(vtop) || x > vtop)) vtop = x;
      size_t i = 0;
      while (i < gt.size()) {
        if (!(std::isfinite(gv[i]) && gv[i] >= c.plateau_min_speed)) { i++; continue; }
        double s = 0, s2 = 0; int k = 0; size_t j = i;
        for (; j < gt.size(); j++) {
          if (!std::isfinite(gv[j])) break;
          double ns = s + gv[j], ns2 = s2 + gv[j] * gv[j]; int nk = k + 1;
          double m = ns / nk, var = std::max(0.0, ns2 / nk - m * m);
          if (nk >= 5 && (std::sqrt(var) > c.plateau_cv * m || std::fabs(gv[j] - s / k) > c.plateau_cv * (s / k))) break;   // CV y escalón
          s = ns; s2 = ns2; k = nk;
        }
        size_t last = j > i ? j - 1 : i;
        // CF1 [I]: meseta rápida o tras un salto grande de velocidad: descartar más y exigir más duración
        bool cf1 = false;
        if (c.cf1_enabled && k > 0) {
          double pm = s / k, cov0, prev = window_mean(gt, gv, gt[i] - 10.0, gt[i], &cov0);
          cf1 = (std::isfinite(vtop) && pm >= c.cf1_fast_fraction * vtop) || (std::isfinite(prev) && cov0 >= 0.5 && pm - prev >= c.cf1_jump_m_s);
        }
        const double need_s = cf1 ? std::max(c.plateau_min_s, c.cf1_min_s) : c.plateau_min_s;
        const double discard_s = cf1 ? std::max(c.plateau_discard_s, c.cf1_discard_s) : c.plateau_discard_s;
        if (cf1 && gt[last] - gt[i] >= c.plateau_min_s && gt[last] - gt[i] < need_s) { i = last + 1; continue; }   // demasiado corta con CF1
        if (gt[last] - gt[i] >= need_s) {
          double b = gt[last], a = gt[i] + discard_s;
          if (b - a >= c.plateau_avg_s) {
            double w0 = b - c.plateau_avg_s, cov;
            double sp = window_mean(gt, gv, w0, b, &cov);
            double hsum = 0; int hk = 0; double rrsum = 0;
            for (size_t q = 0; q < ht.size(); q++) if (ht[q] >= w0 && ht[q] <= b) { hsum += hv[q]; hk++; rrsum += 60.0 / hv[q]; }
            bool use = std::isfinite(sp) && cov >= 0.8 && hk >= 3 && rrsum >= 0.8 * c.plateau_avg_s;
            if (use) {   // GN1: meseta en curva o con aceleración alta → marcada (y excluida solo si se pide)
              r->gn1_plateaus++;
              double lf = gn1_low(w0, b);
              if (std::isfinite(lf) && lf >= gn1_low_fraction) { r->gn1_plateaus_low++; if (gn1_exclude) { r->gn1_plateaus_excluded++; use = false; } }
            }
            if (use) { pts.push_back({sp, hsum / hk}); pt_t.push_back(w0); if (cf1) r->cf1_plateaus++; }
          }
          i = last + 1;
        } else i++;
      }
    }
    v.points = (int)pts.size();
    if ((int)pts.size() < c.regression_min_points) v.reason = "menos de 3 mesetas de velocidad utilizables";
    else {
      double n = pts.size(), sx = 0, sy = 0, sxx = 0, sxy = 0, syy = 0;
      for (auto& p : pts) { sx += p.first; sy += p.second; sxx += p.first * p.first; sxy += p.first * p.second; syy += p.second * p.second; }
      double den = n * sxx - sx * sx;
      if (den <= 0) v.reason = "mesetas a la misma velocidad";
      else {
        v.slope = (n * sxy - sx * sy) / den; v.intercept = (sy - v.slope * sx) / n;
        double sst = syy - sy * sy / n, sse = 0;
        for (auto& p : pts) { double e = p.second - (v.intercept + v.slope * p.first); sse += e * e; }
        v.r2 = sst > 0 ? 1.0 - sse / sst : kNaN;
        double hlo = 1e9, hhi = -1e9; for (auto& p : pts) { hlo = std::min(hlo, p.second); hhi = std::max(hhi, p.second); }
        if (!(v.slope > 0)) v.reason = "pendiente FC–velocidad no positiva";
        else if (!(v.r2 >= c.regression_r2_min)) v.reason = "R² de la recta FC–velocidad < 0,90";
        else if (c.v200_bpm < hlo || c.v200_bpm > hhi) v.reason = "200 lpm fuera del rango de las mesetas (no se extrapola)";
        else {
          v.value = (c.v200_bpm - v.intercept) / v.slope;
          v.warmup_ok = warmup_before(*std::min_element(pt_t.begin(), pt_t.end()));   // antes de la primera meseta
        }
        // VHRmax por la regresión (sin extrapolar más de 2 lpm)
        if (v.slope > 0 && v.r2 >= c.regression_r2_min && std::isfinite(r->hr_peak) && r->hr_peak >= hlo && r->hr_peak <= hhi + 2.0) {
          r->vhrmax.value = (r->hr_peak - v.intercept) / v.slope; r->vhrmax.method = V200_METHOD_REGRESSION;
        }
      }
    }
  }
  if (std::isnan(r->vhrmax.value)) {
    double best = -1; for (const auto& e : r->epochs) if (epoch_ok(e) && std::isfinite(e.speed) && e.hr > best) { best = e.hr; r->vhrmax.value = e.speed; }
    if (std::isfinite(r->vhrmax.value)) r->vhrmax.method = "EPOCA_FC_MAXIMA";
    else r->vhrmax.reason = have_speed ? "sin épocas válidas con velocidad" : "sin velocidad GNSS alineada";
  }

  // 6. resumen de la ectopia (candidatos a revisar, nunca un diagnóstico)
  int complex_interp = 0, hr100_interp = 0;
  for (size_t i = 0; i < beats.size(); i++) {
    const EcgBeat& b = beats[i];
    if (!b.candidate) continue;
    r->candidates++;
    bool first_of_run = i == 0 || !beats[i - 1].candidate;
    bool interp = b.phase >= 0 && r->phases[b.phase].interpretable;
    bool hr100 = 60.0 / b.ref_rr > 100;
    if (interp && hr100) hr100_interp++;
    if (!first_of_run) continue;
    if (b.run <= 1) r->isolated++; else if (b.run == 2) r->pairs++; else if (b.run == 3) r->triplets++; else r->runs++;
    if (b.run >= 2 && b.phase >= 0) r->phases[b.phase].complex++;   // EC1
    if (interp && hr100 && b.run >= 3) complex_interp++;
  }
  char tb[400];
  if (r->candidates == 0) r->ectopy_text = "sin latidos prematuros candidatos";
  else {
    snprintf(tb, sizeof(tb), "%d latidos prematuros candidatos (%d aislados, %d parejas, %d tripletes, %d rachas ≥ 4): candidatos a revisar "
             "con el ECG por un veterinario; no es un diagnóstico", r->candidates, r->isolated, r->pairs, r->triplets, r->runs);
    r->ectopy_text = tb;
  }
  if (complex_interp > 0 || hr100_interp > c.ectopy_tolerated) r->ectopy_level = "VIGILAR";
  r->beats = std::move(beats);
  int nb = 0; for (const auto& b : r->beats) if (b.rr_valid) nb++;
  if (nb < 10 || !std::isfinite(r->artifact)) r->quality = "NO_UTILIZABLE";
  else r->quality = r->artifact <= 0.05 ? "BUENA" : r->artifact <= 0.10 ? "UTILIZABLE" : r->artifact <= 0.30 ? "POBRE" : "NO_UTILIZABLE";
  if (r->phases[PH_MAX].duration_s <= 0 && nb >= 10) r->warnings.push_back("la FC no supera 185 lpm: sin fase MAXIMA");
  for (int p = 0; p < PH_COUNT; p++)
    if (r->phases[p].duration_s > 0 && !r->phases[p].interpretable)
      r->warnings.push_back(std::string("fase ") + cardio_phase_name(p) + " NO INTERPRETABLE (artefacto > 10 % o < 5 latidos)");
  if (std::isfinite(r->v200.value)) r->warnings.push_back("V200 NO VALIDADA: falta el error típico propio del caballo (≥ 3 pruebas comparables)");
  if (std::isfinite(r->v200.value) && !r->v200.warmup_ok) r->warnings.push_back("V200 con calentamiento corto (< 1000 m y < 10 min, WU1)");
  if (std::isfinite(r->warmup.high_hr_still_s) && r->warmup.high_hr_still_s >= c.wu_high_hr_mark_s) {
    char wb[200];
    snprintf(wb, sizeof(wb), "FC ≥ %.0f lpm al paso o parado durante %.0f s del calentamiento (WU2): excitación, calor o artefacto; sin calibrar",
             c.wu_high_hr_bpm, r->warmup.high_hr_still_s);
    r->warnings.push_back(wb);
  }
}

// ------------------------------------------------------------------ sesión completa
CardioResult analyse_cardio(const Session& s, const ClockMap& chest_to_gnss, const std::vector<double>& gnss_t,
                            const std::vector<double>& gnss_v, const SyncConfig& sync, const CardioConfig& c,
                            const std::vector<uint8_t>* gnss_low, double gn1_low_fraction, bool gn1_exclude) {
  CardioResult r;
  if (!c.enabled || s.ecg.empty()) return r;
  r.present = true;
  r.batches = (uint32_t)s.ecg.size(); r.duplicates = s.ecg_duplicates;
  const double per_us = s.ecg[0].period_us > 0 ? s.ecg[0].period_us : 1953.125;
  const double fs = 1e6 / per_us;
  r.fs_hz = fs;
  // reloj de la cincha → pecho → GNSS (un par por lote: su última muestra)
  std::vector<double> gx, cy;
  for (const auto& b : s.ecg) { gx.push_back((b.t0_us + (b.duv.size() - 1) * b.period_us) * 1e-6); cy.push_back(b.chest_us * 1e-6); }
  ClockMap map;
  if (!chest_to_gnss.pieces.empty()) map = compose_girth_map(gx, cy, chest_to_gnss, sync);
  r.aligned_gnss = !map.pieces.empty();
  double first_girth = gx.empty() ? 0 : s.ecg[0].t0_us * 1e-6;
  auto to_t = [&](double tg, double* out) {
    if (r.aligned_gnss) return map.map(tg, out);
    *out = tg - first_girth; return true;
  };
  // tramos continuos de muestras válidas
  std::vector<EcgBeat> beats;
  std::vector<std::pair<double, double>> gaps;
  std::vector<double> run; double run_t0 = 0, prev_end = kNaN, expected = kNaN;
  double t_begin = kNaN, t_end = kNaN;
  auto flush = [&]() {
    if (run.empty()) return;
    double run_t1 = run_t0 + (run.size() - 1) / fs;
    if (run.size() >= (size_t)(2.0 * fs)) {
      int pol = 0;
      std::vector<EcgBeat> bb = detect_beats(run, fs, c, &pol);
      if (pol) r.polarity = pol;
      for (auto& b : bb) {
        double tg = run_t0 + b.t_girth;
        if (tg < run_t0 + 0.1 || tg > run_t1 - 0.1) continue;   // bordes del filtro
        double t; if (!to_t(tg, &t)) continue;
        b.t_girth = tg; b.t = t; beats.push_back(b);
      }
    } else {
      double a, b; if (to_t(run_t0, &a) && to_t(run_t1, &b)) gaps.push_back({a, b});
    }
    run.clear();
  };
  for (const auto& b : s.ecg) {
    double t0 = b.t0_us * 1e-6, dt = b.period_us * 1e-6;
    if (std::isfinite(expected) && std::fabs(t0 - expected) > 0.5 * dt) {
      flush();
      double a, bb;
      if (std::isfinite(prev_end) && t0 > prev_end && to_t(prev_end, &a) && to_t(t0, &bb)) gaps.push_back({a, bb});
    }
    for (size_t i = 0; i < b.duv.size(); i++) {
      double t = t0 + i * dt;
      r.samples++;
      { double m; if (to_t(t, &m)) { if (std::isnan(t_begin) || m < t_begin) t_begin = m; if (std::isnan(t_end) || m > t_end) t_end = m; } }
      if (b.duv[i] == ECG_INVALID_DUV) {
        r.invalid_samples++;
        if (!run.empty()) { flush(); }
        double a, bb; if (to_t(t, &a) && to_t(t + dt, &bb)) gaps.push_back({a, bb});
        continue;
      }
      if (run.empty()) run_t0 = t;
      run.push_back(b.duv[i] * 1e-4);   // 0,1 µV → mV
    }
    expected = t0 + b.duv.size() * dt;
    prev_end = expected;
  }
  flush();
  if (!r.aligned_gnss) r.warnings.push_back("ECG sin alinear con el GNSS: tiempos en el reloj de la cincha, sin velocidad");
  if (std::isnan(t_begin)) return r;
  analyse_rr(beats, r.aligned_gnss ? gnss_t : std::vector<double>(), r.aligned_gnss ? gnss_v : std::vector<double>(), gaps, t_begin, t_end, c, &r,
             r.aligned_gnss ? gnss_low : nullptr, gn1_low_fraction, gn1_exclude);
  return r;
}

const char* cardiac_cost_band_name(int k) { return k == 0 ? "TROTE" : k == 1 ? "CANTER" : "GALOPE_MEDIO"; }

// ------------------------------------------------------------------ JSON
// EC1 (cardio 1.5.0, KB 1.48.0): orden de lectura con la recuperación primero y fiabilidad por fase. Solo presentación:
// no cambia el nivel de A11 (VIGILAR sigue igual) y nunca es un diagnóstico.
static std::string cardio_ec1_json(const CardioResult& r) {
  int rec_c = 0, rec_b = 0, rec_x = 0, max_c = 0, other_c = 0, prio = -1, first_interp_rec = -1;
  bool rec_any = false;
  for (int p : {PH_REC_EARLY, PH_REC_LATE}) {
    const CardioPhaseStats& ps = r.phases[p];
    if (ps.duration_s <= 0 || !ps.interpretable) continue;
    rec_any = true; rec_c += ps.candidates; rec_b += ps.beats; rec_x += ps.complex;
    if (first_interp_rec < 0) first_interp_rec = p;
  }
  for (int k = 0; k < PH_COUNT && prio < 0; k++) {
    const CardioPhaseStats& ps = r.phases[EC1_READ_ORDER[k]];
    if (ps.duration_s > 0 && ps.interpretable && ps.candidates > 0) prio = EC1_READ_ORDER[k];
  }
  if (prio < 0) prio = first_interp_rec;
  for (int p = 0; p < PH_COUNT; p++) {
    if (p == PH_MAX) max_c += r.phases[p].candidates;
    else if (p != PH_REC_EARLY && p != PH_REC_LATE) other_c += r.phases[p].candidates;
  }
  int all_rec = r.phases[PH_REC_EARLY].candidates + r.phases[PH_REC_LATE].candidates;
  bool only_gallop = r.candidates > 0 && max_c == r.candidates;
  char tb[600];
  if (r.candidates == 0)
    snprintf(tb, sizeof(tb), "Sin candidatos. Si aparecen, mirar primero la recuperación, donde la lectura del ECG es más fiable (EC1, sin calibrar).");
  else if (only_gallop)
    snprintf(tb, sizeof(tb), r.candidates == 1 ? "%d candidato, en el galope,"
             " donde la lectura del ECG es poco fiable (0–20 %% de acuerdo entre lectores, Trachsel 2011): revisar el ECG con un veterinario y "
             "comprobar si se repite en la recuperación de otra sesión. No es un diagnóstico (EC1, sin calibrar)." : "%d candidatos, todos en el galope, donde la lectura del ECG es poco fiable (0–20 %% de acuerdo entre lectores, Trachsel 2011): revisar "
             "el ECG con un veterinario y comprobar si se repiten en la recuperación de otra sesión. No es un diagnóstico (EC1, sin calibrar).", r.candidates);
  else
    snprintf(tb, sizeof(tb), "Revisar el ECG con un veterinario empezando por %s: %d candidatos en la recuperación%s y %d en el galope (lectura poco "
             "fiable). No es un diagnóstico (EC1, sin calibrar).", prio >= 0 ? cardio_phase_name(prio) : "la fase con candidatos", all_rec,
             rec_any ? "" : " (no interpretable)", max_c);
  std::ostringstream o;
  o << "{\"regla\":\"EC1\",\"validado\":false,\"cambia_nivel\":false,\"orden_lectura\":[";
  for (int k = 0; k < PH_COUNT; k++) o << (k ? "," : "") << "\"" << cardio_phase_name(EC1_READ_ORDER[k]) << "\"";
  o << "],\"fase_prioritaria\":" << (prio >= 0 ? "\"" + std::string(cardio_phase_name(prio)) + "\"" : std::string("null"))
    << ",\"recuperacion_interpretable\":" << (rec_any ? "true" : "false")
    << ",\"candidatos_recuperacion\":" << (rec_any ? std::to_string(rec_c) : std::string("null"))
    << ",\"latidos_recuperacion\":" << (rec_any ? std::to_string(rec_b) : std::string("null"))
    << ",\"complejos_recuperacion\":" << (rec_any ? std::to_string(rec_x) : std::string("null"))
    << ",\"candidatos_recuperacion_por_1000_latidos\":" << num(rec_any && rec_b > 0 ? 1000.0 * rec_c / rec_b : NAN)
    << ",\"candidatos_maxima\":" << max_c << ",\"candidatos_calentamiento\":" << other_c
    << ",\"solo_en_galope\":" << (only_gallop ? "true" : "false") << ",\"texto\":\"" << esc(tb) << "\""
    << ",\"etiquetas\":{\"fiabilidad_MAXIMA\":\"E-r/I-raza\",\"fiabilidad_RECUPERACION_0_2MIN\":\"E-r/I-raza\",\"fiabilidad_RECUPERACION_TARDIA\":\"E-r/I-raza (6–45 min; corte de 2 min I)\","
       "\"fiabilidad_CALENTAMIENTO\":\"I\",\"orden_lectura\":\"E/I\"}"
    << ",\"evidencia\":\"Trachsel 2011 [E-r, warmblood I-raza]: acuerdo en la detección de arritmias 0–20 % en ejercicio, 18–82 % en la "
       "recuperación de 0–5 min, 55–100 % en la de 6–45 min y 92,6–97 % en reposo; Ter Woort 2023 [E]: arritmias sobre todo en la recuperación (11 de 21); "
       "Navas de Solis 2026 [E]: serie descriptiva sin controles\"}";
  return o.str();
}

std::string cardio_json(const CardioResult& r, const CardioConfig& c, bool series) {
  std::ostringstream o;
  o << "{\"presente\":" << (r.present ? "true" : "false") << ",\"version\":\"" << CARDIO_VERSION << "\",\"algoritmo\":\"" << CARDIO_DETECTOR_ID << "\"";
  if (!r.present) { o << "}"; return o.str(); }
  auto v200 = [&](const V200Result& v) {
    std::ostringstream q;
    q << "{\"valor_m_s\":" << num(v.value) << ",\"metodo\":\"" << esc(v.method) << "\",\"validada\":false";
    if (v.method == V200_METHOD_CROSSING) q << ",\"fuente\":\"POINSARD_2026\",\"t_cruce_s\":" << num(v.t_cross) << ",\"fc_lpm\":" << num(c.v200_bpm) << ",\"mantenida_s\":" << num(c.v200_hold_s);
    if (v.method == V150_METHOD_CROSSING) q << ",\"fuente\":\"POINSARD_2026\",\"t_cruce_s\":" << num(v.t_cross) << ",\"fc_lpm\":" << num(c.v150_bpm) << ",\"mantenida_s\":" << num(c.v200_hold_s)
                                            << ",\"v_min_m_s\":" << num(c.v150_min_speed_m_s) << ",\"etiquetas\":{\"metodo\":\"E/I-raza\",\"v_min\":\"I\"}";
    if (v.method == V200_METHOD_REGRESSION) q << ",\"fuente\":\"VERMEULEN_EVANS_2006\",\"pendiente_lpm_por_m_s\":" << num(v.slope) << ",\"intercepto_lpm\":" << num(v.intercept)
                                              << ",\"r2\":" << num(v.r2) << ",\"mesetas\":" << v.points;
    q << ",\"calentamiento_suficiente\":" << (v.warmup_ok ? "true" : "false") << ",\"motivo\":" << (v.reason.empty() ? "null" : "\"" + esc(v.reason) + "\"") << "}";
    return q.str();
  };
  int valid = 0; for (const auto& b : r.beats) if (b.rr_valid) valid++;
  o << ",\"fuente\":\"CINCHA_MAX30003_FMT2\",\"lotes\":" << r.batches << ",\"lotes_duplicados\":" << r.duplicates << ",\"muestras\":" << r.samples
    << ",\"muestras_no_validas\":" << r.invalid_samples << ",\"fs_hz\":" << num(r.fs_hz) << ",\"alineada_gnss\":" << (r.aligned_gnss ? "true" : "false")
    << ",\"duracion_s\":" << num(r.duration_s) << ",\"polaridad_s\":" << r.polarity << ",\"latidos\":" << r.beats.size() << ",\"rr_validos\":" << valid
    << ",\"artefacto_pct\":" << num(std::isfinite(r.artifact) ? 100.0 * r.artifact : NAN) << ",\"calidad\":\"" << r.quality << "\""
    << ",\"fc_pico_lpm\":" << num(r.hr_peak) << ",\"fc_max_epoca_lpm\":" << num(r.hr_epoch_max) << ",\"fc_media_lpm\":" << num(r.hr_mean)
    << ",\"fin_esfuerzo_s\":" << num(r.effort_end_t) << ",\"fc_bajo_120_tras_s\":" << num(r.below_120_after_s)
    << ",\"vuelta_calma\":" << (r.cooldown_class.empty() ? "null" : "\"" + r.cooldown_class + "\"") << ",\"fases\":{";
  for (int p = 0; p < PH_COUNT; p++) {
    const CardioPhaseStats& ps = r.phases[p];
    o << (p ? "," : "") << "\"" << cardio_phase_name(p) << "\":{\"t0\":" << num(ps.t0) << ",\"t1\":" << num(ps.t1) << ",\"duracion_s\":" << num(ps.duration_s)
      << ",\"artefacto_pct\":" << num(std::isfinite(ps.artifact) ? 100.0 * ps.artifact : NAN) << ",\"interpretable\":" << (ps.interpretable ? "true" : "false")
      << ",\"latidos\":" << ps.beats << ",\"ectopicos_candidatos\":" << ps.candidates << ",\"ectopicos_candidatos_fc_mayor_100\":" << ps.candidates_hr100
      << ",\"complejos\":" << ps.complex << ",\"candidatos_por_1000_latidos\":" << num(ps.beats > 0 ? 1000.0 * ps.candidates / ps.beats : NAN)
      << ",\"fiabilidad_lectura\":\"" << (ps.duration_s <= 0 ? "SIN_FASE" : ps.interpretable ? cardio_phase_reliability(p) : "NO_INTERPRETABLE") << "\"}";
  }
  o << "},\"v200\":" << v200(r.v200) << ",\"v150\":" << v200(r.v150) << ",\"v200_regresion\":" << v200(r.v200_regression)
    << ",\"vhrmax\":{\"valor_m_s\":" << num(r.vhrmax.value) << ",\"metodo\":" << (r.vhrmax.method.empty() ? "null" : "\"" + r.vhrmax.method + "\"")
    << ",\"fc_pico_lpm\":" << num(r.hr_peak) << ",\"validada\":false,\"motivo\":" << (r.vhrmax.reason.empty() ? "null" : "\"" + esc(r.vhrmax.reason) + "\"") << "}"
    << ",\"recuperacion\":[";
  for (size_t i = 0; i < r.recovery.size(); i++)
    o << (i ? "," : "") << "{\"min\":" << num(r.recovery[i].minute) << ",\"fc_lpm\":" << num(r.recovery[i].hr) << ",\"caida_lpm\":" << num(r.recovery[i].drop) << "}";
  o << "],\"ectopia\":{\"tipo\":\"CANDIDATO_A_REVISAR\",\"umbral_pct\":" << num(c.premature_pct) << ",\"candidatos\":" << r.candidates
    << ",\"aislados\":" << r.isolated << ",\"parejas\":" << r.pairs << ",\"tripletes\":" << r.triplets << ",\"rachas\":" << r.runs
    << ",\"nivel\":\"" << r.ectopy_level << "\",\"texto\":\"" << esc(r.ectopy_text) << "\",\"diagnostico\":false,\"ec1\":" << cardio_ec1_json(r) << "}";
  {  // CG1 carga interna (KB 1.30.0): descriptiva, nunca un riesgo de lesión
    const KbTrimpConfig& T = c.trimp;
    bool usable = r.quality != "NO_UTILIZABLE" && std::isfinite(r.trimp.trimp);
    bool low = !std::isfinite(r.trimp_coverage) || r.trimp_coverage < T.min_coverage;
    o << ",\"carga_interna\":{\"regla\":\"CG1\",\"algoritmo\":\"" << KB_TRIMP_ALGORITHM << "\",\"validado\":false"
      << ",\"trimp\":" << (usable ? num(r.trimp.trimp) : "null") << ",\"trimp_sin_ponderar\":" << (usable ? num(r.trimp.trimp_unweighted) : "null")
      << ",\"minutos_con_fc\":" << num(r.trimp.minutes) << ",\"cobertura_pct\":" << num(std::isfinite(r.trimp_coverage) ? 100.0 * r.trimp_coverage : NAN)
      << ",\"cobertura_baja\":" << (low ? "true" : "false")
      << ",\"s_mas_180\":" << num(r.trimp.s_above_z1) << ",\"s_mas_200\":" << num(r.trimp.s_above_z2) << ",\"s_sobre_fc_max\":" << num(r.trimp.s_above_max)
      << ",\"fc_reposo_lpm\":" << num(T.hr_rest) << ",\"fc_reposo_origen\":\"" << (T.hr_rest_own ? "CABALLO" : "POR_DEFECTO") << "\""
      << ",\"fc_max_lpm\":" << num(T.hr_max) << ",\"fc_max_origen\":\"" << (T.hr_max_own ? "CABALLO" : "POR_DEFECTO") << "\""
      << ",\"b\":" << num(T.b) << ",\"c\":" << num(T.c)
      << ",\"fc_basal\":{\"regla\":\"CG1_FB\",\"validado\":false,\"lpm\":" << num(r.quality != "NO_UTILIZABLE" ? std::round(r.basal.hr * 10) / 10 : NAN)
      << ",\"t0_s\":" << num(r.basal.t0) << ",\"fase\":" << (r.basal.phase.empty() || r.quality == "NO_UTILIZABLE" ? "null" : "\"" + r.basal.phase + "\"")
      << ",\"ventana_s\":" << num(c.basal_window_s) << ",\"v_max_m_s\":" << num(c.basal_still_m_s) << ",\"etiqueta\":\"I\"}"
      << ",\"etiquetas\":{\"formula\":\"E-r\",\"coeficientes\":\"NV\",\"fc_reposo\":\"" << (T.hr_rest_own ? "propia" : "E-r") << "\",\"fc_max\":\"" << (T.hr_max_own ? "propia" : "I") << "\"}"
      << ",\"histograma_fc\":{\"ancho_lpm\":" << num(KB_HR_BIN_BPM) << ",\"s\":[";
    bool first = true;
    for (size_t k = 0; k < r.hr_hist.size(); k++)
      if (r.hr_hist[k] > 0) { o << (first ? "" : ",") << "[" << num(k * KB_HR_BIN_BPM) << "," << num(r.hr_hist[k]) << "]"; first = false; }
    o << "]},\"nota\":\"carga interna descriptiva (forma de Banister, coeficientes sin validar en caballos); no es un riesgo de lesion\"}";
  }
  {  // cinética de la FC (cardio 1.2.0, KB 1.33.0): atributos y tendencia propia, sin calibrar
    const auto& w = r.warmup; const auto& F = r.fixed_warmup; const auto& T = r.tau;
    auto sq = [](const std::string& x) { return x.empty() ? std::string("null") : "\"" + esc(x) + "\""; };
    bool high = std::isfinite(w.high_hr_still_s) && w.high_hr_still_s >= c.wu_high_hr_mark_s;
    o << ",\"cinetica\":{\"validado\":false"
      << ",\"calentamiento\":{\"regla\":\"WU2\",\"origen\":" << sq(w.origin) << ",\"t0\":" << num(w.t0) << ",\"t1\":" << num(w.t1)
      << ",\"duracion_s\":" << num(w.duration_s) << ",\"distancia_m\":" << num(w.distance_m) << ",\"fc_media_lpm\":" << num(w.hr_mean)
      << ",\"velocidad_media_m_s\":" << num(w.speed_mean) << ",\"suficiente\":" << (std::isfinite(w.duration_s) ? (w.sufficient ? "true" : "false") : "null")
      << ",\"s_fc_alta_sin_velocidad\":" << num(w.high_hr_still_s) << ",\"fc_alta_sin_velocidad\":" << (high ? "true" : "false")
      << ",\"umbrales\":{\"fraccion_rapida\":" << num(c.wu_fast_fraction) << ",\"fc_alta_lpm\":" << num(c.wu_high_hr_bpm) << ",\"v_lenta_m_s\":" << num(c.wu_low_speed_m_s)
      << ",\"marca_s\":" << num(c.wu_high_hr_mark_s) << ",\"min_m\":" << num(c.warmup_min_m) << ",\"min_s\":" << num(c.warmup_min_s) << "}"
      << ",\"etiquetas\":{\"minimo\":\"E-r\",\"umbrales\":\"I\"}}"
      << ",\"tramo_fijo\":{\"regla\":\"FW1\",\"t0\":" << num(F.t0) << ",\"duracion_s\":" << num(F.duration_s) << ",\"fc_media_lpm\":" << num(F.hr)
      << ",\"velocidad_media_m_s\":" << num(F.speed) << ",\"cv_velocidad_pct\":" << num(std::isfinite(F.cv) ? 100.0 * F.cv : NAN)
      << ",\"banda_m_s\":[" << num(c.fw_v_lo) << "," << num(c.fw_v_hi) << "],\"etiquetas\":{\"idea\":\"E-r\",\"tramo\":\"I\"},\"fuente\":\"YAMANOBE_1993_JRA\"}"
      << ",\"recuperacion_tau\":{\"regla\":\"CF2\",\"modelo\":\"A+B*exp(-t/tau)\",\"tau_s\":" << num(T.tau_s) << ",\"asintota_lpm\":" << num(std::isfinite(T.tau_s) ? T.asymptote : NAN)
      << ",\"amplitud_lpm\":" << num(std::isfinite(T.tau_s) ? T.amplitude : NAN) << ",\"r2\":" << num(T.r2) << ",\"epocas\":" << T.points
      << ",\"cobertura_pct\":" << num(std::isfinite(T.coverage) ? 100.0 * T.coverage : NAN) << ",\"desde_s\":" << num(c.tau_from_s) << ",\"hasta_s\":" << num(c.tau_to_s)
      << ",\"vuelta_calma\":" << sq(r.cooldown_class) << ",\"motivo\":" << sq(T.reason)
      << ",\"etiquetas\":{\"modelo\":\"E-r\",\"ventana\":\"I\"},\"nota\":\"solo tendencia del propio caballo con la misma vuelta a la calma; sin valores de referencia\"}"
      << ",\"thr100\":{\"regla\":\"RC1\",\"s\":" << num(r.thr100_s) << ",\"fc_lpm\":" << num(c.thr100_bpm) << ",\"referencia_jra_s\":" << num(c.thr100_jra_ref_s)
      << ",\"etiqueta\":\"OFICIAL\",\"nota\":\"referencia institucional de la JRA, nunca una alerta\"}"
      << ",\"cf1\":{\"regla\":\"CF1\",\"activa\":" << (c.cf1_enabled ? "true" : "false") << ",\"mesetas_afectadas\":" << r.cf1_plateaus
      << ",\"descarte_s\":" << num(c.cf1_discard_s) << ",\"meseta_min_s\":" << num(c.cf1_min_s) << ",\"fraccion_rapida\":" << num(c.cf1_fast_fraction)
      << ",\"salto_m_s\":" << num(c.cf1_jump_m_s) << ",\"etiquetas\":{\"tau_vo2\":\"E-r\",\"umbrales\":\"I\"}}"
      << ",\"gn1\":{\"regla\":\"GN1\",\"mesetas\":" << r.gn1_plateaus << ",\"mesetas_baja_confianza\":" << r.gn1_plateaus_low
      << ",\"mesetas_excluidas\":" << r.gn1_plateaus_excluded << ",\"cruce_baja_confianza\":" << (r.gn1_cross_low < 0 ? "null" : r.gn1_cross_low ? "true" : "false")
      << ",\"etiqueta\":\"I\",\"nota\":\"mesetas o cruce en curva de radio < 200 m o con aceleración alta: velocidad GNSS de confianza reducida; sin calibrar\"}}";
  }
  {  // CC1 coste cardíaco (cardio 1.4.0, KB 1.46.0): descriptivo, sin calibrar
    auto sq = [](const std::string& x) { return x.empty() ? std::string("null") : "\"" + esc(x) + "\""; };
    o << ",\"coste_cardiaco\":{\"regla\":\"CC1\",\"algoritmo\":\"" << CARDIAC_COST_ALGORITHM << "\",\"activo\":" << (c.cc_enabled ? "true" : "false")
      << ",\"nivel\":\"INFO\",\"validado\":false,\"bandas\":[";
    bool usable = r.quality != "NO_UTILIZABLE";
    for (int k = 0; k < CC_BANDS; k++) {
      const auto& C = r.cc[k];
      bool has = usable && std::isfinite(C.beats_per_m);
      auto f = [&](double x) { return has ? num(x) : std::string("null"); };
      o << (k ? "," : "") << "{\"banda\":\"" << cardiac_cost_band_name(k) << "\",\"v_desde_m_s\":" << num(c.cc_band_edges[k]) << ",\"v_hasta_m_s\":" << num(c.cc_band_edges[k + 1])
        << ",\"latidos_por_m\":" << f(C.beats_per_m) << ",\"latidos_por_km\":" << f(1000.0 * C.beats_per_m) << ",\"fc_media_lpm\":" << f(C.hr)
        << ",\"velocidad_media_m_s\":" << f(C.speed) << ",\"cv_velocidad_pct\":" << f(100.0 * C.cv) << ",\"distancia_m\":" << f(C.distance_m)
        << ",\"s_utiles\":" << num(C.useful_s) << ",\"tramos\":" << C.runs << ",\"motivo\":" << (has ? "null" : !usable && C.reason.empty() ? "\"ECG no utilizable\"" : sq(C.reason)) << "}";
    }
    o << "],\"parametros\":{\"descarte_s\":" << num(c.cc_discard_s) << ",\"min_utiles_s\":" << num(c.cc_min_useful_s) << ",\"tolerancia_tramo_pct\":" << num(100.0 * c.cc_run_tol)
      << ",\"factor_mas_rapido\":" << num(c.cc_faster_factor) << ",\"tramo_mas_rapido_s\":" << num(c.cc_faster_hold_s)
      << "},\"etiquetas\":{\"formula\":\"E/I-raza\",\"solo_antes_de_lo_rapido\":\"E/I-raza\",\"bandas\":\"I\",\"tolerancia_tramo_pct\":\"I\",\"factor_mas_rapido\":\"I\",\"descarte\":\"E-r/I\",\"min_utiles\":\"I\"}"
      << ",\"fuente\":\"POINSARD_2026\",\"nota\":\"latidos por metro a velocidad submáxima; baja al subir la velocidad, así que solo se compara dentro de la misma banda y del propio caballo; sin calibrar\"}";
  }
  o << ",\"avisos\":[";
  for (size_t i = 0; i < r.warnings.size(); i++) o << (i ? "," : "") << "\"" << esc(r.warnings[i]) << "\"";
  o << "]";
  if (series) {
    o << ",\"epocas\":[";
    for (size_t i = 0; i < r.epochs.size(); i++) {
      const HrEpoch& e = r.epochs[i];
      o << (i ? "," : "") << "[" << num(e.t0) << "," << num(e.hr) << "," << num(e.speed) << "," << num(e.artifact) << "]";
    }
    o << "],\"latidos_rr\":[";
    bool first = true;
    for (const auto& b : r.beats) {
      if (!b.rr_valid) continue;
      o << (first ? "" : ",") << "[" << num(b.t) << "," << num(b.rr) << "," << (b.candidate ? 1 : 0) << "]"; first = false;
    }
    o << "]";
  }
  o << "}";
  return o.str();
}

}  // namespace avoeq
