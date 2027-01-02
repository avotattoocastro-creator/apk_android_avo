# 13 · AVO Track Work 1.0.0 — entrenamientos de caballos de carreras (perfiles PSI y árabe)

**Objetivo: analizar los ENTRENAMIENTOS (trabajo en pista), no las carreras.** El código interno se llama `racing`.

Código: `include/avo_eq/racing.h`, `src/racing/racing.cpp`. Pruebas: `tests/test_racing.cpp` (suite `pista`, 10 casos).
Bloque `trabajo_pista` del JSON `avo-equine-analysis`. Opciones de `avo_eq_analyse_ex`:
- `raza`: `GENERICO` (por defecto), `PSI` o `ARABE`;
- `parcial_m`: 200 por defecto (201.168 = furlong);
- `signo_mano`: 0 = autocalibrar, 1 o −1.

**Todo es exploratorio y NO VERIFICADO con caballos reales.** Los perfiles de raza son valores de partida.

## Perfiles de raza
| | GENERICO | PSI | ARABE |
|---|---|---|---|
| Galope de trabajo desde | 9 m/s | 11 m/s | 10 m/s |
| Trabajo RÁPIDO si la máxima llega a | 12 m/s | 14,5 m/s | 13 m/s |
| Alta velocidad (carga) | 11 m/s | 15 m/s | 13,5 m/s |
| Velocidades de referencia de la zancada | 10 y 12 m/s | 14 y 16 m/s | 13 y 15 m/s |
| Frecuencia de zancada plausible | 1,5–3,0 Hz | 1,6–2,9 Hz | 1,6–3,0 Hz |
| Longitud de zancada plausible | 2,5–9 m | 3–9 m | 3–8,5 m |

## A. Cincha en el marco del caballo (`IMU_HORSE_FRAME_V1`)
- **Escala:**
  - con la cincha GIRTH ≥ 0.4.3 (byte 15 de la cabecera = 1) se usan las unidades del BNO085: aceleración Q8 m/s² y giro Q9 rad/s;
  - si no, la aceleración se escala con la mediana de |a| (= 1 g) y el giro con la escala nominal del LSM6 (70 mdps/LSB). Queda avisado.
  - El motor guarda `Session::imu_units` y cuenta los lotes fusionados (formato 1), que todavía no se usan.
- **Vertical:** paso bajo de 0,25 Hz de la aceleración (gravedad). Aceleración dinámica = a − gravedad.
  - Vertical dinámica: proyección sobre la vertical.
  - **VeDBA:** |a dinámica|.
- **Eje de avance:** dirección principal (PCA) de la aceleración horizontal dinámica mientras el caballo se mueve. El eje lateral es vertical × avance.
- **Sentido del avance:** una aceleración sostenida inclina la gravedad estimada hacia el movimiento. Su componente sobre el eje se correlaciona con la aceleración longitudinal del GNSS; con |r| > 0,3 queda confirmado.
- **Giro sobre la vertical:** ω·vertical, suavizado a 1 Hz (+ = izquierda). No depende del eje de avance.
  - Se da el tiempo y los grados girando a cada mano (|giro| ≥ 4 °/s), total y por aire, y el índice de equilibrio (izquierda − derecha) / total.
- **Carga de la cincha:** VeDBA medio en movimiento, por aire, y la carga ∫VeDBA dt (g·min).
- **Saturación:** muestras en el límite del rango (±8 g).

## B. Zancadas en galope (`STRIDE_V1`)
1. En cada tramo de GALOPE de al menos 3 s se busca la frecuencia fundamental de la vertical dinámica, dentro del rango de la raza.
2. Se filtra con paso bajo a 1,6·f0. Cada zancada va de pico a pico, y solo se aceptan duraciones entre 0,6/f0 y 1,5/f0.
3. Por zancada se calcula:
   - duración y frecuencia;
   - pico vertical (g);
   - **desplazamiento vertical del tronco**: doble integración dentro de la zancada, quitando la media y la tendencia; se da pico a pico;
   - VeDBA y giro medio;
   - **rasgo lateral**: correlación lateral/vertical, entre 0,5 y 8 Hz;
   - **longitud (STRIDE_V2, motor 2.0.0-dev55):** distancia RTK acumulada interpolada en el final de la zancada menos la
     del principio (`d1 − d0`); la velocidad de la zancada es esa longitud entre la duración. Sin distancia, como STRIDE_V1
     (velocidad media de los extremos × duración). Se anula si sale del rango plausible.
4. **Longitud media por tramos (STRIDE_V2):** en cada trabajo, los tramos de ≥ 8 zancadas seguidas [I] (sin huecos de más
   de 50 ms) dan distancia RTK del tramo / nº de zancadas (`l_media_tramos_m`, `zancadas_tramos`). Solo cuentan las dos
   puntas de cada tramo, así que el error de reloj de la IMU (~10 ms a 100 Hz) se reparte entre todas las zancadas: a 16 m/s
   y 10 zancadas (~70 m), ±16 cm en total, unos ±1,6 cm por zancada, más el error de posición RTK (cm).

**Por qué la distancia y no la velocidad.** La espalda da posiciones RTK a 8 Hz (por defecto) y un PSI a 16–17 m/s da unas
2,3–2,5 zancadas por segundo: hay 3–4 puntos por zancada, nunca uno justo en cada marca de la IMU. La posición entre dos
puntos se interpola; como la velocidad dentro de una zancada oscila poco y el error de interpolación se compensa de una
zancada a la siguiente, la media por tramos es la cifra fiable. La longitud de **cada** zancada suelta es menos precisa.
**Falta:** validar con vídeo a 240 fps y conos cada 10 m (o huellas medidas con cinta) y comprobar el reloj común IMU–GNSS.

## C. Mano de galope (`LEAD_V1`, EXPERIMENTAL)
- Galopar a una mano o a la otra es una imagen especular. La vertical no cambia y la lateral cambia de signo, así que el rasgo lateral cambia de signo con la mano.
- Qué signo es la izquierda se calibra así:
  - **CURVAS** (por defecto): en las zancadas en curva se espera la mano de dentro. Se elige el signo que más coincide; hace falta un acuerdo ≥ 65 % y al menos 12 zancadas.
  - **OPCION:** el signo que se guardó (`signo` del resultado) se pasa como `signo_mano`. Así se puede usar en sesiones sin curvas o con un caballo que galopa por fuera.
- Se suaviza por mayoría de 5 zancadas, y una mano tiene que durar al menos 3 zancadas. Se dan los cambios de mano (eventos `CAMBIO_DE_MANO`) y el porcentaje de mano de fuera en curva.
- **Límite:** con la autocalibración, un caballo que galopa siempre por fuera en las curvas sale «por dentro». La prueba `lead_sign_option` lo documenta.

## C bis. Mano por sentido de la curva y tendencia propia (ML1, motor 2.0.0-dev54, KB-1 1.45.0, EXPERIMENTAL)
**Por sesión** (`trabajo_pista.mano.ml1`, código `src/racing/lead_ml1.cpp`), con las zancadas ya clasificadas por LEAD_V1:
- **Curvas por sentido:** una zancada en curva con giro > 0 es de curva a izquierda (mano de dentro IZQUIERDA); con giro
  < 0, de curva a derecha. % mano de fuera = zancadas en la mano contraria / zancadas con mano conocida, por sentido y
  total. **Asimetría** = % fuera en curvas izquierdas − % fuera en curvas derechas (pp).
- **Recta:** zancadas por mano y **% en la mano contraria** a la de dentro de la pista (derecha en antihoraria).
- **Tiempo por mano:** suma de la duración de las zancadas de cada mano.
- **Sentido de la pista:** opción `sentido_pista` (OPCION); si no, DEDUCIDO cuando ≥ 70 % [I] de los grados girados en
  galope (≥ 180° [I]) van a una mano (izquierda → ANTIHORARIO). En la historia manda la ficha (`pista.sentido`).
- **Apto para la tendencia** solo con el signo fijado (OPCION): con la autocalibración CURVAS el signo se elige para que
  coincida con la mano de dentro en ≥ 65 %, así que el % de mano de fuera queda acotado (≤ 35 %) por construcción.

**En la historia** (`estado.mano_galope`, `src/training/lead.cpp`): la última sesión apta (signo fijado, ≥ 12 zancadas
en curva con mano conocida [I]) frente a la **mediana** de sus comparables anteriores en 120 d [I] (mismo sentido de
pista, también aptas; ≥ 3 [I]). Cambio = último − mediana; con |cambio| ≥ 10 pp [I, sin calibrar] se anota
MAS_MANO_DE_FUERA o MENOS_MANO_DE_FUERA; si no, SIN_CAMBIO. También la asimetría frente a su mediana. Con sesiones
autocalibradas se da el **signo sugerido** (≥ 3 sesiones [I] con ≥ 80 % [I] del mismo signo) para fijarlo tras
confirmarlo con vídeo. Siempre INFO: nunca cambia el estado ni es un riesgo de lesión.

