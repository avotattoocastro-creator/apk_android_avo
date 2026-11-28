// C API of AVO Race Profile (see avo_eq_c.h and avo_eq/race_profile.h).
#include <cstdlib>
#include <cstring>
#include <string>
#include "avo_eq/avo_eq_c.h"
#include "avo_eq/json.h"
#include "avo_eq/race_profile.h"

namespace {
char* rdup(const std::string& s) {
  char* p = (char*)std::malloc(s.size() + 1);
  if (p) std::memcpy(p, s.c_str(), s.size() + 1);
  return p;
}
int rfail(char** out, int code, const std::string& m) {
  *out = rdup("{\"error\":\"" + avoeq::json::escape(m) + "\",\"codigo\":" + std::to_string(code) + "}");
  return code;
}
}  // namespace

extern "C" {

AVO_EQ_API int avo_eq_race_profile(const char* input_json, const char* options_json, char** json_out) {
  if (!json_out) return 2;
  *json_out = nullptr;
  if (!input_json) return rfail(json_out, 2, "falta la entrada");
  try {
    avoeq::json::Value in, opt;
    std::string err;
    if (!avoeq::json::parse(input_json, &in, &err)) return rfail(json_out, 2, "entrada no válida: " + err);
    if (options_json && *options_json && !avoeq::json::parse(options_json, &opt, &err)) return rfail(json_out, 5, "opciones no válidas: " + err);
    avoeq::RaceProfileConfig c;
    avoeq::race_profile_options(opt, &c);
    std::string out;
    if (!avoeq::race_profile(in, c, &out, &err)) return rfail(json_out, 1, err);
    *json_out = rdup(out);
    return 0;
  } catch (const std::exception& e) { return rfail(json_out, 3, e.what()); }
}

}  // extern "C"
