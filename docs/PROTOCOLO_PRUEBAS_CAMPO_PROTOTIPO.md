# Protocolo de pruebas de campo del PROTOTIPO para calibrar el motor

**Versión:** 1.0 (21/11/2026) · **Motor:** 2.0.0-dev27 (Training Analytics 1.1.0, KB-1 1.25.0) · **Estado:** protocolo
escrito, **sin ejecutar**. Nada de lo que describe está verificado con caballos reales.

**Para qué sirve:** convertir los umbrales de partida ([I]) de las reglas A7, A8 y A9 en números de la cuadra. Para
eso hace falta medir el **error típico (TE) propio** de cada métrica con trabajos repetidos, y registrar en cada sesión
las condiciones que cambian la medida (superficie, franja de playa, marea, going, temperatura, pesos).

Referencias: `equine-intelligence/docs/algoritmos/12_ENTRENAMIENTO.md` (ficha de campo),
`14_BASE_CIENTIFICA.md` (reglas), `knowledge/estudios/2026-11-18_estudio_ampliado_PSI_arabe.md` (fase 2 del plan de
validación), `2026-11-19_extra5_modeloB_signo_b_playa_franjas.md` (playa por franjas) y
`2026-11-20_2209_lesiones_arabes_turquia_repetibilidad_v200.md` (bloque RB1).

## 1. Equipo (solo PROTOTIPO)

| Pieza | Placa | Firmware |
|---|---|---|
| Pecho | Waveshare ESP32-S3 AMOLED 2.06" (caja REV D) | **3.7.10** (o la 3.7.11 si ya está instalada; anotar cuál) |
| Espalda | Heltec Wireless Stick Lite V3 + ZED-F9P + Pololu S7V8F3 (carcasa V2.2H Rev E.5) | **3.14.x** (o la 3.15.0; nunca la 4.0.0-dev de la espalda V4) |
| Cincha | XIAO ESP32-C6 + BNO085 + MAX30003 (cápsula REV 5.10) | **0.5.0** |
| App | iPad (ficha de campo y carreras previstas) | build de TestFlight con motor 2.0.0-dev27 |

- Ninguna pieza BETA (cincha PCB REV D, casco V5, DOCK V1, espalda V4) entra en estas pruebas.
- RTK: anotar en cada sesión si hubo **FIX** en el tramo de referencia. Sin FIX el tramo no cuenta para el TE.
- Antes de cada jornada: baterías cargadas, hora del pecho correcta, cincha en la misma posición (marca en la cincha).

## 2. Qué registrar en cada sesión

En el iPad, Análisis › **Valoración del entrenador** › **Ficha de campo**. Todo es opcional para el motor, pero en las
pruebas de calibración es **obligatorio** lo marcado con ●.

| Campo | Cómo | Para qué |
|---|---|---|
| ● Caballo y jinete | asignación de la sesión (Cuadra) | línea base propia |
| ● Tipo de sesión | TRABAJO · TRABAJO_REFERENCIA_1000 · CARRERA · TRIAL · DESCANSO_ACTIVO | TE (solo referencias), A4 (CARRERA/TRIAL) |
| ● Superficie | pista › superficie (playa, arena, hierba…) | comparables de A7/A8 |
| ● Franja de playa | ORILLA_FIRME · HUMEDA_PROFUNDA · SECA_PROFUNDA · TRANSICION | PL1: comparables por franja |
| ● Marea | hora (HH:MM, hora local) y tipo (BAJAMAR/PLEAMAR) de la marea de referencia | PL2 |
| Going | FIRME · BUENO_FIRME · BUENO · BUENO_BLANDO · BLANDO · PESADO (fuera de la playa) | GO1 |
| ● Temperatura y humedad | del móvil o estación más cercana, a la hora del trabajo | TC1–TC5, RB1 |
| ● Peso del jinete | con silla y equipo, en kg | PC1–PC4 |
| Peso del caballo | báscula, **por la mañana en ayunas** y nunca < 12 h tras un trabajo rápido | PE1–PE3 |
| ● RPE y estado | RPE 1–10 y BIEN/CANSADO/RARO/COJERA | sRPE, estado |
| ● Incidencia | tipo (TROPIEZO, CAIDA, ESPANTADA, COJERA, HERRAJE, EQUIPO, OTRA) y texto con el tramo | descartar la sesión del TE |
| Nota | lluvia de las últimas 24–48 h, viento, cambio de herraje, calentamiento distinto | PL2, WU3 |

Además, en la hoja de la jornada (papel o nota del iPad): hora de inicio del calentamiento, versión de los tres
firmwares y número de serie de la cincha.

## 3. Trabajo de referencia de 1.000 m (fase 2 del plan de validación)

**Objetivo:** el TE propio de cada métrica, con `TE = DE(diferencias entre las dos repeticiones) / √2` (Hopkins [E]).

### 3.1 Diseño
- **Caballos:** 8–10 (anotar raza PSI o ÁRABE; si hay de las dos, cada raza es su propio grupo).
- **Repeticiones:** el mismo trabajo **2 veces en 3–7 días** por caballo. Si se puede, una 3.ª dentro de los 7 días:
  así el bloque cumple RB1 (≥ 3 sesiones con ≤ 7 d entre ellas).
- **Constante entre repeticiones:** el mismo tramo (mismos conos o puntos GNSS de salida y meta), la misma superficie y
  franja, el mismo calentamiento (mismo tiempo de paso y trote, ±20 %), el mismo jinete si es posible, y la misma
  consigna de velocidad.
- **Consigna de velocidad:** PSI con los últimos 600 m a 15,5–16,7 m/s; árabe al 93–100 % de su `v_ref` (14,5 m/s por
  defecto). El trabajo debe pasar por **14 y 16 m/s en PSI** y por **13 y 14 m/s en árabe** con al menos 3 s estables
  en cada una (son las velocidades de referencia de la zancada).
- **Ficha:** tipo de sesión **TRABAJO_REFERENCIA_1000** en las dos repeticiones. No hacer otro trabajo rápido entre las
  dos (≥ 72 h desde el último, RT1).

### 3.2 Procedimiento
1. Calentamiento fijo (por ejemplo 10 min de paso y 8 min de trote; anotar el que se use y repetirlo).
2. Canter de aproximación de 400 m.
3. Trabajo de 1.000 m con la consigna; los últimos 600 m son los que mide A8.
4. Vuelta a la calma al paso, **sin parar al caballo en los primeros 2 min** (recuperación de la FC a 60 y 120 s).
5. Ficha de campo completa en el iPad antes de 1 h.

