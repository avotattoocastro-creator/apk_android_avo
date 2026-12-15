// Peso corporal en la historia (TRAINING 1.8.0, KB 1.35.0, motor 2.0.0-dev43).
//  PE1  solo cuentan los pesajes MATINALES EN AYUNAS y nunca los hechos < 12 h después de un trabajo rápido o una
//       carrera (tras la carrera el peso cae −2,71 % y a la mañana siguiente sigue −1,24 %, Coleman 2002, trotones
//       [E-r/I-raza]; −1,0 % a 24 h en PSI de chuckwagon, Warren & Whelen 2002 [E-r/I-raza]) [I].
//  PE2  desvío de cada pesaje válido frente a la MEDIANA de los pesajes válidos de los 7 días anteriores (≥ 3); solo
//       cuenta si persiste ≥ 3 mañanas seguidas en la misma dirección: AVISO con |desvío| ≥ 2 %, ALTO con ≥ 4 % en las
//       tres [I]. Sustituye la lectura del 2 % instantáneo de SO1.
//  PE3  los pesajes de los 3 días siguientes a un transporte quedan fuera (PSI: 0,45–0,55 %/h de transporte y
//       recuperación en 3–7 d, Oikawa & Maeda 2011 [E]); se informa de la pérdida esperada y de la observada.
//  SO1  si A9 (pérdida de forma) está activa y el peso baja de forma persistente, se anotan «dos señales coincidentes»
//       (Hamlin 2002: la V200 y el peso bajan juntos en trotones sobrecargados [E-r/I-raza]).
//  SO3  (TRAINING 1.16.0, KB 1.43.0) en potros en crecimiento (edad de carreras ≤ 2 por defecto) el último pesaje se
//       compara además con su TENDENCIA PROPIA: recta por mínimos cuadrados de los pesajes válidos de los 56 d que acaban
//       7 d antes del último pesaje (≥ 6 pesajes en ≥ 21 d; pendiente negativa recortada a 0: no se «espera» perder
//       peso); desvío = 100·(kg − esperado)/esperado; persistencia y cortes de PE2 (≥ 3 mañanas, 2 % / 4 %) [I]. Los
//       potros siguen creciendo en el entrenamiento (Wijnberg 2008: 392 → 427 kg [E, I-raza trotón]) y lo hacen a
//       saltos (crecimiento compensatorio de primavera a ≈ 26 meses, Onoda 2013 [E]); la mediana plana de PE2 tarda en
//       ver que un potro deja de crecer. Sin curva de crecimiento poblacional: solo la tendencia propia.
//  PE4  (TRAINING 1.23.0, KB 1.51.0) error típico propio del peso con pares de pesajes válidos consecutivos (≤ 2 d,
//       últimos 60 d, ≥ 6 pares): TE = DE(diferencias)/√2 (Hopkins 2000 [E]), CMD = 1,96·√2·TE; INFO si el aviso de PE2
//       (2 %) queda por debajo del CMD propio.
// Todo SIN CALIBRAR: marcas INFO / AVISO informativas que nunca cambian el estado del caballo. No es un diagnóstico.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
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
double median(std::vector<double> v) {
  if (v.empty()) return NAN;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}
// Minuto UTC de «AAAA-MM-DDTHH:MM…» (-1 si no trae hora).
int minute_of(const std::string& iso) {
  if (iso.size() < 16 || (iso[10] != 'T' && iso[10] != ' ') || iso[13] != ':') return -1;
  for (int i : {11, 12, 14, 15}) if (!isdigit((unsigned char)iso[i])) return -1;
  int h = (iso[11] - '0') * 10 + (iso[12] - '0'), m = (iso[14] - '0') * 10 + (iso[15] - '0');
  if (h > 23 || m > 59) return -1;
  return h * 60 + m;
}
std::string hhmm(int minute) {
  if (minute < 0) return "";
  char b[16]; snprintf(b, sizeof(b), "%02d:%02d", (minute / 60) % 24, minute % 60);
  return b;
}

const char* const EV_PE1 = "PE1 [I] (estudio 20/11 20:08): −2,71 % tras la carrera y −1,24 % a la mañana siguiente (Coleman 2002, trotones "
                           "[E-r/I-raza]); −1,0 % a 24 h (Warren & Whelen 2002, PSI de chuckwagon [E-r/I-raza]); 12 h sin calibrar";
const char* const EV_PE2 = "PE2 [I] (estudio 20/11 20:08): mediana propia de 7 d, ≥ 3 mañanas, AVISO ≥ 2 % y ALTO ≥ 4 %; cortes sin calibrar "
                           "con datos propios (falta el error típico del peso en báscula)";
