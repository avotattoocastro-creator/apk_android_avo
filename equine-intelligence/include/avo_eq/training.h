// AVO Training Analytics (fase 1): análisis de la HISTORIA de entrenamientos de un caballo.
// Trabaja sobre resúmenes de sesión extraídos de los JSON "avo-equine-analysis" (no vuelve a leer los RAW).
//   1. Resumen por sesión: tiempo y distancia por aire, velocidad, tranco, cadencia, regularidad, aceleraciones.
//   2. Carga de entrenamiento: carga externa por aires (heurística configurable, NO validada) y, si el entrenador
//      la anota, carga sRPE (RPE x minutos, Foster). Carga aguda 7 d, crónica 28 d, ACWR, monotonía y tensión.
//   3. Línea base del propio caballo (mediana y MAD de sus sesiones anteriores) y desvíos robustos (z).
//   4. Tendencias de forma (pendiente Theil-Sen por semana) y descanso.
//   5. Estado orientativo NORMAL | VIGILAR | REVISAR con los motivos. Sin términos clínicos ni diagnósticos.
// Determinista: misma entrada y versión dan la misma salida.
#pragma once
#include <cmath>
#include <functional>
#include <map>
#include <string>
#include <vector>
#include "avo_eq/json.h"
#include "avo_eq/knowledge.h"