### 3.3 Qué sale de cada repetición
| Métrica | Dónde la da el motor | Regla que calibra |
|---|---|---|
| V200 (velocidad a 200 lpm) | ECG de la cincha 0.5.0, regresión FC–velocidad (pendiente A9) | A9 |
| Velocidad de los últimos 600 m | `trabajo_pista.v_ultimos_600m` | A8 |
| Zancada a 14 y 16 m/s (PSI) / 13 y 14 m/s (árabe) | `trabajo_pista.referencia[].l_m` (métricas `TRABAJO.l_v1_m`, `TRABAJO.l_v2_m`) | A7 |
| Regularidad (correlación entre ciclos, CV de intervalos) | `aires.GALOPE` | desvíos de la línea base |
| Recuperación de la FC a 60 y 120 s | ECG de la cincha | RB1, A9 |

### 3.4 Criterios para que una repetición cuente
- RTK FIX durante todo el tramo de 1.000 m.
- Cincha sin saturaciones en el tramo (`trabajo_pista.eventos.saturacion = 0`) y ECG con < 10 % de latidos no interpretables.
- Sin incidencia (tipo NINGUNA o vacío) y la misma franja que la otra repetición.
- Velocidad media de los últimos 600 m a ±0,3 m/s de la otra repetición (si no, el jinete no repitió la consigna).

Las repeticiones que no cumplan se guardan, pero no entran en el TE; se anota por qué.

## 4. Playa de Laredo: franja y marea

No hay datos publicados de galope de carreras sobre playa: la medida propia es la única referencia. En la playa el suelo
cambia la zancada a igual velocidad más que el umbral de A7 (hasta 0,186 m en Pfau 2024 [E]), así que **cada franja
es una superficie distinta**.

- **Franja:** elegir antes del trabajo y no cambiarla dentro del tramo de referencia. Si el tramo cruza de una franja a
  otra, anotar TRANSICION (esa sesión no se compara con las demás).
  - ORILLA_FIRME: arena compactada y húmeda junto al agua (la que deja la bajamar).
  - HUMEDA_PROFUNDA: arena mojada en la que el casco se hunde.
  - SECA_PROFUNDA: arena seca y suelta por encima de la línea de pleamar.
- **Marea:** anotar la hora de la **bajamar** más cercana (pantalla Mareas de la app). Para las referencias, trabajar en
  la misma ventana respecto a la bajamar en las dos repeticiones (por ejemplo, entre −1 h y +1 h), porque la anchura y
  la humedad de la orilla cambian con la marea.
- **Lluvia de las 24–48 h previas y viento fuerte:** en la nota.
- **Rápidos sobre orilla compactada y cambios bruscos de franja** dentro de una semana: anotarlos (PL6); son los casos
  que la base marca para revisar.
- Las primeras 4–6 sesiones en cada franja forman su línea base; hasta entonces A7/A8 no juzgan esa franja.
- **Motor 2.0.0-dev39 (PL2–PL6, `estado.playa`):** para calibrarlo hace falta, por caballo, ≥ 4 sesiones en cada franja
  usada (mínimo `min_sesiones_franja`), con la cincha y la espalda (zancada a las 2 velocidades de referencia y
  velocidades distintas entre sesiones: la pendiente propia pide ≥ 8 pares y DE de la velocidad ≥ 0,5 m/s). En la ficha:
  `humedad_suelo_pct` (3–5 lecturas con sonda TDR en la franja del trabajo, mismo operador), `lluvia_48h_mm` (AEMET
  Treto o pluviómetro de la cuadra) y `nota_suelo` del jinete. Con esos datos se ajustan los cortes de humedad (13/19 %),
  el de orilla compacta, el 70 % de franja dominante y el efecto de cada franja frente a la orilla firme.
- **Motor 2.0.0-dev71 (PL3B y PL4B):** la cincha bien apretada y en el **mismo sitio** en todas las sesiones (marcar la
  posición; el pico vertical cambia con la colocación). Por franja, al menos un tramo con **dos o tres velocidades
  distintas** (p. ej. canter, galope medio y rápido) para la pendiente propia (≥ 60 zancadas en ≥ 2 sesiones, DE de v
  ≥ 0,5 m/s dentro de la sesión) y ≥ 20 zancadas de galope sin saturación (SAT1) por sesión. Para el TE del pico: 3
  sesiones seguidas en la misma franja, velocidad y marea. Grabar en vídeo (≥ 120 fps) una de cada franja para ver si
  el cambio del pico viene del suelo. Con eso se ajustan el 15 %/2 MAD de la marca y el 1 m/s sin pendiente.

## 5. Cómo se usan los datos para calibrar A7, A8 y A9

1. **Exportar** los resúmenes de sesión (`training_summary.json`) de las referencias y la ficha.
2. **TE por métrica, raza y superficie/franja:** `TE = DE(x₂ − x₁)/√2` con los pares válidos (8–10 caballos).
   SWC = 0,2 × DE entre caballos de la media de sus repeticiones.
3. **Umbral de cambio real:** `max(2·TE·√(1 + 1/n), SWC)` (`kb_change_threshold`), con n = sesiones de la línea base.
4. **A7 (zancada):** si el umbral calculado para `l_v1_m`/`l_v2_m` difiere del de partida (0,10 m), proponer el nuevo
   valor de `caida_zancada_m` por franja; si el TE de la playa es mayor que el de la pista, A7 se queda solo con el
   CUSUM en la playa hasta tener más sesiones.
5. **A8 (velocidad final):** lo mismo con `v_ultimos_600m` y `caida_v_600m` (partida 0,20 m/s). Si el TE es comparable
   a la variación de la consigna del jinete, A8 se queda en INFO.
6. **A9 (V200):** el TE propio y el umbral `max(√2·TE, SWC)` son los que faltan para implementarla (sigue PENDIENTE);
   solo con bloques RB1 y temperatura registrada.
7. **Base científica:** los TE y umbrales nuevos entran en `knowledge/base_cientifica.json` como hallazgo de la cuadra
   (fecha, caballos, sesiones), con nueva `KNOWLEDGE_VERSION`, sus pruebas y un PR propio. Nunca se cambia un umbral
   con menos de 8 caballos o sin los pares válidos.

## 6. Carreras previstas (A4) durante las pruebas

En la Cuadra, cada caballo con carrera o trial a la vista lleva sus **carreras previstas**. Con ellas la historia avisa
(A4, informativo) si en los 28 días previos hay menos de 2 días de trabajo rápido, y el planificador muestra los que
faltan. Las sesiones con tipo CARRERA o TRIAL cuentan como carrera. Es una pauta de la literatura con corte [I], no una
orden: el entrenador decide.

## 6 bis. Carga de entrenamiento CG1–CG3 (motor 2.0.0-dev34)
Para calibrar la carga descriptiva (hoy con valores por defecto «no propios»):
- **FC de reposo:** 5 min con el caballo parado en el box o atado, con la cincha 0.5.0 puesta y el ECG en marcha antes de
  montar; anotar la mediana de la FC en la valoración (se pasará como `fc_reposo_lpm`). Repetir 3 días.
- **FC máxima propia:** basta con ≥ 3 trabajos rápidos con ECG `BUENA` o `UTILIZABLE` (el motor la toma sola, FM1);
  revisar en las épocas que el pico no sea un artefacto.