const char* const EV_PE3 = "PE3 [E/I]: 0,45–0,55 %/h de transporte y recuperación en 3–7 d (Oikawa & Maeda 2011, PSI [E]); 3 d de gracia [I]";
const char* const EV_SO3 = "SO3 [E/I] (estudio 20/11 19:08 y noche 07/12): potros en crecimiento durante el entrenamiento (Wijnberg 2008, "
                           "392 → 427 kg [E, I-raza trotón]); crecimiento compensatorio de primavera hacia los 26 meses (Onoda 2013, JES 24:63 [E]); "
                           "en PSI japoneses el peso de carrera sigue subiendo de 2 a 4 años (Tozaki 2017, JES 28:127 [E]); recta propia, "
                           "ventana de 56 d, hueco de 7 d, recorte de la pendiente negativa y cortes sin calibrar [I]";
int year_of(long day) { return std::atoi(training_day_text(day).substr(0, 4).c_str()); }

const char* const EV_PE4 = "PE4 [I] (noche 15/12): error típico = DE de las diferencias entre pares / √2 (Hopkins 2000, Sports Med 30:1 [E]) "
                           "y cambio mínimo detectable 1,96·√2·TE; sin error típico publicado del peso matinal en PSI ni árabes [NV]; "
                           "el contenido digestivo mueve el peso varios puntos (ayuno de 24 h ≈ −3,5 % en ponis, Duren, revisión KER [E-r/I-raza]); "
                           "ventana de 60 d, pares ≤ 2 d y mínimo de 6 pares sin calibrar";
const char* const EV_SO1 = "SO1 [I] (estudio 20/11 19:08): severidad alta solo con 2 señales; la V200 y el peso bajan juntos con sobrecarga "
                           "(Hamlin 2002, trotones [E-r/I-raza]); no es un diagnóstico";

}  // namespace