| Parámetro (opción `mano_galope`) | Defecto | Etiqueta |
|---|---|---|
| `dias_ventana` | 120 | [I] |
| `zancadas_curva_min` | 12 | [I] (= LEAD_V1) |
| `comparables_min` | 3 | [I] |
| `cambio_pp` | 10 | [I] sin calibrar |
| `solo_signo_fijo` | true | [I] |
| `sesiones_signo_min` / `consistencia_signo_min` | 3 / 0,80 | [I] |
| `sentido_fraccion_min` / `sentido_grados_min` (análisis) | 0,70 / 180° | [I] |

Contexto (no umbral): Parkes 2020 [E], 7 PSI en pista antihoraria a 6,0–13,7 m/s: mano de fuera en 195 de 1.130
zancadas en curva (**17,3 %**) y 164 de 801 en recta (**20,5 %**); 18,6 % sobre el total.

**Ejemplo numérico** (prueba `lead_ml1.history_trend_by_hand`): comparables antihorarias con signo fijado al 20 %,
25 % y 30 % (mediana 25 %); una sesión horaria (90 %) y otra autocalibrada (5 %) no cuentan. Última: 40 % → cambio
+15 pp ≥ 10 → MAS_MANO_DE_FUERA. Por sesión (`lead_ml1.session_split_by_hand`): curvas izquierdas 2 de 10 fuera (20 %),
derechas 2 de 5 (40 %) → total 26,7 %, asimetría −20 pp; recta 4 izquierda / 2 derecha → contraria 33,3 % en
antihoraria; tiempo 7 s / 3,5 s → 66,7 % a la izquierda.

**Falta:** validar LEAD_V1 con vídeo ≥ 120 fps, calibrar el corte de 10 pp y mostrarlo en las apps
(`docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md`, § 6 sexdecies).

## D. Trabajos del entrenamiento (`EFFORT_V1`, solo GNSS)
- Un trabajo es un tramo con velocidad ≥ v_trabajo, que admite bajadas de hasta 3 s y dura al menos 10 s. Es `TRABAJO_RAPIDO` si la máxima llega a v_rápido; si no, es `GALOPE_TRABAJO`.
- De cada trabajo se calcula:
  - distancia, duración y velocidad media;
  - **velocidad máxima** (media de 1 s) y tiempo hasta alcanzarla;
  - distancia por encima del 90 % de la máxima;
  - aceleración máxima;
  - **parciales** cada 200 m, o cada furlong;
  - **mejores** 200, 400, 600, 800, 1000, 1200 y 1600 m;
  - últimos 200 y 400 m;
  - **índice de caída** = (máxima − velocidad media de los últimos 200 m) / máxima. Solo si el trabajo mide 400 m o más.
- **Con cincha**, también:
  - frecuencia y longitud de zancada a la velocidad máxima (zancadas a ≥ 95 % de la máxima);
  - máximas (percentil 95);
  - rectas f = a + b·v y l = c + d·v;
  - **frecuencia y longitud a las velocidades de referencia**, solo dentro del rango medido. Es lo que permite comparar sesiones con trabajos distintos.
- Para toda la sesión: distancia de galope de trabajo, distancia rápida, máxima y mejor 200 m.

## F. Estructura del entrenamiento (`SESSION_PHASES_V1`)
- **Fases:**
  - **calentamiento:** desde el inicio hasta el primer trabajo;
  - **trabajo:** desde el primer trabajo hasta el último;
  - **vuelta a la calma:** desde el último trabajo hasta el final.
  - De cada fase se dan la duración, la distancia y el tiempo parado, al paso, al trote y al galope.
- **Por trabajo:**
  - **recuperación hasta el paso:** tiempo desde el final hasta bajar de 2,2 m/s y mantenerse 5 s;
  - **pausa hasta la siguiente repetición** y su velocidad media.
- **Series:**
  - repeticiones y repeticiones rápidas;
  - **caída de la velocidad máxima** y **de la longitud de zancada** entre la primera y la última repetición rápida;
  - recuperación media.
- **Calentamiento corto:** aviso si el primer trabajo rápido empieza antes de 10 min (`warmup_min_s`, valor de partida).

## G. Recorrido de entrenamiento (líneas de salida y meta, geocerca), OPCIONAL
- **Fuentes de datos:** todo sale del **chaleco GPS RTK** y de la **cincha BNO085**.
- **Sin líneas** (lo normal), el motor detecta calentamiento, trabajos, series y vuelta a la calma por la velocidad RTK y la cincha, en cualquier zona. La zona de entrenamiento puede cambiar.
- **Con líneas** (opción `recorrido` o `plan_geocercas`, que es el mismo `geocercas.json` de Windows e iPad), las pasadas se cortan exactamente en las líneas:
  - **detección del cruce:** se usa la misma prueba geométrica que el reloj (`avo_session.cpp`) y AVO Windows (`LineAnalysis.Crosses`), con el instante interpolado;
  - **sentido:** AMBOS, IZQ_A_DCHA o DCHA_A_IZQ, mirando de A a B, como en Windows;
  - **qué es una pasada:** va de la última SALIDA en el sentido correcto a la META siguiente que cuenta. Si la línea de SALIDA se cruza en sentido contrario (el calentamiento que va hacia el otro lado), la salida pendiente se anula. Con una línea SALIDA_META, se cuentan las vueltas;
  - **qué se calcula de cada pasada:** lo mismo que de un trabajo (parciales con un último tramo hasta la meta, máxima, caída, zancada, mano y recuperación);
  - **fases:** pasan a contarse por las líneas (`fases.base` = `LINEAS`).
- **Geocerca de grabación:** es opcional. Se da el porcentaje de épocas dentro de ella, y avisa si baja del 95 %.
- **Historia:** `RECORRIDO.mejor_pasada_s` y `RECORRIDO.v_media_mejor` (informativas). Sirven para comparar días en el mismo recorrido.
- **Referencia del usuario:** Playa del Regatón (Laredo). Calentamiento hacia el oeste hasta pasada la salida, trabajo de la salida a la meta hacia el este, vuelta a la calma pasada la meta y salida por el acceso central. Es aproximada y puede variar.

## E. Eventos de la cincha (EXPERIMENTAL)
- `IMPACTO_ATIPICO`: pico vertical de una zancada por encima de mediana + 6·MAD de la sesión y de 1,5 g. Puede ser un tropiezo o una mala pisada.
- `MOVIMIENTO_LATERAL_BRUSCO`: en ventanas de 1 s, pico lateral por encima de mediana + 6·MAD y de 1 g, junto con un giro de más de 30 °/s. Puede ser una espantada o un quiebro.
- `SATURACION`: episodios fuera de ±8 g.

## Historia de entrenamientos (ficha 12)
El resumen de sesión (`avo-training-session`) añade el bloque `trabajo_pista`, con `sesion` (calentamiento, vuelta a la calma, repeticiones, caídas, recuperación y calentamiento corto). La distancia a alta velocidad usa el umbral de la raza.

La historia incluye:
- **Carga VeDBA** con su propia ACWR (ACWR > 1,5 → VIGILAR).
- **Líneas base y tendencias** de:
  - `TRABAJO.f_v1_hz`, `l_v1_m`, `f_v2_hz` y `l_v2_m` (zancada a las velocidades de referencia);
  - `mano_de_fuera_curva_pct`;
  - `indice_caida_pct`, `v_max`, `mejor_200m_s`, `f_en_v_max_hz`, `l_en_v_max_m` y `desplazamiento_vertical_m`;
  - `CINCHA.vedba_galope_g`;
  - `TRABAJO.recuperacion_hasta_paso_s`, `TRABAJO.caida_entre_series_pct` y `TRABAJO.calentamiento_s` (informativas).
- **Métricas que suben el nivel:** la zancada a la velocidad de referencia (la longitud solo si baja) y la mano de fuera en curva (solo si sube). Las demás son informativas.
- Los impactos atípicos suben a VIGILAR.

## Validación
- Sesión sintética con física conocida:
  - trote, galope a 9 m/s, aceleración a 17 m/s, 30 s a 17 m/s, caída a 14,5 m/s y parada;
  - curva a la derecha de 60 m de radio y curva a la izquierda de 200 m;
  - mano derecha, izquierda y derecha;
  - cincha girada 170° y 35°, deriva del reloj de 40 ppm y latencia variable.