- **Cobertura:** que ≥ 80 % de cada sesión tenga FC válida (electrodos húmedos, cincha bien apretada); si no, la sesión
  no aporta TRIMP a la historia.
- **Continuidad:** ≥ 8 semanas seguidas con GNSS y ECG en todas las sesiones para ver cómo se mueve el cociente propio
  (con > 20 % de sesiones sin dato en 28 días el motor no lo calcula).
- Los coeficientes b y c del TRIMP no se pueden calibrar con el PROTOTIPO (harían falta prueba estándar y lactato).

## 6 ter. Planificador semanal, capa 2 (motor 2.0.0-dev35)
La historia propone la semana siguiente (`estado.planificador.semana_siguiente`) con separaciones y topes **sin
calibrar**. Para calibrarlos con el PROTOTIPO hace falta:
- **Registrar todas las sesiones**, también las lentas, con la espalda (GNSS RTK): el planificador deduce los descansos
  (P6) y el inicio del bloque (P4, DM1–DM4) de los días sin sesión; una sesión no grabada parece un día libre.
- **Año de nacimiento** de cada caballo en la Cuadra (el iPad lo pasa como `fecha_nacimiento`): sin él no se aplican
  las pautas de potros de 2 años.
- **Anotar la semana que hizo de verdad el entrenador** frente a la propuesta durante ≥ 8 semanas por caballo
  (rápidos por semana, días entre rápidos, días libres, distancia del rápido) para ajustar `rapidos_semana_*`,
  `dias_min_entre_rapidos`, `dias_sin_rapido_precarrera` y `dias_sin_rapido_poscarrera` a la práctica de la cuadra.
- **Vuelta de un descanso ≥ 60 d:** anotar cuándo vuelve el primer rápido y su distancia (P4/P7: 28 días lentos y
  75 % de la mediana anterior son [I]).
- **P5:** ≥ 180 días de historia continua para tener el P75 propio de la distancia rápida de 60 d.

## 6 quater. Cinética de la FC: calentamiento y recuperación (motor 2.0.0-dev40)
El motor calcula el calentamiento (WU2), la FC de un tramo fijo de trote (FW1), la τ de recuperación (CF2) y el THR100
(RC1), todo **sin calibrar**. Para calibrarlos con el PROTOTIPO (cincha 0.5.0 con ECG, espalda con GNSS RTK):
- **Tramo fijo:** el mismo calentamiento cada día, con ≥ 60 s seguidos de trote estable entre 3 y 6 m/s justo antes del
  trabajo rápido, en la misma superficie (y franja en la playa).
- **Recuperación:** dejar el ECG grabando **≥ 10 min** tras el último rápido, sin quitar la cincha, y hacer siempre la
  misma vuelta a la calma (al paso de la mano o montado); anotarla si cambia. Sin ≥ 5,5 min no hay τ.
- **Error típico propio:** ≥ 3 sesiones iguales en ≤ 7 días para ver cuánto varían τ, THR100 y la FC del tramo fijo de
  un día a otro; con eso se sustituirán el +25 % y los +8 lpm por defecto.
- **Temperatura:** anotar la temperatura en la ficha de campo; desde el motor 2.0.0-dev41 es criterio de comparables
  (±5 °C, TC2) y el calor alarga la recuperación.

## 6 quinquies. Condiciones del trabajo: temperatura, calor, peso y going (motor 2.0.0-dev41)
El motor separa las comparables por temperatura (±5 °C), calor (WBGT ≥ 28 °C o ≥ 30 °C con humedad ≥ 70 %), peso del
jinete (±3 kg), jinete y going. Los cortes son **sin calibrar**. Para calibrarlos con el PROTOTIPO:
- **Cada sesión:** temperatura y humedad (estación o móvil, a la hora del trabajo rápido), going (o nota del suelo en la
  playa), jinete y **peso del jinete con equipo** en la ficha de campo. Si hay un medidor de WBGT, anotar `wbgt_c`: con
  él se valida la aproximación del Bureau of Meteorology, que tiende a sobrestimar.
- **Peso del caballo:** en báscula, por la mañana, al menos una vez por semana (para el peso cargado relativo, PC3).
- **Temperatura (TC5):** repetir el mismo trabajo de referencia (V200 con la cincha 0.5.0) en días frescos y en días con
  calor, ≥ 3 de cada, misma pista y going; con eso se estima un coeficiente propio de V200 por °C o por WBGT y se decide
  si los ±5 °C y los 28 °C sirven.
- **Aclimatación (TC4):** en la primera ola de calor, repetir el trabajo de referencia los días 1–3 y 10–14.
- **Peso y jinete (PC4):** el mismo caballo con dos jinetes distintos (≥ 3 sesiones cada uno, misma pista y franja) para
  ver si la zancada y los últimos 600 m cambian más que su ruido propio.

## 6 sexies. Peso corporal (motor 2.0.0-dev43)
El motor usa el peso del caballo para PE1–PE3 con cortes **sin calibrar** (2 % y 4 % durante 3 mañanas). Para
calibrarlos:
- **Pesaje:** en báscula, **cada mañana antes de comer** y siempre en la misma báscula y a la misma hora; anotarlo en la
  ficha (`pesos.caballo_kg` con `caballo_momento` = `MATINAL_AYUNAS`) o en la lista de pesajes de la historia.
- **Error típico propio:** ≥ 14 mañanas seguidas sin trabajo rápido ni transporte (o con trabajo lento) por caballo; con
  esa serie se calcula el error típico del peso y se decide si el 2 % es ruido o señal.
- **Trabajo rápido y carrera:** pesar también la mañana siguiente (≥ 12 h) y a las 48 h, para medir la caída propia frente
  a la de Coleman 2002 (−1,24 % a la mañana siguiente, trotones).
- **Transporte:** anotar las horas de viaje (`transporte.horas`) y pesar las 3 mañanas siguientes, para comparar con la
  pérdida esperada de 0,5 %/h y ajustar los 3 días de gracia.

## 6 septies. Velocidad final relativa (motor 2.0.0-dev45)
VF1–VF3 comparan cómo termina el trabajo rápido con su propia media y con el par del caballo; cortes **sin calibrar**
(±1 DE para la clase, −1,5 DE para la marca). Para calibrarlos:
- **Trabajos repetidos:** ≥ 4 trabajos rápidos por caballo **en la misma pista, superficie y distancia (±25 %)**, con la
  espalda RTK (FIX ≥ 90 % del trabajo) para que los parciales de 200 m sean fiables.
- **Instrucción del jinete:** anotar en la nota de la sesión si el trabajo fue «en mano», «a ritmo» o «apretado al final»;
  hoy el motor no lo distingue y mezcla los tres.
- **Repetibilidad:** dos trabajos iguales en ≤ 7 días sin cambios de carga para medir la DE propia del FS % y del último
  200 m (y decidir si 1 punto y 0,10 m/s son buenas DE mínimas).