BodyWeightStatus training_body_weight(const std::vector<SessionSummary>& ok, long at, bool a9, const TrainingConfig& c) {
  BodyWeightStatus w;
  const auto& P = c.bw;
  if (!P.enabled) { w.reason = "desactivado por opción"; return w; }
  const double fast_m = c.kb.gallop_session_min_m;
  // trabajos rápidos y carreras (minuto absoluto) y transportes
  std::vector<double> fast_t;
  std::vector<TrainingConfig::Transport> transports = P.transports;
  int no_moment = 0;
  for (const auto& s : ok) {
    if (s.day > at) break;
    bool fast = s.counts_as_race() || (s.race.present && std::isfinite(s.race.kb_gallop_m) && s.race.kb_gallop_m >= fast_m);
    if (fast) {
      int m = minute_of(s.date_utc);
      fast_t.push_back(s.day * 1440.0 + (m >= 0 ? m : P.assumed_session_minute_utc));
    }
    if (std::isfinite(s.transport_h) && s.transport_h > 0) transports.push_back({s.day, s.transport_h});
  }
  std::sort(transports.begin(), transports.end(), [](const TrainingConfig::Transport& a, const TrainingConfig::Transport& b) { return a.day < b.day; });
  // pesajes: los de la opción «pesajes» mandan sobre la ficha del mismo día
  std::vector<WeightPoint> pts;
  for (const auto& x : P.weighings) {
    if (x.day > at || !std::isfinite(x.kg)) continue;
    WeightPoint p; p.day = x.day; p.minute_utc = x.minute_utc; p.kg = x.kg; p.origin = "PESAJE";
    p.status = x.morning ? "VALIDO" : "NO_MATINAL";
    pts.push_back(p);
  }
  for (const auto& s : ok) {
    if (s.day > at) break;
    if (!std::isfinite(s.horse_kg)) continue;
    bool dup = false;
    for (const auto& p : pts) if (p.day == s.day) dup = true;
    if (dup) continue;
    WeightPoint p; p.day = s.day; p.kg = s.horse_kg; p.origin = "FICHA"; p.session_id = s.id;
    if (s.horse_kg_moment == "MATINAL_AYUNAS") p.status = "VALIDO";
    else { p.status = "NO_MATINAL"; if (s.horse_kg_moment.empty()) no_moment++; }
    pts.push_back(p);
  }
  std::stable_sort(pts.begin(), pts.end(), [](const WeightPoint& a, const WeightPoint& b) { return a.day < b.day; });
  if (pts.empty()) {
    w.reason = "sin pesajes del caballo (opción «pesajes» o pesos.caballo_kg de la ficha de campo)";
    return w;
  }
  w.available = true;
  // PE1 (tras rápido) y PE3 (gracia de transporte)
  for (auto& p : pts) {
    if (p.status != "VALIDO") continue;
    double t = p.day * 1440.0 + (p.minute_utc >= 0 ? p.minute_utc : P.assumed_weigh_minute_utc);
    for (double f : fast_t)
      if (t - f >= 0 && t - f < P.min_hours_after_fast * 60.0) { p.status = "TRAS_RAPIDO"; break; }
    if (p.status != "VALIDO") continue;
    for (const auto& tr : transports)
      if (p.day - tr.day >= 1 && p.day - tr.day <= P.transport_grace_days) { p.status = "GRACIA_TRANSPORTE"; break; }
  }
  // PE2: referencia (mediana de los válidos de los ref_days anteriores) para todos los pesajes
  auto ref_at = [&](long day, int* n) {
    std::vector<double> v;
    for (const auto& z : pts) if (z.status == "VALIDO" && z.day < day && z.day >= day - P.ref_days) v.push_back(z.kg);
    *n = (int)v.size();
    return (int)v.size() >= P.min_ref ? median(v) : NAN;
  };
  for (auto& p : pts) {
    p.ref_kg = ref_at(p.day, &p.ref_n);
    if (std::isfinite(p.ref_kg) && p.ref_kg > 0) p.dev_pct = 100.0 * (p.kg - p.ref_kg) / p.ref_kg;
    if (p.status == "VALIDO") w.valid++; else w.excluded++;
  }
  w.ref_kg = ref_at(at + 1, &w.ref_n);
  // último pesaje válido y persistencia
  std::vector<const WeightPoint*> valid;
  for (const auto& p : pts) if (p.status == "VALIDO") valid.push_back(&p);
  char b[480];
  if (!valid.empty()) {
    const WeightPoint& L = *valid.back();
    w.last_day = L.day; w.last_kg = L.kg; w.last_dev_pct = L.dev_pct; w.last_status = L.status;
    if (at - L.day <= P.marks_days && std::isfinite(L.dev_pct)) {
      int dir = L.dev_pct <= -P.warn_pct ? -1 : L.dev_pct >= P.warn_pct ? 1 : 0;
      int run = 0; bool all_high = true; long from = L.day, next_day = L.day;
      if (dir != 0) {
        for (size_t k = valid.size(); k-- > 0;) {
          const WeightPoint& z = *valid[k];
          if (!std::isfinite(z.dev_pct) || next_day - z.day > P.max_gap_days) break;
          if (dir < 0 ? !(z.dev_pct <= -P.warn_pct) : !(z.dev_pct >= P.warn_pct)) break;
          if (run < P.persist_mornings && std::fabs(z.dev_pct) < P.high_pct) all_high = false;
          run++; from = z.day; next_day = z.day;
        }
      }
      w.run = run;
      w.grade = "NORMAL";
      if (dir != 0 && run >= P.persist_mornings) {
        w.direction = dir < 0 ? "BAJA" : "SUBE";
        w.run_from = from;
        w.grade = all_high ? "ALTO" : "AVISO";
        snprintf(b, sizeof(b), "peso %s de su mediana propia en un %.1f %% (%.0f kg frente a %.0f kg) durante %d mañanas seguidas desde el %s; "
                 "%s, sin calibrar: no cambia el estado del caballo", dir < 0 ? "por debajo" : "por encima", std::fabs(L.dev_pct), L.kg, L.ref_kg, run, training_day_text(from).c_str(), w.grade == "ALTO" ? "grado ALTO" : "grado AVISO");
        w.marks.push_back({L.day, "PE2", dir < 0 ? "AVISO" : "INFO", b, EV_PE2});
      } else if (dir != 0) {
        snprintf(b, sizeof(b), "último pesaje válido %+.1f %% frente a la mediana propia (%d de %d mañanas seguidas): aún no es persistente; sin calibrar",
                 L.dev_pct, run, P.persist_mornings);
        w.marks.push_back({L.day, "PE2", "INFO", b, EV_PE2});
      }
    } else if (at - L.day > P.marks_days) {
      w.grade = "SIN_DATOS";
      w.notes.push_back("el último pesaje válido tiene más de " + std::to_string(P.marks_days) + " días: sin estado de peso actual");
    } else {
      w.grade = "SIN_DATOS";
      w.notes.push_back("faltan pesajes válidos para la referencia (≥ " + std::to_string(P.min_ref) + " en los " + std::to_string(P.ref_days) +
                        " días anteriores): sin desvío (PE2)");
    }
  } else {
    w.notes.push_back("ningún pesaje válido (matinal en ayunas, ≥ 12 h tras un rápido y fuera de la gracia de transporte): sin desvío (PE1)");
  }
  // marcas PE1 de pesajes recientes descartados por un trabajo rápido
  for (const auto& p : pts) {
    if (at - p.day > P.marks_days) continue;
    if (p.status == "TRAS_RAPIDO") {
      snprintf(b, sizeof(b), "pesaje del %s (%.0f kg) a menos de %.0f h de un trabajo rápido o una carrera: no se usa (PE1)",
               training_day_text(p.day).c_str(), p.kg, P.min_hours_after_fast);
      w.marks.push_back({p.day, "PE1", "INFO", b, EV_PE1});
    }
  }
  // PE3: transportes recientes, pérdida esperada y observada en el primer pesaje tras el viaje
  for (const auto& tr : transports) {
    if (tr.day > at || at - tr.day > P.marks_days) continue;
    WeightTransport t; t.day = tr.day; t.hours = tr.hours;
    if (std::isfinite(tr.hours)) t.expected_pct = tr.hours * P.transport_loss_pct_h;
    int n = 0; double ref = ref_at(tr.day + 1, &n);
    if (std::isfinite(ref) && std::isfinite(t.expected_pct)) t.expected_kg = ref * t.expected_pct / 100.0;
    for (const auto& p : pts)
      if (p.day > tr.day && p.day - tr.day <= std::max(P.transport_grace_days, 1) && (p.status == "GRACIA_TRANSPORTE" || p.status == "VALIDO")) {
        t.first_day = p.day;
        if (std::isfinite(ref) && ref > 0) t.first_dev_pct = 100.0 * (p.kg - ref) / ref;
        break;
      }
    w.transports.push_back(t);
    snprintf(b, sizeof(b), "transporte del %s (%s h): pérdida esperada ≈ %s %%%s; los pesajes de los %d días siguientes no cuentan para el desvío (PE3)",
             training_day_text(tr.day).c_str(), num(tr.hours, 1).c_str(), num(t.expected_pct, 1).c_str(),
             std::isfinite(t.first_dev_pct) ? (", observada " + num(t.first_dev_pct, 1) + " % el " + training_day_text(t.first_day)).c_str() : "",
             P.transport_grace_days);
    w.marks.push_back({tr.day, "PE3", "INFO", b, EV_PE3});
  }
  // SO3: desvío frente a la tendencia propia de crecimiento (potros)
  {
    WeightGrowth& g = w.growth;
    if (c.planner.has_birth) { g.age_years = year_of(at) - year_of(c.planner.birth_day); g.age_origin = "FECHA_NACIMIENTO"; }
    else if (c.planner.age_years >= 0) { g.age_years = c.planner.age_years; g.age_origin = "EDAD_ANOS"; }
    if (!P.growth_enabled) g.reason = "SO3 desactivado por opción";
    else if (g.age_years < 0) g.reason = "sin edad del caballo (opción fecha_nacimiento o edad_anos): SO3 solo se aplica a potros en crecimiento";
    else if (g.age_years > P.growth_max_age) g.reason = "edad " + std::to_string(g.age_years) + " años (> " + std::to_string(P.growth_max_age) + "): basta la mediana de PE2";
    else if (valid.empty() || at - valid.back()->day > P.marks_days) { g.applies = true; g.reason = "sin pesaje válido reciente"; }
    else {
      g.applies = true;
      const long Ld = valid.back()->day;
      g.fit_to = Ld - P.growth_gap_days; g.fit_from = g.fit_to - P.growth_fit_days + 1;
      double sx = 0, sy = 0, sxx = 0, sxy = 0; long first = -1, last = -1;
      for (const WeightPoint* z : valid) {
        if (z->day < g.fit_from || z->day > g.fit_to) continue;
        double x = (double)(z->day - g.fit_to);
        sx += x; sy += z->kg; sxx += x * x; sxy += x * z->kg; g.n++;
        if (first < 0) first = z->day;
        last = z->day;
      }
      g.fit_last = last;
      double den = g.n * sxx - sx * sx;
      if (g.n < P.growth_min_points) g.reason = "pocos pesajes válidos en la ventana de ajuste (" + std::to_string(g.n) + " de " + std::to_string(P.growth_min_points) + ")";
      else if (last - first < P.growth_min_span_days) g.reason = "el ajuste abarca " + std::to_string(last - first) + " d (mínimo " + std::to_string(P.growth_min_span_days) + ")";
      else if (Ld - last > P.growth_max_extrap_days) g.reason = "el último pesaje del ajuste está a " + std::to_string(Ld - last) + " d (máximo " + std::to_string(P.growth_max_extrap_days) + "): no se extrapola";
      else if (!(den > 0)) g.reason = "ajuste degenerado";
      else {
        g.evaluated = true;
        g.raw_slope_kg_day = (g.n * sxy - sx * sy) / den;
        g.slope_kg_day = g.raw_slope_kg_day;
        g.intercept_kg = (sy - g.slope_kg_day * sx) / g.n;
        if (g.slope_kg_day < 0) { g.slope_clamped = true; g.slope_kg_day = 0; g.intercept_kg = sy / g.n; }
        double ss = 0;
        for (const WeightPoint* z : valid) {
          if (z->day < g.fit_from || z->day > g.fit_to) continue;
          double r = z->kg - (g.intercept_kg + g.slope_kg_day * (double)(z->day - g.fit_to));
          ss += r * r;
        }
        if (g.n > 2) g.resid_sd_kg = std::sqrt(ss / (g.n - 2));
        g.extrap_days = (int)(Ld - last);
        // desvío de los pesajes válidos posteriores al ajuste
        for (auto& p : pts) {
          if (p.status != "VALIDO" || p.day <= g.fit_to || p.day > Ld) continue;
          p.trend_kg = g.intercept_kg + g.slope_kg_day * (double)(p.day - g.fit_to);
          if (p.trend_kg > 0) p.trend_dev_pct = 100.0 * (p.kg - p.trend_kg) / p.trend_kg;
        }
        const WeightPoint& L = *valid.back();
        g.expected_kg = L.trend_kg; g.dev_pct = L.trend_dev_pct;
        int dir = g.dev_pct <= -P.warn_pct ? -1 : g.dev_pct >= P.warn_pct ? 1 : 0;
        int run = 0; bool all_high = true; long from = Ld, next_day = Ld;
        if (dir != 0) {
          for (size_t k = valid.size(); k-- > 0;) {
            const WeightPoint& z = *valid[k];
            if (z.day <= g.fit_to || !std::isfinite(z.trend_dev_pct) || next_day - z.day > P.max_gap_days) break;
            if (dir < 0 ? !(z.trend_dev_pct <= -P.warn_pct) : !(z.trend_dev_pct >= P.warn_pct)) break;
            if (run < P.persist_mornings && std::fabs(z.trend_dev_pct) < P.high_pct) all_high = false;
            run++; from = z.day; next_day = z.day;
          }
        }
        g.run = run;
        g.grade = "NORMAL";
        if (dir != 0 && run >= P.persist_mornings) {
          g.direction = dir < 0 ? "BAJA" : "SUBE";
          g.run_from = from;
          g.grade = all_high ? "ALTO" : "AVISO";
          snprintf(b, sizeof(b), "potro de %d años: peso %s de su tendencia de crecimiento en un %.1f %% (%.0f kg frente a %.0f kg esperados, "
                   "tendencia %+.2f kg/semana) durante %d mañanas seguidas desde el %s; %s, sin calibrar: no cambia el estado del caballo",
                   g.age_years, dir < 0 ? "por debajo" : "por encima", std::fabs(g.dev_pct), L.kg, g.expected_kg, 7 * g.slope_kg_day, run,
                   training_day_text(from).c_str(), all_high ? "grado ALTO" : "grado AVISO");
          w.marks.push_back({Ld, "SO3", dir < 0 ? "AVISO" : "INFO", b, EV_SO3});
        } else if (dir != 0) {
          snprintf(b, sizeof(b), "último pesaje válido %+.1f %% frente a la tendencia de crecimiento (%d de %d mañanas seguidas): aún no es persistente; sin calibrar",
                   g.dev_pct, run, P.persist_mornings);
          w.marks.push_back({Ld, "SO3", "INFO", b, EV_SO3});
        }
        if (g.slope_clamped)
          w.notes.push_back("SO3: el peso ya bajaba en la ventana de ajuste (" + num(7 * g.raw_slope_kg_day, 2) +
                            " kg/semana): se toma como esperado un peso estable, no la pérdida");
      }
    }
  }
  // PE4: error típico propio del peso con pares de pesajes válidos consecutivos
  {
    WeightTypicalError& T = w.te;
    if (!P.te_enabled) T.reason = "PE4 desactivado por opción";
    else {
      std::vector<double> d, m;
      for (size_t k = 1; k < valid.size(); k++) {
        const WeightPoint& a0 = *valid[k - 1];
        const WeightPoint& a1 = *valid[k];
        if (at - a0.day > P.te_window_days || a1.day - a0.day < 1 || a1.day - a0.day > P.te_max_pair_gap_days) continue;
        d.push_back(a1.kg - a0.kg); m.push_back(0.5 * (a0.kg + a1.kg));
        if (T.from < 0) T.from = a0.day;
        T.to = a1.day;
      }
      T.pairs = (int)d.size();
      if (T.pairs < P.te_min_pairs) {
        T.reason = "pocos pares de pesajes válidos separados ≤ " + std::to_string(P.te_max_pair_gap_days) + " d en los últimos " +
                   std::to_string(P.te_window_days) + " d (" + std::to_string(T.pairs) + " de " + std::to_string(P.te_min_pairs) + ")";
      } else {
        double sd = 0, sm = 0, mk = 0;
        for (double x : d) sd += x;
        for (double x : m) mk += x;
        T.mean_diff_kg = sd / T.pairs; T.mean_kg = mk / T.pairs;
        for (double x : d) sm += (x - T.mean_diff_kg) * (x - T.mean_diff_kg);
        T.sd_diff_kg = std::sqrt(sm / (T.pairs - 1));
        T.te_kg = T.sd_diff_kg / std::sqrt(2.0);
        if (T.mean_kg > 0) {
          T.evaluated = true;
          T.te_pct = 100.0 * T.te_kg / T.mean_kg;
          T.mdc_pct = P.te_z * std::sqrt(2.0) * T.te_pct;
          T.warn_in_noise = P.warn_pct < T.mdc_pct ? 1 : 0;
          if (T.warn_in_noise == 1) {
            snprintf(b, sizeof(b), "el aviso de PE2 (%.1f %%) queda dentro del ruido propio del peso: error típico %.2f %% (%.1f kg), cambio mínimo "
                     "detectable %.1f %% con %d pares; mejorar la rutina de pesaje (misma hora, antes del pienso y del agua); sin calibrar",
                     P.warn_pct, T.te_pct, T.te_kg, T.mdc_pct, T.pairs);
            w.marks.push_back({T.to, "PE4", "INFO", b, EV_PE4});
          }
        } else T.reason = "pesos no válidos";
      }
    }
  }
  const bool down = w.direction == "BAJA" || w.growth.direction == "BAJA";
  // SO1: coincidencia con A9
  if (a9 && down) {
    w.so1 = true;
    w.marks.push_back({w.last_day, "SO1", "AVISO",
                       w.direction == "BAJA" ? "dos señales coinciden: pérdida de forma (A9) y bajada de peso persistente (PE2); revisar carga, descanso y "
                       "alimentación con el veterinario; sin calibrar, no cambia el estado ni es un diagnóstico" :
                       "dos señales coinciden: pérdida de forma (A9) y peso por debajo de su tendencia de crecimiento (SO3); revisar carga, descanso y "
                       "alimentación con el veterinario; sin calibrar, no cambia el estado ni es un diagnóstico", EV_SO1});
  }
  if (no_moment > 0)
    w.notes.push_back(std::to_string(no_moment) + " pesos de la ficha de campo sin momento del pesaje: no se usan para el desvío "
                      "(anotar pesos.caballo_momento = MATINAL_AYUNAS si se pesó por la mañana en ayunas)");
  for (const auto& p : pts) if (at - p.day <= P.series_days) w.series.push_back(p);
  return w;
}

