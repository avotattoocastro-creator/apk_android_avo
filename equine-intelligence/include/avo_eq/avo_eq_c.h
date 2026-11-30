/* AVO Equine Intelligence Engine — C API (stable ABI for Android JNI, Windows P/Invoke and Python ctypes).
 * One implementation of the mathematics for every platform. All strings are UTF-8. */
#ifndef AVO_EQ_C_H
#define AVO_EQ_C_H
#ifdef __cplusplus
extern "C" {
#endif

#if defined(AVO_EQ_STATIC)
#  define AVO_EQ_API
#elif defined(_WIN32)
#  if defined(AVO_EQ_BUILD_DLL)
#    define AVO_EQ_API __declspec(dllexport)
#  else
#    define AVO_EQ_API __declspec(dllimport)
#  endif
#else
#  define AVO_EQ_API __attribute__((visibility("default")))
#endif

/* Engine version, e.g. "1.0.0-dev1". Static string, do not free. */
AVO_EQ_API const char* avo_eq_version(void);

/* Analyses one session made of n RAW segment files (in order).
 * processed_at_utc: ISO-8601 text stored in the result (may be NULL). include_series: 0/1.
 * On success returns 0 and *json_out points to a heap string the caller releases with avo_eq_free().
 * On error returns non-zero and *json_out holds {"error": "..."} (also released with avo_eq_free). */
AVO_EQ_API int avo_eq_analyse_files(const char* const* paths, int n, const char* processed_at_utc, int include_series, char** json_out);

/* CSV exports of the same analysis (gnss, aires, cadencia). which: 0 gnss, 1 gait, 2 cadence. */
AVO_EQ_API int avo_eq_export_csv(const char* const* paths, int n, int which, char** csv_out);

/* Fundamental (cycle) frequency of a uniformly sampled signal; returns 0 if none. strength may be NULL. */
AVO_EQ_API double avo_eq_fundamental(const double* x, int n, double fs, double f_min, double f_max, double* strength);

AVO_EQ_API void avo_eq_free(char* p);

/* ---------------- API version 2 (engine 1.1.0) ----------------
 * Return codes: 0 ok, 1 input error (files), 2 bad arguments, 3 internal error, 4 cancelled, 5 invalid options.
 * On any error *json_out holds {"error": "...", "codigo": N} (release it with avo_eq_free).
 * cancel: optional flag polled between stages; set it to non-zero from another thread to stop.
 * options_json (UTF-8, may be NULL), all keys optional:
 *   "modo": "OFFLINE" | "TIEMPO_REAL"      "series": true|false         "procesado_utc": "2026-10-24T10:00:00Z"
 *   "clasificador_rendimiento": "V1" | "V2" (default V1)                "modelo_aires": path to an ml/avo_ml.py model
 *   "cache_dir": directory for derived results (RAW files are never modified)   "forzar": true = recalculate
 *   "sensores_calibrados": true|false
 *   "raza": "GENERICO" | "PSI" | "ARABE"   "parcial_m": 200 (201.168 = furlong)   "signo_mano": 0 (autocalibrar) | 1 | -1
 *   "recorrido": {"nombre", "salida"|"meta"|"salida_meta": {"a":[lat,lon], "b":[lat,lon], "sentido": "AMBOS|IZQ_A_DCHA|DCHA_A_IZQ"},
 *                 "geocerca": [[lat,lon], …]}   o   "plan_geocercas": el objeto de geocercas.json de AVO Windows / iPad
 *   "trabajos_manuales": [{"itow0_ms", "itow1_ms"}, …] (corrección: los trabajos son estos; [] = ninguno)
 *   "fases_manuales": {"inicio_trabajo_itow_ms", "fin_trabajo_itow_ms"} (límites de la fase de trabajo, iTOW GPS en ms)
 * With cache_dir the result always contains series and a "cache" key: ACIERTO | CALCULADO | RECALCULADO. */
AVO_EQ_API int avo_eq_api_version(void);
AVO_EQ_API int avo_eq_analyse_ex(const char* const* paths, int n, const char* options_json, const volatile int* cancel, char** json_out);

/* Compares two sessions. Extra options: "seleccion_a"/"seleccion_b": {"tipo": "SESION|TIEMPO|DISTANCIA|AIRE|EVENTO|POSICION",
 * "a": .., "b": .., "aire": "WALK|TROT|..", "evento": "EV0003", "lat": .., "lon": .., "radio_m": ..}, "mismo_recorrido": true|false.
 * Output format "avo-equine-comparison". */
AVO_EQ_API int avo_eq_compare_ex(const char* const* paths_a, int na, const char* const* paths_b, int nb, const char* options_json,
                                 const volatile int* cancel, char** json_out);

/* Removes stored analyses made by other engine / algorithm versions. Returns files removed, -1 on error. */
AVO_EQ_API int avo_eq_cache_invalidate(const char* cache_dir);

/* ---------------- Análisis de entrenamientos (AVO Training Analytics 1.0.0) ----------------
 * avo_eq_training_summary: resumen pequeño de UNA sesión ("avo-training-session") a partir del JSON de
 *   avo_eq_analyse_ex. Guardarlo junto a la sesión: la historia se analiza con resúmenes, no con los análisis completos.
 *   extra_json (puede ser NULL) completa o corrige: {"id","caballo","jinete","fecha_utc",
 *   "valoracion": {"rpe": 1..10, "estado": "BIEN|CANSADO|RARO|COJERA", "nota"}, "pista": {"superficie","estado"}}
 * avo_eq_training_analyse: historia de un caballo ("avo-training-analysis").
 *   input_json: {"caballo": "...", "fecha_referencia": "AAAA-MM-DD" (opcional), "sesiones": [ cada una con
 *   "resumen" (avo-training-session) o "analisis" (avo-equine-analysis) o "ruta_resumen"/"ruta_analisis" (fichero),
 *   más los mismos campos de extra_json ] }
 *   options_json (puede ser NULL): factor_paso, factor_trote, factor_galope, alta_velocidad_m_s, factor_alta_velocidad,
 *   dias_aguda, dias_cronica, acwr_alto, acwr_bajo, monotonia_alta, dias_linea_base, min_sesiones_linea_base,
 *   z_vigilar, z_revisar, min_segundos_aire, dias_tendencia, min_sesiones_tendencia, dias_descanso_aviso.
 * Mismos códigos de retorno que la API 2; el texto devuelto se libera con avo_eq_free. */
AVO_EQ_API int avo_eq_training_summary(const char* analysis_json, const char* extra_json, char** json_out);
AVO_EQ_API int avo_eq_training_analyse(const char* input_json, const char* options_json, const volatile int* cancel, char** json_out);

/* ---------------- PPK (AVO PPK 1.0.0, motor 2.0.0-dev33) ----------------
 * Posición poscalculada (PPK) de la espalda con RTKLIB demo5 (BSD-2): RXM-RAWX/SFRBX de la sesión (espalda PROTOTIPO
 * >= 3.16.0, tramas GNSS_UBX_FRAG; casco BETA V5, tramas GNSS_UBX enteras) frente a una estación base (RINEX 3).
 * avo_eq_ppk_need: qué base hace falta. paths = segmentos .avr. Devuelve {"formato":"avo-ppk-necesita",
 *   "tiene_rawx", "rawx", "inicio_utc", "fin_utc", "lat", "lon", "rover": {...}}. Sin RAWX: "tiene_rawx": false (código 0).
 * avo_eq_ppk: base_paths = ficheros RINEX 3 de la base, de observación (texto o Hatanaka .crx, ya sin gzip) y,
 *   opcionalmente, de navegación. options_json (puede ser NULL): "elev_min" (15), "frecuencias" (2), "glonass_ar" (false),
 *   "fix_and_hold" (true), "ratio" (3), "edad_max_s" (30), "combinar" (true), "base_xyz": [x,y,z] ECEF m (coordenadas
 *   oficiales; por defecto APPROX POSITION XYZ), "dir_trabajo" (copias RINEX expandidas), "epocas" (true).
 *   Devuelve "avo-ppk" (rover, base, resultado, avisos, epocas[]: semana, tow_s, utc_ms, lat, lon, h, q 1 FIX/2 FLOAT/5 SINGLE,
 *   ns, sdn/sde/sdu, ratio, edad_s, vn/ve/vu). Mismos códigos de retorno que la API 2. */
AVO_EQ_API int avo_eq_ppk_need(const char* const* paths, int n, char** json_out);
/* avo_eq_gunzip (27/11/2026, motor 2.0.0-dev40): decodes a gzip file in memory (IGN base, .crx.gz / .rnx.gz) and writes the result to
 * out_path. Returns 0 and {"bytes": N}; on error non-zero and {"error": "..."} (truncated or damaged: CRC-32/ISIZE). */
AVO_EQ_API int avo_eq_gunzip(const unsigned char* data, long long size, const char* out_path, char** json_out);
AVO_EQ_API int avo_eq_ppk(const char* const* paths, int n, const char* const* base_paths, int nb, const char* options_json,
                          const volatile int* cancel, char** json_out);

/* ---------------- Perfil de carreras (AVO Race Profile 1.0.0, motor 2.0.0-dev42) ----------------
 * avo_eq_race_profile: nota 1–10 de cada carrera y perfil del caballo por condiciones (terreno, ritmo, colocación,
 *   distancia, cuerda, participantes, descanso y preparación). Detalle y fórmulas en avo_eq/race_profile.h.
 *   input_json: {"caballo": "...", "carreras": [{"id", "fecha": "AAAA-MM-DD", "hipodromo", "nombre", "categoria",
 *   "distancia_m", "terreno": "BON_SOUPLE"… (escala France Galop, opcional), "participantes",
 *   "corredores": [{"nombre", "jockey", "nuestro": true|false, "puesto", "cuerda", "tiempo_s", "ultimos_600_s",
 *   "metros_vs_ganador", "sectores": [{"desde_m", "hasta_m", "acumulado_s", "sector_s", "posicion"}]}]}],
 *   "entrenamientos": [{"fecha_utc", "distancia_km", "vmax_kmh", "mejor_200_s"}] }
 *   options_json (puede ser NULL): "pesos": {"puesto","margen","final"}, "margen_tau_s", "final_rango", "ritmo_lento",
 *   "ritmo_rapido", "umbral_rapido_kmh", "diferencia_nota".
 *   Devuelve "avo-race-profile" (resumen, carreras[], factores[], avisos). Mismos códigos de retorno que la API 2. */
AVO_EQ_API int avo_eq_race_profile(const char* input_json, const char* options_json, char** json_out);

#ifdef __cplusplus
}
#endif
#endif