## 6 octies. Error típico propio (motor 2.0.0-dev46)
RB1/TE2 calculan el ruido de medida de cada caballo; los cortes (21 d por bloque, TE mínimo 1 %, 4,5 % sin estandarizar)
están **sin calibrar**. Para calibrarlos:
- **Bloque de repetibilidad:** 3 trabajos iguales en ≤ 7 días (misma pista, superficie, franja, jinete y distancia; sin
  cambios de carga entre ellos), con la cincha 0.5.0 (ECG utilizable) y la espalda RTK; repetir el bloque al mes.
- **Ficha de campo completa:** temperatura (y humedad) en cada sesión — sin ella las métricas de FC no entran en el
  bloque — y el jinete, para que la sesión cuente como estandarizada (TE2).
- **Calentamiento fijo:** ≥ 1000 m o ≥ 10 min de paso/trote antes de la meseta (WU1).
- Con ≥ 3 bloques por caballo, comparar el TE propio de V200 con el 3 % por defecto y el CMD95 de la zancada con los
  10 cm de A7.

## 6 nonies. Calidad de la velocidad GNSS en curva (motor 2.0.0-dev47)
GN1 marca la velocidad de la espalda como de confianza reducida en curvas de radio < 200 m y con \|a\| ≥ 0,5 m/s²; los
cortes están **sin calibrar**. Para calibrarlos:
- **Fotocélulas o puertas de cronometraje cada 200 m** en una recta y en una curva de la misma pista (radio medido),
  con la espalda RTK (FIX ≥ 90 %): comparar la velocidad media GNSS de cada parcial con la de las fotocélulas.
- Hacer el mismo trabajo **a ritmo constante** y **acelerando/frenando** para ver desde qué \|a\| crece el error.
- Anotar el **sentido de la pista** (horario o antihorario) y el radio de las curvas en la ficha de la pista.
- Con ≥ 10 parciales por geometría: decidir el radio y la aceleración de corte y si las mesetas marcadas de la V200 se
  excluyen por defecto (`excluir_mesetas_v200`).

## 6 decies. Pendiente del recorrido (motor 2.0.0-dev48)
PD1 clasifica cada trabajo como LLANO, SUBIDA, BAJADA u ONDULADO con la altitud RTK FIXED de la espalda; los cortes (1 %
neto, 2 % en 100 m, vAcc ≤ 0,10 m, tramo ≥ 200 m con ≥ 70 % de altitud) están **sin calibrar**. Para calibrarlos:
- **Cuesta de perfil conocido** (levantamiento topográfico o perfil oficial de la pista) recorrida al paso, al trote y a
  galope a velocidad fija, ida y vuelta, con la espalda RTK (FIX ≥ 90 %): comparar la pendiente por tramos de 100 y 200 m
  con la del perfil y medir el ruido de la altitud en movimiento.
- **Llano de referencia** (la recta de la pista) con el mismo protocolo: la pendiente medida debe quedar < 1 %.
- **FC a igual velocidad en llano y en cuesta** (cincha 0.5.0 con ECG), mismo día, mismo jinete y calentamiento: estimar
  los lpm por 1 % propios frente a los 4–6 de la JRA.
- Anotar `pista.cuesta` en la ficha cuando el trabajo sea en cuesta, para contrastar el perfil automático.

## 6 undecies. Prior poblacional por raza y edad (motor 2.0.0-dev49)
ES1 sitúa la V200 de cada caballo frente a la población de su raza y edad y ES3 su FC pico frente a 220 ± 8 lpm. Solo
hay prior publicado para PSI de 2 años (Kobayashi 2000, otro método de prueba); el resto está **sin calibrar**. Para
calibrarlo con el PROTOTIPO (cincha 0.5.0 con ECG + espalda RTK):
- **V200 de la cuadra por estrato:** ≥ 5 caballos del mismo estrato (p. ej. PSI de 3 años) con ≥ 3 V200 cada uno por el
  método CRUCE_200_10S, en la misma pista y superficie, temperatura anotada y calentamiento suficiente (WU1). Con ellas,
  μ_pop = media de las medias por caballo y DE entre caballos = √(varianza de las medias − TE²/n) (componentes de
  varianza); cargarlas en `prior_poblacional.estratos` con `fuente: "CUADRA"`.
- Rellenar siempre **fecha de nacimiento** (o edad) y **raza** del caballo en la app: sin ellas no hay estrato.
- **FC máxima:** anotar las FC pico de trabajos rápidos a fondo con ECG BUENA; revisar a mano (trazado) todo pico
  > 244 lpm para contrastar el corte de «posible artefacto» y los caballos con picos < 200 lpm en ≥ 3 rápidos.
- Decidir con esos datos si A9 debe usar la línea base contraída en caballos con < 4 sesiones (hoy no la usa).

## 6 duodecies. Índice tendinoso heurístico (motor 2.0.0-dev50)
El índice cuenta componentes cualitativos del tendón flexor superficial; sus cortes y bandas están **sin calibrar** y no
es una predicción de lesiones. Para calibrarlo con los PROTOTIPOS (espalda RTK + cincha) y la ficha de campo:
- Anotar en cada trabajo rápido el **going** (o la nota del suelo DURO/NORMAL/BLANDO/PROFUNDO): sin él `SUELO_FIRME`
  queda SIN_DATO.
- Pasar por opción (`indice_tendinoso.antecedente_tfds` y `ecografias_tfds`) el antecedente en el tendón y las
  ecografías del veterinario (área de sección en mm² por extremidad, fecha); idealmente una al empezar la preparación y
  otra a los 2 meses (como Beaumont 2025).
- Registrar cualquier incidencia del tendón (fecha, extremidad, diagnóstico del veterinario) para contrastar después
  las bandas BAJA/MODERADA/ALTA con lo ocurrido en la cuadra (mínimo una temporada completa por caballo).
- Revisar si `FATIGA_SESION` (velocidad final por debajo del par o A7/A8) coincide con la valoración del jinete al
  final del trabajo.

## 6 terdecies. Persistencia NV1 y señales de sobrecarga SO1 (motor 2.0.0-dev51)
NV1 traslada a sesiones de trabajo la regla de «3 salidas seguidas» de StrideSAFE; está **sin calibrar**. Para
calibrarla con los PROTOTIPOS (espalda RTK + cincha):
- Repetir el mismo trabajo de referencia (misma pista, superficie, jinete y distancia) al menos 1 vez por semana, para
  que haya ≥ 8 comparables por caballo: sin ellas `estado` queda SIN_LINEA_BASE.
- Anotar cada vez que A7/A8 salgan INFO por falta de racha y si a la sesión siguiente se repite; contrastar con la
  revisión del veterinario o del herrador. Objetivo: ≥ 20 caballos-temporada para decidir si N = 3 sobra o falta.