std::string training_body_weight_json(const BodyWeightStatus& w, const TrainingConfig& c) {
  const auto& P = c.bw;
  std::ostringstream o;
  o << "{\"reglas\":[\"PE1\",\"PE2\",\"PE3\",\"PE4\",\"SO1\",\"SO3\"],\"disponible\":" << (w.available ? "true" : "false")
    << ",\"activa\":" << (P.enabled ? "true" : "false") << ",\"nivel\":\"INFO\",\"validado\":false,\"cambia_estado\":false,\"motivo\":" << q(w.reason)
    << ",\"parametros\":{\"dias_referencia\":" << P.ref_days << ",\"min_pesajes_referencia\":" << P.min_ref
    << ",\"aviso_pct\":" << num(P.warn_pct) << ",\"alto_pct\":" << num(P.high_pct) << ",\"mananas_persistencia\":" << P.persist_mornings
    << ",\"max_dias_entre_pesajes\":" << P.max_gap_days << ",\"horas_min_tras_rapido\":" << num(P.min_hours_after_fast)
    << ",\"hora_pesaje_supuesta_utc\":" << q(hhmm(P.assumed_weigh_minute_utc)) << ",\"hora_sesion_supuesta_utc\":" << q(hhmm(P.assumed_session_minute_utc))
    << ",\"dias_gracia_transporte\":" << P.transport_grace_days << ",\"perdida_transporte_pct_h\":" << num(P.transport_loss_pct_h)
    << ",\"dias_marcas\":" << P.marks_days << ",\"dias_serie\":" << P.series_days
    << ",\"crecimiento\":" << (P.growth_enabled ? "true" : "false") << ",\"crecimiento_edad_max_anos\":" << P.growth_max_age
    << ",\"crecimiento_dias_ajuste\":" << P.growth_fit_days << ",\"crecimiento_dias_hueco\":" << P.growth_gap_days
    << ",\"crecimiento_min_pesajes\":" << P.growth_min_points << ",\"crecimiento_min_dias\":" << P.growth_min_span_days
    << ",\"crecimiento_max_extrapolacion_dias\":" << P.growth_max_extrap_days
    << ",\"etiquetas\":{\"dias_referencia\":\"I\",\"min_pesajes_referencia\":\"I\",\"aviso_pct\":\"I\",\"alto_pct\":\"I\","
       "\"mananas_persistencia\":\"I\",\"max_dias_entre_pesajes\":\"I\",\"horas_min_tras_rapido\":\"E-r/I-raza/I\",\"hora_supuesta\":\"I\","
       "\"dias_gracia_transporte\":\"E/I\",\"perdida_transporte_pct_h\":\"E\",\"coincidencia_so1\":\"E-r/I-raza/I\","
       "\"crecimiento_edad_max_anos\":\"E/I\",\"crecimiento_dias_ajuste\":\"I\",\"crecimiento_dias_hueco\":\"I\",\"crecimiento_min_pesajes\":\"I\","
       "\"crecimiento_min_dias\":\"I\",\"crecimiento_max_extrapolacion_dias\":\"I\",\"recorte_pendiente_negativa\":\"I\"}}";
  o << ",\"referencia_kg\":" << num(w.ref_kg, 1) << ",\"referencia_n\":" << w.ref_n << ",\"ultimo\":";
  if (w.last_day < 0) o << "null";
  else o << "{\"fecha\":" << q(training_day_text(w.last_day)) << ",\"kg\":" << num(w.last_kg, 1) << ",\"desvio_pct\":" << num(w.last_dev_pct, 2) << "}";
  o << ",\"grado\":" << q(w.grade) << ",\"persistencia\":{\"direccion\":" << q(w.direction) << ",\"mananas\":" << w.run
    << ",\"desde\":" << (w.run_from < 0 ? std::string("null") : q(training_day_text(w.run_from))) << "}"
    << ",\"coincide_a9\":" << (w.so1 ? "true" : "false");
  {
    const WeightGrowth& g = w.growth;
    o << ",\"crecimiento\":{\"regla\":\"SO3\",\"aplica\":" << (g.applies ? "true" : "false") << ",\"evaluado\":" << (g.evaluated ? "true" : "false")
      << ",\"validado\":false,\"edad_anos\":" << (g.age_years < 0 ? std::string("null") : std::to_string(g.age_years)) << ",\"edad_origen\":" << q(g.age_origin)
      << ",\"motivo\":" << q(g.reason)
      << ",\"ajuste\":" << (g.fit_to < 0 ? std::string("null") : "{\"desde\":" + q(training_day_text(g.fit_from)) + ",\"hasta\":" + q(training_day_text(g.fit_to)) +
                              ",\"pesajes\":" + std::to_string(g.n) + ",\"ultimo_pesaje\":" + (g.fit_last < 0 ? std::string("null") : q(training_day_text(g.fit_last))) + "}")
      << ",\"pendiente_kg_semana\":" << num(7 * g.slope_kg_day, 3) << ",\"pendiente_ajuste_kg_semana\":" << num(7 * g.raw_slope_kg_day, 3)
      << ",\"pendiente_recortada\":" << (g.slope_clamped ? "true" : "false") << ",\"dispersion_kg\":" << num(g.resid_sd_kg, 2)
      << ",\"dias_extrapolados\":" << (g.evaluated ? std::to_string(g.extrap_days) : std::string("null"))
      << ",\"esperado_kg\":" << num(g.expected_kg, 1) << ",\"desvio_pct\":" << num(g.dev_pct, 2) << ",\"grado\":" << q(g.grade)
      << ",\"persistencia\":{\"direccion\":" << q(g.direction) << ",\"mananas\":" << g.run
      << ",\"desde\":" << (g.run_from < 0 ? std::string("null") : q(training_day_text(g.run_from))) << "},\"evidencia\":" << q(EV_SO3) << "}";
  }
  {
    const WeightTypicalError& T = w.te;
    o << ",\"error_tipico\":{\"regla\":\"PE4\",\"activo\":" << (P.te_enabled ? "true" : "false") << ",\"evaluado\":" << (T.evaluated ? "true" : "false")
      << ",\"validado\":false,\"nivel\":\"INFO\",\"cambia_estado\":false,\"motivo\":" << q(T.reason) << ",\"pares\":" << T.pairs
      << ",\"desde\":" << (T.from < 0 ? std::string("null") : q(training_day_text(T.from))) << ",\"hasta\":" << (T.to < 0 ? std::string("null") : q(training_day_text(T.to)))
      << ",\"media_kg\":" << num(T.mean_kg, 1) << ",\"diferencia_media_kg\":" << num(T.mean_diff_kg, 2) << ",\"de_diferencias_kg\":" << num(T.sd_diff_kg, 2)
      << ",\"te_kg\":" << num(T.te_kg, 2) << ",\"te_pct\":" << num(T.te_pct, 3) << ",\"cambio_minimo_detectable_pct\":" << num(T.mdc_pct, 2)
      << ",\"aviso_pct\":" << num(P.warn_pct) << ",\"aviso_dentro_del_ruido\":" << (T.warn_in_noise < 0 ? "null" : T.warn_in_noise ? "true" : "false")
      << ",\"parametros\":{\"dias_ventana\":" << P.te_window_days << ",\"max_dias_par\":" << P.te_max_pair_gap_days << ",\"min_pares\":" << P.te_min_pairs
      << ",\"z\":" << num(P.te_z) << "},\"etiquetas\":{\"metodo_te\":\"E\",\"z\":\"E\",\"dias_ventana\":\"I\",\"max_dias_par\":\"I\",\"min_pares\":\"I\"}"
      << ",\"evidencia\":" << q(EV_PE4) << "}";
  }
  o << ",\"pesajes_validos\":" << w.valid << ",\"pesajes_excluidos\":" << w.excluded
    << ",\"serie\":[";
  for (size_t i = 0; i < w.series.size(); i++) {
    const WeightPoint& p = w.series[i];
    o << (i ? "," : "") << "{\"fecha\":" << q(training_day_text(p.day)) << ",\"hora_utc\":" << q(hhmm(p.minute_utc)) << ",\"kg\":" << num(p.kg, 1)
      << ",\"origen\":" << q(p.origin) << ",\"sesion\":" << q(p.session_id) << ",\"estado\":" << q(p.status)
      << ",\"referencia_kg\":" << num(p.ref_kg, 1) << ",\"referencia_n\":" << p.ref_n << ",\"desvio_pct\":" << num(p.dev_pct, 2)
      << ",\"tendencia_kg\":" << num(p.trend_kg, 1) << ",\"desvio_tendencia_pct\":" << num(p.trend_dev_pct, 2) << "}";
  }
  o << "],\"transportes\":[";
  for (size_t i = 0; i < w.transports.size(); i++) {
    const WeightTransport& t = w.transports[i];
    o << (i ? "," : "") << "{\"fecha\":" << q(training_day_text(t.day)) << ",\"horas\":" << num(t.hours, 1)
      << ",\"perdida_esperada_pct\":" << num(t.expected_pct, 2) << ",\"perdida_esperada_kg\":" << num(t.expected_kg, 1)
      << ",\"primer_pesaje\":" << (t.first_day < 0 ? std::string("null") : q(training_day_text(t.first_day)))
      << ",\"primer_pesaje_desvio_pct\":" << num(t.first_dev_pct, 2) << "}";
  }
  o << "],\"marcas\":[";
  for (size_t i = 0; i < w.marks.size(); i++)
    o << (i ? "," : "") << "{\"fecha\":" << q(training_day_text(w.marks[i].day)) << ",\"regla\":" << q(w.marks[i].rule)
      << ",\"nivel\":" << q(w.marks[i].level) << ",\"texto\":" << q(w.marks[i].text) << ",\"evidencia\":" << q(w.marks[i].evidence) << "}";
  o << "],\"notas\":[";
  for (size_t i = 0; i < w.notes.size(); i++) o << (i ? "," : "") << q(w.notes[i]);
  o << "],\"nota\":\"peso corporal sin calibrar: los avisos son informativos, no suben el estado del caballo ni son un diagnóstico\"}";
  return o.str();
}

}  // namespace avoeq