- Resultados:
  - máxima 17,04 m/s;
  - frecuencia a la máxima 2,451 Hz (real 2,43), longitud 6,95 m (real 7,0);
  - pendiente de la frecuencia 0,0396 (real 0,04);
  - mano 100 % en curvas y 2 cambios detectados de 2;
  - giros de 71° y 85° (reales 73° y 86°);
  - impacto inyectado detectado;
  - mañana de entrenamiento sintética (calentamiento de 4 min, 2 repeticiones a 16 y 15 m/s con paseo entre ellas y vuelta a la calma): repeticiones, caída del 6,24 % (real 6,25 %), recuperación de 6,5 s (real 6,1 s), fases y aviso de calentamiento corto;
  - cadena análisis → resumen → historia.
- **NO VERIFICADO** con caballos reales:
  - falta comprobar el rasgo de la mano con sesiones etiquetadas (vídeo), los rangos de zancada por raza y los umbrales de los eventos;
  - el eje de avance por PCA supone que la oscilación longitudinal del tronco domina la lateral.

## 2.0.0 · EFFORT_V2: trabajo completo
- Cada trabajo conserva su **núcleo** (velocidad ≥ galope de trabajo, `t0`–`t1`), del que salen parciales, mejores
  distancias, caída y fatiga.
- Además tiene **límites completos** (`t0_completo`–`t1_completo`, `distancia_completa_m`): desde la arrancada (aceleración
  ≥ 0,10 m/s²) hasta la frenada (aceleración ≤ −0,10 m/s²).
  - El límite se corta al bajar de 1,5 m/s, en un hueco de más de 3 s o al llegar al trabajo anterior.
- La fase de trabajo y el calentamiento usan los límites completos.
- **«Distancia de trabajo»** (`distancia_trabajo_m`, `t0_trabajo`–`t1_trabajo`): suma de los trabajos rápidos completos, o
  de todos los trabajos si no hay ninguno rápido. Es lo que el entrenador llama «el trabajo», y las apps lo seleccionan tal cual.
- `distancia_rapida_m` (metros por encima del umbral rápido) se mantiene en el JSON.

## Playa por franjas (motor 2.0.0-dev39)
La historia usa la franja de cada sesión (anotada o automática) para una línea base propia por franja: zancada y
frecuencia ajustadas a una velocidad común, impactos atípicos por km relativos a la franja y marcas de suelo
(`estado.playa`, PL2–PL6; PL3B y PL4B con las zancadas y el pico vertical de cada zancada de `zancadas.lista`, motor
2.0.0-dev71). Detalle: ficha 14, §3 septies y septies B.

## Velocidad final relativa VF1–VF3 (motor 2.0.0-dev45, TRAINING 1.9.0, KB-1 1.36.0)
En la **historia** (ficha 12), no en el análisis de una sesión. Del análisis se toma el **trabajo rápido de referencia**:
el `TRABAJO_RAPIDO` de mayor `v_max` (`distancia_m`, `v_media`, `v_ultimos_200m`, `v_ultimos_400m`, `v_ultimos_600m`).

| Regla | Fórmula | Defecto (opción `velocidad_final`) | Etiqueta |
|---|---|---|---|
| VF1 | FS % = 100 · v final / v media del trabajo, con el último 200 m (trabajos ≥ 600 m) y con los últimos 600 m (trabajos ≥ 1000 m). 100 % = terminó a su media; < 100 % = aflojó | `fs200_min_trabajo_m` 600, `fs600_min_trabajo_m` 1000 | fórmula E (Timeform, Finishing Speed %); cortes I |
| VF2 | Par propio = mediana del FS % en los trabajos comparables anteriores: misma superficie y franja de playa, mismo tipo (trabajo frente a carrera/trial), distancia ±25 %, peso y going (PC2/GO1; mismo jinete si hay ≥ `min_sesiones` + 3), en 180 d, las 12 más recientes, ≥ 4. Diferencia en puntos y en DE propias (DE muestral, mínima 1 punto). Clase ±1 DE; marca INFO con ≤ −1,5 DE en los últimos 14 d | `dias_ventana` 180, `min_sesiones` 4, `max_sesiones` 12, `distancia_comparable_pct` 25, `clase_de` 1, `marca_de` 1,5, `de_minima_pct` 1 | E (par de pista y distancia) / I |
| VF3 | v del último parcial de 200 m (unidad de Wong 2023) frente a su mediana y DE propias en las mismas comparables (DE mínima 0,10 m/s); **sin umbral fijo** (el ruido entre carreras ≈ 0,66 m/s, KB 1.14.0) | `de_minima_v_m_s` 0,10 | E (unidad) / I |

**Ejemplo (a mano y en `tests/test_final_speed.cpp`).** Cinco trabajos de 1200 m en arena a 15,00 m/s de media con el
último 200 m a 15,00 · 15,30 · 15,60 · 15,15 · 15,45 m/s → FS 100, 102, 104, 101 y 103 %. Par = mediana 102 %, DE =
√(10/4) = 1,58. El sexto termina a 14,25 m/s → FS = 100 · 14,25 / 15 = **95 %**, −7 puntos = **−4,43 DE** → clase
POR_DEBAJO y marca VF2. VF3: par 15,30 m/s, DE = √(0,225/4) = 0,237 m/s; 14,25 m/s = −1,05 m/s (−4,43 DE) → marca VF3.
Los últimos 600 m (15,0 m/s en los cinco, 14,7 en el sexto): par 100 %, DE 0 → DE mínima 1 → 98 % = −2 DE → marca VF2.
Con 2 comparables (las demás de otra distancia, otro tipo u otra superficie) sale `SIN_PAR` y `par: null`.

Lo que pidió el jinete cambia el final («en mano» frente a «apretado»): sin ese dato en la ficha, comparar solo
trabajos del mismo tipo. No es una predicción de lesiones ni cambia el estado del caballo.

## Calidad de la velocidad GNSS GN1 (motor 2.0.0-dev47, trabajo_pista 1.1.0, KB-1 1.38.0)
La velocidad GNSS de la espalda es menos exacta en curva y cuando el caballo acelera o frena: el GPS a 10 Hz infraestima
la velocidad en curvas cerradas (Parkes 2019 [E]) y Witte 2006 [E] descarta las zancadas con aceleraciones rápidas. No
hay ninguna cifra publicada de RTK a galope [NV], así que los cortes son de diseño y **sin calibrar**
(`src/gnss/speed_quality.cpp`, opción `calidad_velocidad`).

| Elemento | Fórmula / criterio | Defecto | Etiqueta |
|---|---|---|---|
| Época en curva | v ≥ `v_min_m_s` y \|κ\| ≥ 1/`radio_max_m` y \|κ\| ≥ `k_sigma_curvatura`·σκ (κ = ω/v de la espalda) | 200 m, k = 2, 2 m/s | 200 m = recta en Parkes 2020 [E]; como umbral [I] |
| Época con aceleración alta | \|a longitudinal\| ≥ `aceleracion_max_m_s2` | 0,5 m/s² | I |
| Baja confianza | curva **o** aceleración alta | — | I |
| Geometría de un tramo | fracción de su **distancia** en curva: < `fraccion_recta_max` → RECTA; ≥ `fraccion_curva_min` → CURVA; si no, MIXTA. Confianza ALTA si < 20 % de la distancia es de baja confianza | 0,20 / 0,80 | I |
| Mesetas de la V200 | meseta marcada si ≥ `fraccion_meseta_baja_confianza` de sus épocas GNSS son de baja confianza; se excluye **solo** con `excluir_mesetas_v200` | 0,5; `false` | I |
| Último 200 m | cada trabajo lleva `geometria_ultimos_200m` y `confianza_ultimos_200m`; VF2/VF3 comparan el último 200 m solo con trabajos de la misma geometría (los resúmenes sin geometría siguen contando) | `velocidad_final.misma_geometria_200m` = true | I |

**Ejemplo (a mano y en `tests/test_speed_quality.cpp`).** 20 s a 10 m/s (200 m): 10 s rectos y 10 s en curva de
R = 100 m (κ = 0,01 1/m, σκ = 0,001 → 0,01 ≥ 0,005 y ≥ 0,002: curva). El tramo completo tiene 100 m de 200 en curva →
fracción 0,5 → **MIXTA**, confianza REDUCIDA, radio mínimo 100 m. El tramo [0 s, 11,765 s] tiene 17,65 m de curva sobre
117,65 m → 0,15 < 0,20 → **RECTA**. Con |a| = 0,6 m/s² en los 5 últimos segundos: tiempo en movimiento 20,1 s, en curva
10,1 s, con aceleración alta 5,1 s, baja confianza 10,1 s (la aceleración cae dentro de la curva) → fracción 0,50.
VF3: si el último 200 m de hoy es RECTA y uno de los cinco trabajos anteriores lo hizo en CURVA, el par sale de los otros
cuatro (15,30 · 15,60 · 15,15 · 15,45 m/s → mediana **15,375 m/s**, n = 4) y la nota dice cuántos quedaron fuera.