- En la valoración del iPad usar los estados CANSADO, RARO, MAL, IRRITABLE o NO_COMPLETA cuando proceda (no BIEN por
  defecto): es la tercera señal de SO1. Anotar también el apetito aparte (no cuenta: la evidencia no lo respalda).
- Con pesajes matinales y ECG en las mismas semanas, revisar cuántas veces coinciden 2 o 3 señales y qué pasó después.

## 6 quaterdecies. Peso de los potros frente a su tendencia (SO3, motor 2.0.0-dev52)
SO3 compara el peso de los potros de 2 años con su propia tendencia de crecimiento; ventana, hueco y cortes están
**sin calibrar**. Para calibrarlo:
- Anotar la fecha de nacimiento (o la edad) en la historia: sin edad SO3 no se evalúa.
- Pesar a cada potro **cada mañana en ayunas** (mínimo 3 por semana) durante toda la preparación, también en invierno y
  primavera, para medir su ganancia propia por estación (kg/semana) y su dispersión en báscula.
- Anotar aparte las incidencias (cólico, cambios de ración, transporte, enfermedad) para ver si SO3 las detecta antes
  que PE2 y cuántos avisos son ruido. Objetivo: ≥ 10 potros-temporada.

## 6 quindecies. Going y estado del terreno (GO2–GO4, motor 2.0.0-dev53)
GO2 separa la zancada corta por suelo blando de la fatiga; GO4 marca las mejoras que solo vienen del suelo firme. La
pendiente propia, los cortes (0,10 m y 0,20 m/s) y el prior (publicado solo para césped) están **sin calibrar**. Para
calibrarlo con la espalda RTK y la cincha del PROTOTIPO:
- Anotar en cada sesión el **going** y su **fuente** (OFICIAL, JINETE o MEDIDO) y, si la cuadra tiene penetrómetro,
  la **penetración** media de 3–5 lecturas en el tramo rápido (nunca la cizalla).
- Repetir el mismo trabajo de referencia a la misma velocidad en al menos **dos goings distintos** de la misma pista
  (≥ 8 sesiones en total por caballo) para tener la pendiente propia de la zancada.
- Anotar a la vez la nota del jinete y cualquier cojera o cansancio, para ver cuántas caídas de zancada «explicadas
  por el going» eran de verdad fatiga y cuántas mejoras en firme se mantienen en going bueno.

## 6 sexdecies. Mano de galope en curva (ML1, motor 2.0.0-dev54)
La mano sale de la cincha (LEAD_V1) y **no está validada**: ninguna fuente publica la exactitud de la detección con un
solo sensor en el tronco. La tendencia propia (`estado.mano_galope`) y el corte de 10 pp están **sin calibrar**. Para
validarla con el PROTOTIPO (XIAO ESP32-C6 + BNO085 en la cincha y espalda RTK):
- Grabar **vídeo a ≥ 120 fps** de lado en al menos 3 sesiones de galope con curvas en los dos sentidos y anotar a mano
  la mano de cada zancada (≥ 300 zancadas en curva y ≥ 300 en recta por caballo); comparar zancada a zancada con
  `zancadas.lista[].mano` y calcular exactitud, sensibilidad por mano y acierto en los cambios.
- Con una sesión etiquetada, **fijar el signo** (`signo_mano`, o el `signo_sugerido` de la historia confirmado con el
  vídeo) y usarlo en todas las sesiones de ese caballo y esa cincha: sin signo fijado no hay tendencia.
- Anotar en la ficha el **sentido de la pista** (`pista.sentido`: ANTIHORARIO u HORARIO); si no, se deduce de los giros.
- Repetir el mismo trabajo en la misma pista y sentido (≥ 6 sesiones) para medir la variación habitual del % de mano
  de fuera en curva y fijar el corte del cambio (hoy 10 pp [I]).

## 6 septdecies. Coste cardíaco a velocidad submáxima (CC1, motor 2.0.0-dev56)
El ruido por defecto (4,4 %) es de **trotones** y la pendiente de 6 lpm por m/s sale de medias de 11 PSI: las dos están
**sin calibrar** en estos caballos. Con el PROTOTIPO (cincha con ECG 0.5.0 y espalda RTK):
- **Error típico:** por caballo, ≥ 3 sesiones iguales en ≤ 7 días, misma superficie y hora parecida, con la temperatura
  anotada: 5 min de trote y 5 min de canter a velocidad estable **antes** de cualquier trabajo rápido.
- **Pendiente propia:** un día con 2–3 min estables a dos velocidades de trote y dos o tres de canter, de menos a más.
- **Descarte inicial:** en esos tramos, mirar en `epocas` cuánto tarda la FC en estabilizarse (hoy se quitan 30 s).
- Anotar peso del jinete, excitación y recolocación de los electrodos, para separar un cambio de forma de otra causa.
- Objetivo: ≥ 6 sesiones comparables por caballo y banda antes de mirar los avisos de cambio sostenido.

## 6 octodecies. Coeficientes propios de temperatura y peso (TC5 y PC4, motor 2.0.0-dev57)
`estado.coeficientes_propios` solo se estima con datos propios y **no se aplica** hasta calibrarlo. Con el PROTOTIPO:
- **TC5:** el mismo trabajo de referencia (misma pista, going y pendiente, calentamiento parecido) en ≥ 3 mañanas
  frescas y ≥ 3 con calor, con ≥ 8 °C de diferencia; anotar en la ficha temperatura y humedad (y WBGT si hay medidor).
  Mejor repartidas en semanas alternas que todas las frescas primero, para que la fecha no se confunda con la estación.
- **PC4:** el mismo caballo con dos jinetes (≥ 3 sesiones cada uno, alternando) y, si se puede, lastre de 4–6 kg en la
  montura del mismo jinete; anotar el peso del jinete con equipo pesado el mismo día.
- Comprobar que el signo sale como se espera (V200 baja y FC sube con el calor) y que el IC 95 % no cruza 0 antes de
  proponer al usuario usarlo para corregir A7, A8 o A9.

## 6 novodecies. Ectopia por fase con la recuperación primero (EC1, motor 2.0.0-dev58)
`cardio.ectopia.ec1` y `estado.ectopia` son INFO sin calibrar: nunca cambian el estado ni el nivel de A11. Con el
PROTOTIPO (pecho + espalda RTK + cincha 0.5.0 con ECG, cápsula REV 5.10):
- Dejar la cincha puesta **10–15 min después del trabajo** (al paso o parado) para que haya ≥ 100 latidos
  interpretables de recuperación; sin eso la sesión no entra en la tendencia.
- ≥ 6 sesiones por caballo, al menos 3 con galope (fase MAXIMA) y 3 sin él: la línea base se separa por ese estrato.
- Que un veterinario revise y anote a mano los candidatos de 3–5 sesiones (recuperación y galope por separado) para
  medir cuántos candidatos del motor son reales en cada fase y ajustar `min_candidatos` y `p_valor`.