namespace avoeq {

static const char* const TRAINING_VERSION = "1.40.0";  // 1.40.0: VD4, el balance de D′ de cada sesión (análisis) pasa al resumen y a estado.velocidad_critica.uso_d_prima.sesiones; 1.39.0: VD3, uso de la D′ aparente por sesión (clase SUAVE/MODERADO/FUERTE/CERCA_DEL_MAXIMO), sesiones fuertes recientes y distancias modeladas con la CS y D′ de VD2 sin extrapolar, INFO sin calibrar (KB 1.68.0); 1.38.0: VD2, modelo velocidad–duración en la historia (envolvente de la velocidad media máxima por duración de VD1, velocidad crítica aparente y D′, y tendencia frente a la ventana anterior), INFO sin calibrar (KB 1.67.0); 1.37.0: FF2, τ propias de forma y fatiga por rejilla con validación cruzada dejando una fuera, y validación cruzada del pico previsto de FF1, en sombra y sin calibrar (KB 1.66.0); 1.36.0: FF1, respuesta propia a la carga (modelo forma–fatiga de Banister ajustado a la V200 propia) y pico previsto sin carga, INFO sin calibrar (KB 1.65.0); 1.35.0: EX10, cumplimiento del plan (propuesto frente a hecho) en las semanas cerradas, INFO sin calibrar (KB 1.64.0); 1.34.0: SY1, tendencia propia de la simetría de la señal de la cincha al trote frente a sus comparables (misma superficie), con persistencia, INFO sin calibrar (KB 1.63.0); 1.33.0: SAT2, saturación de la cincha (SAT1) en la historia y criterio de ±16 g para la cincha BETA, indicador del sensor sin calibrar (KB 1.62.0); 1.32.0: RB1-CF, error típico propio de τ, THR100 y FC del tramo fijo y clase de ruido de las marcas CF2/RC1/FW1, sin calibrar (KB 1.61.0); 1.31.0: EX8, horizonte de varias semanas repitiendo la semana tipo (A1, A2, A3, P5, A6B, A6C), sin calibrar (KB 1.60.0); 1.30.0: EX4–EX7, proyección de 60 d de la semana propuesta (A3, P5, A6C, A5/A6) y distancia de las carreras previstas, sin calibrar (KB 1.59.0); 1.29.0: PL3B, pendiente zancada~velocidad con las zancadas de la cincha (intra-sesión), y PL4B, pico vertical de la cincha a velocidad común por franja de playa, sin calibrar (KB 1.58.0); 1.28.0: OB2–OB3, modelo óseo B con adaptación y reparación sobre la historia y proyección de trabajo y descanso, en sombra (KB 1.57.0); 1.27.0: ZF2, factor propio de cadencia (zancada medida por la cincha frente al modelo del hueso, ZF1) y fatiga ósea de 7 d con ese factor, en sombra (KB 1.56.0); 1.26.0: WU3B, intensidad del calentamiento (velocidad media) frente a sus comparables de la cinética de la FC (KB 1.55.0); 1.25.0: PA2, tendencia propia del perfil aceleración–velocidad (PA1) frente a sesiones comparables (KB 1.54.0); 1.24.0: ZT2, tendencia propia de la longitud de zancada por tramos (ZT1) a velocidad estandarizada (KB 1.52.0); 1.23.0: PE4, error típico propio del peso corporal y cambio mínimo detectable (KB 1.51.0); 1.22.0: capa 3 del planificador, explicación por día, confianza EX2, proyección de A1/A2 con la semana propuesta EX1 y guarda de la V200 EX3 (KB 1.49.0); 1.21.0: EC1, tendencia propia de los candidatos ectópicos por fase (recuperación primero) frente a la línea base del caballo (KB 1.48.0); 1.20.0: TC5 y PC4, coeficientes propios de temperatura y de peso del jinete, informados y nunca aplicados (KB 1.47.0); 1.19.0: CC1, coste cardíaco a velocidad submáxima como tendencia propia, y V150 en RB1 (KB 1.46.0); 1.18.0: ML1, mano de galope por sentido de la curva y tendencia propia con el signo fijado (KB 1.45.0); 1.17.0: GO2–GO4, zancada con el going como covariable, fuente del going y mejora en firme (KB 1.44.0); 1.16.0: SO3, desvío del peso frente a la tendencia propia de crecimiento en potros (KB 1.43.0); 1.15.0: NV1, A7/A8 solo VIGILAR con persistencia en 3 sesiones comparables seguidas, y SO1 con la señal de comportamiento (KB 1.42.0); 1.14.0: índice tendinoso heurístico por bandas y orden TA1/TA2 (KB 1.41.0); 1.13.0: prior poblacional ES1 (V200 por raza y edad) y ES3 (FC máxima común) (KB 1.40.0); 1.12.0: PD1, comparables por perfil de pendiente (KB 1.39.0); 1.11.0: GN1, último 200 m de VF2/VF3 solo con la misma geometría (KB 1.38.0); 1.10.0: error típico propio RB1, TE2 y MV1 (KB 1.37.0); 1.9.0: velocidad final relativa VF1–VF3 (KB 1.36.0); 1.8.0: peso corporal PE1–PE3 y coincidencia SO1 (KB 1.35.0); 1.7.0: comparables por condiciones TC1–TC4, PC1–PC3 y GO1 (KB 1.34.0); 1.6.0: cinética de la FC en la historia (CF2, RC1, FW1, WU3; KB 1.33.0); 1.5.0: línea base de la playa por franja PL2–PL6 (AVO BEACH, KB 1.32.0); 1.4.0: planificador en semana natural (lunes–domingo) con lo realizado; 1.1.0: ficha de campo, A4 y base del planificador; 1.2.0: carga CG1–CG3;
                                                       // 1.3.0: planificador semanal, capa 2 (semana siguiente)
static const char* const TRAINING_LOAD_ALGORITHM = "AVO_TRAINING_LOAD_V1";

// Aires que cuentan para la historia (los demás —transición, desconocido— solo suman tiempo).
enum class TGait { WALK = 0, TROT = 1, CANTER = 2, COUNT = 3 };
const char* tgait_name(TGait g);   // PASO, TROTE, GALOPE

struct TrainingConfig {
  // Carga externa: minutos en cada aire x factor + metros por encima de high_speed_m_s x factor_hs / 100.
  double factor_walk = 1.0, factor_trot = 3.0, factor_canter = 6.0;
  double high_speed_m_s = 11.0;        // ~40 km/h
  double factor_high_speed = 1.0;      // por cada 100 m a alta velocidad
  int acute_days = 7, chronic_days = 28;
  double acwr_high = 1.5, acwr_low = 0.8;
  double monotony_high = 2.0;
  int baseline_days = 60;              // ventana de sesiones anteriores para la línea base
  int baseline_min_sessions = 4;       // menos sesiones: sin línea base (no se juzga)
  double z_watch = 2.0, z_review = 3.0;
  double min_gait_seconds = 60;        // tiempo mínimo en un aire para que sus métricas cuenten en la sesión
  int trend_days = 56;                 // 8 semanas
  int trend_min_sessions = 5;
  int rest_watch_days = 10;            // más días sin entrenar: aviso de vuelta al trabajo
  KbRuleConfig kb;                     // base científica KB-1 (knowledge.h)
  // CG1–CG3 (KB 1.30.0): carga interna (TRIMP) y externa (bandas GNSS) solo descriptivas, nivel INFO.
  struct LoadCg {
    bool enabled = true;
    KbTrimpConfig trimp;               // FC de reposo 33 y máxima 213 por defecto («no propias»)
    int ewma_acute_days = 7, ewma_chronic_days = 28;   // Williams 2017 [E-r]
    int window_short_days = 7, window_long_days = 30;  // totales de CG2
    double max_missing_fraction = 0.20;                // más sesiones sin dato en la ventana crónica: sin cociente [I]
    int hr_max_min_sessions = 3;                       // FM1: FC máxima propia = pico de ≥ 3 trabajos rápidos [I]
    // CG1-FB (KB 1.61.0, TRAINING 1.32.0): FC de reposo propia = mediana de la FC basal en pista (cardio 1.6.0) de ≥ N
    // sesiones con ECG utilizable en basal_days [I]. Con montura y en la pista sale por encima de la FC de reposo en
    // cuadra [I]: por defecto solo se INFORMA (en sombra); usar_fc_basal_propia la aplica al TRIMP si no hay opción manual.
    int basal_min_sessions = 3;
    int basal_days = 60;
    bool use_basal_rest = false;
  } cg;
  // Línea base de la playa por franja (TRAINING 1.5.0, KB 1.32.0): PL2–PL6. Todo SIN CALIBRAR: descriptivo, marcas INFO,
  // nunca cambia el estado del caballo. Etiquetas en la ficha 13_TRABAJO_PISTA.md y en el JSON («etiquetas»).
  struct Beach {
    bool enabled = true;
    int window_days = 180;             // sesiones de playa usadas para la línea base [I]
    int min_sessions_band = 4;         // PL5: 4–6 sesiones por caballo y franja antes de usarla [I]
    double slope_sl_prior = 0.359;     // PL3: +0,359 m de zancada por m/s (Pfau 2024, PSI en tierra) [E]
    double slope_sf_prior = 0.018;     // PL3: +0,018 Hz por m/s (Pfau 2024) [E]
    int min_pairs_own_slope = 8;       // PL3: pares (v, zancada) para usar la pendiente propia [I]
    double min_speed_sd = 0.5;         // PL3: dispersión mínima de la velocidad dentro de la franja (m/s) para la pendiente propia [I]
    double soil_dry_max_pct = 13;      // PL2: humedad ≤ 13 % = SECA (cortes de Pfau 2024 en tierra [E]; en playa [I])
    double soil_wet_min_pct = 19;      // PL2: humedad > 19 % = HUMEDA (Pfau 2024 [E]; Crevier-Denoix 2011: 19 % en orilla firme [E-r]; en playa [I])
    double compact_soil_max_pct = 13;  // PL6: rápido en orilla firme con humedad ≤ 13 % o nota DURO = orilla muy compactada [I]
    double band_pct_min = 70;          // PL6: franja dominante < 70 % del trabajo rápido = cambio de franja en el galope [I]
    int band_change_days = 7;          // PL6: rápido en otra franja que el anterior de ≤ 7 días [I]
    double rain_recent_mm = 5;         // PL2: lluvia ≥ 5 mm en 48 h = suelo distinto del de sus comparables [I]
    int marks_days = 14;               // marcas PL2/PL6 de las sesiones de los últimos 14 días [I]
    // PL3B (TRAINING 1.29.0, KB 1.58.0): pendiente zancada~velocidad con las ZANCADAS de la cincha (pares v, l de cada
    // zancada de galope ≥ v_trabajo), intra-sesión (efecto fijo de la sesión). Manda sobre la de los pares de referencia.
    bool stride_slope = true;          // opción «pl3_zancadas»
    int min_strides_own_slope = 60;    // zancadas en total (≥ 2 sesiones) para usarla [I]
    double min_stride_speed_sd = 0.5;  // DE de la velocidad intra-sesión mínima (m/s) [I]
    // PL4B (TRAINING 1.29.0, KB 1.58.0): pico vertical de la cincha (g) a una velocidad común, por franja. No hay pendiente
    // publicada del pico del tronco frente a la velocidad en galope [NV]: solo la propia (intra-sesión) o ninguna.
    bool impact_g = true;              // opción «pl4_pico_g»
    int min_strides_session_peak = 20; // zancadas con pico fiable para el pico de la sesión [I]
    double peak_outlier_k = 6.0;       // fuera picos > mediana + k·1,4826·MAD de la sesión (igual que IMPACTO_ATIPICO) [I]
    int min_strides_peak_slope = 60;   // zancadas en total (≥ 2 sesiones) para la pendiente propia del pico [I]
    double peak_slope_abs_max = 1.0;   // |pendiente propia| plausible (g por m/s); fuera de rango no se usa [I]
    double peak_max_dv_no_slope = 1.0; // sin pendiente: |v de la sesión − v común| máxima para comparar (m/s) [I]
    double impact_g_change_pct = 15;   // marca INFO si la última se aparta ≥ 15 % de la mediana de su franja… [I]
    double impact_g_z = 2.0;           // …y ≥ 2 MAD robustas (si la MAD > 0) [I]
  } beach;
  // Cinética de la FC en la historia (TRAINING 1.6.0, KB 1.33.0): τ de recuperación (CF2), THR100 (RC1) y FC del tramo
  // fijo del calentamiento (FW1) frente a la línea base propia en sesiones comparables (WU3). SIN CALIBRAR: marcas INFO,
  // nunca cambian el estado del caballo.
  struct HrKin {
    bool enabled = true;
    int window_days = 90;              // sesiones anteriores usadas para la línea base [I]
    int min_baseline = 3;              // comparables mínimas (RB1: bloques de ≥ 3 sesiones, Poinsard 2026 [E-r]) [I]
    int max_baseline = 10;             // las 10 comparables más recientes [I]
    double tau_rise_pct = 25;          // CF2: τ ≥ 25 % más lento que su mediana = marca INFO [I]
    double thr100_rise_pct = 25;       // RC1: THR100 ≥ 25 % más largo = marca INFO [I]
    double fw_hr_rise_bpm = 8;         // FW1: FC del tramo fijo ≥ 8 lpm más alta a la misma velocidad = marca INFO [I]
    double fw_speed_match_m_s = 0.3;   // FW1: tramos comparables con |Δv| ≤ 0,3 m/s [I]
    double warmup_match_pct = 20;      // WU3: calentamiento parecido (distancia ±20 %) para comparar τ y THR100 [I]
    // WU3B (KB 1.55.0, TRAINING 1.26.0): intensidad del calentamiento = velocidad media; Mukai 2010 [E-r]: con la MISMA
    // distancia, un calentamiento más intenso cambia la FC y el VO2 del esfuerzo siguiente. Diferencia relativa ±20 % [I]
    // sin calibrar: por defecto solo se INFORMA (comparables con intensidad distinta y marca INFO); filtrar es opcional.
    double warmup_intensity_pct = 20;
    bool warmup_intensity_filter = false;
    int marks_days = 14;               // marcas de las sesiones de los últimos 14 días [I]
    // RB1-CF (KB 1.61.0, TRAINING 1.32.0): error típico propio de τ, THR100 y FC del tramo fijo por bloques de RB1 sobre
    // las comparables, cambio mínimo detectable al 95 % (1,96·√2·TE, Hopkins 2000 [E]) y clase de ruido del cambio.
    // Sin TE propio, τ usa un TE de referencia del 13,5 % (Bonato 2018, HRRτ en personas [I-especie]); THR100 y FW1 no
    // tienen TE de referencia publicado [NV]. SIN CALIBRAR: solo informa; suprimir las marcas en ruido es opcional.
    bool te_enabled = true;
    double te_tau_default_pct = 13.5;  // 0 = sin TE de referencia para τ
    bool suppress_marks_in_noise = false;
  } hrkin;
  // Comparables por condiciones (TRAINING 1.7.0, KB 1.34.0): temperatura y calor (TC1–TC4), peso cargado y jinete
  // (PC1–PC3) y estrato de going (GO1). Solo FILTRAN las sesiones comparables de A7, A8, A9 y de la cinética de la FC
  // (CF2, RC1, FW1); si alguna de las dos sesiones no tiene el dato, se mantiene la comparación. Todo SIN CALIBRAR [I]:
  // las marcas son INFO y nunca cambian el estado del caballo. Sin coeficiente de corrección (TC5, PC4).
  struct Conditions {
    bool enabled = true;
    double temp_match_c = 5;           // TC2: A9 y recuperación solo con |ΔT| ≤ 5 °C [I]
    double wbgt_heat_c = 28;           // TC3: WBGT ≥ 28 °C = «no comparable por calor» (Nomura 2019, norma citada [E-r]; corte [I])
    double heat_temp_c = 30, heat_humidity_pct = 70;   // TC3: o ≥ 30 °C con humedad ≥ 70 % (Geor 1995, Marlin 1996 [E-r]; corte [I])
    bool wbgt_estimate = true;         // WBGT estimado con la aproximación del Bureau of Meteorology (T y humedad) [E-r/I]
    int acclim_days = 10;              // TC4: primeros 10 días de un periodo de calor = transición (Geor 1996 [E-r]; 10–14 d [I])
    int heat_gap_days = 14;            // TC4: 14 días sin sesiones con calor cierran el periodo [I]
    double weight_match_kg = 3;        // PC2: A7/A8 solo con |Δpeso del jinete con equipo| ≤ 3 kg [I]
    bool prefer_same_rider = true;     // PC2: mismo jinete si hay comparables suficientes [I]
    double cwbw_info_pct = 13;         // PC3: peso cargado / peso corporal > 13 % = INFO (límite de Lee & Park 2011 [E]; no es riesgo)
    bool going_strata = true;          // GO1: mismo estrato de going (FIRME | BUENO | BLANDO | PESADO) [I]
    bool slope_strata = true;          // PD1: mismo perfil de pendiente (LLANO | SUBIDA | BAJADA | ONDULADO) [I]
    int marks_days = 14;               // marcas de las sesiones de los últimos 14 días [I]
  } cond;
  // Peso corporal (TRAINING 1.8.0, KB 1.35.0): PE1 (solo pesajes matinales en ayunas y nunca < 12 h tras un trabajo
  // rápido), PE2 (desvío frente a la mediana propia de 7 d persistente ≥ 3 mañanas: AVISO ≥ 2 %, ALTO ≥ 4 %), PE3
  // (gracia de 3 d tras un transporte) y SO1 (coincidencia con A9). Todo SIN CALIBRAR [I]: marcas informativas que
  // nunca cambian el estado del caballo. No es un diagnóstico.
  struct Weighing { long day = 0; int minute_utc = -1; double kg = NAN; bool morning = true; };
  struct Transport { long day = 0; double hours = NAN; };
  struct BodyWeight {
    bool enabled = true;
    int ref_days = 7;                  // PE2: mediana de los pesajes válidos de los 7 días anteriores [I]
    int min_ref = 3;                   // PE2: pesajes válidos mínimos en esa ventana [I]
    double warn_pct = 2.0;             // PE2: AVISO con |desvío| ≥ 2 % [I] (Coleman 2002: −1,24 % la mañana siguiente a una carrera, trotones [E-r/I-raza])
    double high_pct = 4.0;             // PE2: ALTO con |desvío| ≥ 4 % [I]
    int persist_mornings = 3;          // PE2: ≥ 3 mañanas seguidas en la misma dirección [I]
    int max_gap_days = 3;              // PE2: «seguidas» = pesajes válidos separados ≤ 3 días [I]
    double min_hours_after_fast = 12;  // PE1: pesaje < 12 h después de un trabajo rápido o carrera = no válido [I]
    int assumed_weigh_minute_utc = 360;    // PE1: hora supuesta del pesaje sin hora (06:00 UTC ≈ 07:00 en Madrid en invierno) [I]
    int assumed_session_minute_utc = 720;  // PE1: hora supuesta de una sesión sin hora en su fecha (12:00 UTC) [I]
    int transport_grace_days = 3;      // PE3: pesajes de los 3 días siguientes a un transporte, fuera (Oikawa 2011: recuperación 3–7 d [E]) [I]
    double transport_loss_pct_h = 0.5; // PE3: pérdida esperada 0,45–0,55 %/h de transporte (Oikawa & Maeda 2011, PSI [E]); solo informativa
    int marks_days = 14;               // marcas y estado con pesajes de los últimos 14 días [I]
    int series_days = 60;              // pesajes que salen en la serie [I]
    // SO3 (TRAINING 1.16.0, KB 1.43.0): en potros en crecimiento (≤ 2 años por defecto) el desvío se mide además frente a
    // la TENDENCIA PROPIA de crecimiento (recta por mínimos cuadrados de los pesajes válidos de 56 d que acaban 7 d antes
    // del último pesaje), no solo frente a la mediana plana de PE2: un potro que deja de crecer o pierde peso mientras su
    // tendencia sube queda oculto en la mediana (crecimiento compensatorio de primavera, Onoda 2013 [E]). SIN CALIBRAR [I].
    bool growth_enabled = true;
    int growth_max_age = 2;            // SO3: edad de carreras máxima (año de nacimiento, 1 de enero) [I]
    int growth_fit_days = 56;          // SO3: ventana de ajuste de la tendencia (8 semanas) [I]
    int growth_gap_days = 7;           // SO3: la ventana de ajuste acaba 7 d antes del último pesaje (= ventana de PE2) [I]
    int growth_min_points = 6;         // SO3: pesajes válidos mínimos para la recta [I]
    int growth_min_span_days = 21;     // SO3: el ajuste debe abarcar ≥ 21 d [I]
    int growth_max_extrap_days = 21;   // SO3: no se extrapola más de 21 d desde el último pesaje del ajuste [I]
    // PE4 (TRAINING 1.23.0, KB 1.51.0): ERROR TÍPICO PROPIO del peso (Hopkins 2000 [E]: TE = DE de las diferencias entre
    // dos medidas / √2) con pares de pesajes VÁLIDOS consecutivos separados ≤ 2 d dentro de los últimos 60 d (≥ 6 pares),
    // y cambio mínimo detectable al 95 % (CMD = 1,96·√2·TE). Si el aviso de PE2 (2 %) queda por debajo del CMD propio, se
    // informa de que el aviso está dentro del ruido del caballo. No hay error típico publicado del peso matinal en PSI ni
    // árabes [NV]: todo [I] y SIN CALIBRAR; nunca cambia el grado de PE2 ni el estado del caballo.
    bool te_enabled = true;
    int te_window_days = 60;           // PE4: pesajes de los últimos 60 d [I]
    int te_max_pair_gap_days = 2;      // PE4: pares de pesajes válidos consecutivos separados ≤ 2 d [I]
    int te_min_pairs = 6;              // PE4: pares mínimos [I]
    double te_z = 1.96;                // PE4: CMD al 95 % (z normal) [E: estadística]
    std::vector<Weighing> weighings;   // opción «pesajes»
    std::vector<Transport> transports; // opción «transportes» (y «transporte.horas» de la ficha de campo)
  } bw;
  // Velocidad final relativa (TRAINING 1.9.0, KB 1.36.0): VF1 (FS % = v final / v media × 100, al estilo de la
  // Finishing Speed % de Timeform), VF2 (par propio por superficie, franja, distancia y tipo de sesión) y VF3 (último
  // parcial de 200 m junto a su dispersión propia, unidad de Wong 2023). Todo SIN CALIBRAR [I]: descriptivo, marcas
  // INFO que nunca cambian el estado del caballo. No es una predicción de lesiones.
  struct FinalSpeed {
    bool enabled = true;
    int window_days = 180;             // VF2: sesiones anteriores usadas para el par propio [I]
    int min_sessions = 4;              // VF2: comparables mínimas para el par (como PL5: 4–6) [I]
    int max_sessions = 12;             // VF2: las 12 comparables más recientes [I]
    double fs200_min_effort_m = 600;   // VF1: FS % del último parcial de 200 m solo en trabajos ≥ 600 m [I]
    double fs600_min_effort_m = 1000;  // VF1: FS % de los últimos 600 m solo en trabajos ≥ 1000 m [I]
    double distance_match_pct = 25;    // VF2: comparables con distancia del trabajo ±25 % (Timeform compara por pista y distancia [E]; corte [I])
    double class_sd = 1.0;             // VF2/VF3: |diferencia| ≥ 1 DE propia = fuera del rango habitual [I]
    double mark_sd = 1.5;              // VF2/VF3: marca INFO con diferencia ≤ −1,5 DE propias [I]
    double sd_floor_pct = 1.0;         // VF2: DE mínima del FS % (puntos) para no exagerar con historias muy regulares [I]
    double sd_floor_v = 0.10;          // VF3: DE mínima de la v del último 200 m (m/s); unidad de Wong 2023 [E/I]
    int marks_days = 14;               // marcas de las sesiones de los últimos 14 días [I]
    int series_days = 90;              // sesiones que salen en la serie [I]
    bool same_geometry_200 = true;     // GN1 (KB 1.38.0): el último 200 m solo se compara con parciales de la misma geometría [I]
  } fs;
  // Error típico PROPIO y repetibilidad (TRAINING 1.10.0, KB 1.37.0): RB1 (bloques de ≥ 3 sesiones comparables con ≤ 7 d
  // entre ellas y temperatura registrada), TE2 (TE por defecto de V200 del 3 % en sesiones estandarizadas y del 4,5 % en
  // las demás) y MV1 (TE solo dentro del mismo método de V200). TE = DE intra-bloque agrupada en escala logarítmica
  // (Hopkins 2000 [E]); cambio mínimo detectable al 95 % = 1,96·√2·TE (Poinsard 2026 [E]). Todo SIN CALIBRAR [I]:
  // descriptivo; A9 usa el TE propio cuando existe (o el de TE2) y nunca cambia por ello su nivel.
  struct TypicalError {
    bool enabled = true;
    int window_days = 365;             // sesiones usadas para el TE propio [I]
    int block_gap_days = 7;            // RB1: ≤ 7 d entre sesiones del bloque (Poinsard 2026 [E-r]) [I]
    int block_min_sessions = 3;        // RB1: bloques de ≥ 3 sesiones (Poinsard 2026; Hopkins 2000: ≥ 3 pruebas [E]) [I]
    int block_max_span_days = 21;      // un bloque no dura más de 21 d, para no confundir ruido con cambio real [I]
    bool require_temperature = true;   // RB1: métricas de FC solo con temperatura anotada [I]
    double block_temp_match_c = 5;     // RB1/TC2: dentro del bloque |ΔT| ≤ 5 °C respecto a la primera sesión [I]
    int min_df = 2;                    // VT1: TE propio con ≥ 3 pruebas (gl ≥ 2) [I]
    double floor_pct = 1.0;            // TE mínimo usado (no exagerar con historias muy regulares) [I]
    double nonstd_pct = 4.5;           // TE2: TE por defecto de V200/VHRmax en sesiones no estandarizadas (4–5 %) [E-r/I]
    bool use_in_a9 = true;             // A9 usa el TE propio del bloque de línea base o el de TE2
    int series_days = 120;             // bloques que salen en el detalle [I]
  } te;
  // Planificador semanal, capa 2 (TRAINING 1.3.0, KB 1.31.0): propuesta orientativa de la semana siguiente con P1, P2,
  // P4–P7, RT1–RT3 y DM1–DM4. Todo SIN CALIBRAR: sale como pautas informativas y nunca cambia el estado del caballo.
  struct Planner {
    bool enabled = true;
    int horizon_days = 7;                 // solo con calendar_week = false (7 días desde el día siguiente a la referencia)
    bool calendar_week = true;            // semana natural de lunes a domingo que contiene la fecha de referencia (25/11/2026)
    int fast_per_week_mature = 2;      // P1: 2,0 rápidos/semana en maduros (Morrice-West 2020) [E]; objetivo 2 [I]
    int fast_per_week_2y = 2;          // P1/DM1: 1,7 rápidos/semana en 2 años (Morrice-West 2020) [E]; tope 2 [I]
    int min_days_between_fast = 3;     // RT1/P2: ≥ 72 h y ≥ 2 días lentos entre rápidos [I] (sin evidencia directa)
    int free_days = 1;                 // P2: un día libre por semana (práctica) [E]
    int prerace_no_fast_days = 3;      // sin rápido en los 3 días previos a una carrera [I]
    int postrace_no_fast_days = 5;     // sin rápido en los 5 días siguientes a una carrera; el siguiente, libre [I]
    int p4_slow_days = 28;             // P4: ~4 semanas de trabajo lento tras > 60 d sin rápido (Morrice-West 2020: 4,0) [E]
    int p4_block_gap_days = 14;        // hueco sin sesiones que abre un bloque nuevo de trabajo [I]
    int p7_window_days = 21;           // P7: 21 d (prudente 30) con 1 rápido/semana tras volver (Carrier 1998 [E-r]) [I]
    double p7_distance_fraction = 0.75;// P4/P7: «distancia reducida» = 75 % de la mediana propia anterior [I]
    int p5_window_days = 60;           // P5: media diaria de distancia rápida en 60 d (Estberg 1998 [E-r])
    double p5_percentile = 75;         // P5: frente al P75 propio [I]
    int p5_min_history_days = 180;     // P5: historia mínima para el P75 propio [I]
    int p6_break_min_days = 40;        // P6: descanso ≥ 40 d sin sesiones (6,3 semanas, IC 5,7–6,8; Morrice-West 2020) [E/I]
    int p6_interval_days = 183;        // P6: ~2 descansos al año (1,9–2,1; Morrice-West 2020) [E]; corte [I]
    double dm1_fast_max_m = 400;       // DM1: rápidos cortos de 200–400 m en 2 años (Oliveira 2006 [E], Boston 2000 [E-r]) [I]
    int dm4_weeks = 12;                // DM4: escalones antes de 12–16 semanas de preparación (Oliveira 2006, n = 42) [E/I]
    double dm4_from_m = 500, dm4_to_m = 700;   // DM4: aviso al pasar de ≈ 500 a ≥ 700 m [E/I]
    double dm2_ratio = 1.5;            // DM2: subida brusca frente a la media acumulada propia [I]
    double dm2_min_fast_m = 200, dm2_min_canter_m = 2000;   // DM2: volumen mínimo de la ventana para avisar [I]
    int dm2_min_history_days = 28;     // DM2: historia propia mínima antes de la ventana [I]
    int age_years = -1;                // edad de carreras (opción «edad_anos»); -1: sin dato
    long birth_day = -1000000;         // fecha de nacimiento (opción «fecha_nacimiento»); edad = año de referencia − año
    bool has_birth = false;            //   de nacimiento (convenio del 1 de enero, hemisferio norte) [OFICIAL]
    // Capa 3 (TRAINING 1.22.0, KB 1.49.0): explicación y confianza de la propuesta. Todo [I] (diseño del estudio
    // ampliado 18/11: «confianza según las semanas de datos comparables»); sin calibrar.
    bool explain = true;               // opción planificador.explicacion
    int ex_weeks_window = 8;           // EX2: semanas que se miran hacia atrás [I]
    int ex_high_weeks = 6;             // EX2: ALTA con ≥ 6 semanas con datos de carga [I]
    int ex_mid_weeks = 3;              // EX2: MEDIA con ≥ 3 semanas [I]
    double ex_high_coverage = 0.8;     // EX2: ALTA con ≥ 80 % de las sesiones de 28 d con bloque de carga GNSS [I]
    double ex_mid_coverage = 0.5;      // EX2: MEDIA con ≥ 50 % [I]
    std::string ex_cap = "MEDIA";      // EX2: tope mientras las pautas no estén calibradas con datos propios [I]
    double ex_watch_fraction = 0.9;    // EX1: CERCA desde el 90 % del umbral de A1/A2 en la proyección [I]
    int ex_v200_days = 30;             // EX3: V200 de los últimos 30 d frente a la mediana de los 60 d anteriores [I]
    // EX4–EX7 (TRAINING 1.30.0, KB 1.59.0): proyección de 60 d con la semana propuesta (A3, P5, A6C y A5/A6) y
    // distancia de las carreras previstas. Todo [I] salvo los umbrales de cada regla, que son los vigentes.
    bool ex_long = true;               // opción planificador.explicacion.proyeccion_60d
    double ex_a6c_watch_margin = 0.05; // EX6: CERCA si el cociente proyectado de A6C queda ≤ 1,6 + 0,05 [I]
    double race_gallop_fraction = 1.0; // EX7: fracción de la distancia de la carrera que cuenta como galope > 14 m/s [I]
    std::vector<std::pair<long, double>> race_distance_m;   // EX7: carreras previstas con distancia (día, m)
    // EX8 (TRAINING 1.31.0, KB 1.60.0): horizonte de varias semanas repitiendo la semana tipo (lo hecho + lo propuesto)
    // para ver en qué semana saltaría cada regla de carga (A1, A2, A3, P5, A6B, A6C). Todo [I] salvo los umbrales.
    int ex_horizon_weeks = 4;          // opción planificador.explicacion.horizonte_semanas (0: apagado; 1–12) [I]
    int ex_horizon_a6b_watch_days = 1; // EX8: A6B CERCA con ≤ 2 + 1 días de galope en 60 d [I]
    // EX9 (TRAINING 1.33.0, KB 1.62.0): desviación de la última sesión frente a su línea base de A7 (zancada a las dos
    // velocidades de referencia) y A8 (últimos 600 m), con las mismas comparables, mediana y umbrales que A7/A8, en el
    // texto de cada rápido propuesto. Informativa [I]: no cambia la propuesta ni el estado.
    int ex_dev_days = 14;              // opción planificador.explicacion.desviacion_dias (0: apagado): antigüedad máxima de la sesión [I]
    // EX10 (TRAINING 1.35.0, KB 1.64.0): cumplimiento del plan, propuesto frente a hecho en las semanas naturales ya
    // cerradas. La propuesta de cada semana se rehace con la historia hasta el domingo anterior (7 días siguientes, sin
    // la semana en curso) y se compara con lo realizado. Descriptivo e INFO [I]: no cambia la propuesta ni el estado.
    // Sirve para calibrar EX2 («≥ 8 semanas de práctica real, propuesto frente a hecho»).
    int adh_weeks = 8;                 // opción planificador.cumplimiento.semanas (0: apagado; 1–26) [I]
    int adh_tolerance_days = 1;        // un rápido hecho a ±1 día del propuesto cuenta como coincidente [I]
    double adh_cap_tolerance_pct = 10; // rápido «sobre el tope» si supera rapido_max_m en más de un 10 % [I]
    double adh_follow_pct = 75;        // semana SIGUE con ≥ 75 % de rápidos coincidentes, sin separaciones cortas ni topes [I]
    double adh_min_coverage = 0.8;     // semana evaluable con ≥ 80 % de sus sesiones con bloque de carga GNSS [I]
    int adh_min_weeks = 4;             // estado global y comparación con la pauta con ≥ 4 semanas evaluadas [I]
    double adh_follow_weeks_fraction = 0.75;   // global SIGUE con ≥ 75 % de las semanas evaluadas en SIGUE [I]
    double adh_target_gap = 1.0;       // aviso de práctica distinta si la mediana de rápidos/semana hechos difiere ≥ 1 del objetivo [I]
  } planner;
  // Prior poblacional ES1 y ES3 (TRAINING 1.13.0, KB 1.40.0): referencia de la población por raza y edad (no por sexo)
  // para la V200 y FC máxima común. Todo SIN CALIBRAR: descriptivo, nivel INFO, nunca cambia el estado del caballo.
  struct PriorStratum {
    std::string stratum;               // PSI_2 | PSI_3 | PSI_4_MAS | ARABE_3 | ARABE_4 | ARABE_5_MAS
    std::string metric = "V200";       // por ahora solo V200
    double mean = NAN, sd = NAN;       // media y DE ENTRE caballos (m/s)
    std::string method;                // método de la fuente (MV1: se avisa si no coincide con el propio)
    std::string label, source;         // etiqueta de evidencia y fuente
  };
  struct PopulationPrior {
    bool enabled = true;
    int window_days = 60;              // ES1: V200 propias usadas para la media (60 d: la V200 de los jóvenes cambia) [I]
    double young_tau2_factor = 2.0;    // ES1: τ² × 1,5–2 en PSI de 2 años y árabes de 3 (menos contracción) [I]
    double hr_max_mean = 220;          // ES3: FC máxima de la población 215–226 lpm (Massie 2024 [E], Mukai 2007 [E-r]) [I]
    double hr_max_sd = 8;              // ES3: DE entre caballos ≈ 8 lpm (Mukai 2007 EE→DE 8,2; Massie 2024 ± 7–9) [E-r/I]
    double hr_max_high_sd = 3.0;       // ES3: FC máxima propia > μ + 3·DE: posible artefacto del ECG (revisar) [I]
    double hr_max_low_sd = 2.5;        // ES3: < μ − 2,5·DE con ≥ N rápidos: quizá no alcanzó su máxima [I]
    double low_pct = 10, high_pct = 90;// ES1: percentiles que separan BAJA / DENTRO / ALTA respecto a la referencia [I]
    std::string breed;                 // opción «raza» (manda sobre la de las sesiones); "" = la de trabajo_pista
    // Por defecto solo hay prior publicado para PSI de 2 años: Kobayashi 2000, 623 ± 55 → 691 ± 64 m/min en 5 meses
    // (media 657 m/min = 10,95 m/s; DE agrupada 59,7 m/min = 0,995 m/s) [E-r]. Los demás estratos se configuran con
    // la media y la DE de la propia cuadra («prior_poblacional.estratos»).
    std::vector<PriorStratum> strata = {
        {"PSI_2", "V200", 10.95, 0.995, "PRUEBA_CAMPO", "E-r", "KOBAYASHI_2000_V200"}};
  } prior;
  // Índice tendinoso heurístico y orden TA1/TA2 (TRAINING 1.14.0, KB 1.41.0): bandas CUALITATIVAS por recuento de
  // componentes presentes (sin pesos ni probabilidades: no hay curva S-N ni OR combinables del tendón [E: Thorpe 2014]).
  // Todo SIN CALIBRAR: nivel INFO, nunca cambia el estado del caballo; no es una predicción de lesiones.
  struct TendonCsa { long day = 0; double csa_mm2 = NAN; std::string limb; };   // ecografía anotada a mano
  struct TendonIndex {
    bool enabled = true;
    int psi_min_age = 3;               // EDAD: PSI ≥ 3 años (Perkins 2005: IRR 6,76 a 4 años y 15,26 a ≥ 5 frente a 2 [E-r]) [I corte]
    int arabe_min_age = 3;             // EDAD: árabes ≥ 3 años; 3–4 = grupo de más casos (Çalışkan 2020a, Pap 2026 [E-r]) [I]
    int arabe_peak_to = 4;
    int prior_injury = -1;             // ANTECEDENTE_TFDS (opción «antecedente_tfds»): -1 sin dato, 0 no, 1 sí (Reardon 2012 [E-r])
    int firm_window_days = 30;         // SUELO_FIRME: trabajos rápidos de los últimos 30 d [I]
    double firm_min_fraction = 0.5;    // presente si ≥ 50 % de los rápidos con going anotado fueron en FIRME o nota DURO [I]
    std::vector<int> summer_months = {6, 7, 8, 9};   // VERANO: jun–sep (hemisferio norte; Reardon 2012/2013 «verano» sin meses [NV]) [I]
    double csa_increase_pct = 10.0;    // ECOGRAFIA_CSA: ≥ +10 % en ≈ 2 meses (Beaumont 2025, trotones [E-r, I-raza]) [I]
    int csa_min_gap_days = 28, csa_max_gap_days = 90;  // pareja de medidas de la misma extremidad separadas 28–90 d [I]
    int csa_max_age_days = 60;         // la última ecografía debe ser de los últimos 60 d [I]
    std::vector<TendonCsa> csa;        // opción «ecografias_tfds»: [{fecha, csa_mm2, extremidad}]
    int fatigue_window_days = 14;      // FATIGA_SESION: último trabajo rápido de los últimos 14 d [I]
    int min_evaluable = 3;             // menos componentes evaluables: SIN_DATOS_SUFICIENTES [I]
    int high_count = 3;                // ≥ 3 presentes: ALTA; 1–2: MODERADA; 0: BAJA [I]
    std::string breed;                 // opción «raza» ("" = la de las sesiones)
  } tendon;
  // NV1 y SO1 (comportamiento) (TRAINING 1.15.0, KB 1.42.0). NV1: A7 y A8 solo suben a VIGILAR si la caída persiste en
  // las `min_sessions` últimas sesiones comparables SEGUIDAS (Hall 2026, StrideSAFE [E-r]: VPP ≈ 0,08–0,09 de una sola
  // carrera frente a 0,74 con 3 salidas seguidas; el corte de 3 es diseño [I]); sin persistencia salen INFO. SO1: cuenta
  // las señales coincidentes de sobrecarga (A9, bajada de peso PE2 y comportamiento anotado por el entrenador) [I];
  // todo SIN CALIBRAR: el bloque es INFO y SO1 nunca cambia el estado.
  struct Persistence {
    bool enabled = true;               // NV1 activo (limita A7/A8); false = comportamiento anterior a 2.0.0-dev51
    int min_sessions = 3;              // sesiones comparables seguidas bajo el umbral [E-r/I]
    bool so1_behaviour = true;         // SO1: tercera señal (comportamiento) [I]
    int behaviour_days = 14;           // ventana de las anotaciones de comportamiento [I]
    int behaviour_min = 2;             // ≥ 2 sesiones anotadas CANSADO / RARO / MAL / IRRITABLE / NO_COMPLETA en la ventana [I]
  } persist;
  // GO2–GO4 (TRAINING 1.17.0, KB 1.44.0): going y estado del terreno. GO2: zancada a la velocidad de referencia con el
  // going (o la penetración medida) como covariable: pendiente propia por mínimos cuadrados con ≥ min_own sesiones y
  // ≥ min_levels niveles, o, en césped, prior de Morrice-West 2020 (zancadas de más por 200 m a igual velocidad [E],
  // convertido a metros de zancada [I]); una zancada corta que se explica por el going más blando no es fatiga. GO3: la
  // descripción oficial del going coincide con la deducida del rendimiento solo en ≈ 51 % (Northrop 2024 [E]); se avisa
  // y, por opción, no se usa en los comparables de GO1. GO4: una mejora de los últimos 600 m en firme frente a los
  // trabajos en going bueno o más blando no implica mejor forma y supone más carga ósea (Morrice-West 2022, Rosanowski
  // 2018 [E]; corte [I]). Todo SIN CALIBRAR: INFO, nunca cambia el estado ni es una predicción de lesiones.
  struct Going {
    bool enabled = true;
    int window_days = 120;             // ventana de las sesiones comparables (misma superficie y franja) [I]
    int min_own = 8;                   // GO2: sesiones con zancada y going para la pendiente propia [I]
    int min_levels = 2;                // GO2: niveles de going distintos para la pendiente propia [I]
    bool prior_turf = true;            // GO2: prior de Morrice-West 2020 en césped si no hay pendiente propia
    // zancadas de más por 200 m a igual velocidad frente a BUENO (Good 4), por nivel FIRME … PESADO, de la tabla 3 de
    // Morrice-West 2020 (frente a sintética: Firm 2 −0,005, Good 4 +0,047, Soft 5 +0,081, Soft 7 +0,293, Heavy 8 +0,442,
    // Heavy 10 +0,642) [E]: FIRME −0,052 (IC amplio, ns), BUENO_BLANDO +0,034, BLANDO +0,246, PESADO +0,495 (media de
    // Heavy 8 y 10); BUENO_FIRME (Good 3) no publicado [NV] → punto medio −0,026 [I]
    double prior_strides_200m[6] = {-0.052, -0.026, 0, 0.034, 0.246, 0.495};
    std::vector<std::string> prior_surfaces = {"CESPED", "HIERBA", "TURF"};
    bool official_in_comparables = true;   // GO3: false = el going OFICIAL no cuenta como estrato de GO1 [I]
    int go4_days = 30;                 // GO4: ventana de la carga en firme [I]
    int go4_min_comparables = 3;       // GO4: trabajos no firmes mínimos para comparar [I]
  } going;
  // ML1 (TRAINING 1.18.0, KB 1.45.0): mano de galope EXPERIMENTAL en la historia. % de zancadas en mano de fuera en curva
  // (por sentido de la curva) de la última sesión frente a la mediana de sus comparables (mismo sentido de pista, signo
  // de la mano fijado), y signo sugerido a partir de las sesiones autocalibradas. Sin validar con vídeo ≥ 120 fps: INFO,
  // nunca cambia el estado ni es un riesgo de lesión. Contexto (no umbral): Parkes 2020 [E], 17,3 % en curva y 20,5 % en
  // recta en mano de fuera (7 PSI, pista antihoraria).
  struct Lead {
    bool enabled = true;
    int window_days = 120;             // ventana de las sesiones comparables [I]
    int min_curve_strides = 12;        // zancadas en curva con mano conocida para que una sesión cuente [I] (= LEAD_V1)
    int min_comparables = 3;           // comparables anteriores para la línea base [I]
    double delta_pp = 10.0;            // cambio de % de mano de fuera en curva que se anota [I] sin calibrar
    bool only_fixed_sign = true;       // solo sesiones con el signo fijado (OPCION) [I]: con CURVAS el % está acotado
    int sign_min_sessions = 3;         // sesiones CURVAS para sugerir un signo [I]
    double sign_min_consistency = 0.80;   // fracción mínima de sesiones con el mismo signo para sugerirlo [I]
  } lead;
  // CC1 (TRAINING 1.19.0, KB 1.46.0): coste cardíaco (latidos por metro) por banda submáxima frente a la línea base
  // propia, ajustado a la velocidad de la última sesión. INFO sin calibrar: nunca cambia el estado.
  struct CardiacCostCfg {
    bool enabled = true;
    int window_days = 90;              // sesiones comparables [I]
    int min_baseline = 3;              // comparables mínimas [I]
    int max_baseline = 10;             // las 10 comparables más recientes [I]
    int recent = 3;                    // sesiones recientes para un cambio sostenido [I]
    double speed_match_pct = 10.0;     // |Δv| ≤ 10 % de la velocidad de la última sesión [I]
    double hr_slope = 6.0;             // lpm por m/s para llevar la FC a la misma velocidad (Lee 2019, medias de 11 PSI [E]; uso [I])
    double te_default_pct = 4.4;       // TE por defecto: CMD95 0,04 sobre 0,325 latidos/m (Poinsard 2026 [E, I-raza])
  } cc;
  // FF1 (TRAINING 1.36.0, KB 1.65.0): respuesta propia a la carga con el modelo impulso–respuesta de Banister
  // (forma − fatiga) ajustado a la V200 del propio caballo. Constantes de tiempo humanas por defecto [I-especie];
  // INFO sin calibrar: nunca cambia el estado del caballo ni la propuesta del planificador.
  struct FitnessFatigueCfg {
    bool enabled = true;
    double tau_fitness_d = 42;         // τ1 de la forma (Banister/Morton, valores humanos habituales [I-especie])
    double tau_fatigue_d = 7;          // τ2 de la fatiga (ídem [I-especie])
    int fit_days = 365;                // ventana de las V200 usadas en el ajuste [I]
    int load_days = 365;               // carga anterior que entra en la forma y la fatiga (≥ 5·τ1 ≈ 210 d) [I]
    int min_points = 8;                // V200 mínimas (3 parámetros + 5 grados de libertad) [I]
    int min_span_days = 28;            // separación mínima entre la primera y la última V200 [I]
    double max_corr = 0.95;            // |r(forma, fatiga)| máxima para separar k1 y k2 [I]
    int horizon_days = 21;             // proyección sin carga para el pico previsto [I]
    double min_trimp_fraction = 0.8;   // fracción de sesiones con TRIMP para usarlo como carga (si no, carga externa) [I]
    std::string load_source = "AUTO"; // AUTO | TRIMP | EXTERNA
    // FF2 (TRAINING 1.37.0, KB 1.66.0): τ propias por rejilla, elegidas por validación cruzada dejando una fuera (PRESS)
    // y comparadas con las τ por defecto. En sombra: solo se aplican al ajuste con «aplicar» = true [I].
    bool own_tau = true;
    int own_min_points = 20;           // V200 mínimas para buscar τ propias (pendiente de FF1) [I]
    double tau1_min_d = 14, tau1_max_d = 84, tau1_step_d = 7;   // rejilla de la forma (Scarf 2019: 16–201 d en ciclistas [I-especie]) [I]
    double tau2_min_d = 2, tau2_max_d = 21, tau2_step_d = 1;    // rejilla de la fatiga (Hellard 2006: IC 6–32 d [I-especie]) [I]
    double min_improvement_pct = 5;    // mejora mínima del error de validación cruzada (τ propias frente a 42/7; modelo frente a la media) [I]
    double near_pct = 5;               // zona casi igual de buena: PRESS ≤ mínimo·(1 + 5 %) → intervalo de τ [I]
    bool apply_own_tau = false;        // usar las τ propias en el ajuste principal (solo si el estado es PROPIAS) [I]
  } ff;
  // EC1 (TRAINING 1.21.0, KB 1.48.0): candidatos ectópicos por 1000 latidos en la recuperación (fiabilidad de lectura
  // media–alta) y en el galope (baja) frente a la línea base PROPIA (tasa agrupada de las sesiones anteriores del mismo
  // estrato: con fase MAXIMA o sin ella). «Por encima» = P(X ≥ k | Poisson con la tasa propia) < p_valor y k ≥ mínimo.
  // INFO sin calibrar [I]: nunca cambia el estado ni el nivel de A11, y nunca es un diagnóstico.
  struct EctopyTrendCfg {
    bool enabled = true;
    int window_days = 120;             // sesiones de la línea base [I]
    int min_baseline = 3;              // sesiones anteriores mínimas [I]
    int max_baseline = 10;             // las 10 más recientes [I]
    int recent = 3;                    // sesiones recientes que se miran para «repetido» [I] (como NV1)
    int min_repeated = 2;              // de las recientes, cuántas por encima para REPETIDO [I]
    int min_beats = 100;               // latidos interpretables mínimos del grupo en una sesión [I]
    int min_candidates = 3;            // candidatos mínimos para «por encima» [I]
    double p_value = 0.01;             // cola de Poisson [I]
    double prior_candidates = 0.5;     // candidatos añadidos a la línea base para que una tasa 0 no lo marque todo [I]
  } ect;
  // ZT2 (TRAINING 1.24.0, KB 1.52.0): tendencia PROPIA de la longitud de zancada por tramos (ZT1, bloque «zancada_tramos»
  // del análisis) a la velocidad de la última sesión, por aire (TROTE, GALOPE). L' = L + b·(v_ult − v) con b propia
  // (regresión entre sesiones, ≥ min_propia sesiones y DE de v ≥ min_de_v) o publicada: galope +0,359 m por m/s (Pfau 2024,
  // PSI outriders [E]); trote +0,46 m por m/s (Gmel 2024, Franches-Montagnes en cinta [E, I-raza]). Comparables: misma
  // superficie y franja, condiciones mecánicas (peso, jinete, going, pendiente) y |Δv| ≤ dif_velocidad_pct. CMD95 =
  // 1,96·√2·TE (TE propio RB1; sin él, te_defecto_pct [I]: no hay TE entre días publicado [NV]). INFO sin calibrar: nunca
  // cambia el estado del caballo ni es una predicción de lesiones.
  struct StrideTrendCfg {
    bool enabled = true;
    int window_days = 90;              // sesiones comparables [I]
    int min_baseline = 3;              // comparables mínimas [I]
    int max_baseline = 10;             // las 10 comparables más recientes [I]
    int recent = 3;                    // sesiones recientes para un cambio sostenido [I] (como NV1 y CC1)
    int min_segments = 2;              // tramos ZT1 usados mínimos del aire en la sesión [I] (≥ 400 m con 200 m por tramo)
    double speed_match_pct = 10.0;     // |Δv| ≤ 10 % de la velocidad de la última sesión [I]
    double slope_gallop = 0.359;       // m por m/s al galope (Pfau 2024 [E], PSI outriders; transferencia [I])
    double slope_trot = 0.46;          // m por m/s al trote (Gmel 2024 [E, I-raza], cinta rodante; transferencia [I])
    int min_own = 8;                   // sesiones del aire para la pendiente propia [I] (como PL3 y GO2)
    double min_own_sd_v = 0.5;         // DE mínima de la velocidad entre sesiones para la pendiente propia (m/s) [I]
    double te_default_pct = 2.0;       // TE por defecto [I] (ZT1 ≈ 1–1,5 % de medida + variación biológica [NV])
  } zt;
  // PA2 (TRAINING 1.25.0, KB 1.54.0): tendencia PROPIA del perfil aceleración–velocidad de la sesión (PA1, bloque
  // «perfil_aceleracion» del análisis). Métrica principal: potencia de la envolvente p = a·v (W/kg); secundaria: A0.
  // Comparables: perfil válido, misma superficie y franja, velocidad máxima observada a ±dif_vmax_pct de la última (el
  // perfil depende de hasta qué velocidad llegó la sesión) en dias_ventana. Cambio = (última − mediana)/mediana. Ruido:
  // CMD95 = 1,96·√2·TE con TE por defecto 6 % [I] «no propio» (TE entre días del perfil A–V en caballos [NV]).
  // INFO sin calibrar: nunca cambia el estado del caballo ni es una predicción de lesiones.
  // ZF2 (TRAINING 1.27.0, KB 1.56.0): factor PROPIO de cadencia del caballo = mediana de la razón de ciclos de ZF1
  // (zancadas medidas por la cincha / las del modelo de Witte 2006 en el mismo tiempo) de las sesiones válidas en
  // dias_ventana (las max_sesiones más recientes; ≥ min_sesiones). Estado COMO_EL_MODELO si |factor − 1| < aviso_pct;
  // si no, MAS_CICLOS / MENOS_CICLOS; DISPERSO si la DE entre sesiones supera dispersion_max_pct (cincha o terreno
  // inestables). Con factor: fatiga ósea de 7 d «con zancada propia» = Σ7d %SBFL × factor. EN SOMBRA e INFO: nunca
  // sustituye al índice oficial (A3/A5) ni cambia el estado; no es un riesgo de lesión. Cortes [I] sin calibrar.
  struct BoneCadenceCfg {
    bool enabled = true;
    int window_days = 120;             // [I]
    int min_sessions = 3;              // [I]
    int max_sessions = 10;             // [I]
    double note_pct = 5.0;             // [I] ≈ 2 DE entre caballos de la duración de zancada (2,8 %, Morrice-West EVJ [E])
    double max_spread_pct = 6.0;       // [I] DE entre sesiones por encima: DISPERSO (≈ la caída por fatiga de 5–6 %, Takahashi 2021 [E-r])
    // ACTIVADO por el usuario (22/12/2026): la fatiga ósea oficial (7 d y semana habitual) se expresa con el factor propio
    // de cadencia del caballo cuando ZF2 es fiable. El cociente frente a su semana habitual (KB_FATIGA_OSEA_7D) no cambia,
    // porque el factor escala todas las semanas por igual. Opción zancada_medida_oficial.
    bool apply_official = true;
  } zf;
  // OB2–OB3 (TRAINING 1.28.0, KB 1.57.0): modelo óseo B (Pan 2025 / Anwar 2026) con adaptación y reparación, EN SOMBRA.
  // Constantes del modelo [E] en BoneBConfig; el resto, [I] sin calibrar. Ver src/training/bone_b_trend.cpp.
  struct BoneBTrendCfg {
    bool enabled = true;
    BoneBConfig model;
    int window_days = 730;             // [I] historia máxima que se integra
    int stim_days = 7;                 // [I] el estímulo es el de la sesión más rápida de la última semana
    int trend_days = 28;               // [I] formado frente a reparado
    double balance_margin = 0.10;      // [I] ±10 %: EQUILIBRIO
    double start_margin = 0.25;        // [I] intervalo máximo del índice para dar por olvidado el punto de partida
    double start_f = NAN, start_damage = NAN;   // punto de partida central; NaN: TRAS_DESCANSO (0,864 / 0,460)
    double canter_m = 2000.0, canter_speed = 7.5;   // SOLO_CANTER: 7,5 m/s [E]; 2000 m/día [E, cálculo I desde la tabla 4]
    int max_weeks = 26;                // [I] puntos de la serie semanal
    // ACTIVADO por el usuario (22/12/2026): con la tendencia firme, ACUMULA pone al caballo en VIGILAR (AVISO, nunca
    // LIMITAR). Opción modelo_oseo_b_estado.
    bool apply_status = true;
  } ob;
  // SAT2 (TRAINING 1.33.0, KB 1.62.0): saturación de la cincha (SAT1) llevada a la historia. Por sesión con SAT1
  // evaluada en dias_ventana: trabajo RÁPIDO si la v_max de la sesión ≥ v_rapida_m_s. Criterio del protocolo de campo
  // (§6 duovicies): si el peor tramo pasa de limite_tramo_pct en MÁS de frac_frecuente de los trabajos rápidos (≥
  // min_rapidas), los picos de la cincha ±8 g no valen a esa velocidad y la cincha BETA debería ir a ±16 g. Todo [I],
  // INFO, sin calibrar: es un indicador del SENSOR, nunca del caballo; nunca cambia el estado.
  struct SaturationTrendCfg {
    bool enabled = true;
    int window_days = 60;              // [I]
    double v_fast_m_s = 15.0;          // [I] galope rápido del protocolo (≥ 15 m/s); en árabes [I-raza]
    int min_fast = 3;                  // [I] 3 trabajos rápidos por caballo (protocolo §6 duovicies)
    double frequent_frac = 1.0 / 3.0;  // [I] «más de 1 de cada 3 trabajos»
    double run_limit_pct = 0.1;        // [I] mismo límite por tramo que SAT1 (solo para el texto y la sesión DESPRECIABLE)
    int max_series = 20;               // puntos de la serie
  } sat2;
  // SY1 (TRAINING 1.34.0, KB 1.63.0): tendencia propia de la simetría de la señal vertical de la cincha AL TROTE
  // (bloque «simetria» del análisis, grupo TROTE: ln(A1/A2) y asimetría temporal (d1−d2)/(d1+d2)). Última sesión apta
  // frente a la mediana de sus comparables (misma superficie [E-r, Hardeman 2019], dias_ventana, sin la primera sesión
  // del caballo por habituación [E-r, Hardeman 2019]); z = (x − mediana)/max(1,4826·MAD, suelo); cambio con |z| ≥ k y
  // persistencia en ≥ persist_min de las persist_de últimas aptas. Todo [I], INFO, sin calibrar: la cincha no tiene error
  // típico publicado ni dice qué extremidad cambia (Rhodin 2018); nunca cambia el estado ni da un lado o un diagnóstico.
  struct SymmetryTrendCfg {
    bool enabled = true;
    int window_days = 60;              // [I] la variación crece con el intervalo entre medidas (Pfau 2025 [E-r])
    int last_max_days = 14;            // [I] la última sesión apta debe ser reciente
    int min_windows = 5;               // [I] ventanas regulares de trote por sesión (las mismas que pide «simetria»)
    int min_comparables = 3;           // [I]
    int max_comparables = 8;           // [I]
    double k = 2.0;                    // [I] ≈ percentil 90–95 de las diferencias entre días (Sepulveda Caviedes 2018 [E-r])
    double amp_floor = 0.03;           // [I] suelo de la dispersión de ln(A1/A2) (MAD inestable con 3 sesiones)
    double timing_floor = 0.01;        // [I] suelo de la dispersión de la asimetría temporal
    int persist_of = 3, persist_min = 2;   // [I] persistencia (como NV1)
    bool same_surface = true;          // [E-r] Hardeman 2019: la superficie cambia la variación
    bool skip_first = true;            // [E-r] Hardeman 2019: el primer día varía más (habituación)
    int max_series = 20;
  } sy1;
  struct AccelTrendCfg {
    bool enabled = true;
    int window_days = 90;              // [I]
    int min_baseline = 3;              // [I]
    int max_baseline = 10;             // [I]
    double vmax_match_pct = 15.0;      // [I] |Δ v_max observada| ≤ 15 % de la de la última sesión
    double te_default_pct = 6.0;       // [I] sin TE propio publicado ni medido [NV]
  } pa;
  // VD2 (TRAINING 1.38.0, KB 1.67.0): modelo velocidad–duración en la historia. Envolvente de la velocidad media máxima
  // por duración (VD1 de cada sesión) en los últimos dias_ventana y ajuste lineal distancia–tiempo d = CS·t + D′ con
  // las duraciones entre ajuste_min_s y ajuste_max_s. CS = velocidad crítica APARENTE (los trabajos no son pruebas
  // máximas: con datos de entrenamiento la CS sale por debajo, Smyth 2020 [E-r, personas]); D′ = distancia por encima de
  // la CS. Tendencia: CS de esta ventana frente a la de la ventana anterior del mismo largo. Todo INFO y sin calibrar.
  struct SpeedDurationTrendCfg {
    bool enabled = true;
    int window_days = 42;              // [I]
    double fit_min_s = 30.0;           // [I-raza] Lauderdale 1999: pruebas de 30–240 s en trotones en cinta
    double fit_max_s = 240.0;          // [I-raza] (personas: 2–15 min, Lipková 2025 [E-r]); récords de PSI ≈ 1–4 km (Burnley 2023)
    int min_points = 3;                // [E-r] Burnley 2023 / Lipková 2025: ≥ 3 duraciones
    double r2_min = 0.98;              // [I]
    double min_speed_m_s = 8.0;        // [I] puntos de la envolvente por debajo (paso o trote) no entran en el ajuste
    double change_pct = 5.0;           // [I] |Δ CS| para la marca INFO (CV de la CS en campo 0,4 % en personas, Galbraith 2014 [E-r])
    int marks_days = 14;               // [I] la marca solo si la última sesión con curva es reciente
    // VD3 (TRAINING 1.39.0, KB 1.68.0): uso de la D′ aparente por sesión y distancias modeladas con la CS y D′ de VD2.
    // D′ usada = máx sobre las duraciones de la curva VD1 de (v − CS)·D (solo el tramo sobre la CS gasta D′: Jones &
    // Vanhatalo 2017 [E-r, personas]); % de D′ y clase por cortes [I]; tiempo modelado para una distancia
    // t = (d − D′)/CS, solo si cae dentro del rango ajustado (sin extrapolar) [I].
    bool d_use_enabled = true;
    double d_use_moderate_pct = 25.0;  // [I] < 25 % SUAVE
    double d_use_strong_pct = 60.0;    // [I] ≥ 60 % FUERTE
    double d_use_max_pct = 90.0;       // [I] ≥ 90 % CERCA_DEL_MAXIMO
    int strong_days = 7;               // [I] ventana para contar sesiones FUERTES o CERCA_DEL_MAXIMO recientes
    std::vector<double> distances_m = {400, 600, 800, 1000, 1200, 1600, 2000};  // [I] distancias de carreras en llano
    double model_v_max_m_s = 21.0;     // [E] por encima del p98 de la v máxima en carreras de PSI (19,05 m/s, Spence 2012): no físico
  } vd;
  // TC5 y PC4 (TRAINING 1.20.0, KB 1.47.0): coeficientes PROPIOS del caballo. Regresión por mínimos cuadrados, con la
  // fecha como segunda covariable (la forma cambia con el tiempo), de la V200 (en escala logarítmica) y de la FC del
  // canter a igual velocidad frente a la temperatura (TC5), y de la v de los últimos 600 m y de la zancada a la velocidad
  // de referencia frente al peso del jinete con equipo (PC4), más la diferencia entre jinetes. Solo se estiman con un
  // rango suficiente y sesiones en los dos extremos. SIN CALIBRAR [I]: se informan y NUNCA se aplican a A7, A8 ni A9.
  struct OwnCoef {
    bool enabled = true;
    int window_days = 365;             // sesiones usadas (un año: abarca estaciones) [I]
    int min_sessions = 6;              // sesiones mínimas por métrica (≥ 3 frescas y ≥ 3 con calor, estudio 28/11) [I]
    int min_per_end = 3;               // sesiones mínimas en cada tercio extremo del rango [I]
    double temp_range_c = 8;           // TC5: rango mínimo de temperatura (o WBGT) entre sesiones [I]
    double weight_range_kg = 4;        // PC4: rango mínimo del peso del jinete con equipo (> 3 kg de PC2) [I]
    bool time_trend = true;            // la fecha entra como covariable (separa estación y forma) [I]
    double ref_temp_c = 15;            // TC5: temperatura de referencia del valor «llevado a» (solo informativo) [I]
    bool wbgt = false;                 // TC5: covariable WBGT (medido o estimado) en lugar de la temperatura [I]
    int rider_min_sessions = 3;        // PC4: sesiones mínimas de cada jinete para compararlos (estudio 28/11) [I]
    double collinear_r = 0.8;          // |r| entre la covariable y la fecha por encima del cual se avisa de confusión [I]
  } coef;
};

// Métricas de un aire dentro de una sesión. NaN = no disponible.
struct GaitSummary {
  double duration_s = 0, distance_m = 0;
  double speed_mean = NAN, speed_max = NAN, stride_length_m = NAN, cadence_hz = NAN;
  double cycle_corr = NAN, interval_cv = NAN;   // regularidad (mediana ponderada por duración de segmentos)
};

// Trabajo en pista de la sesión (bloque "trabajo_pista" del análisis): entrenamiento de caballos de carreras.
struct RaceSummary {
  bool present = false;
  std::string breed;                            // GENERICO | PSI | ARABE
  double vedba_load_gmin = NAN, vedba_gallop_g = NAN;
  double gallop_left_s = 0, gallop_right_s = 0; // tiempo girando a cada mano en galope
  int lead_left = 0, lead_right = 0, lead_changes = 0;
  double wrong_lead_curve_pct = NAN;
  std::string lead_calibration;
  double lead_sign = 0, lead_agreement = NAN;   // signo aplicado y acuerdo en curvas (LEAD_V1)
  // ML1 (TRAINING 1.18.0, KB 1.45.0): bloque «mano.ml1» del análisis; ml1_present = false en análisis anteriores
  bool ml1_present = false;
  int ml1_cl_n = 0, ml1_cl_out = 0, ml1_cr_n = 0, ml1_cr_out = 0, ml1_st_left = 0, ml1_st_right = 0;
  double ml1_time_left_pct = NAN;
  std::string ml1_dir, ml1_dir_source;           // ANTIHORARIO | HORARIO ; OPCION | DEDUCIDO
  int efforts = 0, fast_efforts = 0;
  double vmax = NAN, best_200_s = NAN, dist_fast_m = 0, dist_work_m = 0;
  double fatigue_pct = NAN;                     // del trabajo con mayor velocidad
  double v_last_600 = NAN;                      // últimos 600 m del trabajo rápido más veloz (A8, KB 1.5.0)
  // VF1–VF3 (TRAINING 1.9.0, KB 1.36.0): trabajo rápido de referencia (el de mayor v_max) para la velocidad final
  // relativa. NaN en análisis anteriores.
  double vf_dist_m = NAN, vf_v_mean = NAN, vf_v_last_200 = NAN, vf_v_last_400 = NAN, vf_v_last_600 = NAN;
  std::string vf_geom_200;             // GN1 (KB 1.38.0): RECTA | CURVA | MIXTA del último 200 m ("" = desconocida)
  double ref_speed[2] = {NAN, NAN}, sf_ref[2] = {NAN, NAN}, sl_ref[2] = {NAN, NAN};
  double sf_at_vmax = NAN, sl_at_vmax = NAN, vert_disp_m = NAN;
  int impacts = 0, lateral_jolts = 0, saturations = 0;
  // SAT2 (TRAINING 1.33.0, KB 1.62.0): SAT1 de la sesión (trabajo_pista.cincha.saturacion_galope con «evaluada»).
  bool sat_eval = false;
  long sat_gallop_n = 0, sat_gallop_sat = 0;   // muestras de galope y saturadas (≥ 7,9 g en algún eje bruto)
  int sat_runs = 0, sat_runs_bad = 0, sat_clipped = 0;   // tramos de galope, tramos > 0,1 % y zancadas con pico no fiable
  double sat_max_run_pct = NAN;                // % del peor tramo
  // estructura del entrenamiento
  double warmup_s = NAN, cooldown_s = NAN;
  int reps = 0, fast_reps = 0;
  double vmax_drop_pct = NAN, stride_drop_pct = NAN, recovery_mean_s = NAN;
  bool warmup_short = false;
  // recorrido (líneas de salida y meta)
  std::string course_name;
  int passes = 0;
  double best_pass_s = NAN, best_pass_speed = NAN, best_pass_fatigue_pct = NAN;
  // base científica KB-1 (bloque "base_cientifica" de trabajo_pista; NaN en análisis anteriores)
  double kb_race_pace = NAN, kb_band_m[KB_BANDS] = {NAN, NAN, NAN}, kb_canter_m = NAN, kb_gallop_m = NAN;
  double kb_bone_pct = NAN, kb_bone_low_pct = NAN, kb_strides = NAN;
  // CG2 (KB 1.30.0): bandas de velocidad de Morrice-West 2020; NaN en análisis anteriores
  double kb_cg_band_m[KB_CG_BANDS] = {NAN, NAN, NAN, NAN, NAN, NAN};
  double kb_hs_m = NAN;                         // metros de trabajo rápido (≥ 13,3 m/s en PSI)
  std::string kb_cg_scale;                      // ABSOLUTAS_PSI | RELATIVAS_V_CARRERA
  // ZF1 (KB 1.56.0): zancada medida por la cincha en el rango validado del hueso (solo si «valido»); NaN si no
  double kb_zf_ratio = NAN, kb_zf_coverage = NAN, kb_zf_bone_pct = NAN; int kb_zf_strides = 0;
  // OB1 (KB 1.57.0): daño base (σ0 139, sin E_nom/E) y velocidad de estímulo; NaN en análisis anteriores
  double kb_ob_damage0 = NAN, kb_ob_vstim = NAN;
};

// ECG de la cincha 0.5.x (bloque "cardio" del análisis, motor 2.0.0-dev29). NaN / vacío = no disponible.
struct CardioSummary {
  bool present = false;
  std::string quality;                          // BUENA | UTILIZABLE | POBRE | NO_UTILIZABLE
  double v200 = NAN;                            // método principal (CRUCE_200_10S, Poinsard 2026), NO VALIDADA
  std::string v200_method;
  bool v200_warmup_ok = false;                  // WU1 (atributo)
  double v200_regression = NAN;                 // REGRESION_FC_VELOCIDAD (aparte)
  double vhrmax = NAN;
  std::string vhrmax_method;
  double hr_peak = NAN;
  double recovery_hr[6] = {NAN, NAN, NAN, NAN, NAN, NAN};   // 1, 2, 4, 5, 10 y 15 min
  int ectopy_candidates = 0;
  std::string ectopy_level, ectopy_text;        // candidatos a revisar; nunca un diagnóstico
  // CG1 (KB 1.30.0, cardio 1.1.0): TRIMP de la sesión y su histograma de FC (para recalcular con la FC propia)
  double trimp = NAN, trimp_coverage_pct = NAN;
  std::vector<std::pair<double, double>> hr_hist;   // [límite inferior lpm, segundos]
  // Cinética de la FC (cardio 1.2.0, KB 1.33.0); NaN / vacío en análisis anteriores
  double warmup_s = NAN, warmup_m = NAN, warmup_hr = NAN, high_hr_still_s = NAN;   // WU2
  double warmup_speed = NAN;                    // WU3B (KB 1.55.0): velocidad media del calentamiento (m/s)
  double fw_hr = NAN, fw_speed = NAN;           // FW1
  double tau_s = NAN, tau_r2 = NAN;             // CF2
  double thr100_s = NAN;                        // RC1
  double hr_basal = NAN;                        // CG1-FB (cardio 1.6.0): FC basal en pista (lpm)
  // CC1 (cardio 1.4.0, KB 1.46.0): FC y velocidad medias por banda submáxima; V150. NaN en análisis anteriores
  double cc_hr[3] = {NAN, NAN, NAN}, cc_speed[3] = {NAN, NAN, NAN};   // TROTE | CANTER | GALOPE_MEDIO
  double v150 = NAN;
  std::string cooldown_class;                   // WU4: PARADO | PASO | TROTE
  // EC1 (cardio 1.5.0, KB 1.48.0): latidos, candidatos y complejos por fase (CALENTAMIENTO, MAXIMA, RECUPERACION_0_2MIN,
  // RECUPERACION_TARDIA); interpretable −1 = sin dato (análisis anteriores), 0/1 = puerta de calidad de la fase
  int ph_beats[4] = {0, 0, 0, 0}, ph_cand[4] = {0, 0, 0, 0}, ph_complex[4] = {0, 0, 0, 0}, ph_interp[4] = {-1, -1, -1, -1};
};

// ZT1 (bloque «zancada_tramos» del análisis, motor 2.0.0-dev62): resumen por aire de los tramos usados. NaN = sin dato.
static const int ZT_GAITS = 2;         // 0 TROTE, 1 GALOPE
struct StrideSegSummary {
  int used = 0;                        // tramos usados en el resumen de ZT1
  double length_m = NAN, speed_m_s = NAN, rel_unc = NAN, distance_m = NAN;
};
const char* stride_trend_gait_name(int k);

// PL3B / PL4B (TRAINING 1.29.0): estadísticos suficientes de las zancadas de galope de la sesión (v ≥ v_trabajo), centrados
// en la sesión: n, medias y sumas de productos cruzados. Permiten la regresión intra-sesión agrupada sin guardar la lista.
struct StridePairStats { int n = 0; double v_mean = NAN, l_mean = NAN, f_mean = NAN, sxx = 0, sxl = 0, sxf = 0; };
struct StridePeakStats { int n = 0, excluded = 0; double v_mean = NAN, p_mean = NAN, sxx = 0, sxp = 0; };
struct StrideSample { double v = NAN, l = NAN, f = NAN, peak_g = NAN; bool clipped = false; };
// Calcula los estadísticos de PL3B (v, l, f válidos) y PL4B (picos no recortados y sin atípicos > mediana + k·1,4826·MAD).
void training_stride_stats(const std::vector<StrideSample>& z, double v_min, double outlier_k, StridePairStats* pl3, StridePeakStats* pl4);

// SY1 (TRAINING 1.34.0): grupo TROTE del bloque «simetria» del análisis (IMU de menor id con ese grupo).
struct SymTrot {
  bool present = false;
  int imu = 0, windows = 0;
  double amp = NAN, amp_iqr = NAN;     // ln(A1/A2): mediana e IQR entre ventanas
  double timing = NAN, half = NAN;     // asimetría temporal y similitud de mitades (medianas)
};

struct SessionSummary {
  std::string id, horse, rider, date_utc;       // date_utc ISO-8601 (AAAA-MM-DD[THH:MM:SSZ])
  long day = 0;                                 // días desde 1970-01-01 (calculado)
  double moving_s = 0, distance_m = 0, speed_max = NAN;
  double high_speed_m = 0;                      // metros por encima de high_speed_m_s (segmentos)
  GaitSummary gait[3];
  int accel_events = 0, decel_events = 0, lateral_peaks = 0;
  double accel_peak = NAN, decel_peak = NAN;    // m/s² (trayectoria GNSS)
  std::string gnss_quality, imu_quality;        // del bloque "calidad" del análisis
  bool has_imu = false;
  // Valoración del entrenador (opcional)
  double rpe = NAN;                             // 1..10
  std::string state, note;                      // BIEN | CANSADO | RARO | COJERA | … texto libre
  std::string surface, track_state;             // pista
  SymTrot sym;                                  // SY1 (TRAINING 1.34.0): simetría de la cincha al trote
  // Ficha de campo (TRAINING 1.1.0, todo opcional; la app la pasa en «extra»). Vacío / NaN = sin anotar.
  std::string session_type;   // TRABAJO | TRABAJO_REFERENCIA_1000 | CARRERA | TRIAL | DESCANSO_ACTIVO
  std::string beach_band;     // franja de playa: ORILLA_FIRME | HUMEDA_PROFUNDA | SECA_PROFUNDA | TRANSICION
  std::string track_direction;   // ML1 (TRAINING 1.18.0): sentido de la pista de la ficha (pista.sentido): ANTIHORARIO | HORARIO
  std::string going;          // FIRME | BUENO_FIRME | BUENO | BUENO_BLANDO | BLANDO | PESADO
  std::string going_source;   // GO3 (TRAINING 1.17.0): OFICIAL | JINETE | MEDIDO ("" = sin anotar)
  double penetration = NAN;   // GO2/GO3: penetración del penetrómetro o del GoingStick (nunca la cizalla); NaN = sin medir
  std::string tide_time;      // HH:MM (hora local) de la bajamar o pleamar de referencia
  std::string tide_type;      // BAJAMAR | PLEAMAR
  // AVO BEACH 1.0.0 (motor dev36): franja AUTOMÁTICA (GPS + líneas de playa + marea) y marea del trabajo (predicción).
  bool beach_band_auto = false;   // true = beach_band viene del análisis; la ficha de campo la sustituye
  std::string tide_level;         // BAJA | MEDIA | ALTA en el inicio del trabajo
  std::string tide_trend;         // SUBE | BAJA
  double tide_height_m = NAN;
  double beach_band_pct = NAN;    // % de los metros del trabajo en la franja dominante (solo franja AUTO; PL6)
  // PL2 (TRAINING 1.5.0): registro del suelo de la playa en la ficha de campo. NaN / vacío = sin anotar.
  double soil_moisture_pct = NAN; // humedad volumétrica del suelo (sonda TDR, media de 3–5 lecturas en la franja)
  double rain_48h_mm = NAN;       // lluvia de las 48 h anteriores
  std::string ground_note;        // nota del jinete sobre el suelo: DURO | NORMAL | BLANDO | PROFUNDO
  // PD1 (TRAINING 1.12.0, KB 1.39.0): perfil de pendiente del trabajo (bloque «pendiente» del análisis, AUTO) o de la
  // ficha de campo (pista.cuesta, MANUAL, que manda). Vacío = desconocido (análisis anteriores o sin altitud RTK).
  std::string slope_profile;      // LLANO | SUBIDA | BAJADA | ONDULADO
  double slope_grade_pct = NAN;   // pendiente neta del trabajo de referencia (%)
  bool slope_auto = false;
  double temperature_c = NAN, humidity_pct = NAN;
  double wbgt_c = NAN;            // TC1 (TRAINING 1.7.0): WBGT medido, si la ficha lo trae (condiciones.wbgt_c)
  double rider_kg = NAN, horse_kg = NAN;        // peso del jinete (con equipo) y peso corporal del caballo
  std::string horse_kg_moment;                  // PE1 (TRAINING 1.8.0): MATINAL_AYUNAS | OTRO | "" (sin anotar)
  double transport_h = NAN;                     // PE3: horas de transporte del día de la sesión (ficha «transporte.horas»)
  std::string incident_type, incident_text;     // NINGUNA | TROPIEZO | CAIDA | ESPANTADA | COJERA | HERRAJE | EQUIPO | OTRA
  bool counts_as_race() const { return session_type == "CARRERA" || session_type == "TRIAL"; }
  RaceSummary race;
  CardioSummary cardio;
  StrideSegSummary zt[ZT_GAITS];      // ZT2 (TRAINING 1.24.0): longitud de zancada por tramos de ZT1
  // PA2 (TRAINING 1.25.0): perfil aceleración–velocidad válido de la sesión (PA1); NaN = sin perfil válido
  double pa_a0 = NAN, pa_s0 = NAN, pa_power = NAN, pa_vmax = NAN;
  // VD2 (TRAINING 1.38.0): curva de velocidad media máxima por duración de la sesión (VD1): (duración s, v m/s)
  std::vector<std::pair<double, double>> vd;
  // VD4 (motor 2.0.0-dev82, TRAINING 1.40.0): balance de D′ de la sesión (análisis, velocidad_duracion.balance_d_prima)
  double vd_bal_used_pct = NAN, vd_bal_min_m = NAN, vd_bal_cs = NAN, vd_bal_dp = NAN;
  std::string vd_bal_cls;             // vacío = sin balance
  StridePairStats zpairs;             // PL3B (TRAINING 1.29.0): pares (v, l, f) de las zancadas de galope
  StridePeakStats zpeak;              // PL4B (TRAINING 1.29.0): pico vertical de la cincha frente a la velocidad
  std::vector<std::string> warnings;
};

// Extrae el resumen de un JSON "avo-equine-analysis" (v1 o v2). false + *err si no es un análisis válido.
bool training_summary_from_analysis(const json::Value& analysis, const TrainingConfig& c, SessionSummary* out, std::string* err);
std::string training_summary_to_json(const SessionSummary& s);
// Lee la ficha de campo de un objeto con la forma del resumen o de «extra» (tipo_sesion, pista.franja, pista.going,
// pista.marea, condiciones, pesos, incidencia). Solo sobrescribe los campos presentes y válidos; los no válidos se
// descartan con un aviso en s->warnings.
void training_read_field_sheet(const json::Value& x, SessionSummary* s);
bool training_summary_from_json(const json::Value& v, SessionSummary* out, std::string* err);

struct Deviation {
  std::string metric;          // p. ej. "TROTE.longitud_tranco_m"
  double value = NAN, baseline = NAN, mad = NAN, z = NAN;
  int n = 0;                   // sesiones de la línea base
  std::string level;           // NORMAL | VIGILAR | REVISAR
  std::string direction;       // MAYOR | MENOR
};

struct SessionLoad {
  double external = 0, srpe = NAN;
  double acute = 0, chronic_weekly = 0, acwr = NAN;      // sobre la carga externa
  double acute_srpe = NAN, chronic_weekly_srpe = NAN, acwr_srpe = NAN;
  double imu = NAN, acute_imu = NAN, chronic_weekly_imu = NAN, acwr_imu = NAN;   // carga VeDBA de la cincha (g·min)
  double monotony = NAN, strain = NAN;
  int rest_days_before = -1;   // días desde la sesión anterior (-1: primera)
};

// CG1–CG3 (KB 1.30.0): carga descriptiva. NaN = sin dato.
struct CgSeries {
  double session = NAN;                // valor de la sesión (o del día de referencia)
  double sum_short = NAN, sum_long = NAN;   // totales de 7 y 30 días
  double ewma_acute = NAN, ewma_chronic = NAN, ratio = NAN;
  double monotony = NAN, strain = NAN;
  int sessions_long = 0, missing_long = 0;  // sesiones con y sin dato en la ventana crónica
  std::string reason;                  // por qué falta el cociente
};
struct CgStatus {
  bool available = false;
  double hr_rest = NAN, hr_max = NAN;
  std::string hr_rest_origin, hr_max_origin;   // POR_DEFECTO | CABALLO | PROPIA_HISTORIA
  int hr_max_sessions = 0;             // trabajos rápidos con FC pico usados para la FC máxima propia
  double hr_basal = NAN;               // CG1-FB: mediana de la FC basal en pista de las sesiones válidas (NaN si < N)
  int hr_basal_sessions = 0;
  double hr_basal_last = NAN;          // la de la última sesión con dato
  bool hr_basal_applied = false;
  CgSeries internal, external;         // TRIMP y metros de trabajo rápido
  double band_short_m[KB_CG_BANDS] = {NAN, NAN, NAN, NAN, NAN, NAN}, band_long_m[KB_CG_BANDS] = {NAN, NAN, NAN, NAN, NAN, NAN};
  std::string scale;
  std::vector<std::pair<long, std::pair<double, double>>> daily;   // día, (metros rápidos, TRIMP) en la ventana crónica
  std::vector<std::string> notes;
};

// Línea base de la playa por franja (TRAINING 1.5.0): una entrada por franja con sesiones en la ventana.
struct BeachStat { double median = NAN, mad = NAN; int n = 0; };
struct BeachBandBaseline {
  std::string band;
  int sessions = 0, auto_n = 0, manual_n = 0, fast_sessions = 0;
  long last_day = -1;
  bool usable = false;                 // PL5: sesiones ≥ min_sessions_band
  BeachStat stride, freq, v600, v200, impacts_km, soil;   // zancada y frecuencia a la 1.ª v de referencia, últimos 600 m, V200, impactos/km, humedad
  BeachStat peak_g;                    // PL4B: pico vertical de la cincha a la velocidad común (g), una por sesión
  double peak_g_effect = NAN;          // PL4B: mediana de la franja − mediana de la franja de referencia (g)
  int stride_n = 0;                    // PL3B: zancadas de la franja usadas en la pendiente
  int pairs = 0;
  double v_mean = NAN, sl_mean = NAN, sf_mean = NAN;   // medias de los pares (v, zancada, frecuencia)
  double sl_adj = NAN, sf_adj = NAN;   // PL3: zancada y frecuencia ajustadas a la velocidad común
  double sl_effect_m = NAN, sf_effect_hz = NAN;   // PL3: efecto de la franja frente a la de referencia
};
struct BeachMark { long day = 0; std::string id, rule, text, evidence; };
struct BeachBaseline {
  bool available = false;
  std::string reason;
  int beach_sessions = 0;
  std::string ref_band;                // ORILLA_FIRME si es utilizable; si no, la franja utilizable con más sesiones
  double slope_sl = NAN, slope_sf = NAN, v_common = NAN;
  std::string slope_origin;            // PROPIA | PFAU_2024
  int pairs = 0;
  std::vector<BeachBandBaseline> bands;
  // última sesión de playa
  std::string last_id, last_band, last_soil_class;
  long last_day = -1;
  double last_impacts_km = NAN, last_impacts_rel = NAN;   // PL4: impactos/km y relativo a la mediana de su franja
  // PL3B: pendiente con las zancadas (intra-sesión)
  int stride_n = 0, stride_sessions = 0;
  double stride_speed_sd = NAN, stride_slope_sl = NAN, stride_slope_sf = NAN;
  // PL4B: pico vertical de la cincha a velocidad común
  std::string peak_slope_origin;       // PROPIA_ZANCADAS | SIN_PENDIENTE
  std::string peak_ref_band;
  int peak_n = 0, peak_sessions = 0;
  double peak_slope = NAN, peak_speed_sd = NAN, peak_v_common = NAN;
  double last_peak_g = NAN, last_peak_v = NAN, last_peak_change_pct = NAN, last_peak_z = NAN;
  std::string last_peak_status;        // COMPARADA | SIN_LINEA_BASE | VELOCIDAD_DISTINTA | SIN_PICOS
  int fast_firm_7d = 0;                // PL6: rápidos en orilla firme en los 7 días hasta la referencia
  std::vector<BeachMark> marks;
  std::vector<std::string> notes;
};
// PL2: clase de humedad del suelo (SECA | MEDIA | HUMEDA, "" sin dato).
std::string training_soil_class(double pct, const TrainingConfig& c);
BeachBaseline training_beach_baseline(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_beach_json(const BeachBaseline& b, const TrainingConfig& c);

// Cinética de la FC en la historia (TRAINING 1.6.0): una entrada por métrica de la última sesión con ECG.
struct HrKinMetric {
  std::string metric, rule, unit, comparable;   // TAU_RECUPERACION (CF2) | THR100 (RC1) | FC_TRAMO_FIJO (FW1)
  double last = NAN, baseline = NAN, mad = NAN, change = NAN;   // change: % (τ, THR100) o lpm (FW1)
  int n = 0;
  int n_intensity_diff = 0;            // WU3B: comparables usadas con calentamiento de intensidad distinta (sin filtro)
  int n_intensity_excluded = 0;        // WU3B: excluidas por intensidad (con warmup_intensity_filter)
  bool marked = false;
  // RB1-CF (TRAINING 1.32.0): TE de la métrica entre las comparables y clase de ruido del cambio
  int te_blocks = 0, te_sessions = 0;
  double te_pct = NAN, te_abs = NAN;   // TE usado: % (τ, THR100) o lpm (FW1)
  std::string te_origin;               // PROPIO | REFERENCIA_HUMANA | SIN_TE
  double mdc = NAN;                    // cambio mínimo detectable al 95 %, en la unidad de «change»
  std::string noise;                   // DENTRO_DEL_RUIDO | FUERA_DEL_RUIDO | "" (sin TE o sin cambio)
  bool suppressed = false;             // marca quitada por estar dentro del ruido (opción)
};
struct HrKinMark { long day = 0; std::string id, rule, text, evidence; };
struct HrKinetics {
  bool available = false;
  std::string reason, last_id, cooldown_class;
  long last_day = -1;
  int ecg_sessions = 0;
  double warmup_m = NAN, warmup_s = NAN;
  // WU3B (KB 1.55.0): intensidad del calentamiento de la última sesión frente a la mediana de sus comparables
  // (misma superficie y franja, condiciones TC/GO comparables, distancia de calentamiento ±warmup_match_pct, ventana)
  struct WarmupIntensity {
    double speed = NAN, hr = NAN;      // velocidad media (m/s) y FC media (lpm) del calentamiento
    double baseline = NAN, change_pct = NAN;   // mediana de la velocidad de las comparables y diferencia relativa (%)
    int n = 0;
    std::string state;                 // PARECIDA | MAS_INTENSA | MENOS_INTENSA | SIN_BASE | SIN_DATO
  } intensity;
  std::vector<HrKinMetric> metrics;
  std::vector<HrKinMark> marks;
  std::vector<std::string> notes;
  int marks_suppressed = 0;            // RB1-CF: marcas quitadas por estar dentro del ruido (opción)
};
HrKinetics training_hr_kinetics(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_hr_kinetics_json(const HrKinetics& k, const TrainingConfig& c);

// Comparables por condiciones (TRAINING 1.7.0): TC1–TC4, PC1–PC3 y GO1.
enum class CondUse { FC = 0, MECANICA = 1 };   // FC: A9, CF2, RC1, FW1 (temperatura, calor, going); MECANICA: A7, A8 (peso, jinete, going)
struct CondInfo {
  double wbgt = NAN;                   // WBGT medido o estimado
  std::string wbgt_origin;             // MEDIDO | ESTIMADO_T_HR | ""
  std::string heat;                    // CALOR | NORMAL | "" (sin dato)
  std::string going_stratum;           // FIRME | BUENO | BLANDO | PESADO | ""
  double cwbw_pct = NAN;               // peso del jinete con equipo / peso corporal × 100
};
struct CondCount {
  int base = 0, kept = 0;              // comparables con los criterios anteriores (superficie, franja, método…) y con las condiciones
  int temperature = 0, heat = 0, going = 0, weight = 0, rider = 0, slope = 0;   // excluidas por cada criterio (la primera que falla)
  bool same_rider = false;             // PC2: se usó solo el mismo jinete
};
// Aproximación del WBGT del Bureau of Meteorology de Australia: 0,567·T + 0,393·e + 3,94, con e (hPa) =
// HR/100 · 6,105 · exp(17,27·T / (237,7 + T)). Supone sol y brisa ligera; tiende a sobrestimar. NaN sin dato.
double training_wbgt_estimate(double temp_c, double humidity_pct);
std::string training_going_stratum(const std::string& going);
CondInfo training_condition_info(const SessionSummary& s, const TrainingConfig& c);
// true si «z» es comparable con «ref» por condiciones; *why = criterio que falla (TEMPERATURA | CALOR | GOING | PENDIENTE | PESO).
bool training_conditions_comparable(const SessionSummary& ref, const SessionSummary& z, CondUse use, const TrainingConfig& c, std::string* why);
// Índices j ≤ i que cumplen «base» y las condiciones; con MECANICA y rider_min > 0, solo el mismo jinete si hay ≥ rider_min.
std::vector<size_t> training_comparables(const std::vector<SessionSummary>& ok, size_t i, CondUse use,
                                         const std::function<bool(const SessionSummary&)>& base, const TrainingConfig& c,
                                         int rider_min, CondCount* cnt);
struct CondRule { std::string rule, metric; CondCount count; };
struct CondMark { long day = 0; std::string id, rule, text, evidence; };
struct ConditionsStatus {
  bool available = false;              // hay una última sesión
  std::string reason, last_id, rider, going;
  std::string slope_profile;           // PD1: perfil de pendiente de la última sesión ("" = desconocido)
  double slope_grade_pct = NAN;
  bool slope_auto = false;
  long last_day = -1;
  double temperature_c = NAN, humidity_pct = NAN, rider_kg = NAN, horse_kg = NAN;
  CondInfo info;
  int acclim_day = -1;                 // TC4: día del periodo de calor (1 = primero); -1: no aplica
  std::vector<CondRule> rules;         // A9 (V200), A7 (zancada), A8 (últimos 600 m), CF2 (τ)
  std::vector<CondMark> marks;
  std::vector<std::string> notes;
};
ConditionsStatus training_conditions(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_conditions_json(const ConditionsStatus& k, const TrainingConfig& c);
std::string training_condition_info_json(const CondInfo& ci);

// Peso corporal (TRAINING 1.8.0): PE1–PE3 y SO1.
struct WeightPoint {
  long day = 0; int minute_utc = -1;
  double kg = NAN, ref_kg = NAN, dev_pct = NAN;
  double trend_kg = NAN, trend_dev_pct = NAN;   // SO3: peso esperado por la tendencia de crecimiento y desvío frente a ella
  int ref_n = 0;
  std::string origin;                  // PESAJE (opción «pesajes») | FICHA (pesos.caballo_kg de una sesión)
  std::string status;                  // VALIDO | NO_MATINAL | TRAS_RAPIDO | GRACIA_TRANSPORTE
  std::string session_id;
};
struct WeightTransport { long day = 0; double hours = NAN, expected_pct = NAN, expected_kg = NAN, first_dev_pct = NAN; long first_day = -1; };
struct WeightMark { long day = 0; std::string rule, level, text, evidence; };
// SO3: tendencia propia de crecimiento (TRAINING 1.16.0).
struct WeightGrowth {
  bool applies = false, evaluated = false;
  int age_years = -1; std::string age_origin;    // FECHA_NACIMIENTO | EDAD_ANOS | ""
  std::string reason;                  // por qué no se evalúa
  int n = 0; long fit_from = -1, fit_to = -1, fit_last = -1;
  double slope_kg_day = NAN, raw_slope_kg_day = NAN, intercept_kg = NAN, resid_sd_kg = NAN;
  bool slope_clamped = false;          // pendiente negativa en el ajuste: se espera peso estable (no pérdida) [I]
  double expected_kg = NAN, dev_pct = NAN;   // último pesaje válido frente a la tendencia
  int extrap_days = 0;
  std::string grade = "SIN_DATOS";     // NORMAL | AVISO | ALTO | SIN_DATOS
  std::string direction;               // BAJA | SUBE | ""
  int run = 0; long run_from = -1;
};
// PE4 (KB 1.51.0): error típico propio del peso corporal.
struct WeightTypicalError {
  bool evaluated = false;
  std::string reason;
  int pairs = 0;
  long from = -1, to = -1;             // primer y último día de los pares usados
  double mean_kg = NAN, mean_diff_kg = NAN, sd_diff_kg = NAN;
  double te_kg = NAN, te_pct = NAN, mdc_pct = NAN;
  int warn_in_noise = -1;              // 1: aviso_pct < CMD; 0: no; -1: sin evaluar
};
struct BodyWeightStatus {
  bool available = false;
  std::string reason;
  double ref_kg = NAN;                 // mediana de los pesajes válidos de los 7 días anteriores a la referencia
  int ref_n = 0;
  long last_day = -1; double last_kg = NAN, last_dev_pct = NAN; std::string last_status;
  std::string grade = "SIN_DATOS";     // NORMAL | AVISO | ALTO | SIN_DATOS (PE2, sin calibrar)
  std::string direction;               // BAJA | SUBE | "" (persistencia de PE2)
  int run = 0;                         // mañanas seguidas con |desvío| ≥ warn_pct en esa dirección
  long run_from = -1;
  bool so1 = false;                    // SO1: A9 (pérdida de forma) y bajada de peso persistente (PE2 o SO3) coinciden
  WeightGrowth growth;                 // SO3
  WeightTypicalError te;               // PE4
  int valid = 0, excluded = 0;
  std::vector<WeightPoint> series;
  std::vector<WeightTransport> transports;
  std::vector<WeightMark> marks;
  std::vector<std::string> notes;
};
// ok: sesiones en orden cronológico; a9: true si A9_PERDIDA_FORMA está activa a la fecha de referencia (SO1).
BodyWeightStatus training_body_weight(const std::vector<SessionSummary>& ok, long at, bool a9, const TrainingConfig& c);
std::string training_body_weight_json(const BodyWeightStatus& w, const TrainingConfig& c);

// Velocidad final relativa (TRAINING 1.9.0): VF1–VF3.
struct FsPar {
  std::string metric;                  // FS_200_PCT | FS_600_PCT | V_ULTIMOS_200M
  double last = NAN, par = NAN, sd = NAN, sd_used = NAN, diff = NAN, diff_sd = NAN;
  int n = 0;
  std::string cls;                     // DENTRO_DEL_RANGO | POR_ENCIMA | POR_DEBAJO | SIN_PAR
};
struct FsPoint {
  long day = 0; std::string id, surface, band, type;
  double dist_m = NAN, v_mean = NAN, v200 = NAN, v600 = NAN, fs200 = NAN, fs600 = NAN;
};
struct FsMark { long day = 0; std::string rule, text, evidence; };
struct FinalSpeedStatus {
  bool available = false;
  std::string reason, last_id, surface, band, type;
  long last_day = -1;
  double dist_m = NAN, v_mean = NAN, v200 = NAN, v400 = NAN, v600 = NAN, fs200 = NAN, fs600 = NAN;
  std::string geom200;                 // GN1: geometría del último 200 m de la sesión ("" = desconocida)
  int geom_excluded = 0;               // GN1: comparables con último 200 m de otra geometría (fuera del par del 200 m)
  int comparables = 0;                 // sesiones comparables del par (antes del mínimo)
  CondCount count;                     // exclusiones por condiciones (PC2, GO1)
  std::vector<FsPar> pars;
  std::vector<FsPoint> series;
  std::vector<FsMark> marks;
  std::vector<std::string> notes;
};
// VF1: FS % = 100 · v final / v media del trabajo; NaN si falta un dato o el trabajo es más corto que min_effort_m.
double training_fs_pct(double v_final, double v_mean, double effort_m, double min_effort_m);
FinalSpeedStatus training_final_speed(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_final_speed_json(const FinalSpeedStatus& f, const TrainingConfig& c);

// Error típico propio (TRAINING 1.10.0, KB 1.37.0): RB1, TE2, MV1. Ver TrainingConfig::TypicalError.
struct TePoint { long day = 0; double value = NAN, temp_c = NAN; };
struct TeBlock { long from = 0, to = 0; int n = 0; double mean = NAN, cv_pct = NAN; };
struct TeEstimate {
  int blocks = 0, sessions = 0, df = 0;  // bloques válidos, sesiones dentro de ellos y grados de libertad Σ(n−1)
  int no_temp = 0;                     // sesiones fuera por no tener temperatura (RB1)
  double te_pct = NAN;                 // TE propio en % (escala log): 100·(e^s − 1); NaN si gl < min_df
  double te_abs = NAN;                 // TE propio en las unidades de la métrica (DE intra-bloque agrupada)
  bool own = false;                    // gl ≥ min_df
  std::vector<TeBlock> detail;
};
// RB1: bloques de puntos en orden cronológico y TE agrupado. fc = true exige temperatura (si require_temperature).
TeEstimate training_te_blocks(const std::vector<TePoint>& pts, bool fc, const TrainingConfig& c);
// RB1-CF (TRAINING 1.32.0): TE de τ/THR100/FW1 sobre sus comparables (bloques de RB1), CMD95 y clase de ruido de m->change.
void hrkin_noise(const std::vector<TePoint>& pts, bool relative, double default_pct, const TrainingConfig& c, HrKinMetric* m);
// TE2: sesión estandarizada = superficie, jinete y temperatura anotados y meseta tras calentamiento suficiente (WU1).
bool training_te2_standardized(const SessionSummary& s);
struct TeMetric {
  std::string metric, unit, group;     // V200 | VHRMAX | RECUPERACION_FC_1MIN | ZANCADA_V_REF_1 | V_ULTIMOS_600M | V_ULTIMOS_200M
  std::string method, surface, band, going, kind, last_id;
  long last_day = -1;
  double last = NAN;
  int comparables = 0;
  TeEstimate est;
  std::string origin;                  // PROPIO | POR_DEFECTO_TE2_ESTANDAR | POR_DEFECTO_TE2_NO_ESTANDAR | SIN_TE
  double te_pct_used = NAN, te_abs_used = NAN, mdc_pct = NAN, mdc_abs = NAN;
  double mdc_own_abs = NAN;            // CMD95 con el TE propio sin el mínimo (el que se compara con A7/A8)
  double fixed_threshold = NAN;        // A7 (m) o A8 (m/s): umbral fijo del motor con el que se compara el ruido propio
  std::string fixed_rule, fixed_class; // A7 | A8; POR_ENCIMA_DEL_RUIDO | DENTRO_DEL_RUIDO
};
struct TypicalErrorStatus {
  bool available = false;
  std::string reason;
  std::vector<TeMetric> metrics;
  std::vector<std::string> notes;
};
TypicalErrorStatus training_typical_error(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_typical_error_json(const TypicalErrorStatus& t, const TrainingConfig& c);

// Prior poblacional ES1 / ES3 (TRAINING 1.13.0, KB 1.40.0). Ver TrainingConfig::PopulationPrior.
struct PriorV200 {
  bool available = false;
  std::string reason;
  std::string method, last_id;         // método de la última V200 (MV1) y su sesión
  long last_day = -1;
  int n = 0;                           // V200 propias del mismo método en la ventana
  double own_mean = NAN, own_sd = NAN; // media y DE propias (DE con n ≥ 2)
  double sigma = NAN;                  // ruido dentro del caballo usado (TE de V200)
  std::string sigma_origin;            // PROPIO | POR_DEFECTO_TE2_ESTANDAR | POR_DEFECTO_TE2_NO_ESTANDAR | POR_DEFECTO_V200_TE
  bool has_prior = false;
  double mu_pop = NAN, sd_pop = NAN, tau = NAN;   // tau = DE usada (con el factor de jóvenes)
  std::string prior_method, prior_label, prior_source;
  bool same_method = false;
  double shrunk = NAN;                 // media contraída hacia la población (Efron & Morris)
  double own_weight = NAN;             // peso del dato propio (0–1)
  double n_half = NAN;                 // sesiones con las que el dato propio pesa el 50 % (σ²/τ²)
  double z = NAN, percentile = NAN;    // posición de la media propia frente a la población
  std::string position;                // BAJA | DENTRO | ALTA
};
struct PriorHrMax {
  bool available = false;
  int sessions = 0, fast_sessions = 0; // sesiones con ECG utilizable y, de ellas, trabajos rápidos
  double own_max = NAN;                // FC pico máxima propia (todas las sesiones utilizables)
  std::string own_id;
  long own_day = -1;
  double z = NAN, percentile = NAN;
  std::string position;                // POR_ENCIMA_DE_LO_PLAUSIBLE | DENTRO | POR_DEBAJO | BAJA_POCOS_RAPIDOS | SIN_DATOS
  double low = NAN, high = NAN;        // límites de la clase DENTRO
};
struct PriorStatus {
  bool enabled = true;
  std::string breed, breed_origin;     // OPCION | SESIONES | ""
  int age_years = -1;
  std::string age_origin;              // FECHA_NACIMIENTO | EDAD_ANOS | ""
  std::string stratum;                 // "" si raza o edad desconocidas
  bool young = false;                  // PSI_2 o ARABE_3 (factor de τ²)
  PriorV200 v200;
  PriorHrMax hrmax;
  std::vector<std::string> notes;
};
// ES1: estrato de la población por raza y edad de carreras ("" si faltan o la raza es GENERICO).
std::string training_prior_stratum(const std::string& breed, int age_years);
PriorStatus training_population_prior(const std::vector<SessionSummary>& ok, long at, const TypicalErrorStatus& te, const TrainingConfig& c);
std::string training_population_prior_json(const PriorStatus& p, const TrainingConfig& c);

// Índice tendinoso heurístico y TA1/TA2 (TRAINING 1.14.0, KB 1.41.0). Ver TrainingConfig::TendonIndex.
struct TendonComponent {
  std::string id;                      // EDAD | REENTRADA | ANTECEDENTE_TFDS | SUELO_FIRME | VERANO | ECOGRAFIA_CSA | FATIGA_SESION
  std::string state;                   // PRESENTE | AUSENTE | SIN_DATO
  double value = NAN;                  // valor numérico del componente (edad, fracción firme, % CSA, mes…) o NaN
  std::string label, source, text;
};
struct TendonStatus {
  bool enabled = true;
  std::string breed, breed_origin;     // OPCION | SESIONES | ""
  int age_years = -1;
  std::vector<TendonComponent> comps;
  int present = 0, evaluable = 0, unknown = 0;
  std::string band, band_max;          // BAJA | MODERADA | ALTA | SIN_DATOS_SUFICIENTES; band_max = si los SIN_DATO fueran presentes
  std::vector<std::string> order;      // TA1/TA2: orden de presentación del resumen de riesgo (TENDON, HUESO)
  std::string order_rule, order_origin;// TA1 | TA2 ; RAZA | POR_DEFECTO
  std::vector<std::string> notes;
};
std::string training_tendon_band(int present, int evaluable, const TrainingConfig& c);
TendonStatus training_tendon_index(const std::vector<SessionSummary>& ok, long at, const KbStatus& kb, const FinalSpeedStatus& fs, const TrainingConfig& c);
std::string training_tendon_index_json(const TendonStatus& t, const TrainingConfig& c);

// NV1 (persistencia de A7/A8) y SO1 con la señal de comportamiento (TRAINING 1.15.0, KB 1.42.0).
// training_nv1_run: x = serie de la métrica en sesiones comparables (orden cronológico, la última es la evaluada).
// Línea base = mediana de las ≤ 12 anteriores a las `window` últimas (≥ min_baseline); «bajo umbral» = x ≤ base − delta.
struct Nv1Run {
  int n = 0, baseline_n = 0, window = 0;
  int hits = 0;                        // sesiones bajo el umbral entre las `window` últimas
  int streak = 0;                      // racha: sesiones seguidas bajo el umbral contando desde la última
  double last = NAN, baseline = NAN, threshold = NAN, drop = NAN;
  bool evaluable = false, persistent = false;
  std::string state;                   // PERSISTENTE | PARCIAL | SIN_CAIDA | SIN_LINEA_BASE | SIN_DATO
};
Nv1Run training_nv1_run(const std::vector<double>& x, double delta, int window, int min_baseline);
// Serie de A7 (metric 0 y 1: zancada a la 1.ª y 2.ª velocidad de referencia) o A8 (metric 2: últimos 600 m) en las
// sesiones comparables con ok[i] (mismos criterios que kb_drift_flags). Vacía si ok[i] no tiene el dato.
std::vector<double> training_drift_series(const std::vector<SessionSummary>& ok, size_t i, int metric, const TrainingConfig& tc);
struct Nv1Metric { std::string rule, metric; double delta = NAN; Nv1Run run; };
struct PersistenceStatus {
  bool enabled = true;
  std::string session_id; long session_day = -1;
  std::vector<Nv1Metric> metrics;      // A7 (2) y A8 (1) de la última sesión dentro de los días agudos
  // SO1
  bool a9 = false, weight_down = false, behaviour = false;
  int behaviour_sessions = 0, signals = 0;
  std::vector<std::string> behaviour_marks;   // «AAAA-MM-DD ESTADO»
  std::string so1_text;
  std::vector<std::string> notes;
};
// GO2–GO4 (TRAINING 1.17.0, KB 1.44.0): going y estado del terreno en la historia. Informativo y sin calibrar.
struct GoingStratumStat { std::string stratum; double median = NAN; int n = 0; };
struct GoingGo2 {
  std::string state = "SIN_DATOS";     // EXPLICADA_POR_GOING | PERSISTE_TRAS_AJUSTE | SIN_CAIDA | SIN_MODELO | SIN_DATOS
  std::string covariate;               // GOING | PENETRACION
  std::string model = "SIN_MODELO";    // PROPIO | PRIOR_CESPED | SIN_MODELO
  double slope = NAN, r2 = NAN;        // m de zancada por nivel de going o por unidad de penetración (PROPIO)
  int n = 0, levels = 0;
  double v_ref = NAN, stride = NAN, x = NAN, x_ref = NAN;
  double baseline = NAN, baseline_adj = NAN, stride_adj = NAN, diff = NAN, diff_adj = NAN, prior_shift_m = NAN;
  std::vector<GoingStratumStat> strata;
  std::string text;
};
struct GoingGo3 { std::string source; bool warn = false; int pool = 0, official = 0; std::string text; };
struct GoingGo4 {
  std::string state = "SIN_DATOS";     // MEJORA_EN_FIRME | SIN_MEJORA | NO_FIRME | SIN_COMPARABLES | SIN_DATOS
  double v600 = NAN, baseline = NAN, gain = NAN;
  int n = 0;
  int fast_30d = 0, fast_firm_30d = 0;
  double firm_m_30d = NAN, firm_fraction = NAN;
  std::string text;
};
struct GoingStatus {
  bool enabled = true;
  std::string session_id, surface, going, stratum; long session_day = -1;
  double penetration = NAN;
  GoingGo2 go2; GoingGo3 go3; GoingGo4 go4;
  std::vector<std::string> notes;
};
// Índice ordinal del going: FIRME 1, BUENO_FIRME 2, BUENO 3, BUENO_BLANDO 4, BLANDO 5, PESADO 6; 0 = desconocido.
int training_going_index(const std::string& going);
// GO2 prior: metros que cambia una zancada de longitud l0 al pasar de BUENO al nivel x (interpolado entre niveles).
double training_going_prior_shift(double l0, double x, const TrainingConfig& c);
GoingStatus training_going(const std::vector<SessionSummary>& ok, long at, int days_since_last, const TrainingConfig& c);
std::string training_going_json(const GoingStatus& g, const TrainingConfig& c);

PersistenceStatus training_persistence(const std::vector<SessionSummary>& ok, long at, int days_since_last, bool a9,
                                       const BodyWeightStatus& w, const TrainingConfig& c);
std::string training_persistence_json(const PersistenceStatus& p, const TrainingConfig& c);

// ML1 (TRAINING 1.18.0, KB 1.45.0): mano de galope experimental en la historia. Informativo y sin validar.
struct LeadSessionStat {
  std::string id, date, direction, direction_source, calibration;
  int curve_n = 0, curve_left_n = 0, curve_right_n = 0;
  double outside_pct = NAN, outside_left_pct = NAN, outside_right_pct = NAN, asym_pp = NAN;
  double straight_counter_pct = NAN, time_left_pct = NAN;
  bool trend_ok = false;
};
struct LeadTrendStatus {
  bool enabled = true;
  bool has_last = false;
  LeadSessionStat last;
  std::string state = "SIN_DATOS";    // SIN_DATOS | NO_APTA | SIN_LINEA_BASE | SIN_CAMBIO | MAS_MANO_DE_FUERA | MENOS_MANO_DE_FUERA
  int comparables = 0;
  double baseline_outside_pct = NAN, baseline_asym_pp = NAN, change_pp = NAN, change_asym_pp = NAN;
  int sign_sessions = 0; double suggested_sign = 0, sign_consistency = NAN;
  std::string text;
  std::vector<std::string> notes;
};
// Sentido de la pista de una sesión: la ficha (pista.sentido) manda sobre el del análisis. "" = desconocido.
std::string training_lead_direction(const SessionSummary& s, std::string* source);
LeadTrendStatus training_lead_trend(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_lead_trend_json(const LeadTrendStatus& l, const TrainingConfig& c);

// CC1 (TRAINING 1.19.0, KB 1.46.0): coste cardíaco a velocidad submáxima. Informativo y sin calibrar.
struct CcPoint { long day = 0; std::string id; double raw = NAN, adjusted = NAN, hr = NAN, speed = NAN; };   // latidos/m
struct CcBand {
  std::string band;                    // TROTE | CANTER | GALOPE_MEDIO
  std::string state = "SIN_DATOS";     // SIN_DATOS | SIN_LINEA_BASE | DENTRO_DEL_RUIDO | SUBE | BAJA | SUBE_SOSTENIDO | MEJORA_SOSTENIDA
  bool has_last = false;
  std::string last_id, surface, beach_band; long last_day = -1;
  double last = NAN, hr = NAN, speed = NAN;         // latidos/m, lpm, m/s
  int comparables = 0, baseline_n = 0;
  double baseline = NAN, change_pct = NAN, change_bpm = NAN;
  bool te_own = false; double te_pct = NAN, mdc_pct = NAN;
  int sustained_n = 0;
  double sustained_baseline = NAN, sustained_pct = NAN, sustained_bpm = NAN, sustained_limit_pct = NAN;
  std::vector<CcPoint> series;
};
struct CardiacCostStatus {
  bool enabled = true, available = false;
  std::string state = "SIN_DATOS", main_band, text;
  std::vector<CcBand> bands;
  std::vector<std::string> notes;
};
CardiacCostStatus training_cardiac_cost(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_cardiac_cost_json(const CardiacCostStatus& t, const TrainingConfig& c);

// FF1 (TRAINING 1.36.0, KB 1.65.0, src/training/fitness_fatigue.cpp): modelo de Banister ajustado a la V200 propia.
struct FfPoint { long day = 0; std::string id; double v200 = NAN, fitness = NAN, fatigue = NAN, fitted = NAN; };
struct FfProjection { int day_offset = 0; double v200 = NAN; };
// FF2 (TRAINING 1.37.0, KB 1.66.0): τ propias por rejilla con validación cruzada dejando una fuera.
struct FfOwnTau {
  bool enabled = true, applied = false, on_edge = false;
  std::string state = "SIN_DATOS";     // DESACTIVADO | SIN_DATOS | POCOS_DATOS | SIN_AJUSTE | EN_BORDE | SIN_MEJORA | PROPIAS
  int combos = 0, valid = 0, near = 0;
  double tau1 = NAN, tau2 = NAN, p0 = NAN, k1 = NAN, k2 = NAN;
  double loo_rmse = NAN, loo_rmse_default = NAN, improvement_pct = NAN;
  double tau1_lo = NAN, tau1_hi = NAN, tau2_lo = NAN, tau2_hi = NAN;
  std::string text;
};
struct FitnessFatigueStatus {
  bool enabled = true, available = false;
  // FF2: τ usadas en el ajuste y validación cruzada (dejar una fuera) del ajuste frente a la media propia
  double tau1_used = NAN, tau2_used = NAN;
  std::string tau_source = "POR_DEFECTO";   // POR_DEFECTO | PROPIAS
  double loo_rmse = NAN, loo_rmse_mean = NAN, cv_improvement_pct = NAN;
  bool peak_validated = false;
  FfOwnTau own;
  std::string state = "SIN_DATOS";     // DESACTIVADO | SIN_DATOS | POCOS_DATOS | NO_IDENTIFICABLE | AJUSTADO
  std::string load_source;             // TRIMP | CARGA_EXTERNA
  int points = 0, span_days = 0, trimp_filled = 0;
  double p0 = NAN, k1 = NAN, k2 = NAN, se_k1 = NAN, se_k2 = NAN, r2 = NAN, rmse = NAN, corr_fg = NAN;
  double fitness_now = NAN, fatigue_now = NAN, net_now = NAN, v200_now = NAN, v200_last = NAN;
  int peak_day_offset = -1; double v200_peak = NAN, peak_gain = NAN;
  std::string text;
  std::vector<FfPoint> series;
  std::vector<FfProjection> projection;
  std::vector<std::string> notes;
};
struct SessionResult;
FitnessFatigueStatus training_fitness_fatigue(const std::vector<SessionResult>& sessions, long at, const TrainingConfig& c);
std::string training_fitness_fatigue_json(const FitnessFatigueStatus& t, const TrainingConfig& c);

// ZT2 (TRAINING 1.24.0, KB 1.52.0): tendencia propia de la longitud de zancada por tramos. Informativo y sin calibrar.
struct ZtPoint { long day = 0; std::string id; double length = NAN, adjusted = NAN, speed = NAN, rel_unc = NAN; int segments = 0; };
struct ZtGait {
  std::string gait;                    // TROTE | GALOPE
  std::string state = "SIN_DATOS";     // SIN_DATOS | SIN_LINEA_BASE | DENTRO_DEL_RUIDO | MAS_LARGA | MAS_CORTA | MAS_LARGA_SOSTENIDA | MAS_CORTA_SOSTENIDA
  bool has_last = false;
  std::string last_id, surface, beach_band; long last_day = -1;
  double last = NAN, speed = NAN, rel_unc = NAN; int segments = 0;
  std::string slope_origin;            // PROPIA | PUBLICADA
  double slope = NAN, slope_r2 = NAN; int slope_n = 0;
  int comparables = 0, baseline_n = 0;
  double baseline = NAN, change_pct = NAN, change_m = NAN;
  bool te_own = false; double te_pct = NAN, mdc_pct = NAN;
  int sustained_n = 0;
  double sustained_baseline = NAN, sustained_pct = NAN, sustained_m = NAN, sustained_limit_pct = NAN;
  std::vector<ZtPoint> series;
};
struct StrideTrendStatus {
  bool enabled = true, available = false;
  std::string state = "SIN_DATOS", main_gait, text;
  std::vector<ZtGait> gaits;
  std::vector<std::string> notes;
};
StrideTrendStatus training_stride_trend(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_stride_trend_json(const StrideTrendStatus& t, const TrainingConfig& c);

// ZF2 (TRAINING 1.27.0, KB 1.56.0): factor propio de cadencia frente al modelo del hueso. En sombra, sin calibrar.
struct ZfPoint { long day = 0; std::string id; double ratio = NAN, coverage = NAN, bone_pct = NAN, bone_pct_measured = NAN; int strides = 0; bool used = false; };
struct BoneCadenceStatus {
  bool enabled = true, available = false;
  std::string state = "SIN_DATOS";     // SIN_DATOS | SIN_LINEA_BASE | COMO_EL_MODELO | MAS_CICLOS | MENOS_CICLOS | DISPERSO
  int sessions = 0;
  double factor = NAN, sd_pct = NAN, deviation_pct = NAN;
  double bone_7d_pct = NAN, bone_7d_own_pct = NAN;
  bool applied = false;                // el índice oficial usa el factor propio (apply_official)
  std::vector<ZfPoint> series;
  std::string text;
};
BoneCadenceStatus training_bone_cadence(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_bone_cadence_json(const BoneCadenceStatus& t, const TrainingConfig& c);

// OB2–OB3 (TRAINING 1.28.0, KB 1.57.0): modelo óseo B sobre la historia. En sombra, sin calibrar.
static const int BONE_B_STARTS = 3;
const char* bone_b_start_name(int k);              // SIN_ENTRENAR | TRAS_DESCANSO | EN_FORMA
BoneBState bone_b_start_state(int k);
struct BoneBPoint { long day = 0; double index = NAN, bone_fraction = NAN; };
struct BoneBScenario { std::string name; int days = 0; double index = NAN, change_pct = NAN, bone_fraction = NAN; };
struct BoneBStatus {
  bool enabled = true, available = false, start_forgotten = false, trend_firm = false;
  bool applied = false;                // ACUMULA firme puso al caballo en VIGILAR (apply_status)
  std::string state = "SIN_DATOS";     // DESACTIVADO | SIN_DATOS | INICIANDO | ACUMULA | EQUILIBRIO | REPARA
  std::string breed, text;
  int sessions = 0, sessions_without = 0, days = 0, session_days = 0;
  long first_day = -1;
  double index = NAN, index_min = NAN, index_max = NAN, bone_fraction = NAN, formed = NAN, repaired = NAN, ratio = NAN;
  std::vector<BoneBScenario> scenarios;
  std::vector<BoneBPoint> series;
  std::vector<std::string> notes;
};
BoneBStatus training_bone_b(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_bone_b_json(const BoneBStatus& t, const TrainingConfig& c);

// SAT2 (TRAINING 1.33.0, KB 1.62.0): saturación de la cincha en la historia. Indicador del sensor, INFO, sin calibrar.
struct SatPoint { std::string id, surface; long day = 0; double vmax = NAN, pct = NAN, max_run_pct = NAN; int runs = 0, runs_bad = 0, clipped = 0; bool fast = false; };
struct SatBand {
  int sessions = 0, with_bad = 0, clipped = 0, runs = 0, runs_bad = 0;
  long samples = 0, saturated = 0;
  double pooled_pct = NAN;             // 100·Σ saturadas / Σ muestras de galope
  double frac_bad = NAN;               // sesiones con algún tramo no fiable / sesiones
  double frac_bad_upper = NAN;         // límite superior de Wilson al 95 % de frac_bad
  double worst_run_pct = NAN;
};
struct SatSurface { std::string surface; int sessions = 0, with_bad = 0; };
struct SaturationTrendStatus {
  bool enabled = true, available = false;
  std::string state = "SIN_DATOS";     // SIN_DATOS | POCOS_DATOS | DESPRECIABLE | OCASIONAL | FRECUENTE
  bool suggest_16g = false;            // FRECUENTE: valorar ±16 g en la cincha BETA (decisión de hardware del usuario)
  long from_day = 0, to_day = 0;
  SatBand fast, slow;
  std::vector<SatSurface> surfaces;    // solo trabajos rápidos
  std::vector<SatPoint> series;
  std::string text;
};
SaturationTrendStatus training_saturation_trend(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_saturation_trend_json(const SaturationTrendStatus& t, const TrainingConfig& c);
double training_wilson_upper(int k, int n, double z = 1.96);

// SY1 (TRAINING 1.34.0, KB 1.63.0): tendencia propia de la simetría de la cincha al trote. INFO, sin calibrar.
struct SymMetric {
  double value = NAN, baseline = NAN, spread = NAN, z = NAN;
  bool floor_used = false, change = false;
  int same_sign = 0;                   // sesiones (de las persist_de últimas evaluables) con |z| ≥ k en el mismo sentido
};
struct SymPoint { std::string id, surface; long day = 0; int windows = 0; double amp = NAN, timing = NAN, z_amp = NAN, z_timing = NAN; };
struct SymmetryTrendStatus {
  bool enabled = true, available = false;
  std::string state = "SIN_DATOS";     // SIN_DATOS | POCOS_DATOS | ESTABLE | CAMBIO_PUNTUAL | CAMBIO_PERSISTENTE
  std::string last_id, surface;
  long last_day = 0;
  int last_windows = 0, evaluated = 0;
  double last_half = NAN;
  SymMetric amp, timing;
  std::vector<std::string> comparables;
  bool coincides_note = false;         // la última sesión trae una valoración o incidencia anotada
  std::string excluded_first;          // id de la primera sesión apta del caballo (habituación), si se excluyó
  std::vector<SymPoint> series;
  std::string text;
};
SymmetryTrendStatus training_symmetry_trend(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_symmetry_trend_json(const SymmetryTrendStatus& t, const TrainingConfig& c);

// PA2 (TRAINING 1.25.0, KB 1.54.0): tendencia propia del perfil aceleración–velocidad. Informativo y sin calibrar.
struct PaPoint { long day = 0; std::string id; double a0 = NAN, s0 = NAN, power = NAN, vmax = NAN; bool comparable = false; };
struct AccelTrendStatus {
  bool enabled = true, available = false;
  std::string state = "SIN_DATOS";     // SIN_DATOS | SIN_LINEA_BASE | DENTRO_DEL_RUIDO | MAYOR | MENOR
  std::string last_id, surface, beach_band; long last_day = -1;
  double last_power = NAN, last_a0 = NAN, last_s0 = NAN, last_vmax = NAN;
  int comparables = 0;
  double base_power = NAN, base_a0 = NAN, change_power_pct = NAN, change_a0_pct = NAN;
  double te_pct = NAN, mdc_pct = NAN;
  std::vector<PaPoint> series;
  std::string text;
};
AccelTrendStatus training_accel_trend(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_accel_trend_json(const AccelTrendStatus& t, const TrainingConfig& c);

// VD2 (TRAINING 1.38.0, KB 1.67.0): modelo velocidad–duración (velocidad crítica aparente y D′) con la envolvente de VD1.
struct VdEnvPoint { double duration_s = NAN, v_m_s = NAN; long day = -1; std::string id; bool used = false; double residual_m = NAN; };
struct VdFit {
  std::string state = "SIN_DATOS";     // SIN_DATOS | POCOS_PUNTOS | AJUSTE_NO_VALIDO | VALIDO
  int sessions = 0, points = 0;
  double cs_m_s = NAN, d_prime_m = NAN, r2 = NAN, resid_sd_m = NAN, d_prime_s = NAN;
  long from_day = -1, to_day = -1;
  std::vector<VdEnvPoint> envelope;
};
struct VdMark { long day = 0; std::string rule, text, evidence; };
struct SpeedDurationStatus {
  bool enabled = true, available = false;
  std::string last_id; long last_day = -1;
  VdFit now, prev;
  std::string trend = "SIN_REFERENCIA"; // SIN_REFERENCIA | DENTRO_DEL_UMBRAL | MAYOR | MENOR
  double change_cs_pct = NAN, change_d_prime_pct = NAN;
  std::vector<VdMark> marks;
  std::vector<std::string> notes;
  std::string text;
  // VD3 (TRAINING 1.39.0): uso de la D′ aparente por sesión y distancias modeladas
  struct DUse { std::string id; long day = -1; double d_used_m = NAN, d_used_pct = NAN, duration_s = NAN, v_m_s = NAN, effort_pct = NAN; std::string cls;
                double bal_used_pct = NAN, bal_cs = NAN, bal_dp = NAN; std::string bal_cls; };   // VD4: balance de la sesión (si lo trae)
  struct DistanceModel { double distance_m = NAN, time_s = NAN, v_m_s = NAN; std::string state; };  // DENTRO_DEL_AJUSTE | FUERA_DEL_AJUSTE | MENOR_QUE_D_PRIMA | VELOCIDAD_NO_FISICA | SIN_MODELO
  bool use_available = false;
  std::vector<DUse> uses;
  std::vector<DistanceModel> distances;
  std::string last_use_class;           // clase de la última sesión con curva de la ventana
  int strong_recent = -1;               // sesiones FUERTE o CERCA_DEL_MAXIMO en los últimos strong_days
  std::string use_text;
};
// VD3: D′ usada por una curva VD1 con CS y D′ dados (expuesto para las pruebas). Devuelve la duración del mejor tramo.
SpeedDurationStatus::DUse training_vd_d_use(const std::vector<std::pair<double, double>>& curve, double cs, double d_prime, const TrainingConfig& c);
// VD3: tiempo y velocidad modelados para una distancia con CS y D′, solo si t cae entre t_min_s y t_max_s (las duraciones
// que entraron de verdad en el ajuste: sin extrapolar) y v ≤ model_v_max_m_s.
SpeedDurationStatus::DistanceModel training_vd_distance(double distance_m, double cs, double d_prime, double t_min_s, double t_max_s, const TrainingConfig& c);
// Ajuste lineal d = cs·t + d′ por mínimos cuadrados (expuesto para las pruebas). false con < 2 puntos o t constante.
bool training_vd_fit_line(const std::vector<double>& t, const std::vector<double>& d, double* cs, double* dp, double* r2, double* sd);
VdFit training_vd_window(const std::vector<SessionSummary>& ok, long from_day, long to_day, const TrainingConfig& c);
SpeedDurationStatus training_speed_duration(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_speed_duration_json(const SpeedDurationStatus& t, const TrainingConfig& c);

// EC1 (TRAINING 1.21.0): tendencia propia de la ectopia por grupo de fases. NaN / −1 = sin dato.
struct EctopyPoint { std::string id; long day = 0; int beats = 0, cand = 0, complex = 0; bool with_max = false; double rate = NAN; std::string state; };
struct EctopyGroup {
  std::string group, reliability, state = "SIN_DATOS";   // RECUPERACION | MAXIMA ; MEDIA_ALTA | BAJA
  bool has_last = false;
  EctopyPoint last;
  int baseline_n = 0, baseline_beats = 0, baseline_cand = 0;
  double baseline_rate = NAN, expected = NAN, p = NAN, ratio = NAN;
  int recent_n = 0, recent_above = 0, recent_complex = 0;
  std::vector<EctopyPoint> series;
};
struct EctopyTrendStatus {
  bool enabled = true, available = false;
  std::string state = "SIN_DATOS", text;
  std::vector<EctopyGroup> groups;
  std::vector<std::string> notes;
};
// P(X ≥ k) con X ~ Poisson(mu). Expuesto para las pruebas.
double poisson_upper_tail(int k, double mu);
EctopyTrendStatus training_ectopy_trend(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_ectopy_trend_json(const EctopyTrendStatus& t, const TrainingConfig& c);

// TC5 y PC4 (TRAINING 1.20.0): coeficiente propio de una métrica frente a una covariable (temperatura, WBGT o peso del
// jinete). NaN = sin dato.
struct OwnFit {
  std::string rule, metric, covariate, unit, expected;   // TC5 | PC4 ; V200 | FC_CANTER | V_ULTIMOS_600 | ZANCADA_V_REF_1 ; ...
  std::string group, state = "SIN_DATOS", reason, text;  // SIN_DATOS | RANGO_INSUFICIENTE | ESTIMADO
  int n = 0, n_low = 0, n_high = 0, df = 0;
  double x_min = NAN, x_max = NAN, ref = NAN;            // ref: velocidad de referencia de FC_CANTER (m/s)
  double slope = NAN, se = NAN, lo = NAN, hi = NAN, r2 = NAN, slope_time = NAN, r_x_time = NAN;
  double slope_pct = NAN, lo_pct = NAN, hi_pct = NAN;    // V200: % por unidad de la covariable
  bool clear = false, collinear = false;
  int coherent = -1;                                     // -1 sin signo esperado o sin estimar; 0 contrario; 1 coherente
  double last = NAN, last_x = NAN, last_at_ref = NAN;    // V200: última y llevada a la temperatura de referencia
  std::string last_id;
};
struct RiderDiff {
  std::string metric, rider_a, rider_b;
  int n_a = 0, n_b = 0;
  double mean_a = NAN, mean_b = NAN, kg_a = NAN, kg_b = NAN, diff = NAN, lo = NAN, hi = NAN, df = NAN;
  bool clear = false;
};
struct OwnCoefStatus {
  bool enabled = true, available = false;
  std::string state = "SIN_DATOS";
  std::vector<OwnFit> fits;
  std::vector<RiderDiff> riders;
  std::vector<std::string> notes;
};
OwnCoefStatus training_own_coefficients(const std::vector<SessionSummary>& ok, long at, const TrainingConfig& c);
std::string training_own_coefficients_json(const OwnCoefStatus& t, const TrainingConfig& c);
// Ajuste por mínimos cuadrados de y frente a x (y la fecha t si use_t). Devuelve false si no hay grados de libertad.
bool training_ols(const std::vector<double>& x, const std::vector<double>& y, const std::vector<double>& t, bool use_t,
                  double* slope, double* se, int* df, double* r2, double* slope_t, double* r_xt);
double training_t975(double df);

struct SessionResult {
  SessionSummary s;
  SessionLoad load;
  double cg_trimp = NAN;       // CG1 recalculado con la FC de referencia de la historia
  std::vector<Deviation> deviations;
  std::string level = "NORMAL";
  std::vector<std::string> reasons;
  KbStatus kb;                 // base científica a la fecha de la sesión
};

struct Trend {
  std::string metric;          // p. ej. "GALOPE.velocidad_media"
  double slope_per_week = NAN, slope_low = NAN, slope_high = NAN;   // Theil-Sen + intervalo aproximado (percentiles 10–90 de pendientes)
  double relative_per_week = NAN;   // pendiente / mediana
  int n = 0;
  std::string direction;       // SUBE | BAJA | ESTABLE | SIN_DATOS
};

// Base del planificador semanal (TRAINING 1.1.0): pautas informativas P1, P3, RT1 y RT3 de la base científica y el
// margen hasta la próxima carrera prevista (A4). Nunca sube el estado; no es un plan automático.
struct PlannerNote { std::string rule, text, evidence; };
struct PlannerStatus {
  bool available = false;              // hay sesiones con el bloque de carga de la base científica
  int fast_days_7d = 0;                // días con sesión rápida en los últimos 7 días
  int days_since_fast = -1;            // -1: ninguna
  int days_between_last_fast = -1;     // separación entre los dos últimos días rápidos (-1: menos de dos)
  long next_race_day = -1;             // próxima carrera prevista (≥ referencia), -1 si no hay
  int days_to_next_race = -1;
  int fast_days_before_race = 0;       // días rápidos ya hechos en los 28 d previos a esa carrera
  int fast_needed = 0;                 // los que faltan para el mínimo de A4
  int days_since_last_race = -1;       // última sesión CARRERA o TRIAL
  std::vector<PlannerNote> notes;
};

// Planificador semanal, capa 2 (TRAINING 1.3.0): propuesta de la semana siguiente. Orientativa y sin calibrar.
struct PlanDay {
  long day = 0;
  std::string type;                    // RAPIDO | LENTO | SUAVE | LIBRE | CARRERA
  std::string reason;
  std::vector<std::string> rules;
  double fast_max_m = NAN;             // distancia rápida máxima propuesta (solo días RAPIDO; NaN: sin tope propio)
  bool done = false;                   // día ya pasado de la semana: lo realizado según las sesiones (no es propuesta)
  double done_fast_m = NAN;            // metros de galope rápido hechos ese día (solo días pasados con datos de carga)
  // Capa 3 (TRAINING 1.22.0): por qué y con qué evidencia (solo días propuestos)
  std::string evidence;                // etiquetas de las reglas del día, p. ej. «E (práctica) / I (objetivo); E-r / I»
  std::string why;                     // explicación con los números
  int days_since_hard = -1;            // días desde el último rápido o carrera anterior (-1: ninguno)
};
// Capa 3 del planificador: proyección de las ventanas de 30 d de A1/A2 con la semana propuesta (EX1).
struct PlanProjection {
  std::string rule, metric;            // A1_CANTER_30D | A2_GALOPE_30D ; CANTER | GALOPE
  long from_day = 0, to_day = 0;       // ventana de 30 d que acaba el último día de la semana
  double done_m = NAN, planned_m = NAN, projected_m = NAN, limit_m = NAN, watch_m = NAN;
  std::string state;                   // DENTRO | CERCA | SUPERA | SIN_DATOS
  std::string label;                   // etiqueta del umbral
  std::string reason;                  // por qué SIN_DATOS
};
// EX4–EX6: proyección de 60 d (A3 rampa 30/30 d, P5 media de 60 d frente al P75 propio, A6C cociente de galope y
// A5/A6 vuelta tras descanso) con lo hecho + la semana propuesta. Informativa: no cambia la propuesta ni el estado.
struct PlanProjectionLong {
  std::string rule;                    // A3_RAMPA | PLANIFICADOR_P5 | A6C_COCIENTE_GALOPE | A5A6_VUELTA
  long from_day = 0, to_day = 0;       // ventana que acaba el último día de la semana (o el último rápido, A6C)
  double done_m = NAN, planned_m = NAN, projected_m = NAN;   // metros de galope rápido (A3: 30 d; P5: 60 d)
  double prev_m = NAN;                 // A3: galope de los 30 d anteriores (todo realizado)
  double older_mean_m = NAN;           // P5: media diaria de la parte de la ventana fuera del último mes
  double value = NAN, limit = NAN, watch = NAN;   // A3 cociente; P5 m/día; A6C cociente (bajo es peor); A5A6 días sin rápido
  double room_m = NAN;                 // A3/P5: metros de galope rápido que aún caben en la ventana sin pasar del umbral
  std::string unit;                    // COCIENTE | M_DIA | DIAS
  int g60 = -1, g90 = -1;              // A6C: días de galope en 60 y 90 d hasta el último rápido (propuesto o hecho)
  long first_fast_day = -1;            // A5A6: primer rápido propuesto
  std::string state;                   // DENTRO | CERCA | SUPERA | SIN_DATOS
  std::string label, reason, text;
};
// EX8: horizonte de varias semanas repitiendo la semana tipo. Informativo: no cambia la propuesta ni el estado.
struct PlanHorizonRule {
  std::string rule;                    // A1_CANTER_30D | A2_GALOPE_30D | A3_RAMPA | PLANIFICADOR_P5 | A6B_POCO_GALOPE_60D | A6C_COCIENTE_GALOPE
  std::string unit;                    // M | COCIENTE | M_DIA | DIAS
  double value = NAN, limit = NAN, watch = NAN;
  std::string state;                   // DENTRO | CERCA | SUPERA | SIN_DATOS
  std::string reason;
};
struct PlanHorizonWeek {
  int week = 0;                        // 1 = semana propuesta
  long from_day = 0, to_day = 0;
  double gallop_m = NAN, canter_m = NAN;   // galope rápido y canter de la semana (hecho + supuesto)
  std::vector<PlanHorizonRule> rules;
};
struct PlanHorizonFirst {
  std::string rule;
  int week_watch = -1, week_over = -1; // primera semana CERCA o peor y primera SUPERA (-1: ninguna en el horizonte)
  long day_over = -1;                  // último día de la primera semana SUPERA
};
struct PlanHorizon {
  bool available = false;
  std::string reason;                  // por qué no hay horizonte
  int weeks = 0;
  double week_gallop_m = NAN, week_canter_m = NAN;   // semana tipo
  int week_fast_days = 0;
  bool races_without_distance = false; // carreras previstas en el horizonte sin distancia (no suman galope)
  int races_in_horizon = 0;
  std::vector<PlanHorizonWeek> wk;
  std::vector<PlanHorizonFirst> first;
  std::string state;                   // peor estado del horizonte
  std::string text;
};
// EX9 (TRAINING 1.33.0): desviación de la última sesión frente a su línea base de A7/A8 (mismas comparables y umbral).
struct PlanBaselineDev {
  std::string rule, metric, unit;      // A7 | A8 ; zancada_v1_m | zancada_v2_m | v_ultimos_600m ; m | m/s
  double last = NAN, baseline = NAN, change = NAN, threshold = NAN;   // change = última − línea base (negativo = por debajo)
  int baseline_n = 0, hits = 0;
  std::string state;                   // SIN_LINEA_BASE | DENTRO | POR_ENCIMA | BAJO_UMBRAL | ALERTA_ACTIVA
};
struct PlanExplanation {
  bool available = false;
  int weeks_window = 0, weeks_with_data = 0;
  int sessions_28d = 0, sessions_28d_load = 0;
  double coverage_28d = NAN;
  int history_days = 0;
  bool age_known = false;
  std::string breed;
  std::string data_confidence, confidence;   // ALTA | MEDIA | BAJA
  std::vector<std::string> limited_by;       // SEMANAS_CON_DATOS | COBERTURA_CARGA | EDAD | RAZA_EXTRAPOLADA | SIN_CALIBRAR
  std::string text;
  std::vector<PlanProjection> proj;
  bool races_without_distance = false;       // carreras previstas en la semana: su distancia no entra en la proyección
  int races_with_distance = 0;               // EX7: carreras previstas de la semana con distancia (entran como galope)
  double races_planned_m = 0;                // EX7: metros de galope que aportan esas carreras
  std::vector<PlanProjectionLong> proj_long; // EX4–EX6 (TRAINING 1.30.0)
  PlanHorizon horizon;                       // EX8 (TRAINING 1.31.0)
  // EX9 (TRAINING 1.33.0): última sesión con datos de pista frente a su línea base de A7/A8
  std::string dev_state = "SIN_DATOS";       // SIN_DATOS | DESACTIVADO | DISPONIBLE
  std::string dev_session_id, dev_reason, dev_text;
  long dev_day = -1;
  std::vector<PlanBaselineDev> dev;
  // EX3: la mejora de la V200 no autoriza por sí sola subir la carga de alta velocidad
  double v200_last = NAN, v200_ref = NAN, v200_change_pct = NAN, v200_te_pct = NAN;
  int v200_ref_n = 0;
  std::string v200_state;                    // SUBE | ESTABLE | BAJA | SIN_DATOS
};
// EX10 (TRAINING 1.35.0): cumplimiento del plan en una semana natural ya cerrada.
struct PlanAdherenceWeek {
  long from_day = 0, to_day = 0;
  std::string state;                   // SIGUE | DIFIERE | INCOMPLETA | SIN_SESIONES | SIN_PLAN
  std::string reason, phase;
  int fast_target = 0, fast_planned = 0, fast_done = 0, fast_matched = 0, fast_same_day = 0;
  int races_planned = 0, races_done = 0, free_planned = 0, free_done = 0, sessions = 0, sessions_load = 0;
  int over_cap = 0, short_gaps = 0, min_gap_used = -1, min_gap_done = -1;
  double fast_max_m = NAN, fast_done_m = NAN, coverage = NAN, adherence_pct = NAN;
  std::vector<std::string> planned, done;   // tipo de cada día (lunes a domingo)
};
struct PlanAdherence {
  bool enabled = false;
  std::string state = "SIN_DATOS";     // SIN_DATOS | POCAS_SEMANAS | SIGUE | DIFIERE | DESACTIVADO
  std::string text;
  int weeks_requested = 0, weeks_evaluated = 0, weeks_follow = 0, weeks_to_calibrate = 0;
  int fast_planned = 0, fast_done = 0, fast_matched = 0, fast_extra = 0, fast_missed = 0, over_cap = 0, short_gaps = 0;
  double mean_pct = NAN, median_done_per_week = NAN, median_target_per_week = NAN;
  std::string practice;                // MAS_RAPIDOS | MENOS_RAPIDOS | COMO_LA_PAUTA | "" (sin comparación)
  std::vector<PlanAdherenceWeek> wk;   // de la más reciente a la más antigua
};
struct WeekPlan {
  bool available = false;
  std::string reason;                  // por qué no hay propuesta
  long from_day = 0, to_day = 0;
  std::string phase;                   // NORMAL | POTRO_2_ANOS | REINCORPORACION_LENTA | REINCORPORACION_RAPIDO
  bool limited = false;                // A1/A2 en LIMITAR: un solo rápido
  int age_years = -1;
  std::string age_origin;              // FECHA_NACIMIENTO | EDAD_ANOS | "" (sin dato)
  std::string breed;
  int fast_target = 0, fast_planned = 0;
  int fast_done = 0;                   // rápidos ya hechos en los días pasados de la semana
  long plan_from_day = 0;              // primer día que se planifica (hoy si aún no hay sesión, si no mañana)
  bool calendar_week = false;
  int slow_days_done = -1;             // P4: días del bloque lento actual (-1: no aplica)
  long return_fast_day = -1;           // P7: primer rápido tras > 60 d sin rápido (-1: no aplica)
  int prep_weeks = -1;                 // semanas del bloque de preparación actual (DM4)
  double fast_ref_m = NAN;             // mediana propia de metros rápidos por día rápido (60 d)
  double fast_max_m = NAN;             // tope propuesto (DM1 o P7); NaN: sin tope
  double p5_mean_m = NAN, p5_p75_m = NAN;   // P5: media diaria de 60 d y su P75 propio
  int days_since_break = -1;           // P6: días desde el final del último descanso ≥ p6_break_min_days (-1: ninguno)
  int min_gap_used = -1;               // separación mínima aplicada entre rápidos esta semana (RT1, P4/P7: 7)
  std::vector<PlanDay> days;
  std::vector<PlannerNote> notes;
  PlanExplanation ex;                  // capa 3 (TRAINING 1.22.0)
  PlanAdherence adh;                   // EX10 (TRAINING 1.35.0)
};

struct TrainingResult {
  std::string horse, reference_date;
  long reference_day = 0;
  std::vector<SessionResult> sessions;            // en orden cronológico
  std::vector<std::pair<long, double>> daily_load; // día, carga externa (días sin sesión = 0) en la ventana crónica
  SessionLoad current;                              // a la fecha de referencia
  int days_since_last = -1;
  std::vector<Deviation> baselines;                 // línea base actual por métrica (value = NaN)
  std::vector<Trend> trends;
  KbStatus kb;                                      // base científica a la fecha de referencia
  PlannerStatus planner;                            // base del planificador semanal a la fecha de referencia
  WeekPlan week;                                    // capa 2: propuesta de la semana siguiente (TRAINING 1.3.0)
  BeachBaseline beach;                              // PL2–PL6: línea base de la playa por franja (TRAINING 1.5.0)
  HrKinetics hrkin;                                 // CF2, RC1, FW1, WU3: cinética de la FC (TRAINING 1.6.0)
  ConditionsStatus cond;                            // TC1–TC4, PC1–PC3, GO1: comparables por condiciones (TRAINING 1.7.0)
  BodyWeightStatus weight;                          // PE1–PE3 y SO1: peso corporal (TRAINING 1.8.0)
  FinalSpeedStatus fs;                              // VF1–VF3: velocidad final relativa (TRAINING 1.9.0)
  TypicalErrorStatus te;                            // RB1, TE2, MV1: error típico propio (TRAINING 1.10.0)
  CgStatus cg;                                      // CG1–CG3 a la fecha de referencia (solo descriptiva)
  PriorStatus prior;                                // ES1, ES3: prior poblacional por raza y edad (TRAINING 1.13.0)
  TendonStatus tendon;                              // índice tendinoso heurístico y TA1/TA2 (TRAINING 1.14.0)
  CardiacCostStatus cc;                             // CC1: coste cardíaco (TRAINING 1.19.0)
  FitnessFatigueStatus ff;                          // FF1: respuesta propia a la carga, Banister (TRAINING 1.36.0)
  StrideTrendStatus zt;                             // ZT2: tendencia propia de la zancada por tramos (TRAINING 1.24.0)
  BoneCadenceStatus zf;                             // ZF2: factor propio de cadencia del hueso (TRAINING 1.27.0)
  BoneBStatus ob;                                   // OB2–OB3: modelo óseo B con reparación (TRAINING 1.28.0)
  SaturationTrendStatus sat2;                       // SAT2: saturación de la cincha en la historia (TRAINING 1.33.0)
  SymmetryTrendStatus sy1;                          // SY1: simetría de la cincha al trote en la historia (TRAINING 1.34.0)
  AccelTrendStatus pa;                              // PA2: tendencia propia del perfil aceleración–velocidad (TRAINING 1.25.0)
  SpeedDurationStatus vd;                           // VD2: modelo velocidad–duración, CS aparente y D′ (TRAINING 1.38.0)
  OwnCoefStatus coef;                               // TC5 y PC4: coeficientes propios (TRAINING 1.20.0)
  EctopyTrendStatus ect;                            // EC1: tendencia propia de la ectopia (TRAINING 1.21.0)
  LeadTrendStatus lead;                             // ML1: mano de galope experimental (TRAINING 1.18.0)
  PersistenceStatus persist;                        // NV1 y SO1 con comportamiento (TRAINING 1.15.0)
  GoingStatus going;                                // GO2–GO4: going y estado del terreno (TRAINING 1.17.0)
  std::string level = "NORMAL";
  std::vector<std::string> reasons, warnings;
};

// Fecha ISO-8601 -> días desde 1970-01-01. false si no se reconoce.
bool training_parse_day(const std::string& iso, long* day);
std::string training_day_text(long day);

TrainingResult analyse_training(std::vector<SessionSummary> sessions, const std::string& reference_date, const TrainingConfig& c);
std::string training_to_json(const TrainingResult& r, const TrainingConfig& c);

// Capa 2 del planificador (src/training/planner.cpp). ok: sesiones en orden cronológico hasta «at»; kbdays: una
// entrada por sesión; kb: base científica a la fecha «at» (para A1/A2 LIMITAR y A3).
WeekPlan training_plan_week(const std::vector<SessionSummary>& ok, const std::vector<KbDay>& kbdays, long at, long first_day,
                            const KbStatus& kb, const TrainingConfig& c);
std::string training_week_plan_json(const WeekPlan& w, const TrainingConfig& c);
// Capa 3 (src/training/plan_explain.cpp): explicación por día, confianza (EX2), proyección de A1/A2 (EX1) y guarda de la
// V200 (EX3). Rellena w->ex, los campos por día y añade pautas PLANIFICADOR_EX1/EX3. Nunca cambia la propuesta ni el estado.
void training_plan_explain(WeekPlan* w, const std::vector<SessionSummary>& ok, const std::vector<KbDay>& kbdays, long at,
                           long first_day, const TrainingConfig& c);
std::string training_plan_explain_json(const PlanExplanation& e, const TrainingConfig& c);
// EX2: nivel de confianza de los datos (ALTA | MEDIA | BAJA) con las semanas con datos y la cobertura de 28 d.
std::string training_plan_confidence(int weeks_with_data, double coverage, const TrainingConfig& c);
// EX7: distancia (m) de la carrera prevista ese día (opción «carreras_previstas» con objetos); NaN si no se dio.
double training_plan_race_distance(const TrainingConfig& c, long day);
// EX4–EX6: proyección de 60 d (A3, P5, A6C, A5/A6) con la semana propuesta; daily: día ≤ at → (galope, canter) con carga.
void training_plan_project_long(WeekPlan* w, const std::map<long, std::pair<double, double>>& daily, long at, long first_day,
                                const TrainingConfig& c);
// EX8 (TRAINING 1.31.0): horizonte de c.planner.ex_horizon_weeks semanas repitiendo la semana tipo.
void training_plan_project_horizon(WeekPlan* w, const std::map<long, std::pair<double, double>>& daily, long at, long first_day,
                                   const TrainingConfig& c);

// EX10 (TRAINING 1.35.0, src/training/plan_adherence.cpp): cumplimiento del plan, propuesto frente a hecho en las
// c.planner.adh_weeks semanas naturales cerradas antes de la semana de «at». Rellena w->adh y, si la práctica difiere,
// añade la pauta PLANIFICADOR_EX10. Nunca cambia la propuesta ni el estado.
void training_plan_adherence(WeekPlan* w, const std::vector<SessionSummary>& ok, const std::vector<KbDay>& kbdays, long at,
                             const TrainingConfig& c);
std::string training_plan_adherence_json(const PlanAdherence& a, const TrainingConfig& c);

// Opciones JSON (todas opcionales): factores, ventanas y umbrales de TrainingConfig con nombres en español.
bool training_config_from_json(const json::Value& v, TrainingConfig* c, std::string* err);

}  // namespace avoeq