Todo es **INFO**: no cambia el estado del caballo ni es una predicción de lesiones. Probado solo con datos sintéticos;
**NO VERIFICADO** con caballos reales.

## Longitud de zancada por tramos ZT1 (motor 2.0.0-dev62, zancada_tramos 1.0.0, KB-1 1.50.0)
La longitud de zancada de una ventana (velocidad GNSS / cadencia de la cincha) arrastra un error de ≈ 1–1,5 % [I]
(estudio 20/11 17:09), del orden de la unidad de 10 cm con la que Wong 2023 [E] relaciona la caída de zancada con las
lesiones; por eso GN1 pide **compararla solo promediada por tramos de ≥ 100–200 m**. ZT1 lo hace en
`src/gnss/stride_segments.cpp` (bloque `zancada_tramos`, opción `zancada_tramos`).

| Elemento | Fórmula / criterio | Defecto | Etiqueta |
|---|---|---|---|
| Ventanas útiles | ventanas fusionadas OK (cadencia válida y sincronía), aire TROTE o GALOPE, v ≥ `v_min_m_s`; una sola IMU (la de más ventanas) | 3 m/s | I |
| Racha | ventanas del mismo aire con huecos entre centros ≤ `hueco_max_s` | 3 s | I |
| Tramo | cortes consecutivos en cuanto la distancia GNSS acumulada llega a `distancia_min_m`; el resto corto se une al último tramo; una racha sin ningún tramo se descarta | 200 m | I (GN1: 100–200 m) |
| Zancadas | n = ∫ f(t) dt con f interpolada linealmente entre centros de ventana (trapecio) | — | — |
| Longitud | L = d / n; cadencia n / T; velocidad d / T | — | — |
| Incertidumbre | √(e_v² + e_f²), e_v = `error_velocidad_rel`, e_f = (σf medio / f medio) / √(T / ventana de cadencia) | 1 % | I |
| Confianza | geometría y confianza GN1 del tramo; en el resumen solo ALTA (salvo `incluir_reducida`) | `false` | I |
| Plausibilidad | a GALOPE con v ≥ `rango_v_min_m_s`, L fuera de [`rango_min_m`, `rango_max_m`] → FUERA_DE_RANGO («revisar la sincronía o la cadencia»), fuera del resumen | 12,57 m/s; 5,3–9,2 m | E (filtro de Morrice-West 2020) |
| Contraste STRIDE_V2 | si las zancadas marcadas por la IMU en los trabajos cubren ≥ `cobertura_marcas_min` del tramo: n_marcas = Σ solape/duración, L_marcas = d / n_marcas y diferencia con L (los dos contadores deben coincidir) | 0,9 | I |

**Ejemplo (a mano y en `tests/test_stride_segments.cpp`).** 60 s en recta a 15 m/s con cadencia 2,0 Hz (σf 0,02 Hz) y
ventanas cada 2 s en t = 2…58 s: el primer corte llega en t = 16 s (d = 210 m ≥ 200), así que salen 4 tramos de 14 s y
210 m; n = 2,0 × 14 = 28 zancadas → **L = 7,50 m**, cadencia 2,0 Hz, 15 m/s. e_f = (0,02 / 2,0) / √(14 / 6) = 0,00655 →
incertidumbre √(0,01² + 0,00655²) = 1,20 % (± 0,090 m). Con la cadencia en rampa 1,9 → 2,1 Hz el primer tramo da
n = 1,925 × 14 = 26,95 → L = 7,792 m. Con marcas de la IMU de 0,52 s, n_marcas = 14 / 0,52 = 26,92 → L_marcas = 7,80 m y
contraste −3,85 %. Si a 15 m/s la cadencia fuese 1,5 Hz, L = 10 m > 9,2 m → FUERA_DE_RANGO.

Todo es **INFO** sin calibrar: no cambia el estado del caballo ni es un indicador de lesión. Probado solo con datos
sintéticos; **NO VERIFICADO** con caballos reales. Falta: calibrar con fotocélulas cada 200 m y vídeo ≥ 120 fps,
tendencia propia de la longitud a velocidad estandarizada en la historia y mostrarla en las apps.

## Tendencia propia de la zancada por tramos ZT2 (motor 2.0.0-dev64, training 1.24.0, KB-1 1.52.0)
La historia (`estado.zancada_tendencia`) compara la longitud de zancada por tramos de ZT1 de la última sesión con la del
propio caballo **a la misma velocidad**, por aire (TROTE, GALOPE). Código: `src/training/stride_trend.cpp`.

- **Dato por sesión:** del bloque `zancada_tramos.por_aire` del análisis, L (mediana de los tramos usados), v, incertidumbre
  relativa y nº de tramos usados (≥ `min_tramos` = 2 [I]). El resumen de sesión lo guarda en `zancada_tramos`
  `[tramos, L, v, incertidumbre, distancia]` por aire.
- **Ajuste de velocidad:** L' = L + b·(v_última − v). b **propia** (regresión L–v entre las sesiones del aire de la ventana,
  misma superficie y franja; ≥ 8 sesiones, DE de v ≥ 0,5 m/s, 0 < b ≤ 1,5 [I]) o **publicada**: galope 0,359 m por m/s
  (Pfau 2024, PSI outriders [E]); trote 0,46 m por m/s (Gmel 2024, Franches-Montagnes en cinta [E, I-raza]).
- **Comparables:** misma superficie y franja, condiciones mecánicas de PC/GO1/PD1 (peso, jinete, going, pendiente) y
  |Δv| ≤ 10 % [I] en 90 d [I]; línea base = mediana de las ≤ 10 anteriores (≥ 3) [I].
- **Ruido:** CMD95 = 1,96·√2·TE (Hopkins 2000 [E]); TE propio por bloques RB1 o **2 % por defecto [I]** (no hay error
  típico entre días publicado de la longitud de zancada [NV]); nunca por debajo de la incertidumbre de ZT1 de la última.
- **Estados:** SIN_DATOS, SIN_LINEA_BASE, DENTRO_DEL_RUIDO, MAS_LARGA / MAS_CORTA (una sesión), MAS_LARGA_SOSTENIDA /
  MAS_CORTA_SOSTENIDA (media de las 3 últimas frente a la mediana anterior, las 3 en la misma dirección y |cambio| ≥
  1,96·TE·√(1/3 + (π/2)/n) [I]).
- **Ejemplo (prueba `stride_trend.sustained_shortening_by_hand`):** galope a 15 m/s; base 6,50, 6,52 (6,879 m a 16 m/s →
  6,879 − 0,359 = 6,52) y 6,48 m; últimas 6,30, 6,31 y 6,29 m. Media reciente 6,30 frente a 6,50: −20 cm (−3,08 %). Con
  TE 1,5 %: límite 1,96·1,5·√(1/3 + 1,5708/3) = 2,72 % → MAS_CORTA_SOSTENIDA; con el 2 % por defecto el límite es 3,63 %
  y queda DENTRO_DEL_RUIDO. La última sola (−2,93 % frente a 6,48) está dentro del CMD95 (4,16 % con TE 1,5 %).
- Opción `zancada_tendencia` (true/false o objeto: `dias_ventana`, `min_comparables`, `max_comparables`,
  `sesiones_recientes`, `min_tramos`, `dif_velocidad_pct`, `pendiente_galope_m_por_m_s`, `pendiente_trote_m_por_m_s`,
  `min_sesiones_pendiente_propia`, `min_de_v_pendiente_propia_m_s`, `te_defecto_pct`).
- **INFO sin calibrar:** nunca cambia el estado del caballo ni es una predicción de lesiones. Calibrar con el PROTOTIPO:
  ≥ 3 sesiones estandarizadas por bloque (≤ 7 d, mismo jinete y pista) para el TE propio, y fotocélulas o vídeo ≥ 120 fps
  cada 200 m para comprobar que un cambio de 10–20 cm se detecta.