- Anotar en la ficha electrodos recolocados, sudor intenso o ruido, que suben los candidatos sin ser del caballo.

## 6 vicies. Confianza de la semana propuesta (capa 3 del planificador, motor 2.0.0-dev59)
`semana_siguiente.explicacion` es INFO sin calibrar y no cambia la propuesta. Para calibrar sus cortes con el PROTOTIPO:
- ≥ 8 semanas seguidas por caballo con la espalda RTK en todos los trabajos (cobertura de carga ≥ 80 %).
- Cada lunes, anotar en la ficha si el entrenador siguió la semana propuesta, la cambió (qué días) o la descartó, y por
  qué; cruzarlo con el nivel de confianza (ALTA/MEDIA/BAJA) para ver si los cortes de 6/3 semanas y 80/50 % separan.
- Anotar la distancia real de las carreras y trials previstos (hoy no entra en la proyección de A1/A2).
- Comparar al final de cada semana la proyección de 30 d (canter y galope) con lo realmente hecho: error medio en km.
- **Horizonte de varias semanas (EX8, motor 2.0.0-dev73):** guardar cada lunes el JSON de `proyeccion_semanas`
  (`primera_semana` de cada regla) y, 4 semanas después, anotar si la regla saltó de verdad y en qué semana. Con ≥ 8
  semanas por caballo: % de avisos acertados (saltó en la semana anunciada ± 1) y % de falsos avisos. Si el entrenador
  cambia mucho la semana tipo, el supuesto de repetición no sirve: anotar cuántas semanas se repitió de verdad el patrón
  (mismo número de rápidos y distancia ± 20 % [I]) para decidir el horizonte por defecto (hoy 4 semanas [I]).

## 6 unvicies. Longitud de zancada por tramos de ≥ 200 m (ZT1, motor 2.0.0-dev62)
`zancada_tramos` es INFO sin calibrar (200 m, 1 % de error de velocidad, hueco 3 s, v ≥ 3 m/s [I]; rango plausible
5,3–9,2 m a ≥ 12,57 m/s [E]). Para calibrarlo con el PROTOTIPO (espalda RTK + cincha XIAO/BNO085):
- En recta, marcar con conos o fotocélulas cada 200 m un tramo de 600–800 m y grabar en vídeo lateral a ≥ 120 fps; contar
  a mano las zancadas de cada tramo de 200 m (referencia de n y de L = 200 / n).
- 3 velocidades por caballo (trote ≈ 4 m/s, canter ≈ 9–10 m/s y galope ≥ 13 m/s), 2 pasadas por velocidad, con RTK FIX.
- Comparar L de ZT1 con la referencia: error medio y DE en %. Si el error es < 1 % con 200 m, probar 100 m; si supera el
  1,5 %, revisar la sincronía de la cincha (σt) y la cadencia.
- Repetir en curva (radio conocido) para ver cuánto empeora (tramos REDUCIDA) y decidir si `incluir_reducida` vale para algo.

## 6 duovicies. Saturación de la cincha (SAT1) y error típico del peso (PE4), motor 2.0.0-dev63
`saturacion_galope` (7,9 g por eje y 0,1 % por tramo de galope [I]) y `peso.error_tipico` (pares ≤ 2 d, ≥ 6 pares [I])
son INFO sin calibrar. Para calibrarlos con el PROTOTIPO:
- **SAT1:** en 3 trabajos rápidos por caballo (galope ≥ 15 m/s, recta y curva) con la cincha XIAO/BNO085 bien apretada,
  anotar `saturadas_galope_pct` y `peor_tramo_pct`. Si el peor tramo supera el 0,1 % en más de 1 de cada 3 trabajos,
  avisar: la BETA debe ir a ±16 g y el pico vertical del PROTOTIPO no vale a esas velocidades.
- **PE4:** pesar al caballo ≥ 14 mañanas seguidas en ayunas, a la misma hora, antes del pienso y del agua, con la misma
  báscula (anotar `pesos.caballo_momento = MATINAL_AYUNAS` en la ficha del iPad), sin trabajo rápido en las 12 h previas.
  Con el `te_pct` resultante, decidir con el usuario si los cortes de 2 % y 4 % de PE2 pasan a múltiplos del CMD propio.

## 6 tervicies. Tendencia propia de la zancada por tramos (ZT2), motor 2.0.0-dev64
`estado.zancada_tendencia` (TE por defecto 2 % [I], pendientes publicadas 0,359 m por m/s al galope y 0,46 al trote,
|Δv| ≤ 10 %) es INFO sin calibrar. Para calibrarlo con el PROTOTIPO (espalda Heltec + ZED-F9P RTK y cincha XIAO/BNO085):
- **TE propio:** 3 sesiones por caballo en ≤ 7 días con el mismo jinete, la misma pista y franja y el mismo trabajo
  (≥ 4 tramos de 200 m seguidos al galope de trabajo, 13–15 m/s, y ≥ 3 al trote), anotando temperatura, going y peso del
  jinete en la ficha. Con ≥ 2 bloques así, el TE propio sustituye al 2 %.
- **Pendiente propia:** ≥ 8 sesiones del mismo aire con velocidades distintas (DE ≥ 0,5 m/s); comprobar que al trote en
  arena sale cerca de 0,46 m por m/s (la publicada es de cinta rodante).
- **Sensibilidad:** en una sesión, conos o fotocélulas cada 200 m y vídeo ≥ 120 fps para contar zancadas; comprobar que un
  cambio de 10–20 cm de L por tramo se ve en `cambio_cm`.

## 6 quatervicies. Relleno de cortes cortos del GNSS con la cincha (RI1), motor 2.0.0-dev65
`relleno_imu` (cortes ≤ 3 s, |Δv| ≤ 1 m/s y 10 %, a ≤ 1 m/s², ΔL ≤ 5 %, todo [I]) es INFO sin calibrar y no cambia la
distancia. Para calibrarlo con el PROTOTIPO (espalda Heltec + ZED-F9P RTK y cincha XIAO/BNO085, sincronizadas):
- **Cortes provocados sin tocar el hardware:** en sesiones reales con RTK FIX continuo (≥ 3 por caballo, trote y galope de
  trabajo, recta y curva), quitar en el análisis tramos de 1, 2, 3, 4 y 5 s del RTK (copia del `.avr`, nunca el original)
  y comparar `distancia_imu_m` con la distancia RTK real del tramo quitado: error medio y percentil 95 por aire y duración.
  Con eso se fijan `hueco_max_s` y los cortes de Δv y ΔL.
- **Cortes reales:** anotar en la ficha de campo dónde se pierde la señal (árboles, tribuna, playa bajo el acantilado) y
  contar en `huecos` cuántos hay por sesión y su duración; si son frecuentes, decidir con el usuario si la distancia con
  relleno sustituye a la GNSS.

