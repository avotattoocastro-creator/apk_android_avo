// AVO Race Profile 1.0.0 — ver include/avo_eq/race_profile.h.
#include "avo_eq/race_profile.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <sstream>
#include <vector>
#include "avo_eq/types.h"

namespace avoeq {

namespace {

const double NaN = std::nan("");
bool ok(double v) { return std::isfinite(v); }
double clamp01(double v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

// ------------------------------------------------------------------ texto y JSON
std::string q(const std::string& s) { return "\"" + json::escape(s) + "\""; }
std::string num(double v, int dec = 3) {
  if (!ok(v)) return "null";
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", dec, v);
  std::string s(b);
  if (s.find('.') != std::string::npos) {
    while (!s.empty() && s.back() == '0') s.pop_back();
    if (!s.empty() && s.back() == '.') s.pop_back();
  }
  return s == "-0" ? "0" : s;
}
// 7.25 → "7,3" (texto para personas, coma decimal).
std::string es(double v, int dec = 1) {
  if (!ok(v)) return "—";
  char b[48];
  std::snprintf(b, sizeof b, "%.*f", dec, v);
  std::string s(b);
  for (char& ch : s) if (ch == '.') ch = ',';
  return s;
}
std::string plural(int n, const char* one, const char* many) { return std::to_string(n) + " " + (n == 1 ? one : many); }

// "AAAA-MM-DD…" → días desde 1970-01-01 (calendario civil); NaN si no se puede leer.
double day_number(const std::string& s) {
  int y = 0, m = 0, d = 0;
  if (s.size() < 10 || std::sscanf(s.c_str(), "%4d-%2d-%2d", &y, &m, &d) != 3 || m < 1 || m > 12 || d < 1 || d > 31) return NaN;
  y -= m <= 2;
  const int era = (y >= 0 ? y : y - 399) / 400;
  const unsigned yoe = (unsigned)(y - era * 400);
  const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return (double)era * 146097 + (double)doe - 719468;
}

double median(std::vector<double> v) {
  v.erase(std::remove_if(v.begin(), v.end(), [](double x) { return !ok(x); }), v.end());
  if (v.empty()) return NaN;
  std::sort(v.begin(), v.end());
  size_t n = v.size();
  return n % 2 ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
}

// ------------------------------------------------------------------ datos de entrada
struct Sector { double from = NaN, to = NaN, cum = NaN, sec = NaN; int pos = 0; };
struct Runner {
  bool ours = false;
  int place = 0, draw = 0;
  double time = NaN, last600 = NaN, metres_vs_winner = NaN;
  std::string name, jockey;
  std::vector<Sector> sectors;
};
struct RaceIn {
  std::string id, date, hippodrome, name, category, going;
  double day = NaN, distance = NaN;
  int field = 0;
  std::vector<Runner> runners;
  int ours = -1;
};
struct Training { double day = NaN, km = NaN, vmax = NaN, best200 = NaN; };

Runner read_runner(const json::Value& r) {
  Runner o;
  o.ours = r["nuestro"].boolean(false);
  o.place = (int)r["puesto"].num(0);
  o.draw = (int)r["cuerda"].num(0);
  o.time = r["tiempo_s"].num(NaN);
  o.last600 = r["ultimos_600_s"].num(NaN);
  o.metres_vs_winner = r["metros_vs_ganador"].num(NaN);
  o.name = r["nombre"].str();
  o.jockey = r["jockey"].str();
  const json::Value& ss = r["sectores"];
  for (const json::Value& s : ss.a) {
    Sector x;
    x.from = s["desde_m"].num(NaN);
    x.to = s["hasta_m"].num(NaN);
    x.cum = s["acumulado_s"].num(NaN);
    x.sec = s["sector_s"].num(NaN);
    x.pos = (int)s["posicion"].num(0);
    if (ok(x.to)) o.sectors.push_back(x);
  }
  std::sort(o.sectors.begin(), o.sectors.end(), [](const Sector& a, const Sector& b) { return a.to < b.to; });
  return o;
}

// Tiempo acumulado de un corredor al llegar a `m` metros desde la salida (solo en un límite de sector).
double cum_at(const Runner& r, double m) {
  for (const Sector& s : r.sectors) if (ok(s.to) && std::fabs(s.to - m) < 1.0 && ok(s.cum)) return s.cum;
  if (!r.sectors.empty() && ok(r.sectors.back().to) && std::fabs(r.sectors.back().to - m) < 1.0 && ok(r.time)) return r.time;
  return NaN;
}
int pos_at(const Runner& r, double m) {
  for (const Sector& s : r.sectors) if (ok(s.to) && std::fabs(s.to - m) < 1.0 && s.pos > 0) return s.pos;
  return 0;
}

// ------------------------------------------------------------------ resultado por carrera
struct RaceOut {
  const RaceIn* in = nullptr;
  double grade = NaN, p_place = NaN, p_margin = NaN, p_finish = NaN;
  double gap_s = NaN, last600 = NaN, field_last600 = NaN, finish_rel = NaN;
  double pace_ratio = NaN, lead_v_early = NaN, lead_v_last = NaN;
  std::string pace = "SIN_DATO";
  double early_rel = NaN;
  std::string style = "SIN_DATO";
  int pos_at_600 = 0, gained_last600 = 0;
  bool has_gained = false;
  std::string going_group = "SIN_DATO", distance_group = "SIN_DATO", draw_group = "SIN_DATO", field_group = "SIN_DATO";
  std::string rest_group = "SIN_DATO", prep_group = "SIN_DATO";
  double rest_days = NaN, days_fast = NaN, days_training = NaN, km14 = NaN, best200_30 = NaN;
  int fast30 = 0, trainings30 = 0;
  std::vector<std::pair<double, int>> path;   // (metros hasta la meta al final del sector, posición)
};

std::string going_group(const std::string& g) {
  if (g == "TRES_LEGER" || g == "LEGER" || g == "BON_LEGER") return "FIRME";
  if (g == "BON" || g == "BON_SOUPLE") return "BUENO";
  if (g == "SOUPLE" || g == "TRES_SOUPLE") return "BLANDO";
  if (g == "COLLANT" || g == "LOURD" || g == "TRES_LOURD") return "PESADO";
  return "SIN_DATO";
}

std::string grade_text(double g) {
  if (!ok(g)) return "Sin nota";
  if (g >= 8.5) return "Excelente";
  if (g >= 7.0) return "Buena";
  if (g >= 5.0) return "Correcta";
  if (g >= 3.0) return "Floja";
  return "Mala";
}

void analyse_race(const RaceIn& r, const RaceProfileConfig& c, const std::vector<Training>& tr, double prev_day,
                  RaceOut* o) {
  o->in = &r;
  if (r.ours < 0) return;
  const Runner& us = r.runners[(size_t)r.ours];
  const int field = r.field > 0 ? r.field : (int)r.runners.size();

  // ---- nota
  if (us.place > 0) o->p_place = field > 1 ? clamp01(1.0 - double(us.place - 1) / double(field - 1)) : 1.0;
  double win_time = NaN;
  for (const Runner& x : r.runners) if (x.place == 1 && ok(x.time)) win_time = x.time;
  if (!ok(win_time)) for (const Runner& x : r.runners) if (ok(x.time) && (!ok(win_time) || x.time < win_time)) win_time = x.time;
  if (us.place == 1) o->gap_s = 0;
  else if (ok(us.time) && ok(win_time)) o->gap_s = std::max(0.0, us.time - win_time);
  else if (ok(us.metres_vs_winner) && ok(us.time) && us.time > 0 && ok(r.distance)) {
    o->gap_s = std::max(0.0, us.metres_vs_winner / (r.distance / us.time));   // metros de más a su velocidad media
  }
  if (ok(o->gap_s)) o->p_margin = std::exp(-o->gap_s / c.margin_tau_s);
  std::vector<double> l6;
  for (const Runner& x : r.runners) l6.push_back(x.last600);
  o->field_last600 = median(l6);
  o->last600 = us.last600;
  if (ok(o->last600) && ok(o->field_last600) && o->field_last600 > 0) {
    o->finish_rel = (o->field_last600 - o->last600) / o->field_last600;     // + = más rápido que la mediana
    o->p_finish = clamp01(0.5 + o->finish_rel / c.finish_span);
  }
  if (ok(o->p_place)) {
    double ws = 0, s = 0;
    if (ok(o->p_place)) { s += c.w_place * o->p_place; ws += c.w_place; }
    if (ok(o->p_margin)) { s += c.w_margin * o->p_margin; ws += c.w_margin; }
    if (ok(o->p_finish)) { s += c.w_finish * o->p_finish; ws += c.w_finish; }
    if (ws > 0) o->grade = std::round((1.0 + 9.0 * s / ws) * 10.0) / 10.0;
  }

  // ---- ritmo (cabeza del grupo en cada punto)
  if (ok(r.distance) && r.distance > 800) {
    const double m600 = r.distance - 600;
    double t600 = NaN, tend = NaN;
    for (const Runner& x : r.runners) {
      double a = cum_at(x, m600), b = cum_at(x, r.distance);
      if (!ok(b)) b = x.time;
      if (ok(a) && (!ok(t600) || a < t600)) t600 = a;
      if (ok(b) && (!ok(tend) || b < tend)) tend = b;
    }
    if (ok(t600) && ok(tend) && t600 > 0 && tend > t600) {
      o->lead_v_early = m600 / t600;
      o->lead_v_last = 600.0 / (tend - t600);
      o->pace_ratio = o->lead_v_last / o->lead_v_early;
      o->pace = o->pace_ratio >= c.pace_slow ? "LENTO" : (o->pace_ratio <= c.pace_fast ? "RAPIDO" : "NORMAL");
    }
    // ---- colocación y remontada
    std::vector<double> rel;
    for (const Sector& s : us.sectors) {
      if (s.pos > 0 && ok(s.to) && s.to <= 0.5 * r.distance + 1 && field > 1) rel.push_back(double(s.pos - 1) / double(field - 1));
      if (s.pos > 0 && ok(s.to)) o->path.push_back({std::max(0.0, r.distance - s.to), s.pos});
    }
    if (!rel.empty()) {
      double m = 0;
      for (double v : rel) m += v;
      o->early_rel = m / rel.size();
      o->style = o->early_rel <= c.style_lead ? "EN_PUNTA" : o->early_rel <= c.style_near ? "CERCA" : o->early_rel <= c.style_mid ? "MEDIO" : "ATRAS";
    }
    o->pos_at_600 = pos_at(us, m600);
    if (o->pos_at_600 > 0 && us.place > 0) { o->gained_last600 = o->pos_at_600 - us.place; o->has_gained = true; }
  }

  // ---- grupos de condiciones
  o->going_group = going_group(r.going);
  if (ok(r.distance)) {
    o->distance_group = r.distance <= 1400 ? "SPRINT" : r.distance <= 1900 ? "MILLA" : r.distance <= 2400 ? "MEDIA" : "FONDO";
  }
  if (us.draw > 0 && field > 1) {
    double qd = double(us.draw) / double(field);
    o->draw_group = qd <= 1.0 / 3 ? "INTERIOR" : qd <= 2.0 / 3 ? "CENTRO" : "EXTERIOR";
  }
  if (field > 0) o->field_group = field <= 8 ? "PEQUENO" : field <= 13 ? "MEDIO" : "GRANDE";
  if (ok(prev_day) && ok(r.day)) {
    o->rest_days = r.day - prev_day;
    o->rest_group = o->rest_days <= 20 ? "CORTO" : o->rest_days <= 45 ? "NORMAL" : "LARGO";
  }

  // ---- preparación (entrenamientos ANTES del día de la carrera)
  if (ok(r.day)) {
    double km = 0;
    bool any60 = false;
    for (const Training& t : tr) {
      if (!ok(t.day) || t.day >= r.day) continue;
      double ago = r.day - t.day;
      if (ago <= 60) any60 = true;
      if (!ok(o->days_training) || ago < o->days_training) o->days_training = ago;
      bool fast = ok(t.vmax) && t.vmax >= c.fast_work_kmh;
      if (fast && (!ok(o->days_fast) || ago < o->days_fast)) o->days_fast = ago;
      if (ago <= 14 && ok(t.km)) km += t.km;
      if (ago <= 30) {
        o->trainings30++;
        if (fast) o->fast30++;
        if (ok(t.best200) && t.best200 > 0 && (!ok(o->best200_30) || t.best200 < o->best200_30)) o->best200_30 = t.best200;
      }
    }
    if (any60) {
      o->km14 = km;
      o->prep_group = !ok(o->days_fast) || o->days_fast > 14 ? "SIN_RAPIDO_14D" : o->days_fast <= 7 ? "RAPIDO_7D" : "RAPIDO_8_14D";
    }
  }
}

// ------------------------------------------------------------------ factores del perfil
struct FactorDef { const char* key; const char* title; std::string RaceOut::*field; };

std::string label_of(const std::string& factor, const std::string& g) {
  static const std::map<std::string, std::string> L = {
    {"terreno|FIRME", "Firme (ligero)"}, {"terreno|BUENO", "Bueno"}, {"terreno|BLANDO", "Blando"}, {"terreno|PESADO", "Pesado"},
    {"ritmo|RAPIDO", "Carrera rápida"}, {"ritmo|NORMAL", "Ritmo normal"}, {"ritmo|LENTO", "Carrera lenta (final rápido)"},
    {"colocacion|EN_PUNTA", "En punta"}, {"colocacion|CERCA", "Cerca de cabeza"}, {"colocacion|MEDIO", "En medio del grupo"},
    {"colocacion|ATRAS", "Esperando atrás"},
    {"distancia|SPRINT", "Velocidad (≤ 1400 m)"}, {"distancia|MILLA", "Milla (1401–1900 m)"},
    {"distancia|MEDIA", "Media distancia (1901–2400 m)"}, {"distancia|FONDO", "Fondo (> 2400 m)"},
    {"cuerda|INTERIOR", "Cuerda interior"}, {"cuerda|CENTRO", "Cuerda centro"}, {"cuerda|EXTERIOR", "Cuerda exterior"},
    {"campo|PEQUENO", "Campo pequeño (≤ 8)"}, {"campo|MEDIO", "Campo medio (9–13)"}, {"campo|GRANDE", "Campo grande (≥ 14)"},
    {"descanso|CORTO", "≤ 3 semanas desde la anterior"}, {"descanso|NORMAL", "3–6 semanas"}, {"descanso|LARGO", "> 6 semanas"},
    {"preparacion|RAPIDO_7D", "Trabajo rápido ≤ 7 días antes"}, {"preparacion|RAPIDO_8_14D", "Trabajo rápido 8–14 días antes"},
    {"preparacion|SIN_RAPIDO_14D", "Sin trabajo rápido en 14 días"},
  };
  auto it = L.find(factor + "|" + g);
  return it != L.end() ? it->second : g;
}

struct Group { std::string key, label; std::vector<const RaceOut*> races; double mean = NaN, best = NaN; };

std::string confidence(size_t a, size_t b) {
  size_t m = std::min(a, b);
  return m >= 4 ? "ALTA" : m >= 2 ? "MEDIA" : "BAJA";
}

}  // namespace

void race_profile_options(const json::Value& opt, RaceProfileConfig* c) {
  if (opt.type != json::Value::OBJ) return;
  const json::Value& w = opt["pesos"];
  if (w.type == json::Value::OBJ) {
    double a = w["puesto"].num(c->w_place), b = w["margen"].num(c->w_margin), f = w["final"].num(c->w_finish);
    if (a >= 0 && b >= 0 && f >= 0 && a + b + f > 0) { c->w_place = a; c->w_margin = b; c->w_finish = f; }
  }
  auto pos = [&](const char* k, double* v) { double x = opt[k].num(NaN); if (ok(x) && x > 0) *v = x; };
  pos("margen_tau_s", &c->margin_tau_s);
  pos("final_rango", &c->finish_span);
  pos("ritmo_lento", &c->pace_slow);
  pos("ritmo_rapido", &c->pace_fast);
  pos("umbral_rapido_kmh", &c->fast_work_kmh);
  pos("diferencia_nota", &c->grade_gap);
}

bool race_profile(const json::Value& in, const RaceProfileConfig& c, std::string* out, std::string* err) {
  if (in.type != json::Value::OBJ) { if (err) *err = "entrada no válida"; return false; }
  std::vector<RaceIn> races;
  std::vector<std::string> warnings;
  for (const json::Value& j : in["carreras"].a) {
    RaceIn r;
    r.id = j["id"].str();
    r.date = j["fecha"].str();
    r.day = day_number(r.date);
    r.hippodrome = j["hipodromo"].str();
    r.name = j["nombre"].str();
    r.category = j["categoria"].str();
    r.going = j["terreno"].str();
    r.distance = j["distancia_m"].num(NaN);
    r.field = (int)j["participantes"].num(0);
    for (const json::Value& x : j["corredores"].a) r.runners.push_back(read_runner(x));
    for (size_t i = 0; i < r.runners.size(); i++) if (r.runners[i].ours) { r.ours = (int)i; break; }
    if (r.field <= 0) r.field = (int)r.runners.size();
    if (r.ours < 0) warnings.push_back("Carrera " + (r.name.empty() ? r.id : r.name) + ": no se sabe cuál es el caballo; sin nota");
    races.push_back(r);
  }
  std::vector<Training> tr;
  for (const json::Value& j : in["entrenamientos"].a) {
    Training t;
    t.day = day_number(j["fecha_utc"].str());
    t.km = j["distancia_km"].num(NaN);
    t.vmax = j["vmax_kmh"].num(NaN);
    t.best200 = j["mejor_200_s"].num(NaN);
    if (ok(t.day)) tr.push_back(t);
  }
  // orden cronológico (las que no tienen fecha, al final)
  std::stable_sort(races.begin(), races.end(), [](const RaceIn& a, const RaceIn& b) {
    if (ok(a.day) != ok(b.day)) return ok(a.day);
    return ok(a.day) && a.day < b.day;
  });
  std::vector<RaceOut> outs(races.size());
  double prev = NaN;
  for (size_t i = 0; i < races.size(); i++) {
    analyse_race(races[i], c, tr, prev, &outs[i]);
    if (ok(races[i].day)) prev = races[i].day;
  }

  // ---- factores
  static const FactorDef F[] = {
    {"terreno", "Estado de la pista", &RaceOut::going_group},
    {"ritmo", "Ritmo de la carrera", &RaceOut::pace},
    {"colocacion", "Colocación en la primera mitad", &RaceOut::style},
    {"distancia", "Distancia", &RaceOut::distance_group},
    {"cuerda", "Cuerda (salida)", &RaceOut::draw_group},
    {"campo", "Número de participantes", &RaceOut::field_group},
    {"descanso", "Descanso desde la carrera anterior", &RaceOut::rest_group},
    {"preparacion", "Preparación (entrenamientos)", &RaceOut::prep_group},
  };
  std::vector<std::string> conclusions_strong, conclusions_weak;
  std::ostringstream fj;
  fj << "[";
  bool firstF = true;
  for (const FactorDef& f : F) {
    std::map<std::string, Group> gm;
    int without = 0;
    for (const RaceOut& o : outs) {
      const std::string& g = o.*(f.field);
      if (!ok(o.grade)) continue;
      if (g == "SIN_DATO") { without++; continue; }
      Group& G = gm[g];
      G.key = g;
      G.label = label_of(f.key, g);
      G.races.push_back(&o);
    }
    std::vector<Group> gs;
    for (auto& kv : gm) {
      Group G = kv.second;
      double s = 0;
      for (const RaceOut* o : G.races) { s += o->grade; G.best = ok(G.best) ? std::max(G.best, o->grade) : o->grade; }
      G.mean = s / G.races.size();
      gs.push_back(G);
    }
    std::sort(gs.begin(), gs.end(), [](const Group& a, const Group& b) { return a.mean > b.mean; });
    std::string reading, pref = "", conf = "SIN_DATOS";
    if (gs.empty()) {
      reading = without > 0 ? "Sin dato en sus carreras." : "Sin carreras con nota.";
    } else if (gs.size() == 1) {
      reading = "Todas sus carreras con nota: " + gs[0].label + " (" + plural((int)gs[0].races.size(), "carrera", "carreras") +
                ", nota media " + es(gs[0].mean) + "). No se puede comparar todavía.";
    } else {
      const Group& a = gs[0];
      size_t rest_n = 0;
      double rest_s = 0;
      for (size_t i = 1; i < gs.size(); i++) { rest_n += gs[i].races.size(); for (const RaceOut* o : gs[i].races) rest_s += o->grade; }
      const double rest_mean = rest_s / rest_n;
      const Group& b = gs.back();
      if (a.mean - rest_mean >= c.grade_gap) {
        pref = a.key;
        conf = confidence(a.races.size(), rest_n);
        reading = "Mejor con " + a.label + ": nota media " + es(a.mean) + " (" + plural((int)a.races.size(), "carrera", "carreras") +
                  ") frente a " + es(rest_mean) + " en el resto (" + plural((int)rest_n, "carrera", "carreras") + ").";
        if (gs.size() > 2) reading += " Lo peor: " + b.label + " (" + es(b.mean) + ").";
        std::string line = std::string(f.title) + ": " + reading;
        if (conf == "BAJA") conclusions_weak.push_back(line + " Pocas carreras: orientativo.");
        else conclusions_strong.push_back(line);
      } else {
        conf = confidence(a.races.size(), rest_n);
        reading = "Sin diferencia clara: " + a.label + " " + es(a.mean) + " frente a " + es(rest_mean) + " en el resto.";
      }
    }
    if (without > 0 && !gs.empty()) reading += " " + plural(without, "carrera", "carreras") + " sin este dato.";
    fj << (firstF ? "" : ",") << "{\"clave\":" << q(f.key) << ",\"titulo\":" << q(f.title) << ",\"preferencia\":"
       << (pref.empty() ? "null" : q(pref)) << ",\"preferencia_texto\":" << (pref.empty() ? "null" : q(label_of(f.key, pref)))
       << ",\"confianza\":" << q(conf) << ",\"sin_dato\":" << without << ",\"lectura\":" << q(reading) << ",\"grupos\":[";
    for (size_t i = 0; i < gs.size(); i++) {
      fj << (i ? "," : "") << "{\"clave\":" << q(gs[i].key) << ",\"etiqueta\":" << q(gs[i].label) << ",\"carreras\":"
         << gs[i].races.size() << ",\"nota_media\":" << num(gs[i].mean, 2) << ",\"nota_mejor\":" << num(gs[i].best, 1) << ",\"ids\":[";
      for (size_t k = 0; k < gs[i].races.size(); k++) fj << (k ? "," : "") << q(gs[i].races[k]->in->id);
      fj << "]}";
    }
    fj << "]}";
    firstF = false;
  }
  fj << "]";

  // ---- resumen
  std::vector<const RaceOut*> graded;
  for (const RaceOut& o : outs) if (ok(o.grade)) graded.push_back(&o);
  double mean = NaN, last3 = NaN, before = NaN;
  const RaceOut* best = nullptr;
  if (!graded.empty()) {
    double s = 0;
    for (const RaceOut* o : graded) { s += o->grade; if (!best || o->grade > best->grade) best = o; }
    mean = s / graded.size();
    size_t n3 = std::min<size_t>(3, graded.size());
    double s3 = 0;
    for (size_t i = graded.size() - n3; i < graded.size(); i++) s3 += graded[i]->grade;
    last3 = s3 / n3;
    if (graded.size() > n3) {
      double sb = 0;
      for (size_t i = 0; i < graded.size() - n3; i++) sb += graded[i]->grade;
      before = sb / (graded.size() - n3);
    }
  }
  std::string trend = "SIN_DATO";
  if (ok(last3) && ok(before)) trend = last3 - before >= c.grade_gap ? "MEJORA" : (before - last3 >= c.grade_gap ? "EMPEORA" : "ESTABLE");
  std::vector<std::string> conclusions;
  if (graded.empty()) conclusions.push_back("Sin carreras con nota todavía.");
  else {
    std::string head = "Nota media " + es(mean) + " en " + plural((int)graded.size(), "carrera", "carreras");
    if (trend == "MEJORA") head += "; las 3 últimas (" + es(last3) + ") mejoran a las anteriores (" + es(before) + ")";
    else if (trend == "EMPEORA") head += "; las 3 últimas (" + es(last3) + ") bajan respecto a las anteriores (" + es(before) + ")";
    conclusions.push_back(head + ".");
    for (auto& s : conclusions_strong) conclusions.push_back(s);
    for (auto& s : conclusions_weak) conclusions.push_back(s);
    if (conclusions_strong.empty() && conclusions_weak.empty())
      conclusions.push_back("Todavía no hay diferencias claras entre condiciones: hacen falta más carreras en condiciones distintas.");
    if (graded.size() < 4) warnings.push_back("Con menos de 4 carreras el perfil es solo orientativo.");
  }

  // ---- JSON
  std::ostringstream o;
  o << "{\"formato\":\"avo-race-profile\",\"version\":" << q(RACE_PROFILE_VERSION) << ",\"motor\":" << q(ENGINE_VERSION)
    << ",\"caballo\":" << q(in["caballo"].str()) << ",\"validacion\":\"NO VERIFICADO con caballos reales; umbrales de partida\""
    << ",\"metodo\":{\"pesos\":{\"puesto\":" << num(c.w_place) << ",\"margen\":" << num(c.w_margin) << ",\"final\":" << num(c.w_finish)
    << "},\"margen_tau_s\":" << num(c.margin_tau_s) << ",\"final_rango\":" << num(c.finish_span) << ",\"ritmo_lento\":"
    << num(c.pace_slow) << ",\"ritmo_rapido\":" << num(c.pace_fast) << ",\"umbral_rapido_kmh\":" << num(c.fast_work_kmh)
    << ",\"diferencia_nota\":" << num(c.grade_gap) << "}";
  o << ",\"resumen\":{\"carreras\":" << outs.size() << ",\"con_nota\":" << graded.size() << ",\"nota_media\":" << num(mean, 2)
    << ",\"nota_ultimas_3\":" << num(last3, 2) << ",\"nota_anteriores\":" << num(before, 2) << ",\"tendencia\":" << q(trend)
    << ",\"mejor_carrera\":" << (best ? q(best->in->id) : "null") << ",\"conclusiones\":[";
  for (size_t i = 0; i < conclusions.size(); i++) o << (i ? "," : "") << q(conclusions[i]);
  o << "]}";
  o << ",\"carreras\":[";
  for (size_t i = 0; i < outs.size(); i++) {
    const RaceOut& r = outs[i];
    const RaceIn& ri = *r.in;
    const Runner* us = ri.ours >= 0 ? &ri.runners[(size_t)ri.ours] : nullptr;
    o << (i ? "," : "") << "{\"id\":" << q(ri.id) << ",\"fecha\":" << q(ri.date) << ",\"nombre\":" << q(ri.name)
      << ",\"hipodromo\":" << q(ri.hippodrome) << ",\"distancia_m\":" << num(ri.distance, 0) << ",\"participantes\":" << ri.field
      << ",\"puesto\":" << (us && us->place > 0 ? std::to_string(us->place) : "null")
      << ",\"nota\":" << num(r.grade, 1) << ",\"nota_texto\":" << q(grade_text(r.grade))
      << ",\"partes\":{\"puesto\":" << num(r.p_place) << ",\"margen\":" << num(r.p_margin) << ",\"final\":" << num(r.p_finish) << "}"
      << ",\"segundos_al_ganador\":" << num(r.gap_s, 2) << ",\"ultimos_600_s\":" << num(r.last600, 2)
      << ",\"mediana_campo_600_s\":" << num(r.field_last600, 2) << ",\"final_vs_campo\":" << num(r.finish_rel, 4)
      << ",\"ritmo\":" << q(r.pace) << ",\"ritmo_cociente\":" << num(r.pace_ratio, 4)
      << ",\"cabeza_v_inicio_ms\":" << num(r.lead_v_early, 2) << ",\"cabeza_v_final_ms\":" << num(r.lead_v_last, 2)
      << ",\"colocacion\":" << q(r.style) << ",\"colocacion_relativa\":" << num(r.early_rel, 3)
      << ",\"posicion_a_600\":" << (r.pos_at_600 > 0 ? std::to_string(r.pos_at_600) : "null")
      << ",\"remontada_600\":" << (r.has_gained ? std::to_string(r.gained_last600) : "null")
      << ",\"terreno\":" << q(ri.going) << ",\"terreno_grupo\":" << q(r.going_group) << ",\"distancia_grupo\":" << q(r.distance_group)
      << ",\"cuerda\":" << (us && us->draw > 0 ? std::to_string(us->draw) : "null") << ",\"cuerda_grupo\":" << q(r.draw_group)
      << ",\"campo_grupo\":" << q(r.field_group) << ",\"descanso_dias\":" << num(r.rest_days, 0) << ",\"descanso_grupo\":" << q(r.rest_group)
      << ",\"preparacion\":{\"grupo\":" << q(r.prep_group) << ",\"dias_ultimo_entreno\":" << num(r.days_training, 0)
      << ",\"dias_ultimo_rapido\":" << num(r.days_fast, 0) << ",\"km_14d\":" << num(r.km14, 2) << ",\"entrenos_30d\":" << r.trainings30
      << ",\"rapidos_30d\":" << r.fast30 << ",\"mejor_200_30d_s\":" << num(r.best200_30, 2) << "}"
      << ",\"trayectoria\":[";
    for (size_t k = 0; k < r.path.size(); k++)
      o << (k ? "," : "") << "{\"a_meta_m\":" << num(r.path[k].first, 0) << ",\"posicion\":" << r.path[k].second << "}";
    o << "]}";
  }
  o << "],\"factores\":" << fj.str() << ",\"avisos\":[";
  for (size_t i = 0; i < warnings.size(); i++) o << (i ? "," : "") << q(warnings[i]);
  o << "]}";
  *out = o.str();
  return true;
}

}  // namespace avoeq