## Relleno de cortes cortos del GNSS con la cincha RI1 (motor 2.0.0-dev65, relleno_imu 1.0.0, KB-1 1.53.0)
La distancia GNSS del motor **no puentea los cortes** (entre épocas no utilizables no se suma nada), así que cada corte en
movimiento (árboles, tribuna, pérdida de fix) acorta la distancia de la sesión. RI1 completa el pendiente de GN1 «velocidad
solo-IMU únicamente como relleno de cortes cortos» y estima lo recorrido dentro de cada corte con la cadencia de la cincha:
- **Hueco:** dos épocas utilizables consecutivas a y b con t_b − t_a > 0,5 s [I].
- **Bordes:** velocidad GNSS v_a y v_b; cadencia f interpolada entre los centros de las ventanas de la cincha con cadencia
  VÁLIDA (también las HUECO_GNSS: la cadencia no depende del GNSS; separación ≤ 3 s [I]); longitud de cada borde
  L = mediana de v/f en 1 s de épocas hacia fuera del hueco [I]; aire de la ventana más cercana.
- **Se rellena solo si** Δt ≤ 3 s [I] (4–7 zancadas), los dos bordes ≥ 3 m/s y con el mismo aire (TROTE o GALOPE),
  |Δv| ≤ min(1 m/s; 10 % de la media) [I], |Δv|/Δt ≤ 1 m/s² [I], |ΔL|/L̄ ≤ 5 % [I] y, a galope rápido (≥ 12,57 m/s), L de
  los dos bordes dentro de 5,3–9,2 m (filtro de Morrice-West 2020 [E]); la cadencia tiene que cubrir todo el hueco.
- **Relleno:** L(t) lineal entre L_a y L_b, **v(t) = f(t)·L(t)**, d_IMU = ∫ v dt y zancadas = ∫ f dt (trapecio, paso
  0,05 s). Se dan también la interpolación lineal d_lin = (v_a + v_b)/2·Δt y la cuerda entre las posiciones de los bordes
  (cota inferior).
- **Incertidumbre relativa** √(0,01² + (ΔL/2L̄)² + (σf/f)²) [I] (1 % de la velocidad RTK, como ZT1).
- **Por qué anclar la longitud:** la cadencia sola predice mal la velocidad (RMSE ≈ 0,8 m/s, Darbandi 2021 [I-raza]) y al
  galope la velocidad sube sobre todo por longitud (Heglund & Taylor 1988 [I-raza]; Witte 2006 y Parkes 2019 en PSI [E]);
  en un corte de pocas zancadas la longitud cambia poco y queda anclada en los dos bordes.
- **Ejemplo** (prueba `ri1_reference_values_constant_gallop`): galope a 15 m/s y 2,0 Hz (L = 7,5 m), corte de 2 s:
  d_IMU = 2·2·7,5 = 30 m, 4 zancadas, incertidumbre √(0,01² + 0 + 0,01²) = 1,41 % (0,42 m). Sesión de 40 s: distancia GNSS
  570 m, con relleno 600 m (+5,26 %). Con la cadencia subiendo a 2,2 Hz dentro del corte (bordes a 2,15 Hz) el relleno da
  30,35 m frente a 30 m de la interpolación lineal (+1,16 %).
- Bloque `relleno_imu` del análisis (ver `docs/FORMATO_RESULTADOS.md`); opción `relleno_imu` (true/false u objeto:
  `hueco_min_s`, `hueco_max_s`, `v_min_m_s`, `dv_max_m_s`, `dv_max_rel`, `a_max_m_s2`, `dl_max_rel`, `ventana_borde_s`,
  `cadencia_hueco_max_s`, `error_velocidad_rel`, `rango_min_m`, `rango_max_m`, `rango_v_min_m_s`).
- **INFO sin calibrar:** `aplicado: false`; nunca cambia la distancia, la velocidad máxima, los parciales, ZT1 ni el estado
  del caballo. Calibrar con el PROTOTIPO quitando a propósito tramos de 1–5 s del RTK en sesiones reales (espalda RTK +
  cincha) y comparando el relleno con la distancia RTK real; decidir con el usuario si la distancia con relleno sustituye a
  la GNSS. iPad: línea «Cortes de GNSS» bajo el tranco en Datos clave.

## Perfil aceleración–velocidad in situ PA1 (motor 2.0.0-dev66, perfil_aceleracion 1.0.0, KB-1 1.54.0)
En cada sesión el caballo acelera muchas veces a distintas velocidades. La **envolvente superior** de los puntos
(velocidad, aceleración longitudinal) describe su capacidad de aceleración sin una prueba específica (perfil «in situ»).
- **Puntos:** épocas GNSS utilizables con v ≥ 3 m/s [I-raza] (Morin 2021: por debajo las aceleraciones no son máximas),
  aceleración longitudinal a > 0 del mismo filtro Kalman + RTS que la velocidad, σ_a ≤ 0,5 m/s² [I] y a ≤ 15 m/s² [I].
- **Envolvente:** bandas de velocidad de 0,5 m/s [I] (en personas 0,2 m/s [I-raza]); en cada banda las 2 mayores
  aceleraciones [I-raza] separadas ≥ 0,5 s [I] (no dos épocas del mismo arranque).
- **Modelo lineal** (Morin 2021, futbolistas [I-raza]): a = A0 + b·v por mínimos cuadrados; se quitan los puntos con
  |residuo| > 1,96·DE (fuera del IC 95 % [I-raza]) y se reajusta una vez. **A0** = aceleración teórica a velocidad 0,
  **S0 = −A0/b** = velocidad teórica a aceleración 0 (EXTRAPOLADA; aviso si supera en > 25 % la máxima observada).
- **Modelo de potencia** (Williams 2009, ponis de polo [I-raza]): en caballos, por encima de ≈ 5 m/s la aceleración
  máxima sigue un límite de potencia constante (a·v ≈ constante) y por debajo la limita el cabeceo (≈ 6 m/s²). Potencia
  longitudinal p = a·v (W/kg de la masa que se mueve, caballo + jinete; sin aire ni pendiente):
  **p_envolvente** = mediana de los 3 mayores a·v con v ≥ 5 m/s; **meseta de cabeceo** = máxima a con v < 5 m/s.
  Referencia de contexto, no umbral: ≈ 30 W/kg de masa del caballo en los ponis de Williams 2009 [I-raza].
- **Válido** con ≥ 6 bandas con puntos [I], rango de velocidad ≥ 4 m/s [I] y pendiente < 0; aviso si R² < 0,5 [I]
  (la envolvente no es lineal: en caballos se espera la curva de potencia, mirar antes p_envolvente que A0/S0).
- **Ejemplo** (prueba `pa1_reference_linear_envelope`): envolvente a = 6 − 0,4·v entre 3,25 y 11,75 m/s (18 bandas, dos
  puntos por banda y uno por debajo que no se usa): A0 = 6 m/s², b = −0,4 s⁻¹, S0 = 15 m/s (27,7 % sobre 11,75 m/s →
  aviso), R² = 1; a·v = 6v − 0,4v² máximo en 7,25 y 7,75 m/s → p_envolvente = 22,475 W/kg; meseta a(3,25) = 4,7 m/s².
  Un pico aislado de 9 m/s² a 10,25 m/s queda fuera del IC 95 % y el reajuste vuelve a A0 = 6 y b = −0,4.
- Bloque `perfil_aceleracion` del análisis (ver `docs/FORMATO_RESULTADOS.md`); opción `perfil_aceleracion` (true/false u
  objeto: `v_min_m_s`, `banda_m_s`, `puntos_por_banda`, `separacion_min_s`, `sigma_max_m_s2`, `a_fisica_max_m_s2`,
  `z_residuos`, `v_potencia_m_s`, `bandas_min`, `rango_min_m_s`, `r2_aviso`).
- **INFO sin calibrar:** descriptor de la sesión, nunca cambia el estado del caballo ni es una predicción de lesiones. La
  aceleración GNSS está suavizada (los picos reales son mayores), la antena va en la espalda del jinete y una sesión sin
  arrancadas a fondo da un perfil bajo que NO significa pérdida de capacidad. Calibrar con el PROTOTIPO: sesiones con
  2–3 arrancadas a fondo (desde paso o salida de cajón) y repetidas en ≤ 7 días para el TE propio (RB1) antes de abrir la
  tendencia en la historia (PA2). NO VERIFICADO con caballos reales.