## 6 quinvicies. Perfil aceleración–velocidad (PA1) y su tendencia (PA2), motor 2.0.0-dev66
- **Qué grabar:** espalda RTK (FIX) + cincha; en cada sesión de calibración, 2–3 arrancadas a fondo desde paso o desde
  parado hasta galope de trabajo, en recta, anotadas en la ficha de campo (superficie, going, peso del jinete y, si se
  puede, peso del caballo).
- **Repetibilidad:** repetir la misma sesión 3 veces en ≤ 7 días (bloque RB1) en la misma pista para el TE propio de la
  potencia de la envolvente y de A0; con él se sustituye el 6 % por defecto de PA2.
- **Cortes a revisar:** banda de 0,5 m/s, 2 puntos por banda, ≥ 6 bandas y ≥ 4 m/s de rango (PA1); ±15 % de velocidad
  máxima observada para comparar sesiones (PA2). Comparar la aceleración GNSS suavizada con la de la cincha en los
  arranques.
- **Interpretación:** INFO sin calibrar; una sesión sin arrancadas a fondo da un perfil bajo que no es pérdida de
  capacidad. Nunca cambia el estado del caballo.

## 6 sexvicies. Verheyen combinada en sombra (VC1) e intensidad del calentamiento (WU3B), motor 2.0.0-dev67
- **VC1:** no necesita sesiones especiales; hace falta que todas las sesiones del mes se graben con la espalda RTK (o que
  las que falten se anoten) para que los kilómetros de canter y galope de 30 d sean reales. Para decidir VC2/VC3 hace
  falta la aprobación del usuario y, a ser posible, el texto completo de Verheyen 2006.
- **WU3B:** dos días de la misma semana con el mismo trabajo rápido y el ECG puesto: uno con calentamiento suave (trote,
  ≈ 3–3,5 m/s) y otro con la misma distancia más intenso (canter, ≈ 5–6 m/s), anotados en la ficha. Repetirlo 3 veces.
  Con eso se ve cuánto cambian la V200, τ y THR100 por la intensidad del calentamiento y si el ±20 % debe filtrar.
- **Interpretación:** INFO sin calibrar; nunca cambia el estado del caballo.

## 6 septvicies. Fatiga ósea con la zancada medida por la cincha (ZF1–ZF2, en sombra), motor 2.0.0-dev68
- **Qué se calibra:** el número de ciclos de carga del hueso con la zancada que mide la cincha frente al modelo de Witte
  2006 (bloque `fatiga_osea.zancada_medida` y `estado.cadencia_osea`). El índice oficial no cambia.
- **Validación de la zancada (obligatoria antes de usar el factor):** en ≥ 2 sesiones rápidas (≥ 12,57 m/s) por caballo,
  vídeo lateral ≥ 120 fps de un tramo recto de 200 m con conos; contar a mano las zancadas del tramo y compararlas con las
  de `trabajo_pista.zancadas.lista` en el mismo intervalo (objetivo: error ≤ 1 zancada por 200 m [I]).
- **Factor propio:** ≥ 6 sesiones rápidas por caballo con la cincha bien colocada (misma posición del pogo) en 120 d;
  anotar superficie, going y si el caballo terminó cansado (la frecuencia cae ≈ 5–6 % con fatiga, Takahashi 2021 [E-r]).
- **Cortes a revisar con los datos:** `min_zancadas` 20, `cobertura_min` 0,30, `aviso_pct` 5 % y `dispersion_max_pct` 6
  [I]. Si el factor de un caballo queda estable (DE < 3 puntos) y fuera de ±5 %, decidir con el usuario si corrige el
  índice oficial.

## 6 octovicies. Modelo óseo con reparación (OB1–OB3, en sombra), motor 2.0.0-dev69
- **Qué se calibra:** el equilibrio entre lo acumulado y lo reparado (`estado.modelo_oseo_b`). El índice oficial no cambia.
- **Grabar todas las salidas** con la espalda del PROTOTIPO, también el canter suave, durante ≥ 12 semanas por caballo: un
  día sin grabar cuenta como descanso y baja el índice.
- **Punto de partida:** anotar en la ficha la fecha y la duración del último descanso y cuántas semanas llevaba en
  entrenamiento el primer día grabado; con eso se fijan `fraccion_osea_inicial` e `indice_inicial`.
- **Descansos:** anotar inicio, fin y tipo (box, paddock, paso) de cada descanso ≥ 7 días para comparar con la proyección.
- **Cortes a revisar:** 100 m, 7 d de estímulo, ±10 % y 0,25 [I]. No hay medida directa del daño en campo: solo se valida la
  coherencia (tendencia firme, descansos que reparan) y, si el veterinario hace imagen, se anota aparte sin sacar conclusiones.

## 6 novovicies. Error típico de la recuperación de la FC (RB1-CF) y FC basal en pista (CG1-FB), motor 2.0.0-dev74
- **Qué se calibra:** el TE propio de τ, THR100 y la FC del trote fijo (`estado.cinetica_fc.ultima.metricas[].error_tipico`)
  y si las marcas CF2/RC1/FW1 dentro del ruido deben quitarse por defecto; y la FC basal en pista frente a la de cuadra.
- **Bloques:** ≥ 3 sesiones iguales en ≤ 7 días (misma pista, jinete y trabajo), con la cincha 0.5.0 y ECG puesto,
  temperatura anotada en la ficha, vuelta a la calma del mismo tipo (paso) y **10–15 min de recuperación grabada**.
  Repetir el bloque cada 4–6 semanas.
- **FC basal:** al llegar a la pista, **≥ 2 min parado** con la cincha puesta antes de calentar; el mismo día, anotar en la
  ficha la FC en cuadra (pulso a mano o el ECG 5 min en el box) para medir la diferencia (hoy [NV]).
- **Cortes a revisar:** TE de referencia de τ 13,5 % (personas), umbral de CF2/RC1 25 % y FW1 8 lpm, ventana de 60 s y
  0,5 m/s de parado [I]. Nada de esto cambia el estado del caballo.

## 6 tricies. Saturación de la cincha en la historia (SAT2) y desviación frente a la línea base (EX9), motor 2.0.0-dev75
- **SAT2:** basta con grabar los trabajos rápidos del §6 duovicies con la cincha XIAO/BNO085 bien apretada (≥ 3 por
  caballo con v_max ≥ 15 m/s, recta y curva, anotando la superficie); `estado.saturacion_cincha` hace la cuenta sola.
  Si sale FRECUENTE (`sugerir_16g`), avisar al usuario antes de pedir la PCB de la cincha BETA (±16 g). Con 3 rápidas sin
  saturación, el límite de Wilson aún es 0,56: seguir hasta ≥ 6 rápidas antes de dar el ±8 g por bueno. En árabes,
  comprobar si 15 m/s es «rápido» o hay que bajar `v_rapida_m_s`. Separar recta y curva requiere marcar la curva por tramo.
- **EX9:** al menos 8 semanas por caballo con rápidos propuestos y hechos, apuntando en la ficha si el entrenador revisó
  al caballo cuando el planificador lo pedía y qué encontró, para decidir con el usuario si BAJO_UMBRAL debe quitar o
  acortar el rápido.

