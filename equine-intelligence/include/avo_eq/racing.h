// AVO Track Work 1.0.0 — análisis de los ENTRENAMIENTOS de caballos de carreras (perfiles PSI y árabe) con la cincha
// y el GNSS. Código interno con nombre «racing»; bloque JSON «trabajo_pista».
//
// A. Cincha sola (IMU_HORSE_FRAME_V1): escala física, vertical por gravedad, ejes de avance y lateral (PCA),
//    VeDBA (aceleración dinámica del cuerpo), giro sobre la vertical (tiempo y grados a cada mano), saturación.
// B. Zancadas en galope (STRIDE_V1): duración, frecuencia, impacto vertical, desplazamiento vertical del tronco,
//    VeDBA, velocidad GNSS y longitud de zancada; relación frecuencia/longitud con la velocidad.
// C. Mano de galope (LEAD_V1, EXPERIMENTAL): el rasgo lateral cambia de signo entre mano izquierda y derecha
//    (simetría especular). El signo se calibra en las curvas (se espera la mano de dentro) o por opción.
// D. Trabajos del entrenamiento (EFFORT_V1, GNSS): galopes de trabajo y trabajos rápidos con parciales cada 200 m
//    (o furlong), mejores distancias, velocidad máxima, índice de caída (fatiga), zancada a velocidad de referencia,
//    recuperación hasta el paso y pausa hasta la siguiente repetición.
// F. Estructura de la sesión (SESSION_PHASES_V1): calentamiento, trabajo y vuelta a la calma (tiempo por aire y
//    distancia), series (repeticiones, caída de velocidad y de zancada entre la primera y la última).
// E. Eventos de la cincha (EXPERIMENTAL): impactos atípicos, movimientos laterales bruscos, saturación.
// Todo es exploratorio y NO VERIFICADO con caballos reales; los perfiles de raza son valores de partida.
#pragma once
#include "avo_eq/knowledge.h"
#include <cmath>
#include <string>
#include <vector>
#include "avo_eq/gnss.h"
#include "avo_eq/motion.h"
#include "avo_eq/speed_quality.h"
#include "avo_eq/sync.h"
#include "avo_eq/types.h"