- **PA2 en la historia** (training 1.25.0, `estado.perfil_aceleracion`): la potencia de la envolvente de la última sesión
  con perfil válido frente a la mediana de ≥ 3 comparables [I] (misma superficie y franja, v máxima observada a ±15 % [I],
  90 d [I], hasta 10 [I]); cambio de potencia y de A0 en %; CMD95 = 1,96·√2·TE (Hopkins 2000 [E]) con TE por defecto 6 %
  [I] «no propio» (TE entre días del perfil A–V en caballos [NV]). Estados SIN_DATOS | SIN_LINEA_BASE | DENTRO_DEL_RUIDO |
  MAYOR | MENOR. Ejemplo (prueba `pa2_reference_by_hand`): base 20, 21 y 19 W/kg (mediana 20), última 18,5 W/kg → −7,5 %,
  dentro de la CMD95 de 16,6 %; con TE 2 % (CMD95 5,5 %) → MENOR. Opción `perfil_aceleracion_tendencia` (true/false u
  objeto: `dias_ventana`, `min_comparables`, `max_comparables`, `dif_vmax_pct`, `te_defecto_pct`). INFO, nunca cambia el
  estado del caballo.

## Velocidad media máxima por duración VD1 y velocidad crítica aparente VD2 (motor 2.0.0-dev80, velocidad_duracion 1.0.0, training 1.38.0, KB-1 1.67.0)
La **velocidad crítica** (CS) es la asíntota de la relación velocidad–duración: por encima de ella el caballo solo puede
recorrer una distancia limitada, **D′**. En caballos la relación tiempo hasta la fatiga–intensidad es hiperbólica
(Lauderdale 1999, 8 trotones en cinta, pruebas de 30–240 s [E-r, I-raza]); con los récords de cinco carreras británicas en
llano de ≈ 1–4 km (PSI con jinete) sale CS ≈ 14,4 m/s y D′ ≈ 297 m (Burnley 2023 [E], **solo contexto**). No hay CS de PSI
ni de árabes medida con GNSS de entrenamiento [NV].

**VD1 — sesión** (`src/gnss/speed_duration.cpp`, bloque `velocidad_duracion` del análisis):
v_max(D) = máx sobre t0 de [d(t0 + D) − d(t0)] / D, con d(t) = distancia GNSS acumulada entre épocas utilizables,
interpolada linealmente, y la ventana entera dentro de un tramo sin huecos > `hueco_max_s`.

| Parámetro | Defecto | Etiqueta |
|---|---|---|
| `duraciones_s` | 10, 20, 30, 45, 60, 90, 120, 180, 240, 300 | I |
| `hueco_max_s` (hueco máximo entre épocas dentro de una ventana) | 2 s | I |
| `v_fisica_max_m_s` (ventana descartada como artefacto) | 21 m/s | E/I (p98 de la v máxima de PSI 19,05 m/s, Spence 2012) |

Ejemplo (prueba `vd1_reference_by_hand`): 60 s a 10 m/s, 30 s a 16 m/s y 60 s a 10 m/s, a 1 Hz → v_max(10 s) = v_max(30 s)
= 16 m/s; v_max(60 s) = (30·16 + 30·10)/60 = **13 m/s** (780 m); 90 s → 12; 120 s → 11,5; 150 s → 11,2; 180 s → `null`.

**VD2 — historia** (`src/training/speed_duration_trend.cpp`, `estado.velocidad_critica`):
1. envolvente de los últimos `dias_ventana` (42 d [I]): para cada duración, la mayor v de las sesiones, con su sesión;
2. ajuste por mínimos cuadrados **d = CS·t + D′** (d = v·t) con los puntos de `ajuste_min_s`–`ajuste_max_s` (30–240 s
   [I-raza], Lauderdale 1999; en personas 2–15 min, Lipková 2025 [E-r]) y v ≥ `v_min_m_s` (8 m/s [I]: fuera paso y trote);
   ≥ `min_puntos` (3 [E-r], Burnley 2023; Lipková 2025); **VALIDO** con R² ≥ `r2_min` (0,98 [I]), CS > 0 y D′ ≥ 0; si no
   POCOS_PUNTOS o AJUSTE_NO_VALIDO; D′/CS en segundos;
3. tendencia: Δ CS % frente a la ventana anterior del mismo largo; MAYOR / MENOR con |Δ| ≥ `cambio_pct` (5 % [I]; CV de la
   CS de campo ≈ 0,4 % en personas, Galbraith 2014 [E-r]), si no DENTRO_DEL_UMBRAL; marca INFO `VD2` si la última sesión
   con curva es de los últimos `dias_marcas` (14 d [I]).

Ejemplo (prueba `vd2_reference_fit_and_trend`): envolvente v(t) = 14 + 300/t (las duraciones cortas de una sesión y las
largas de otra) → d = 14·t + 300 en 30, 45, 60, 90, 120, 180 y 240 s: **CS = 14 m/s, D′ = 300 m, D′/CS = 21,4 s, R² = 1**;
ventana anterior v = 13,3 + 300/t → Δ CS = 0,7/13,3 = **+5,26 %** → MAYOR y marca INFO.

Opciones: `velocidad_duracion` (análisis; true/false u objeto `{activa, duraciones_s, hueco_max_s, v_fisica_max_m_s}`) y
`velocidad_critica` (historia; true/false u objeto `{activa, dias_ventana, ajuste_min_s, ajuste_max_s, min_puntos, r2_min,
v_min_m_s, cambio_pct, dias_marcas}`).

**INFO sin calibrar.** Es una CS **APARENTE**: los trabajos de entrenamiento no son pruebas máximas y con datos de
entrenamiento la CS sale por debajo de la real (Smyth 2020 [E-r, personas]); D′ es mucho menos repetible que la CS
(Galbraith 2014: CV ≈ 13 %; Karsten 2014 [E-r, personas]). Depende de lo que pida el jinete y de la superficie (la playa no
se separa todavía). Nunca cambia el estado del caballo ni es una predicción de carrera o de lesiones. **Calibración con el
PROTOTIPO** (protocolo §6 quinquatricies): ≥ 3 trabajos a fondo de duraciones distintas (≈ 30, 60–90 y 150–240 s) en ≤ 14 d
por caballo, repetidos en dos bloques, para el TE propio de CS y D′ y el corte de cambio. NO VERIFICADO con caballos reales.

### VD3 — uso de la D′ aparente por sesión y distancias modeladas (motor 2.0.0-dev81, training 1.39.0, KB-1 1.68.0)
Bloque `estado.velocidad_critica.uso_d_prima` (`src/training/speed_duration_trend.cpp`), solo con la CS y D′ **VALIDO**
de VD2:
1. **D′ usada** por cada sesión de la ventana = máx sobre su curva VD1 de **(v_D − CS)·D** (solo lo que va por encima de la
   CS gasta D′ y por debajo se recupera: Jones & Vanhatalo 2017 [E-r, personas]; balance de W′, tesis de Skiba [E-r]);
   **% de D′** = D′ usada / D′ · 100; clase **SUAVE** < `corte_moderado_pct` (25 % [I]) ≤ **MODERADO** <
   `corte_fuerte_pct` (60 % [I]) ≤ **FUERTE** < `corte_maximo_pct` (90 % [I]) ≤ **CERCA_DEL_MAXIMO**;
2. **esfuerzo relativo** = máx v_D / (CS + D′/D) en el rango del ajuste (30–240 s, v ≥ 8 m/s);
3. **sesiones fuertes recientes** = FUERTE o CERCA_DEL_MAXIMO en los últimos `dias_fuertes` (7 d [I]);
4. **distancias modeladas** (`distancias_m`, 400–2000 m [I]): **t = (d − D′)/CS** y v = d/t (álgebra del modelo lineal),
   solo si t cae entre la duración más corta y la más larga que entraron de verdad en el ajuste (DENTRO_DEL_AJUSTE);
   fuera, FUERA_DEL_AJUSTE sin cifra (no se extrapola); d ≤ D′, MENOR_QUE_D_PRIMA; v > `v_max_modelada_m_s` (21 m/s,
   por encima del p98 de 19,05 m/s de la v máxima en carreras de PSI, Spence 2012 [E]), VELOCIDAD_NO_FISICA (el modelo
   de dos parámetros sobreestima la velocidad en los esfuerzos más cortos);
5. marca INFO `VD3` si la última sesión es CERCA_DEL_MAXIMO y de los últimos `dias_marcas` (14 d).