## 6 untricies. Simetría de la cincha al trote en la historia (SY1), motor 2.0.0-dev76
- Por caballo, ≥ 5 sesiones con 2 min de trote en recta (ida y vuelta) en la misma pista y superficie en ≤ 3 semanas,
  con la cincha XIAO/BNO085 quitada y vuelta a poner cada día en la misma posición (marca en la cincha): da la dispersión
  propia entre sesiones de ln(A1/A2) y de la asimetría temporal y el efecto de la colocación, para fijar `k` y los suelos.
- Un día, dos tandas con la cincha desplazada a propósito 2–3 cm: si eso solo ya da |z| ≥ 2, subir los suelos.
- Si es posible, un IMU en la cruz (o vídeo a ≥ 120 fps de frente y de lado) en 3 de esas sesiones para comprobar que el
  cambio de la cincha sigue al de la cruz. Anotar siempre la superficie y la valoración del jinete en la ficha.

## 6 duotricies. Cumplimiento del plan (EX10), motor 2.0.0-dev77
- Por caballo, ≥ 8 semanas seguidas con TODAS las salidas grabadas con la espalda RTK (también el trabajo lento), para
  que cada semana tenga ≥ 80 % de sesiones con bloque de carga y EX10 no la marque INCOMPLETA.
- Anotar en la ficha del iPad, por semana, si el entrenador miró la propuesta y por qué cambió un rápido de día (lluvia,
  pista, herraje, carrera, caballo raro): separa «la propuesta no se siguió» de «la propuesta no era realista».
- Con esas semanas: fijar `tolerancia_dias` (±1), `umbral_sigue_pct` (75 %) y `cobertura_min` (80 %), y comprobar si los
  cortes de confianza de EX2 separan las semanas que se siguieron de las que no. Si la cuadra hace de forma estable otro
  número de rápidos, decidir con el usuario si se cambia `rapidos_semana_*`.

## 6 tertricies. Respuesta propia a la carga (FF1), motor 2.0.0-dev78
- Por caballo, ≥ 12 semanas seguidas con la cincha 0.5.0 (ECG) en TODAS las salidas, también el trabajo lento, para que
  FF1 use el TRIMP y no la carga externa.
- Una V200 de referencia cada 5–7 días (misma pista, franja y going, calentamiento fijo de WU1), y al menos una descarga
  de 7–10 días con trabajo suave dentro de esas semanas: sin cambios de carga, forma y fatiga no se separan.
- Con ≥ 20 V200: ajustar τ1 y τ2 propias por rejilla (opción `tau_forma_d`, `tau_fatiga_d`), validar dejando una fuera y
  comprobar si el pico sin carga coincide con la mejor V200 tras la descarga. Solo después decidir con el usuario si la
  tarjeta del iPad deja de decir «sin calibrar» y se lleva a Android y Windows.

## 6 quattuortricies. τ propias y validación cruzada (FF2), motor 2.0.0-dev79
- Las mismas sesiones de §6 tertricies, con ≥ 20 V200 por caballo (unas 20–28 semanas a una V200 por semana, o 12 semanas
  con dos por semana).
- Mirar `respuesta_carga.tau_propias`: anotar estado, τ y su intervalo cada 4 semanas. Las τ son útiles solo si el
  intervalo es estrecho y se repiten entre dos bloques de 8 semanas; si sale EN_BORDE, ampliar la rejilla con la opción.
- Tras la descarga de 7–10 días, comparar la mejor V200 medida con el pico sin carga con τ por defecto y con τ propias
  (`aplicar` = true en un análisis aparte). Solo con `pico_validado` = true en ≥ 2 caballos decidir con el usuario si se
  aplican por defecto y si `mejora_minima_pct` (5 %) se mantiene.

## 6 quinquatricies. Velocidad media máxima por duración y velocidad crítica aparente (VD1–VD2), motor 2.0.0-dev80
- Espalda RTK (Heltec + ZED-F9P) con fix en todo el trabajo; misma pista y superficie (la playa aparte), mismo jinete.
- Bloque de prueba por caballo: en ≤ 14 d, tres trabajos a fondo de duraciones distintas (≈ 30 s, 60–90 s y 150–240 s),
  separados ≥ 72 h (RT1), con calentamiento completo. Repetir el bloque 4–6 semanas después.
- Anotar `velocidad_critica.cs_m_s`, `d_prima_m` y `r2` con solo esos trabajos (prueba) y con toda la ventana de 42 d
  (trabajos normales), para medir cuánto baja la CS aparente con trabajos normales.
- Con los dos bloques: TE propio de la CS y de D′ (Hopkins 2000), y decidir con el usuario el corte de `cambio_pct` (5 %),
  el rango de ajuste (30–240 s) y si la playa necesita su propia ventana.
- **VD3 (motor 2.0.0-dev81):** en cada trabajo de la ventana, anotar en la ficha del iPad la valoración del jinete
  («suave / normal / fuerte / a tope») y guardar el ECG de la cincha (FC de pico); comparar con
  `velocidad_critica.uso_d_prima.sesiones[].clase` para calibrar los cortes de 25/60/90 %. Hacer ≥ 2 trabajos a distancia
  fija (p. ej. 800 y 1200 m) a fondo cronometrados con la espalda RTK y compararlos con `distancias_modeladas` (error en
  segundos). Hasta entonces VD3 es INFO sin calibrar.

## 6 sexatricies. Balance de D′ dentro de la sesión (VD4), motor 2.0.0-dev82
- Requisito: CS y D′ VALIDAS en `estado.velocidad_critica` (bloque de §6 quinquatricies) y que la app las pase al
  análisis (`velocidad_duracion.cs_m_s` y `d_prima_m`).
- Sesión de series por caballo: 3–4 rápidos de 20–40 s por encima del ritmo de la CS con recuperaciones cronometradas
  al paso o trote de 60, 120 y 180 s; espalda RTK con fix, ECG de la cincha y valoración del jinete después de cada rápido.
- Comparar `balance_d_prima.minimo_pct` y el balance antes de cada rápido con la FC de pico del ECG y con la valoración;
  ver si la velocidad del último rápido cae cuando el balance mínimo baja de ~25 %. Con ≥ 3 sesiones, decidir con el
  usuario los cortes de 25/60/90 % y si hace falta un τ propio de recuperación.
- Hasta entonces VD4 es INFO sin calibrar; SUPERADO indica que hay que rehacer la CS/D′, no un caballo agotado.

## 7. Registro

Cada jornada se anota en `docs/REGISTRO_DE_CAMBIOS.md` (o en un informe de sesiones reales) con: fecha, caballos,
versiones de firmware, sesiones válidas y descartadas, y el nivel alcanzado. Hasta entonces todo lo de este protocolo es
**NO VERIFICADO** con caballos reales.