namespace avoeq {

static const char* const RACING_VERSION = "1.3.0";   // 1.2.0: STRIDE_V2, zancada por distancia RTK entre marcas de la IMU; 1.3.0: SAT1 (saturación en galope)
// antes:   // 1.1.0: GN1, geometría y confianza del último 200 m de cada trabajo (KB 1.38.0)

struct BreedProfile {
  std::string name = "GENERICO";     // GENERICO | PSI | ARABE
  double work_speed = 9.0;           // m/s: galope de trabajo a partir de aquí
  double fast_speed = 12.0;          // m/s: un trabajo es RAPIDO si su máxima llega aquí
  double high_speed = 11.0;          // m/s: distancia a alta velocidad (carga)
  double ref_speed[2] = {10.0, 12.0};// m/s: velocidades de referencia para comparar la zancada entre sesiones
  double sf_min = 1.5, sf_max = 3.0; // Hz: frecuencia de zancada plausible en galope
  double sl_min = 2.5, sl_max = 9.0; // m: longitud de zancada plausible
  double race_pace = NAN;            // m/s: ritmo de carrera de referencia (base científica KB-1); NaN en GENERICO
};
// "PSI" (pura sangre inglés), "ARABE" (pura sangre árabe) o "GENERICO". false si no se conoce.
bool breed_profile(const std::string& name, BreedProfile* p);

// Recorrido de entrenamiento (mismo formato que geocercas.json de Windows/iPad: líneas A→B con sentido).
struct GeoPoint { double lat = NAN, lon = NAN; };
struct Gate {
  bool enabled = false;
  std::string name;
  GeoPoint a, b;
  int direction = 0;                 // 0 ambos; +1 de izquierda a derecha (mirando de A a B); −1 de derecha a izquierda
};
struct CourseConfig {
  Gate start, finish;                // SALIDA y META (si solo hay una línea SALIDA_META: vueltas entre cruces)
  Gate start_finish;
  std::vector<GeoPoint> fence;       // geocerca de grabación (polígono), opcional
  std::string name;
  bool defined() const { return (start.enabled && finish.enabled) || start_finish.enabled; }
};

struct RacingConfig {
  BreedProfile breed;
  SpeedQualityConfig speed_quality;  // GN1 (KB 1.38.0): calidad de la velocidad GNSS (también para la V200 y el análisis)
  CourseConfig course;
  double split_m = 200.0;            // parciales (201.168 = furlong)
  double effort_min_s = 10.0;        // duración mínima de un trabajo
  double effort_gap_s = 3.0;         // bajadas cortas por debajo del umbral dentro del mismo trabajo
  // 2.0: límites completos del trabajo = arrancada (acelerando) y frenada (desacelerando) alrededor del núcleo sobre el
  // umbral, hasta que la aceleración se apaga o la velocidad baja del suelo. Las métricas de fatiga siguen en el núcleo.
  bool effort_full_limits = true;
  double effort_extend_accel = 0.10; // m/s²: |aceleración| mínima para seguir dentro de la arrancada / frenada
  double effort_extend_floor = 1.5;  // m/s: por debajo, el caballo ya está al paso
  double gravity_lp_hz = 0.25;       // paso bajo para estimar la vertical
  double turn_min_deg_s = 4.0;       // |giro| por encima: el caballo está girando
  int stride_run_min = 8;            // STRIDE_V2: zancadas seguidas mínimas para la longitud media por tramos [I]
  double lead_sign = 0;              // 0 = autocalibrar en curvas; +1/-1 = signo fijado con una sesión etiquetada
  double lead_min_corr = 0.15;       // |rasgo| mínimo para decidir la mano de una zancada
  double lead_min_agreement = 0.65;  // autocalibración: acuerdo mínimo con la mano de dentro en curvas
  int lead_min_curve_strides = 12;
  // ML1 (KB 1.45.0): mano de galope por sentido de la curva, recta y tiempo, y sentido de la pista. EXPERIMENTAL [I].
  std::string track_direction;       // opción «sentido_pista»: ANTIHORARIO | HORARIO | "" (deducir de los giros en galope)
  double ml1_dir_min_share = 0.70;   // fracción mínima de los grados girados en galope hacia una mano para deducir el sentido [I]
  double ml1_dir_min_deg = 180.0;    // grados mínimos girados en galope (media vuelta) para deducirlo [I]
  double event_k = 6.0;              // eventos: pico por encima de mediana + k·MAD de los picos de zancada
  double event_min_g = 1.5;          // y por encima de este valor absoluto (g)
  // SAT1 (KB 1.51.0, motor 2.0.0-dev63): saturación de la cincha en GALOPE. Una muestra está saturada si algún eje BRUTO
  // (con la gravedad) llega a |a| ≥ 7,9 g (BNO085 ±8 g, hoja de datos BNO080 [E]; 7,9 g = 98,75 % del fondo [I]); sin
  // escala BNO085, el límite de int16. Si en un tramo de galope seguido la fracción saturada supera el 0,1 % [I], los
  // PICOS de sus zancadas (pico vertical) no son fiables: salen marcados, fuera de la mediana y de los impactos atípicos.
  // SIN CALIBRAR: no se sabe con qué frecuencia el tronco de un PSI al galope de carrera llega a 8 g [NV].
  bool sat1 = true;                  // opción «sat1»
  double sat_axis_g = 7.9;           // |a| por eje (g) [I] (fondo de escala ±8 g [E])
  double sat_gallop_max_pct = 0.1;   // % de muestras saturadas en un tramo de galope por encima del cual sus picos no valen [I]
  MeasuredStrideConfig zf1;          // ZF1 (KB 1.56.0): fatiga ósea con las zancadas medidas por la cincha, en sombra
  BoneBSessionConfig ob1;            // OB1 (KB 1.57.0): entrada de la sesión para el modelo óseo B, en sombra
  double walk_speed = 2.2;           // m/s: recuperación = hasta volver al paso (por debajo de esto)…
  double recovery_hold_s = 5.0;      // …y mantenerlo este tiempo
  double warmup_min_s = 600.0;       // aviso si el calentamiento antes del primer trabajo rápido es más corto
  // Correcciones manuales del usuario (tiempo GPS absoluto, iTOW en ms; los datos grabados no se tocan)
  bool manual_efforts_set = false;   // true: los trabajos son exactamente estos (lista vacía = ninguno)
  std::vector<std::pair<double, double>> manual_efforts_itow;
  double manual_work_start_itow = NAN, manual_work_end_itow = NAN;   // límites de la fase de trabajo
  // Base científica KB-1 (knowledge.h): ritmo de carrera propio del caballo (NaN = el de la raza) y modelo óseo
  double race_pace_override = NAN;
  BoneModelConfig bone;
};

struct Stride {
  double t0 = 0, t1 = 0;             // s GNSS
  double duration_s = 0, freq_hz = 0;
  double speed = NAN, length_m = NAN;// GNSS (NaN sin GNSS); STRIDE_V2: longitud = d1 − d0
  double d0 = NAN, d1 = NAN;         // distancia RTK acumulada interpolada en t0 y t1 (m)
  double vert_peak_g = NAN;          // pico de aceleración vertical dinámica
  double vert_disp_m = NAN;          // desplazamiento vertical pico a pico del tronco (doble integración por zancada)
  double vedba_g = NAN;              // media de |a dinámica|
  double lat_feature = NAN;          // correlación lateral/vertical (cambia de signo con la mano)
  double yaw_deg_s = NAN;            // giro medio sobre la vertical (+ izquierda)
  int lead = 0;                      // +1 izquierda, -1 derecha, 0 indeterminada
  bool in_curve = false;
  bool peak_clipped = false;         // SAT1: el tramo de galope de la zancada supera el 0,1 % de muestras saturadas
};

// SAT1 (KB 1.51.0): saturación de la cincha por tramos de galope seguidos (aire GALOPE de la IMU).
struct GallopSaturation {
  bool evaluated = false;            // hay cincha con muestras de galope
  std::string basis;                 // EJE_G (BNO085) | LIMITE_INT16 (escala estimada)
  double threshold_g = NAN, threshold_lsb = NAN;
  uint32_t gallop_samples = 0, gallop_saturated = 0;
  double gallop_pct = NAN;           // % de muestras de galope saturadas (sesión)
  double max_run_pct = NAN;          // % del peor tramo
  int runs = 0, runs_invalid = 0;    // tramos de galope y tramos con picos no fiables
  int strides_clipped = 0;           // zancadas con el pico marcado
  bool peaks_valid = true;           // false si algún tramo supera el límite
};

struct TurnStats { double left_s = 0, right_s = 0, left_deg = 0, right_deg = 0; };

// ML1 (KB 1.45.0, motor 2.0.0-dev54): reparto de la mano de galope (LEAD_V1) por sentido de la curva, en recta y en
// tiempo, y sentido de la pista. EXPERIMENTAL [I]: sin validar con vídeo ≥ 120 fps; nunca un riesgo de lesión. Con la
// autocalibración en curvas (CURVAS) el % de mano de fuera queda acotado por construcción (≤ 1 − acuerdo mínimo), así que
// solo es apto para la tendencia con el signo fijado (OPCION).
struct LeadMl1 {
  int curve_left_known = 0, curve_left_outside = 0;    // curvas a izquierda (giro +): mano de fuera = DERECHA
  int curve_right_known = 0, curve_right_outside = 0;  // curvas a derecha (giro −): mano de fuera = IZQUIERDA
  int straight_left = 0, straight_right = 0;           // zancadas en recta con mano conocida
  double time_left_s = 0, time_right_s = 0;            // suma de la duración de las zancadas por mano
  double curve_left_outside_pct = NAN, curve_right_outside_pct = NAN, curve_outside_pct = NAN;
  double outside_asym_pp = NAN;                        // % fuera en curvas izquierdas − % fuera en curvas derechas
  double straight_left_pct = NAN, time_left_pct = NAN;
  double straight_counter_pct = NAN;                   // % de zancadas en recta en la mano contraria a la de dentro de la pista
  std::string track_direction;                         // ANTIHORARIO | HORARIO | "" (desconocido)
  std::string track_direction_source;                  // OPCION | DEDUCIDO | ""
  double turn_share_left = NAN;                        // fracción de los grados girados en galope a la izquierda
  bool trend_ok = false;                               // signo fijado (OPCION): apto para la tendencia
  std::string calibration;                             // calibración de LEAD_V1 usada (CURVAS | OPCION | SIN_CALIBRAR)
};

struct Sectional { double from_m = 0, to_m = 0, time_s = NAN, speed = NAN; };
struct BestSplit { double distance_m = 0, time_s = NAN, t0 = NAN; };

struct Effort {
  int id = 0;
  std::string type;                  // GALOPE_TRABAJO | TRABAJO_RAPIDO
  double t0 = 0, t1 = 0, duration_s = 0, distance_m = 0, speed_mean = NAN;
  double vmax = NAN, t_to_vmax_s = NAN, dist_above_90_m = NAN, accel_max = NAN;
  double v_last_200 = NAN, v_last_400 = NAN, fatigue_pct = NAN;   // caída: (vmax − media últimos 200 m) / vmax
  double last_200_s = NAN, last_400_s = NAN;
  SegmentGeometry last_200_geometry;  // GN1: geometría del último 200 m (RECTA | CURVA | MIXTA)
  double last_600_s = NAN, v_last_600 = NAN;   // KB-1 1.1.0: velocidad final de Schrurs 2024 (últimos 600 m)
  std::vector<Sectional> sectionals;
  std::vector<BestSplit> best;
  // zancada (si hay cincha)
  int strides = 0;
  double sf_at_vmax = NAN, sl_at_vmax = NAN, sf_max = NAN, sl_max = NAN;
  double sl_mean_runs = NAN; int sl_runs_strides = 0;   // STRIDE_V2: distancia de los tramos seguidos / nº de zancadas
  double sf_slope = NAN, sf_icpt = NAN, sl_slope = NAN, sl_icpt = NAN, fit_r_sf = NAN;   // f = a + b·v ; l = c + d·v
  double sf_ref[2] = {NAN, NAN}, sl_ref[2] = {NAN, NAN};          // a las velocidades de referencia (si están en rango)
  int lead_left = 0, lead_right = 0, lead_changes = 0;
  // entrenamiento
  double recovery_to_walk_s = NAN;   // desde el final del trabajo hasta volver al paso (NaN: no volvió antes del final)
  double pause_to_next_s = NAN, pause_speed_mean = NAN;   // pausa hasta la siguiente repetición
  bool manual = false;               // límites puestos a mano por el usuario
  // 2.0: trabajo completo (arrancada + núcleo + frenada); igual al núcleo en trabajos manuales
  double t0_full = NAN, t1_full = NAN, distance_full_m = NAN;
};

struct GateCrossing { std::string gate; double t = 0; bool left_to_right = false; bool counts = false; };

struct PhaseStats {
  bool present = false;
  double t0 = NAN, t1 = NAN, duration_s = 0, distance_m = 0;
  double walk_s = 0, trot_s = 0, canter_s = 0, stopped_s = 0;
};

struct RacingEvent {
  std::string type;                  // IMPACTO_ATIPICO | MOVIMIENTO_LATERAL_BRUSCO | CAMBIO_DE_MANO | SATURACION
  double t = 0;                      // s GNSS (o s de la cincha si no hay mapa)
  double value = NAN;                // g o grados/s según el tipo
  std::string detail;
};

struct RacingResult {
  std::string profile;
  // A. cincha
  bool has_imu = false;
  std::string scale;                 // BNO085 | GRAVEDAD_ESTIMADA | SIN_CINCHA
  double g_lsb = NAN;                // LSB por g usados
  double frame_quality = NAN;        // 0..1: estabilidad de la vertical estimada
  bool forward_sign_known = false;
  double imu_seconds = 0;
  double vedba_mean_g = NAN, vedba_load_gmin = NAN;   // media en movimiento y carga = ∫VeDBA (g·min)
  double vedba_gait[3] = {NAN, NAN, NAN};             // PASO, TROTE, GALOPE
  TurnStats turns_total, turns_gait[3];
  uint32_t saturated_samples = 0;
  GallopSaturation sat1;             // SAT1 (KB 1.51.0)
  // B/C. zancadas y mano
  std::vector<Stride> strides;
  std::string lead_calibration;      // CURVAS | OPCION | SIN_CALIBRAR
  double lead_sign_used = 0;         // signo aplicado (guardarlo y pasarlo como "signo_mano" en sesiones sin curvas)
  double lead_agreement = NAN;       // acuerdo con la mano de dentro en curvas (autocalibración)
  int lead_left = 0, lead_right = 0, lead_changes = 0;
  double wrong_lead_curve_pct = NAN; // zancadas en curva con la mano de fuera
  LeadMl1 ml1;                       // ML1 (KB 1.45.0): por sentido de la curva, recta, tiempo y sentido de la pista
  // D. trabajos
  std::vector<Effort> efforts;
  double best_200_s = NAN, vmax = NAN, dist_fast_m = 0, dist_work_m = 0;
  // G. recorrido (líneas de salida y meta)
  bool course_defined = false;
  std::string course_name;
  double gate_distance_m = NAN;      // distancia en línea recta entre los centros de salida y meta
  std::vector<GateCrossing> crossings;
  std::vector<Effort> passes;        // PASADA: de la salida a la meta (o vueltas)
  double best_pass_s = NAN;
  double fence_inside_pct = NAN;     // épocas GNSS dentro de la geocerca
  // F. estructura de la sesión
  std::string phase_basis = "VELOCIDAD";   // LINEAS con pasadas por el recorrido; MANUAL con límites corregidos a mano
  bool manual_corrections = false;
  PhaseStats warmup, work, cooldown;
  int reps = 0, fast_reps = 0;
  double vmax_drop_pct = NAN;        // (máxima de la 1.ª repetición rápida − de la última) / 1.ª
  double stride_drop_pct = NAN;      // igual con la longitud de zancada a la máxima
  double recovery_mean_s = NAN;      // media de la recuperación hasta el paso tras los trabajos rápidos
  bool warmup_short = false;
  // E. eventos
  std::vector<RacingEvent> events;
  // H. base científica KB-1: distancias por banda, contadores de Verheyen y fatiga ósea por zancada
  double race_pace_used = NAN;
  KbSessionLoad kb;
  MeasuredStrideLoad zf1;            // ZF1 (KB 1.56.0)
  std::vector<std::string> warnings;
};

// imu_units: 1 = la cincha declara unidades del BNO085 (acc Q8 m/s², giro Q9 rad/s); 0 = escala por gravedad.
// itow0_ms: iTOW de la primera época GNSS de la sesión (base de g.t), para las correcciones manuales.
RacingResult analyse_racing(const GnssResult& g, const std::vector<ImuSeries>& imu, const ClockMap girth_to_gnss[3],
                            const GaitResult& gait, uint8_t imu_units, const RacingConfig& c, double itow0_ms = NAN);
std::string racing_json(const RacingResult& r, const RacingConfig& c);
// ML1 (KB 1.45.0): reparto de la mano a partir de las zancadas ya clasificadas por LEAD_V1 y de los giros en galope.
LeadMl1 racing_lead_ml1(const std::vector<Stride>& strides, const TurnStats& gallop_turns, const std::string& calibration,
                        const RacingConfig& c);
std::string racing_lead_ml1_json(const LeadMl1& m, const RacingConfig& c);

}  // namespace avoeq