Ejemplo (pruebas `vd3_d_prime_use_reference` y `vd3_history_and_json`): CS 14 m/s y D′ 300 m; sesión con 16 m/s en 30 s,
15 en 60 s, 14,5 en 120 s y 12 en 240 s → (v − 14)·D = 60, 60, 60 y −480 m → **D′ usada 60 m = 20 % → SUAVE**; esfuerzo
relativo 14,5/(14 + 300/120) = **87,9 %**; 18 m/s en 60 s → 240 m = **80 % → FUERTE**. Distancias: 1000 m →
t = 700/14 = **50 s (20 m/s)**; 1600 m → 92,9 s (17,23 m/s); 800 m → 35,7 s pero 22,4 m/s → VELOCIDAD_NO_FISICA;
600 m → 21,4 s < 30 s → FUERA_DEL_AJUSTE; 200 m ≤ D′ → MENOR_QUE_D_PRIMA. (Cifras sintéticas; las CS reales de PSI rondan 14,4 m/s con D′ ≈ 297 m, Burnley 2023 [E], solo contexto.)

Opciones en `velocidad_critica`: `uso_d_prima` (true/false), `corte_moderado_pct`, `corte_fuerte_pct`, `corte_maximo_pct`
(0–200, estrictamente crecientes), `dias_fuertes` (1–60), `distancias_m` (lista de ≤ 20, 50–10 000 m) y
`v_max_modelada_m_s` (10–30).

**INFO sin calibrar.** Es un «cuánto se apretó» relativo a lo mejor del propio caballo en 42 d con una CS y D′
**aparentes**: un caballo que no ha hecho nada fuerte tendrá una D′ baja y sus sesiones saldrán «fuertes». Los tiempos
modelados no son una predicción de carrera. No cambia el estado ni el planificador. D′ usada y recuperación de D′ en
caballos: [NV]. **Calibración con el PROTOTIPO** (protocolo §6 quinquatricies): comparar la clase con la valoración del
jinete (ficha del iPad) y con la FC de pico del ECG de la cincha, y los tiempos modelados con trabajos reales a distancia
fija con la espalda RTK. NO VERIFICADO con caballos reales.

### VD4 — balance de D′ dentro de la sesión (motor 2.0.0-dev82, velocidad_duracion 1.1.0, KB-1 1.69.0)
Bloque `velocidad_duracion.balance_d_prima` del **análisis** (`src/gnss/speed_duration.cpp`). Necesita la CS y D′ propias
del caballo (las de `estado.velocidad_critica` de la historia con VD2 **VALIDO**), que la app pasa por opción
`velocidad_duracion.cs_m_s` y `velocidad_duracion.d_prima_m`; sin ellas sale `presente: false` con su motivo y todos los
campos `null`.

Modelo **diferencial de Skiba** aplicado a la velocidad (forma que no difirió del tiempo real hasta el agotamiento en
carrera intermitente sobre suelo, 938 ± 84 s frente a 968 ± 117 s, Vassallo 2019 [E-r, personas]; balance de D′ en
unidades de distancia, Raimundo 2022 [E-r, personas]), con v = Δd/Δt entre épocas utilizables consecutivas:

- si v > CS: **D′bal ← D′bal − (v − CS)·Δt** (gasto);
- si v ≤ CS: **D′ − D′bal ← (D′ − D′bal)·exp(−(CS − v)·Δt / D′)** (recuperación; solución exacta del paso, así el
  resultado no depende de la frecuencia del GNSS);
- huecos > `hueco_max_s` (2 s) no cambian el balance (se suman en `tiempo_en_huecos_s`); intervalos > `v_fisica_max_m_s`
  (21 m/s) se descartan como artefacto.

| Campo | Qué es | Etiqueta |
|---|---|---|
| `minimo_m`, `minimo_pct`, `t_minimo_s` | menor balance de la sesión y en qué segundo | modelo E-r (personas), I-raza |
| `d_prima_usada_max_pct` | 100 − `minimo_pct` | — |
| `final_m`, `final_pct` | balance al terminar | — |
| `tiempo_sobre_cs_s`, `distancia_sobre_cs_m` | tiempo y distancia por encima de la CS | — |
| `tramos_sobre_cs`, `tramo_sobre_cs_max_s` | tramos seguidos sobre la CS de ≥ `tramo_min_s` (3 s) | I |
| `clase` | SUAVE < 25 % ≤ MODERADO < 60 % ≤ FUERTE < 90 % ≤ CERCA_DEL_MAXIMO; **SUPERADO** si el balance baja de 0 | I |

**SUPERADO** no es agotamiento: quiere decir que la CS/D′ aparentes (sacadas de trabajos que no eran pruebas máximas) se
quedan cortas para esta sesión; lo normal es que la historia las suba en el siguiente ajuste.

Ejemplo (prueba `vd4_balance_reference_by_hand`): CS 14 m/s, D′ 300 m; 60 s a 10, 20 s a 17 y 60 s a 10 m/s →
gasto 20·3 = 60 m → **mínimo 240 m (80 %) en t = 80 s, D′ usada 20 % → SUAVE**; recuperación 60 s a 10 m/s:
D′ − bal = 60·e^(−4·60/300) = 26,96 m → **final 273,04 m (91,0 %)**; 20 s y 340 m sobre la CS en un tramo. Con 30 s a
20 m/s se usan 180 m (60 %, FUERTE); con 60 s a 20 m/s, 360 m > D′ → SUPERADO.

Opciones en `velocidad_duracion`: `cs_m_s` (3–21), `d_prima_m` (5–3000), `balance_d_prima` (true/false), `tramo_min_s`
(0–60), `corte_moderado_pct`, `corte_fuerte_pct`, `corte_maximo_pct` (estrictamente crecientes).

**INFO sin calibrar.** Las constantes del modelo son de personas y a nivel individual el balance es poco fiable (CV
intraindividual de τD′ del 306 % en nadadores, Raimundo 2022 [E-r]); en caballos [NV]. No cambia el estado ni el
planificador y nunca es una predicción de lesiones. Calibración con el PROTOTIPO: protocolo §6 sexatricies. NO
VERIFICADO con caballos reales.

## Saturación de la cincha en galope SAT1 (motor 2.0.0-dev63, trabajo_pista 1.3.0, KB-1 1.51.0)
El BNO085 de la cincha PROTOTIPO mide ±8 g (hoja de datos BNO080 rev 1.3, §1 [E]). No hay picos del tronco de PSI al
galope publicados en g ni informes de saturación a ±8 g [NV] (Parkes 2019 usó ±20 g en el sacro de PSI, indicio
indirecto). Un pico recortado por el rango falsea el **pico vertical** de la zancada y los **impactos atípicos**; SAT1 lo
marca por tramo de galope en `src/racing/racing.cpp` (bloque `trabajo_pista.cincha.saturacion_galope`, opción `sat1`).

| Elemento | Criterio | Defecto | Etiqueta |
|---|---|---|---|
| Muestra saturada | algún eje BRUTO (con la gravedad) con \|a\| ≥ `umbral_g`·LSB/g (escala BNO085); sin escala BNO085, ≥ 32 700 LSB (int16) | 7,9 g (98,75 % del fondo) | I (fondo ±8 g: E) |
| Tramo de galope | muestras seguidas con aire GALOPE de la IMU | — | — |
| Tramo no fiable | % de muestras saturadas del tramo > `limite_tramo_pct` | 0,1 % | I |
| Efecto | zancadas del tramo con `pico_recortado: true`, fuera de `pico_vertical_mediano_g` y de la detección de IMPACTO_ATIPICO; aviso SAT1 en `avisos` | — | — |

`muestras_saturadas` (sesión completa) y los eventos SATURACION usan ahora el mismo umbral (antes 0,98·8 = 7,84 g).
Desactivar la invalidación con `sat1: false` (sigue contando). Opción: `sat1` {`activa`, `umbral_g` 7–8,
`limite_tramo_pct` 0–10}.

**Ejemplo (prueba `pista.sat1_gallop_saturation`).** Sesión sintética de 140 s a 125 Hz con un galope de ≈ 86 s
(10 750 muestras) y un golpe de +10 g a t = 50 s que satura 3 muestras (±12 ms): 3 / 10 750 = **0,028 %** < 0,1 % → picos
fiables y el golpe sale como IMPACTO_ATIPICO. Con `limite_tramo_pct` 0,01 el tramo pasa a no fiable: sus zancadas llevan
`pico_recortado` y el golpe ya no cuenta como impacto atípico.

INFO **sin calibrar**: no es un indicador del caballo. Falta medir con la cincha del PROTOTIPO el % de muestras ≥ 7,9 g a
galope rápido (≥ 15 m/s) en recta y curva; si no es despreciable, pasar la BETA a ±16 g (LSM6DSV16X). **NO VERIFICADO**
con caballos reales.


### SAT2: la saturación en la historia (motor 2.0.0-dev75, training 1.33.0, KB-1 1.62.0)
La historia lee el bloque SAT1 de cada sesión (solo con `evaluada` y muestras de galope; resumen
`trabajo_pista.saturacion_galope` = [muestras de galope, saturadas, tramos, tramos no fiables, peor tramo %, zancadas con
pico no fiable]) y saca `estado.saturacion_cincha` (`src/training/saturation_trend.cpp`). Es un indicador del **sensor**,
no del caballo: INFO, sin calibrar, nunca cambia el estado.

| Elemento | Cálculo | Defecto | Etiqueta |
|---|---|---|---|
| Ventana | sesiones con SAT1 en `dias_ventana` hasta la fecha de referencia | 60 d | I |
| Sesión rápida | `v_max` de la sesión ≥ `v_rapida_m_s` | 15 m/s (galope rápido del protocolo §6 duovicies) | I (I-raza en árabes) |
| % conjunto | 100 · Σ saturadas / Σ muestras de galope, por banda (rápidas / resto) | — | — |
| Fracción no fiable | sesiones con algún tramo > 0,1 % / sesiones, con límite superior de Wilson al 95 %: (p + z²/2n + z·√[p(1−p)/n + z²/4n²]) / (1 + z²/n), z = 1,96 | — | E (método, Wilson 1927) |
| Estado | POCOS_DATOS con < `min_rapidas` rápidas; FRECUENTE si la fracción de rápidas > `frac_frecuente`; DESPRECIABLE si ninguna rápida tiene tramos no fiables y el % conjunto < `limite_tramo_pct`; si no, OCASIONAL | 3 rápidas; 1/3; 0,1 % | I |
| Sugerencia | FRECUENTE → `sugerir_16g: true`: los picos de la cincha ±8 g no valen a esa velocidad; valorar ±16 g en la cincha BETA (LSM6DSV16X). Decisión de hardware del usuario | — | I |

Salida: `regla` SAT2, `estado`, `sugerir_16g`, `desde_dia`/`hasta_dia`, `rapidas` y `resto` {`sesiones`,
`con_tramos_no_fiables`, `fraccion_no_fiable`, `fraccion_no_fiable_max95`, `muestras_galope`, `saturadas_galope`,
`saturadas_pct`, `tramos_galope`, `tramos_no_fiables`, `peor_tramo_pct`, `zancadas_pico_no_fiable`}, `por_superficie[]`
(solo rápidas), `serie[]` por sesión, `parametros` con etiquetas, `evidencia` y `texto`. Opción `saturacion_cincha`
(true/false u objeto `{activo, dias_ventana 7–730, v_rapida_m_s 8–20, min_rapidas 1–30, frac_frecuente 0,05–1,
limite_tramo_pct 0–10, max_serie 1–200}`).

**Ejemplo (prueba `saturation_trend.sat2_reference_by_hand`).** Rápidas de 16,0, 15,0 y 16,5 m/s con 10 000, 8000 y
12 000 muestras de galope y 5, 40 y 3 saturadas; solo la de 15,0 m/s tiene un tramo no fiable (0,9 %). % conjunto =
48 / 30 000 = **0,16 %**; fracción 1/3 (no supera 1/3) → **OCASIONAL**; Wilson 95 % de 1/3 = **0,792** («hasta 7,9 de cada
10»). Con dos rápidas no fiables: 2/3 → **FRECUENTE** y `sugerir_16g` (Wilson 0,939). Sin tramos no fiables y 8 saturadas:
0,027 % → **DESPRECIABLE** (Wilson de 0/3 = 0,562: con 3 sesiones aún no se descarta una saturación frecuente).

## Pendiente del recorrido PD1 (motor 2.0.0-dev48, pendiente 1.0.0, training 1.12.0, KB-1 1.39.0)
En cuesta, a igual velocidad, la FC es más alta (≈ 4–6 lpm por cada 1 % desde el canter: JRA, Haneda 2014, sobre la cinta
de Hiraga 1995 con 5 PSI de 2 años [E, OFICIAL, sin revisión por pares]; Hiraga 1995 [E-r]: la FC sube lineal con la
velocidad y con la pendiente y el volumen sistólico no cambia) y la zancada cambia (Parsons 2008 [E]: 6 PSI a 9,5–12,5 m/s,
frecuencia de 2,01 a 2,08 zancadas/s a 9,5 m/s y de 2,10 a 2,17 a 12,5 m/s en 8–12 % frente a 0–2 %). Por eso PD1 separa
las sesiones por **perfil de pendiente**: A7, A8, A9, VF2/VF3, el TE propio (RB1) y la cinética de la FC solo comparan
sesiones del mismo perfil. No se corrige la V200 con ningún coeficiente (`src/gnss/slope.cpp`, opción `pendiente`).

| Elemento | Fórmula / criterio | Defecto | Etiqueta |
|---|---|---|---|
| Altitud válida | hMSL de NAV-PVT en épocas utilizables con RTK FIXED (`solo_fix`) y vAcc ≤ `vacc_max_m` | FIXED, 0,10 m | I (ZED-F9P: 0,01 m + 1 ppm R50 vertical en hoja de datos [E]; en movimiento [NV]) |
| Pendiente neta de un tramo | g = pendiente de la recta de mínimos cuadrados de h frente a la distancia acumulada × 100 | — | I |
| Pendiente sostenida | máx. \|g\| en ventanas de `ventana_m` (paso ¼ de ventana, ≥ 80 % de la ventana con altitud) | 100 m | I |
| Desnivel ± | media móvil ±`suavizado_m` de h y umbral de histéresis `histeresis_m` (filtra la oscilación del jinete) | 10 m, 0,5 m | I |
| Tramo clasificable | distancia ≥ `distancia_min_m` y ≥ `cobertura_min` de la distancia con altitud válida | 200 m, 0,70 | I |
| Perfil | SUBIDA si g ≥ `llano_pct`; BAJADA si g ≤ −`llano_pct`; ONDULADO si \|g\| < `llano_pct` y la sostenida llega a \|`ondulado_pct`\|; LLANO el resto | 1 %, 2 % | 1 % [I] (≈ 4–6 lpm, JRA [E]); 2 % = límite del «llano» de Parsons 2008 [E/I] |
| Perfil de la sesión | el del TRABAJO_RAPIDO de mayor v_max (el de A8 y VF1; `perfil_origen` TRABAJO); sin él, el del tramo desde la primera a la última época ≥ `v_movimiento_m_s` (SESION) | 4 m/s | I |
| FC orientativa | solo en SUBIDA: `fc_lpm_por_pct` × g (rango 4–6 × g) | 5 lpm/% | E-OFICIAL (n 5, cinta) |
| Ficha de campo | `pista.cuesta` = LLANO \| SUBIDA \| BAJADA \| ONDULADO manda sobre el perfil automático (origen MANUAL; si lo contradice, la pendiente medida se descarta) | — | — |
| Comparables | criterio PENDIENTE en `training_comparables` (A7, A8, A9, VF, RB1, CF2/RC1/FW1); sin perfil en alguna de las dos sesiones se mantiene la comparación | `condiciones.estrato_pendiente` = true | I |

**Ejemplo (a mano y en `tests/test_slope.cpp`).** 600 m a 10 m/s con h = 100 + 0,03·d más una oscilación del jinete de
±0,1 m cada 5 m: la regresión da **g = 3,0 %**, desnivel neto 0,03 × 600 = **18 m**, positivo ≈ 18 m → **SUBIDA**; FC
orientativa 5 × 3 = **15 lpm** (12–18). Una loma simétrica de 4 m en el centro de 600 m llanos (100 m al 4 % y 100 m al
−4 %) da g ≈ 0 pero una ventana de 100 m al 4 % ≥ 2 % → **ONDULADO**, desnivel +4/−4 m. Con 250 m de 600 sin altitud RTK
la cobertura es 0,58 < 0,70 → sin perfil («altitud RTK insuficiente en el tramo»). En la historia, 9 trabajos LLANO con
zancada 6,40 m y 3 en SUBIDA con 6,20 m: A7 compara los de subida solo entre sí (9 excluidos por pendiente) y no salta;
sin perfil, la caída de 20 cm sí sale.

Todo es **INFO**: no cambia el estado del caballo, no corrige la V200 y no es una predicción de lesiones. La antena va en
el jinete: la altitud es la de su tronco, no la del caballo. Probado solo con datos sintéticos; **NO VERIFICADO** con
caballos reales.

## Base científica KB-1 (18/11/2026)
- El perfil árabe compara la zancada a **13 y 14 m/s** (antes 13 y 15) y los perfiles llevan `v_carrera` (PSI 16,7; árabe 14,5).
- Bloque nuevo `base_cientifica`: bandas relativas al ritmo de carrera, contadores de Verheyen y fatiga ósea por zancada. Ficha 14.
