# 12 · AVO Training Analytics 1.8.0 — análisis de la historia de entrenamientos

Código: `include/avo_eq/training.h`, `src/training/training.cpp`, `src/capi/training_capi.cpp`.
Herramienta: `tools/training/avo_training_cli.cpp`. Pruebas: `tests/test_training.cpp` (13 casos, suite `entreno`).

**Objetivo:** comparar cada entrenamiento con la **historia del mismo caballo**, no con otros caballos.
Es la fase 1: estadística transparente, sin modelo entrenado. Es la base para las fases 2 (valoraciones del
entrenador como etiquetas) y 3 (modelos predictivos).

## Flujo en las aplicaciones
1. Después de cada análisis (`avo_eq_analyse_ex`), llamar a `avo_eq_training_summary(analisis, extra)` y guardar
   el resumen (`avo-training-session`, ~2 KB) junto a la sesión. `extra` aporta la fecha si el análisis no la
   tiene, la valoración del entrenador (RPE 0–10, estado, nota) y la pista.
2. Para ver la historia de un caballo: `avo_eq_training_analyse({"caballo", "sesiones": [{"resumen": …}, …]}, opciones)`.
   También acepta `analisis` completos o rutas (`ruta_resumen`, `ruta_analisis`).

El análisis de una sesión incluye ahora `sesion.inicio_utc`: la primera época GNSS con fecha y hora UTC resueltas,
o `null` si el receptor nunca las tuvo. Si es `null`, la aplicación pasa la fecha en `extra.fecha_utc`.

## 1. Resumen de sesión
Usa los segmentos de `rendimiento` del clasificador de referencia:
- **Tiempo y distancia** por aire: PASO, TROTE y GALOPE. El tiempo en movimiento suma también las transiciones.
- **Velocidad media** por aire, ponderada por duración. Se excluyen los segmentos con GNSS `NO_UTILIZABLE`.
- **Tranco, cadencia, correlación entre ciclos y CV de intervalos:** mediana ponderada por duración de los
  segmentos con calidad suficiente. Solo cuentan si el aire suma al menos `min_segundos_aire` (60 s); si no,
  quedan en `null`.
- **Distancia a alta velocidad** (> 11 m/s): se integra la serie de velocidad si la hay; si no, suma los
  segmentos con velocidad media por encima del umbral.
- **Aceleraciones** de la trayectoria GNSS (`cinematica`): sostenidas, frenadas y picos laterales, sin contar
  las de calidad `BAJA` o `NO_UTILIZABLE`. Son de la antena del jinete, no de la cincha.

## 1 bis. Ficha de campo (TRAINING 1.1.0, motor 2.0.0-dev28)
Campos opcionales de `extra` (y de cada entrada de la historia); el resumen los guarda con la misma forma. Los códigos
se pasan a mayúsculas; un valor no reconocido o fuera de rango se descarta con un aviso en el resumen.

| Clave | Valores |
|---|---|
| `tipo_sesion` | `TRABAJO`, `TRABAJO_REFERENCIA_1000`, `CARRERA`, `TRIAL`, `DESCANSO_ACTIVO` |
| `pista.franja` | `ORILLA_FIRME`, `HUMEDA_PROFUNDA`, `SECA_PROFUNDA`, `TRANSICION` (franja de playa, PL1) |
| `pista.humedad_suelo_pct` | 0–60: humedad volumétrica del suelo (sonda TDR, media de 3–5 lecturas en la franja; PL2, motor 2.0.0-dev39) |
| `pista.lluvia_48h_mm` | 0–500: lluvia de las 48 h anteriores (PL2) |
| `pista.nota_suelo` | `DURO`, `NORMAL`, `BLANDO`, `PROFUNDO` (nota del jinete sobre el suelo; PL2/PL6) |
| `pista.going` | `FIRME`, `BUENO_FIRME`, `BUENO`, `BUENO_BLANDO`, `BLANDO`, `PESADO` (estratos de GO1) |
| `pista.marea` | `{"hora":"HH:MM", "tipo":"BAJAMAR"\|"PLEAMAR"}` (hora local de la marea de referencia) |
| `condiciones` | `temperatura_c` (−30–55), `humedad_pct` (0–100) |
| `pesos` | `jinete_kg` (30–150, con equipo), `caballo_kg` (150–1000), `caballo_momento` (`MATINAL_AYUNAS`, `OTRO`; PE1, motor 2.0.0-dev43: solo `MATINAL_AYUNAS` cuenta para el desvío de peso) |
| `transporte` | `horas` (0–72): horas de transporte de ese día (PE3, motor 2.0.0-dev43) |
| `incidencia` | `tipo` (`NINGUNA`, `TROPIEZO`, `CAIDA`, `ESPANTADA`, `COJERA`, `HERRAJE`, `EQUIPO`, `OTRA`) y `texto` (≤ 500 caracteres) |

Efectos en la historia: CARRERA y TRIAL cuentan como carrera para A4 y P3; con la franja anotada, A7/A8 solo comparan
la misma superficie y franja (PL1); la incidencia COJERA sube a REVISAR, CAIDA a VIGILAR y las demás solo se anotan
como motivo. El resto de campos se guarda para calibrar (going GO1, pesos PE1–PE3, temperatura TC, repetibilidad RB1).

## 2. Carga de entrenamiento
- **Carga externa (`AVO_TRAINING_LOAD_V1`)** = min_paso·1 + min_trote·3 + min_galope·6 + (m a alta velocidad / 100)·1.
  Es una **heurística configurable, sin validar** con datos fisiológicos (no hay pulsómetro). Sirve para comparar
  al caballo consigo mismo, no como medida absoluta.
- **Carga sRPE** (Foster) = RPE × minutos en movimiento. Solo se calcula si el entrenador anota el RPE. Las
  ventanas sRPE solo se dan cuando todas las sesiones de la ventana crónica tienen RPE.
- **Aguda** = suma de 7 días. **Crónica semanal** = suma de 28 días / 4.
- **ACWR** = (aguda / 1 semana) / crónica semanal. Solo se calcula si la historia cubre los 28 días.
  ACWR > 1,5: subida brusca (VIGILAR). ACWR < 0,8: descarga o parada (informativo).
- **Monotonía** (Foster) = media / desviación de la carga diaria de 7 días, con los días sin sesión a 0.
  Mayor que 2: VIGILAR. **Tensión** = aguda × monotonía.
- **Carga descriptiva CG1–CG3 (TRAINING 1.2.0, motor 2.0.0-dev34):** bloque `estado.carga_cg` con TRIMP recalculado
  desde el histograma de FC de cada sesión con una FC de referencia común (FM1), metros de trabajo rápido por bandas de
  Morrice-West, EWMA 7/28 d, cociente, monotonía y strain. Siempre INFO: **no** cambia el estado (a diferencia del ACWR
  de la carga heurística). Detalle, fórmulas y parámetros: ficha 14, §3 quinquies. Por sesión: `sesiones[].carga_cg`.
  **CG1-FB (TRAINING 1.32.0, motor 2.0.0-dev74):** `fc_referencia.fc_basal_pista` = mediana de la FC basal en pista
  (60 s parado, cardio 1.6.0) de ≥ 3 sesiones en 60 d; en sombra salvo `carga_cg.usar_fc_basal_propia` (ficha 15 §7 bis).

## 3. Línea base y desvíos
- Por aire y por métrica, se toma la **mediana y la MAD** de las sesiones anteriores de los últimos 60 días.
  Hacen falta al menos 4 sesiones; con menos, no se juzga.
- z = (valor − mediana) / max(1,4826·MAD, suelo). El suelo es el mayor entre un valor absoluto por métrica y el
  2 % de la mediana; evita alarmas cuando la historia es casi constante.
- |z| ≥ 2: VIGILAR. |z| ≥ 3: REVISAR. Solo suben el nivel los cambios en la dirección mala:
  - tranco y cadencia: en cualquier dirección;
  - correlación entre ciclos: solo si baja;
  - CV de intervalos: solo si sube.
- La **velocidad** es decisión del jinete: su desvío se informa, pero no sube el nivel.

## 4. Tendencias
Pendiente de **Theil-Sen** por semana en las últimas 8 semanas. Se calcula para cada métrica por aire, la carga
externa y la distancia, y hacen falta al menos 5 sesiones en 3 días distintos. Los percentiles 10 y 90 de las
pendientes por pares dan un intervalo aproximado:
- SUBE si p10 > 0;
- BAJA si p90 < 0;
- ESTABLE en otro caso.

## 5. Estado
`NORMAL | VIGILAR | REVISAR`, siempre con los motivos. Sube el nivel:
- la carga (ACWR o monotonía);
- los desvíos de la última sesión, si fue en los últimos 7 días;
- la valoración del entrenador: COJERA, COJO o DOLOR → REVISAR; CANSADO, RARO o MAL → VIGILAR.

Es **orientativo, no es un diagnóstico veterinario**, y no usa términos clínicos.

## 5 bis. Carreras previstas, A4 y base del planificador (TRAINING 1.1.0)
- Opción `carreras_previstas`: lista de fechas `AAAA-MM-DD` del caballo (en el iPad, Cuadra › Carreras previstas).
- **A4_CARGA_BAJA_PRECARRERA** (ficha 14): menos de 2 días con sesión rápida en los 28 d previos a la carrera →
  AVISO informativo en `base_cientifica.reglas` y comprobación en `base_cientifica.carreras[]`.
- `estado.planificador`: `dias_rapidos_7d`, `dias_desde_rapido`, `dias_entre_ultimos_rapidos`, `dias_desde_carrera`,
  `proxima_carrera` (`fecha`, `dias_hasta`, `dias_rapidos_28d`, `faltan_para_minimo`) y `pautas[]` (`regla`, `texto`,
  `evidencia`) con P1, RT1, A4 y P3. Nunca sube el estado; no es un plan automático.

## 5 ter. Planificador semanal, capa 2: la semana siguiente (TRAINING 1.3.0, motor 2.0.0-dev35)

**TRAINING 1.4.0 (motor 2.0.0-dev37, 25/11/2026, petición del usuario): semana natural de lunes a domingo.** Por defecto
(`planificador.semana_calendario`: true) la ventana es la semana natural que contiene la fecha de referencia (hoy en las
apps). Los días ya pasados salen con `realizado: true` y lo hecho según las sesiones: RAPIDO si ese día hubo ≥ el mínimo de
galope rápido de la sesión, CARRERA si fue carrera o trial, LENTO si hubo entrenamiento sin rápido y LIBRE «sin
entrenamiento registrado». Se planifica desde hoy (o desde mañana si hoy ya hay sesión) hasta el domingo: los rápidos que
faltan son el objetivo de la pauta menos los ya hechos (`rapidos_hechos`), con las mismas separaciones (que cuentan los
rápidos hechos) y el día libre (los días pasados sin entrenamiento cuentan). Si el domingo ya está entrenado, se
planifica la semana siguiente entera. Con `semana_calendario`: false, los 7 días siguientes como en 1.3.0.
`estado.planificador.semana_siguiente` propone los 7 días siguientes a la fecha de referencia. **Sin calibrar:** nunca
cambia el estado del caballo, no es una predicción de lesiones y el entrenador decide (`validado: false`). Código:
`src/training/planner.cpp`.

**Fase** (por orden): `REINCORPORACION_LENTA` si hace > 60 d (`base_cientifica.dias_descanso_vuelta`) del último rápido
(P4): 0 rápidos hasta llevar 28 d de trabajo lento en el bloque actual y después 1 rápido; `REINCORPORACION_RAPIDO`
durante los 21 d siguientes al primer rápido tras > 60 d sin él (P7): 1 rápido por semana (≥ 7 d entre rápidos);
`POTRO_2_ANOS` con edad de carreras 2 (DM1); `NORMAL` en otro caso. Con A1/A2/A3/A5 en LIMITAR, 1 rápido como mucho.
Edad = año de referencia − año de nacimiento (convenio del 1 de enero) o la opción `edad_anos`.

**Colocación** (determinista): carreras previstas → `CARRERA`; rápidos lo antes posible con ≥ 3 días desde el rápido o
la carrera anterior (RT1/P2), sin rápido en los 3 días previos ni en los 5 siguientes a una carrera; el día siguiente a
un rápido `SUAVE` (RT2) y el siguiente a una carrera `LIBRE`; un día `LIBRE` por semana (P2: el último día lento que no
precede a un rápido); el resto `LENTO`. Si no caben todos los rápidos, pauta P2.

**Distancias:** `rapido_ref_m` = mediana de metros rápidos (> 14 m/s en PSI, escalados en árabes) por día rápido en
60 d; tope `rapido_max_m` = 75 % de la mediana anterior en la vuelta (P4/P7 [I]) y 400 m en potros antes de 12 semanas de
preparación (DM1 [E/I]).

**Pautas (solo texto):** P5 media diaria de 60 d > P75 propio de esa media (≥ 180 d de historia) y también en los días
60–31 (no penaliza el último mes); P6 ≥ 183 d sin un hueco de ≥ 40 d sin sesiones; DM2 canter o rápido de 7/14/30 d
> 1,5 × media acumulada del bloque (≥ 28 d antes de la ventana; la de 30 d se omite si ya salta A3); DM3 canter del último
día rápido > mediana de los días lentos de 30 d; DM4 salto a ≥ 700 m sin haber pasado de 700 antes de 12 semanas;
aviso [I-raza] en árabes y aviso sin edad.

| Parámetro (`planificador.*`) | Defecto | Etiqueta |
|---|---|---|
| `rapidos_semana_maduro` / `rapidos_semana_2anos` | 2 / 2 | [E] práctica 2,0 y 1,7 (Morrice-West 2020); objetivo [I] |
| `dias_min_entre_rapidos` | 3 | [I] (sin evidencia directa; glucógeno 48–72 h [E-r]) |
| `dias_libres` | 1 | [E] práctica |
| `dias_sin_rapido_precarrera` / `dias_sin_rapido_poscarrera` | 3 / 5 | [I] |
| `p4_dias_lentos` / `p4_dias_hueco_bloque` | 28 / 14 | [E] 4,0 semanas (Morrice-West 2020) / [I] |
| `p7_dias_ventana` / `p7_fraccion_distancia` | 21 / 0,75 | [E-r] Carrier 1998 / [I] |
| `p5_dias` / `p5_percentil` / `p5_min_historia_dias` | 60 / 75 / 180 | [E-r] Estberg 1998 / [I] |
| `p6_descanso_min_dias` / `p6_intervalo_dias` | 40 / 183 | [E] 1,9–2,1 descansos de 6,3–6,6 sem / [I] |
| `dm1_rapido_max_m` | 400 | [E] Oliveira 2006 (n = 42) / [I] |
| `dm2_ratio`, `dm2_min_rapido_m`, `dm2_min_canter_m`, `dm2_min_historia_dias` | 1,5 / 200 / 2000 / 28 | [I] |
| `dm4_semanas` / `dm4_desde_m` / `dm4_hasta_m` | 12 / 500 / 700 | [E] Oliveira 2006 / [I] |
| `dias_horizonte` | 7 | — |
Opciones en la raíz: `fecha_nacimiento` (AAAA-MM-DD) y `edad_anos`; `planificador: false` lo desactiva.

**Ejemplo (prueba `planner_week_mature`):** maduro con rápido de 600 m cada 4 días y referencia el día de un rápido →
`SUAVE, LENTO, RAPIDO, SUAVE, LENTO, RAPIDO, LIBRE` (rápidos a +3 y +6 d). Potro de 2 años con carrera a +6 d → `SUAVE,
LENTO, LENTO, LENTO, LENTO, CARRERA, LIBRE` y pauta P2 (no cabe ningún rápido). Vuelta tras 82 d sin rápido con 10 d de
lento → semana sin rápidos y tope de 450 m (75 % de 600).

## 5 ter bis. Planificador, capa 3: explicación y confianza (TRAINING 1.22.0, motor 2.0.0-dev59)

`src/training/plan_explain.cpp`, llamado al final de la capa 2. **No cambia la propuesta ni el estado** (prueba
`plan_explain.mature_week_explained`); todo INFO sin calibrar; no predice lesiones.

- **Por día** (solo días propuestos): `evidencia` (etiqueta de cada regla: P1 «E (práctica) / I (objetivo)», P2 «E (día
  libre) / I (separación)», RT1 «E-r / I», RT2 «I», P4 «E», P7 «E-r / I», DM1 «E / I», P3 «E / I»), `por_que` con los
  números («rápido 1 de 2 de la pauta (P1, fase NORMAL); 3 días desde el último rápido o carrera, mínimo 3 (RT1)…») y
  `dias_desde_esfuerzo`.
- **EX2, confianza** [I]: semanas con datos = semanas (de las 8 últimas) con alguna sesión con bloque de carga GNSS;
  cobertura = sesiones de 28 d con bloque / sesiones de 28 d. ALTA si semanas ≥ 6 y cobertura ≥ 0,8; MEDIA si ≥ 3 y
  ≥ 0,5; si no BAJA. Sin edad (`EDAD`) o árabe (`RAZA_EXTRAPOLADA`) → como mucho MEDIA. Tope `tope` = MEDIA mientras no
  esté calibrado (`SIN_CALIBRAR`). Sale `confianza_datos` (antes de topes), `confianza` y `limitada_por`.
- **EX1, proyección de A1/A2** [E-r umbrales / I proyección]: ventana de 30 d que acaba el último día de la semana.
  Realizado = Σ canter y galope rápido con bloque de carga hasta la referencia; propuesto = rápidos × (tope o mediana
  propia de 60 d) y canter = días RAPIDO × mediana del canter de los días rápidos de 30 d + días LENTO × mediana del de
  los días lentos (SUAVE, LIBRE: 0; la distancia de las carreras previstas no entra, `carreras_sin_distancia`).
  SUPERA > umbral (44 / 6 km), CERCA ≥ aviso (40 km en A1; 90 % de 6 km en A2), si no DENTRO; SIN_DATOS sin referencias.
  CERCA y SUPERA añaden la pauta `PLANIFICADOR_EX1`.
- **EX3, V200** [I]: última V200 de 30 d frente a la mediana de las del mismo método en los 60 d anteriores (≥ 3).
  SUBE si el cambio > TE de V200 (3 %, VT1): pauta `PLANIFICADOR_EX3` («no autoriza por sí sola subir la carga de alta
  velocidad»; el corazón se adapta en semanas, el hueso y el tendón en meses). `autoriza_subir_carga` siempre false.
- **EX4–EX6, proyección de 60 d** (TRAINING 1.30.0, KB 1.59.0, motor 2.0.0-dev72) [umbrales E/E-r de las reglas
  vigentes / I proyección]: lista `proyeccion_60d`, con `hasta` = último día de la semana y galope propuesto = días RAPIDO
  × (tope o mediana propia de 60 d) + carreras con distancia.
  | Regla | Valor | Estados | Umbral |
  |---|---|---|---|
  | `A3_RAMPA` (EX4) | (hecho + propuesto en `hasta−29…hasta`) / hecho en `hasta−59…hasta−30`; `margen_m` = 1,4·anterior − hecho (≥ 0) | SUPERA > 1,4; CERCA ≥ 0,9·1,4; DENTRO (también sin galope anterior o < 1000 m, con motivo); SIN_DATOS con < 60 d de historia o distancia propuesta desconocida | Estberg 1996 [E]; ventanas y 90 % [I] |
  | `PLANIFICADOR_P5` (EX5) | media diaria de 60 d con lo propuesto frente al P75 propio; `media_fuera_ultimo_mes_m_dia`; `margen_m` = P75·60 − hecho | SUPERA si media > P75 y fuera del último mes > P75; CERCA si solo el último mes o ≥ 0,9·P75; SIN_DATOS sin P75 (< 180 d) | Estberg 1998 [E-r]; Hitchens 2018 [E]; P75 propio [I] |
  | `A6C_COCIENTE_GALOPE` (EX6) | al último rápido propuesto L: g60/g90 + 1 con días de galope reales (≥ 100 m) y propuestos | SUPERA ≤ 1,6; CERCA ≤ 1,6 + `a6c_margen_cerca` (0,05); SIN_DATOS sin rápidos propuestos o < 90 d | Choi & Parkin 2025 [E]; margen [I] |
  | `A5A6_VUELTA` (EX6) | días entre el último galope real (o la primera sesión con carga) y el primer rápido propuesto | SUPERA ≥ 90 (A6); CERCA ≥ 60 (A5); DENTRO | Carrier 1998 [E]; Choi & Parkin 2025 [E] |
  Pautas `PLANIFICADOR_EX4` (A3 SUPERA, con los metros que caben), `PLANIFICADOR_EX5` (P5 SUPERA) y `PLANIFICADOR_EX6`
  (A6C SUPERA; A5/A6 CERCA o SUPERA, con ecografía de los flexores antes si ≥ 90 d). Informativo, nunca cambia la
  propuesta ni el estado.
- **EX7, carreras previstas con distancia** [E-r / I]: `carreras_previstas` admite `"AAAA-MM-DD"` o
  `{"fecha":"AAAA-MM-DD","distancia_m":1600}` (400–7000 m). La distancia × `carrera_fraccion_galope` (1,0 [I]; Estberg
  1996 sumaba carreras y trabajos oficiales [E-r]) entra como galope en EX1, EX4 y EX5 (`carreras_con_distancia`,
  `carreras_galope_m`); sin distancia, `carreras_sin_distancia` true y A3/P5 salen SIN_DATOS.
- **EX8, horizonte de varias semanas** (TRAINING 1.31.0, KB 1.60.0, motor 2.0.0-dev73) [umbrales E/E-r de las reglas
  vigentes / I supuesto, horizonte y CERCA de A6B]: objeto `proyeccion_semanas`. **Supuesto:** las semanas 2…N
  (`horizonte_semanas`, 4 por defecto) repiten día a día la semana tipo: los días ya hechos con su carga real (galope,
  canter) y los propuestos como en EX1 (RAPIDO = tope o mediana propia de 60 d de galope + canter mediano de los días
  rápidos de 30 d; LENTO = canter mediano de los días lentos; SUAVE y LIBRE = 0). Una CARRERA de la semana propuesta
  suma su distancia × fracción en la semana 1 y no se repite (en las semanas siguientes cuenta como LENTO); las
  carreras previstas que caen en las semanas 2…N suman su distancia (sin distancia: 0 y `carreras_sin_distancia`).
  Para cada semana k (`hasta` = último día de la semana k):
  | Regla | Valor | Estados |
  |---|---|---|
  | `A1_CANTER_30D` | canter de `hasta−29…hasta` (m) | SUPERA > 44 000; CERCA ≥ 40 000; DENTRO |
  | `A2_GALOPE_30D` | galope rápido de 30 d (m) | SUPERA > 6000; CERCA ≥ 0,9·6000 |
  | `A3_RAMPA` | 30 d / 30 d anteriores | SUPERA > 1,4; CERCA ≥ 1,26; DENTRO sin galope anterior o < 1000 m; SIN_DATOS con < 60 d de historia |
  | `PLANIFICADOR_P5` | media diaria de 60 d | SUPERA > P75 propio y también fuera del último mes; CERCA solo por el último mes o ≥ 0,9·P75; SIN_DATOS sin P75 |
  | `A6B_POCO_GALOPE_60D` | días de galope (≥ 100 m) en 60 d (bajo es peor) | SUPERA ≤ 2; CERCA ≤ 2 + `horizonte_a6b_cerca_dias` (1); SIN_DATOS con < 60 d o sin trabajo |
  | `A6C_COCIENTE_GALOPE` | g60/g90 + 1 al último día de galope ≤ `hasta` | SUPERA ≤ 1,6; CERCA ≤ 1,65; DENTRO si el último galope tiene > 30 d (A6C no vigente) |
  Salen `semana_tipo` {`dias_rapido`, `galope_m`, `canter_m`}, `semanas[]` {`semana`, `desde`, `hasta`, `galope_m`,
  `canter_m`, `reglas[]` {`regla`, `valor`, `umbral`, `cerca`, `unidad`, `estado`, `motivo`}}, `primera_semana[]`
  {`regla`, `cerca`, `supera`, `supera_hasta`}, `estado` (el peor) y `texto`. Pauta `PLANIFICADOR_EX8` si alguna regla
  llega a SUPERA en la semana 2 o después (la semana 1 ya la cuentan EX1 y EX4–EX6) o si A6B llega a SUPERA. Sin carga
  GNSS, sin distancia rápida propia o con `horizonte_semanas: 0`: `disponible` false con `motivo` (con 0, `null`).
  Informativo, nunca cambia la propuesta ni el estado; no predice lesiones.
- **EX9, desviación frente a la línea base de A7/A8** (TRAINING 1.33.0, KB 1.62.0, motor 2.0.0-dev75) [umbrales E de
  A7/A8 / I antigüedad, comparables y texto]: objeto `desviacion_linea_base`. Última sesión con datos de pista de
  ≤ `desviacion_dias` (14 d) antes de la referencia; para la zancada a la 1.ª y 2.ª velocidad de referencia (A7) y la v de
  los últimos 600 m (A8): las mismas comparables que A7/A8 (superficie, franja, going, pendiente, jinete y peso) y la
  mediana de hasta 12 sesiones anteriores a las 3 últimas (`kb_drift_down`). **cambio = última − línea base**. Estados:
  SIN_LINEA_BASE (< 5 comparables); ALERTA_ACTIVA si A7/A8 ya saltan (2 de las 3 últimas por debajo del umbral o CUSUM);
  BAJO_UMBRAL si cambio ≤ −umbral (0,10 m Wong 2023 [E]; 0,20 m/s Schrurs 2024 [E]); POR_ENCIMA si cambio ≥ +umbral;
  si no, DENTRO. El porqué de cada rápido propuesto añade «última sesión (fecha): zancada a la 1.ª v de referencia −0.15 m
  frente a su línea base (A7, umbral 0.10; por debajo del umbral)…» y, con BAJO_UMBRAL o ALERTA_ACTIVA, «revisar al
  caballo antes de este rápido (A7/A8)» y la pauta `PLANIFICADOR_EX9`. Salen `estado` (DISPONIBLE | SIN_DATOS |
  DESACTIVADO), `motivo`, `sesion`, `fecha`, `metricas[]` {`regla`, `metrica`, `unidad`, `ultima`, `linea_base`,
  `n_linea_base`, `cambio`, `umbral`, `bajo_umbral_3_ultimas`, `estado`}, `texto`, `dias_max`, `etiqueta`, `validado`
  false. Informativo: no cambia la propuesta ni el estado.
  **Ejemplo (prueba `plan_ex9.below_threshold_in_fast_day_text`):** zancada 6,50 m en todas las sesiones y 6,35 m en la
  última → cambio −0,15 m ≤ −0,10 → BAJO_UMBRAL (solo 1 de 3 por debajo: A7 no salta); últimos 600 m 16,10 frente a
  16,00 → +0,10 < 0,20 → DENTRO. Con las 3 últimas a 6,35 m → ALERTA_ACTIVA.
- **EX10, cumplimiento del plan (propuesto frente a hecho)** (TRAINING 1.35.0, KB 1.64.0, motor 2.0.0-dev77) [todo I;
  contexto I-especie]: objeto `semana_siguiente.cumplimiento` (fuera de `explicacion`; se calcula aunque la capa 3 esté
  apagada). Para cada una de las `semanas` (8) semanas naturales ya cerradas antes de la semana de la referencia se
  **rehace la propuesta que se habría dado el domingo anterior** (historia hasta ese día, los 7 días siguientes, mismas
  pautas P1–P7, RT1–RT3 y DM1–DM4) y se compara con lo realizado (tipo de cada día: CARRERA, RAPIDO con ≥ 100 m de
  galope rápido, LENTO, LIBRE). Por semana:
  - **coincidentes**: cada rápido propuesto se empareja con el rápido hecho más cercano a ±`tolerancia_dias` (1) sin
    repetir; `mismo_dia` los que caen el mismo día;
  - **cumplimiento_pct = 100 · coincidentes / máx(propuestos, hechos)** (100 si los dos son 0);
  - **sobre el tope**: rápidos hechos con más metros que `rapido_max_m` propuesto (DM1 o P4/P7) × (1 + 10 %);
  - **separaciones cortas**: rápidos hechos a menos días del anterior (también de la semana previa) que la pauta de
    esa semana (3, o 7 en reincorporación);
  - estado **SIGUE** (≥ 75 %, sin topes ni separaciones cortas), **DIFIERE**, **INCOMPLETA** (< 80 % de las sesiones con
    bloque de carga GNSS: no se sabe qué rápidos hubo), **SIN_SESIONES** (descanso o sin grabar) o **SIN_PLAN** (sin
    historia antes de la semana; las anteriores no se miran).
  Global con las semanas SIGUE/DIFIERE: SIN_DATOS (0), POCAS_SEMANAS (< 4), **SIGUE** si ≥ 75 % de ellas siguen, si no
  **DIFIERE**; `practica` MAS_RAPIDOS / MENOS_RAPIDOS si la mediana de rápidos hechos por semana difiere ≥ 1 de la
  mediana del objetivo, si no COMO_LA_PAUTA. Con DIFIERE o práctica distinta, pauta `PLANIFICADOR_EX10` (si es la rutina
  de la cuadra, ajustar `rapidos_semana_*`). `semanas_para_calibrar` = 8 − evaluadas (lo que pide EX2). Informativo y
  sin calibrar: no cambia la propuesta ni el estado, no juzga al entrenador y no predice lesiones.
  Campos: `regla` EX10, `estado`, `texto`, `semanas_pedidas`, `semanas_evaluadas`, `semanas_sigue`,
  `semanas_para_calibrar`, `cumplimiento_medio_pct`, `rapidos_propuestos`, `rapidos_hechos`, `rapidos_coinciden`,
  `rapidos_extra`, `rapidos_omitidos`, `rapidos_sobre_tope`, `separaciones_cortas`, `rapidos_semana_hechos_mediana`,
  `rapidos_semana_objetivo_mediana`, `practica`, `semanas[]` (de la más reciente a la más antigua: `desde`, `hasta`,
  `estado`, `motivo`, `fase`, `rapidos_objetivo`, `rapidos_propuestos`, `rapidos_hechos`, `rapidos_coinciden`,
  `mismo_dia`, `carreras_previstas`, `carreras_hechas`, `libres_propuestos`, `libres_hechos`, `sesiones`,
  `sesiones_con_carga`, `cobertura_carga`, `rapido_max_m`, `rapido_hecho_m`, `rapidos_sobre_tope`,
  `separaciones_cortas`, `separacion_pauta_dias`, `separacion_min_hecha_dias`, `cumplimiento_pct`, `propuesta[7]`,
  `hecho[7]`), `parametros` con etiquetas, `validado` false, `nota`.
  | Parámetro (`planificador.cumplimiento`) | Defecto | Rango | Etiqueta |
  |---|---|---|---|
  | `semanas` (0 apaga) | 8 | 0–26 | I (las 8 semanas de EX2) |
  | `tolerancia_dias` | 1 | 0–3 | I |
  | `tolerancia_tope_pct` | 10 | 0–100 | I |
  | `umbral_sigue_pct` | 75 | 0–100 | I |
  | `cobertura_min` | 0,8 | 0–1 | I |
  | `semanas_min` | 4 | 1–26 | I |
  | `fraccion_semanas_sigue` | 0,75 | 0–1 | I |
  | `diferencia_objetivo` | 1 | 0,5–4 | I |
  Contexto: en otras especies lo planificado y lo realizado no siempre coinciden (Brink 2014 [E-r], Inoue 2022 [E];
  ambos I-especie, sin ningún umbral); en PSI y árabes no hay estudios [NV].
  **Ejemplo (prueba `plan_ex10.more_fast_days_than_plan`):** rápidos de 300 m lunes, miércoles y viernes. El domingo
  anterior el último rápido fue el viernes (W−3) → propuesta lunes W y jueves W+3. Hechos W, W+2, W+4: W↔W (mismo día),
  W+3↔W+2 (a 1 día) → 2 coincidentes de 3, 66,7 % < 75 %; separaciones 3, 2 y 2 días → 2 cortas → DIFIERE. Las 5
  semanas igual → global DIFIERE, mediana 3 hechos frente a 2 → MAS_RAPIDOS y pauta EX10. Con martes y viernes
  (`plan_ex10.follows_plan`): propuesta W y W+3, hechos W+1 y W+4 → 2 de 2 a 1 día, 100 %, separaciones 4 y 3 → SIGUE.
- **Opción** `planificador.explicacion`: `false` o `{semanas, semanas_alta, semanas_media, cobertura_alta,
  cobertura_media, tope (ALTA|MEDIA|BAJA), cerca_fraccion, v200_dias, proyeccion_60d (bool), a6c_margen_cerca (0–0,4),
  carrera_fraccion_galope (0,5–1), horizonte_semanas (0–12), horizonte_a6b_cerca_dias (0–10), desviacion_dias (0–60; 0 apaga EX9)}`.

**Ejemplo (prueba `plan_explain.projection_near_and_over`):** maduro con 700 m rápidos cada 4 días y 1000 m de canter
diarios, referencia día 40 → galope de 30 d: 6 × 700 = 4200 hechos + 2 × 700 propuestos = 5600 m ≥ 5400 → CERCA;
canter 23 000 + 4 000 = 27 000 m → DENTRO; 6 de 8 semanas con datos y cobertura 1,0 → datos ALTA, confianza MEDIA
(sin edad, o `SIN_CALIBRAR` con edad). Con 1100 m: A2 ya limita, un solo rápido → 6600 + 1100 = 7700 m → SUPERA.

**Ejemplo EX4–EX6 (prueba `plan_projection.ramp_p5_ratio_return`):** rápido cada 4 días, 500 m hasta el día 66 y 800 m
después; referencia día 89 y rápidos propuestos de 800 m los días 91 y 94. A3: (6 × 800 + 1600) / (7 × 500) = 6400 /
3500 = 1,83 > 1,4 → SUPERA, caben 1,4 × 3500 − 4800 = 100 m. P5 con P75 60 m/día: 9900 / 60 = 165 m/día y 116,7 fuera
del último mes → SUPERA (con P75 150: CERCA). A6C al día 94: 16/23 + 1 = 1,70 → DENTRO. A5/A6: 3 días → DENTRO.

**Ejemplo EX8 (prueba `plan_horizon.repeated_week`):** rápido de 500 m cada 4 días (días 0–88) y 1000 m de canter
diarios; referencia día 89 y semana tipo con dos rápidos de 800 m (91 y 94). Galope de 30 d por semana: 4600, 5200,
5800 (CERCA) y 6900 m (> 6000: A2 SUPERA en la semana 4). A3: 4600/3500 = 1,31 y 5200/4000 = 1,30 (CERCA), 5800/4000 =
1,45 (SUPERA en la semana 3). P5 con P75 120 m/día: semana 1 135 m/día pero 116,7 fuera del último mes (CERCA); semana 2
9200/60 = 153,3 y 133,3 fuera del último mes (SUPERA). A1 30 000 m, A6B 15 días y A6C 1,70–1,67 → DENTRO. Texto:
«… saltaría A2 en la semana 4 …; A3 en la semana 3 …; P5 en la semana 2 …; sin saltar: A1, A6B, A6C».

## 5 quater. Playa por franjas: línea base PL2–PL6 (TRAINING 1.5.0, motor 2.0.0-dev39)
`estado.playa` resume las sesiones de playa con franja por franja (mediana y MAD de zancada y frecuencia a la 1.ª
velocidad de referencia, últimos 600 m, V200, impactos por km y humedad del suelo), el efecto de cada franja sobre la
zancada a una velocidad común (PL3), los impactos de la última sesión relativos a su franja (PL4) y marcas INFO de
suelo (PL2/PL6). La V200 de A9 solo se compara dentro de la misma franja (PL5). Fórmulas, parámetros, etiquetas y
ejemplo: ficha 14, §3 septies. Sin calibrar; no cambia el estado.
TRAINING 1.29.0 (motor 2.0.0-dev71): PL3B usa la velocidad de cada zancada de galope de la cincha para la pendiente de
PL3 (intra-sesión) y PL4B compara el pico vertical de la cincha (g) a una velocidad común entre franjas y la última
sesión con su franja (`estado.playa.pl4b`, marca INFO `PL4B_PICO_VERTICAL_FRANJA`). Ficha 14, §3 septies B.

## 5 quinquies. Cinética de la FC en la historia (TRAINING 1.6.0, motor 2.0.0-dev40)
`estado.cinetica_fc` (`src/training/hr_kinetics.cpp`): τ de recuperación (CF2), THR100 (RC1) y FC del tramo fijo del
calentamiento (FW1) de la última sesión con ECG frente a la mediana de ≥ 3 comparables anteriores (misma superficie y
franja; τ y THR100 con la misma vuelta a la calma y calentamiento ±20 %, WU3; FW1 a la misma velocidad ±0,3 m/s).
Marcas INFO con +25 % (τ, THR100) o +8 lpm (FW1), **sin calibrar**, nunca suben el estado. WU3 filtra también A9.
**Training 1.26.0 (motor 2.0.0-dev67): WU3B**, intensidad del calentamiento (velocidad media ±20 % [I] frente a la mediana
de las comparables) en `ultima.calentamiento_intensidad`, marca INFO y recuento de comparables con intensidad distinta;
filtro opcional (`filtrar_intensidad_calentamiento`).
Opción `cinetica_fc`. Detalle en la ficha 15, §7 ter.

## 5 sexies. Comparables por condiciones: temperatura, calor, peso y going (TRAINING 1.7.0, motor 2.0.0-dev41)
`src/training/conditions.cpp`. Solo **filtra** las sesiones con las que se compara cada métrica; no corrige valores
(TC5 y PC4: el coeficiente propio se **estima e informa** desde el motor 2.0.0-dev57, §5 sexdecies, pero no se aplica). Si a una de las dos sesiones le falta el dato, la
comparación se mantiene (análisis anteriores). Todo **sin calibrar**: marcas INFO, nunca sube el estado.

| Regla | Qué hace | Defecto (opción) | Etiqueta |
|---|---|---|---|
| TC1 | WBGT medido (`condiciones.wbgt_c` de la ficha) o estimado: WBGT = 0,567·T + 0,393·e + 3,94, e = HR/100 · 6,105 · exp(17,27·T/(237,7+T)) hPa (Bureau of Meteorology; supone sol y brisa, tiende a sobrestimar) | `wbgt_estimado` true | E-r / I |
| TC2 | A9 (V200/VHRmax) y cinética de la FC (CF2, RC1, FW1) solo con \|ΔT\| ≤ 5 °C | `temperatura_dif_c` 5 | I |
| TC3 | «Calor» si WBGT ≥ 28 °C, o T ≥ 30 °C con HR ≥ 70 % (sin HR, T ≥ 30 °C). A9 no juzga esa sesión (marca `A9_NO_COMPARABLE_CALOR`, INFO) y las sesiones con calor solo se comparan entre sí | `wbgt_calor_c` 28, `calor_temperatura_c` 30, `calor_humedad_pct` 70 | E-r / I |
| TC4 | Día del periodo de calor (se corta con 14 d sin sesiones con calor); los 10 primeros = transición de aclimatación (INFO) | `dias_aclimatacion` 10, `dias_corte_calor` 14 | E-r / I |
| PC2 | A7 y A8 solo con \|Δpeso del jinete con equipo\| ≤ 3 kg; mismo jinete si tiene ≥ `drift_min_baseline` + 3 = 8 comparables | `peso_dif_kg` 3, `mismo_jinete` true | I |
| PC3 | Peso del jinete / peso del caballo > 13 %: INFO (no es un umbral de riesgo) | `peso_cargado_info_pct` 13 | E / I |
| GO1 | Mismo estrato de going: FIRME (firme, bueno-firme), BUENO, BLANDO (bueno-blando, blando), PESADO; en A7, A8, A9 y la cinética de la FC | `estrato_going` true | I |

**Ejemplo (calculado a mano y en `tests/test_conditions.cpp`).** T = 30 °C y HR = 50 %: e = 0,5 · 6,105 ·
exp(17,27·30/267,7) = 21,14 hPa y WBGT = 17,01 + 8,31 + 3,94 = **29,3 °C ≥ 28 → calor**. Con 25 °C y 60 %, WBGT ≈ 25,6 °C:
sin calor. Ocho sesiones a 12 °C con V200 ≈ 15 m/s y tres a 24 °C con 13,8 m/s: A9 no ve pérdida de forma (las de 24 °C
no tienen comparables a ±5 °C); sin temperatura anotada, sí. 62 kg de jinete sobre 450 kg = 13,8 % → marca PC3.

Salida: `estado.condiciones` (ver `docs/FORMATO_RESULTADOS.md`) con la última sesión, sus condiciones, el recuento de
comparables por regla (A9, A7, A8, CF2: `sesiones_base`, `sesiones_comparables` —incluye la propia sesión— y
`excluidas` por temperatura, calor, going, peso u otro jinete), marcas TC3/TC4/PC3 y notas de lo que falta anotar; y
`sesiones[].condiciones` (`wbgt_c`, `wbgt_origen`, `calor`, `estrato_going`, `peso_cargado_pct`). Opción
`condiciones` (true/false u objeto). Evidencia: estudio `knowledge/estudios/2026-11-28_motor_condiciones_tc_pc_go1.md`.

## 5 septies. Peso corporal PE1–PE3 y coincidencia SO1 (TRAINING 1.8.0, motor 2.0.0-dev43)
`src/training/body_weight.cpp`. Serie de pesajes del caballo con dos orígenes: la opción **`pesajes`** (lista
`{"fecha":"AAAA-MM-DD","kg":480,"hora_utc":"HH:MM"?,"momento":"MATINAL_AYUNAS"|"OTRO"?}`, por defecto matinal en
ayunas) y `pesos.caballo_kg` de la ficha de cada sesión (solo cuenta si `pesos.caballo_momento` = `MATINAL_AYUNAS`).
Si hay los dos el mismo día, manda el de `pesajes`. Transportes: opción **`transportes`**
(`[{"fecha":"AAAA-MM-DD","horas":6}]`) y `transporte.horas` de la ficha. Todo **sin calibrar**: el grado de peso es
informativo y **nunca cambia el estado del caballo**; no es un diagnóstico.

| Regla | Qué hace | Defecto (opción `peso_corporal`) | Etiqueta |
|---|---|---|---|
| PE1 | Solo pesajes matinales en ayunas; fuera los que quedan < 12 h después de un trabajo rápido (galope ≥ `gallop_session_min_m`) o una carrera/trial. Sin hora: pesaje a las 06:00 UTC y sesión a las 12:00 UTC | `horas_min_tras_rapido` 12 | E-r / I-raza / I |
| PE2 | Desvío = (kg − mediana de los pesajes válidos de los 7 d anteriores, ≥ 3) / mediana × 100. Persistente si ≥ 3 mañanas seguidas (separadas ≤ 3 d) en la misma dirección con \|desvío\| ≥ 2 %: grado AVISO; ALTO si las tres ≥ 4 %. Menos mañanas: marca INFO | `dias_referencia` 7, `min_pesajes_referencia` 3, `aviso_pct` 2, `alto_pct` 4, `mananas_persistencia` 3, `max_dias_entre_pesajes` 3 | I |
| PE3 | Los pesajes de los 3 días siguientes a un transporte no cuentan; pérdida esperada = horas × 0,5 % (y en kg sobre la mediana) frente a la observada en el primer pesaje | `dias_gracia_transporte` 3, `perdida_transporte_pct_h` 0,5 | E / I |
| SO1 | A9 (pérdida de forma) activa + bajada de peso persistente (PE2, o SO3 en potros desde 2.0.0-dev52) = «dos señales coincidentes» (marca AVISO informativa, `coincide_a9`) | — | E-r / I-raza / I |

**Ejemplo (calculado a mano y en `tests/test_body_weight.cpp`).** Pesajes matinales de 500, 502, 498, 500 y 501 kg y
después 490, 489 y 488 kg. Día 6: mediana de {500, 502, 498, 500, 501} = 500 → 490 kg = **−2,0 %**. Día 7: mediana de
{490, 498, 500, 500, 501, 502} = 500 → −2,2 %. Día 8: mediana de los 7 anteriores = 500 → −2,4 %. Tres mañanas ≤ −2 %
→ grado **AVISO**, dirección BAJA (con 480, 479 y 478: −4,0, −4,2 y −4,4 % → ALTO). Si el día 6 sigue a un galope
de las 19:00 UTC del día anterior (11 h), ese pesaje queda fuera (PE1) y la racha baja a 2: sin aviso. Con un
transporte de 6 h el día 5: pérdida esperada 3,0 % = 15 kg sobre 500 kg; observada −2,0 % y sin aviso (gracia PE3).

Salida: `estado.peso` (ver `docs/FORMATO_RESULTADOS.md`): parámetros con etiquetas, `referencia_kg`, `ultimo`,
`grado` (NORMAL | AVISO | ALTO | SIN_DATOS), `persistencia`, `coincide_a9`, `serie` (estado de cada pesaje: VALIDO,
NO_MATINAL, TRAS_RAPIDO, GRACIA_TRANSPORTE), `transportes`, `marcas` y `notas`. Evidencia:
`knowledge/estudios/2026-11-29_motor_peso_corporal_pe1_pe3_so1.md`.

## 5 octies. Velocidad final relativa VF1–VF3 (TRAINING 1.9.0, motor 2.0.0-dev45)
`src/training/final_speed.cpp` → `estado.velocidad_final`. Fórmulas, parámetros, etiquetas y ejemplo en la ficha 13
(§ «Velocidad final relativa»). Descriptiva y **sin calibrar**: marcas INFO que **nunca cambian el estado del caballo**.
Evidencia: `knowledge/estudios/2026-11-30_motor_velocidad_final_vf1_vf3.md`.

## 5 nonies. Error típico propio RB1, TE2 y MV1 (TRAINING 1.10.0, motor 2.0.0-dev46)
`src/training/typical_error.cpp` → `estado.error_tipico`: TE propio por métrica (V200, VHRmax, recuperación de la FC a
1 min, τ de recuperación, THR100 y FC del tramo fijo —RB1-CF, motor 2.0.0-dev74, ficha 15 §7 quater bis—, zancada a la
velocidad de referencia, v de los últimos 600 m y del último 200 m) en bloques de ≥ 3 sesiones
comparables con ≤ 7 d entre ellas, y cambio mínimo detectable al 95 %. A9 usa el TE propio de su línea base (o el de TE2);
A7/A8 dicen si su umbral fijo queda dentro del ruido propio. Fórmulas, parámetros, etiquetas y ejemplo en la ficha 15
(§7 quater). **Sin calibrar**: nunca cambia el estado del caballo.

## 5 decies. Prior poblacional ES1 y ES3 (TRAINING 1.13.0, motor 2.0.0-dev49)
`src/training/prior.cpp` → `estado.prior_poblacional`. Sitúa al caballo frente a la población de su **raza y edad**
(nunca por sexo) y estabiliza la línea base de la V200 cuando hay pocas sesiones. Descriptivo y **sin calibrar**: nivel
INFO, `cambia_estado: false`; no cambia A9 ni ningún umbral.

**Estrato (ES1):** PSI `PSI_2` (≤ 2 años) / `PSI_3` / `PSI_4_MAS`; árabes `ARABE_3` (≤ 3) / `ARABE_4` / `ARABE_5_MAS`
(maduran ≈ 1 año después [E-r/OFICIAL]). Raza de `trabajo_pista` (u opción `prior_poblacional.raza`); edad de
`fecha_nacimiento` o `edad_anos` (como el planificador). GENERICO o sin edad → sin estrato.

**V200 contraída (ES1):** con las n V200 propias del mismo método (MV1) de los últimos 60 d (ECG no POBRE), media x̄,
ruido dentro del caballo σ = TE de V200 de `estado.error_tipico` (propio RB1 o TE2) × x̄ (si no hay, 3 %) y el prior del
estrato (μ_pop, DE); τ² = DE² × 2 en `PSI_2` y `ARABE_3` [I]:

    μ* = (n·x̄/σ² + μ_pop/τ²) / (n/σ² + 1/τ²)        (Efron & Morris 1975 [E])
    peso propio = (n/σ²)/(n/σ² + 1/τ²);  n½ = σ²/τ²
    z = (x̄ − μ_pop)/√(τ² + σ²/n);  percentil = 100·Φ(z) → BAJA (< P10) · DENTRO · ALTA (> P90) [I]

Prior por defecto **solo** para `PSI_2`: Kobayashi 2000, 623 ± 55 → 691 ± 64 m/min en 5 meses → μ 10,95 m/s y DE
agrupada 0,995 m/s [E-r] (método de campo distinto: `mismo_metodo: false` y nota MV1). Los demás estratos se configuran
con la media y la DE de la cuadra.

**FC máxima común (ES3):** población 220 ± 8 lpm «no propia» (Massie 2024 [E], Mukai 2007 EE→DE [E-r]); FC pico
máxima propia (ECG no POBRE): > μ + 3·DE (244) = `POR_ENCIMA_DE_LO_PLAUSIBLE` (revisar artefacto); < μ − 2,5·DE (200)
con ≥ 3 trabajos rápidos = `POR_DEBAJO` (quizá no alcanzó su máxima); con menos rápidos `BAJA_POCOS_RAPIDOS`.

| Opción (`prior_poblacional`) | Defecto | Etiqueta |
|---|---|---|
| `activo` | true | — |
| `dias_ventana` | 60 | [I] |
| `factor_tau2_jovenes` | 2 (1,5–2) | [I] |
| `estratos` | `[{PSI_2, V200, 10,95, 0,995, PRUEBA_CAMPO, E-r, KOBAYASHI_2000_V200}]` | [E-r] / cuadra [I] |
| `raza` | — (de las sesiones) | — |
| `fcmax_media` / `fcmax_de` | 220 / 8 lpm | [E/E-r/I] |
| `fcmax_alta_de` / `fcmax_baja_de` | 3 / 2,5 | [I] |
| `percentil_bajo` / `percentil_alto` | 10 / 90 | [I] |

**Ejemplo (prueba `prior.es1_single_session_te2_low_position_and_no_age`):** PSI de 2 años, una V200 de 9,0 m/s sin
temperatura → σ = 4,5 % (TE2) = 0,405; τ² = 0,995²·2 = 1,98005; peso propio = 6,0966/(6,0966 + 0,50504) = 0,9235;
μ* = 9,149 m/s; z = (9,0 − 10,95)/√(1,98005 + 0,164025) = −1,332 → percentil 9,1 → **BAJA**. Con 3 V200 en bloque
(11,5 · 11,6 · 11,4; TE 1 %) el peso propio sube a 0,998 y μ* = 11,499 (percentil 65, DENTRO).
Evidencia: `knowledge/estudios/2026-12-04_motor_prior_poblacional_es1_es3.md`.

## 5 undecies. Índice tendinoso heurístico y orden TA1/TA2 (TRAINING 1.14.0, motor 2.0.0-dev50)
`src/training/tendon.cpp` → `estado.indice_tendinoso`. Junta en una sola lectura los factores del tendón flexor digital
superficial (TFDS) cuya **dirección** está publicada, sin pesos ni probabilidades (no hay curva S-N ni exponente de daño
del tendón equino, Thorpe 2014 [E]; las OR publicadas no se pueden combinar). **Sin calibrar**: nivel INFO, nunca cambia
el estado del caballo y **no es una predicción de lesiones**.

| Componente | PRESENTE si… | Etiqueta | Fuente |
|---|---|---|---|
| `EDAD` | PSI ≥ 3 años; árabe ≥ 3 (3–4 = grupo con más casos) | [E-r] dirección, corte [I] | Perkins 2005 (IRR 6,76 a 4 años y 15,26 a ≥ 5 frente a 2); Çalışkan 2020a, Pap 2026 |
| `REENTRADA` | A6, A6B o A6C activas a la fecha | [E] | Choi & Parkin 2025 (OR 3,098; 1,737–5,526) |
| `ANTECEDENTE_TFDS` | opción `antecedente_tfds: true` | [E-r] | Reardon 2012 (vallas) |
| `SUELO_FIRME` | ≥ 50 % de los rápidos de 30 d con going anotado en FIRME/BUENO_FIRME o nota DURO | [E-r] / [I] | Reardon 2012 y 2013 |
| `VERANO` | mes de la fecha de referencia en `meses_verano` (jun–sep) | [E-r] / meses [I] | Reardon 2012 y 2013 (sin meses [NV]) |
| `ECOGRAFIA_CSA` | +≥ 10 % de área de sección entre 2 ecografías de la misma extremidad separadas 28–90 d (la base más cercana a 60 d), la última de ≤ 60 d | [E-r, I-raza] / [I] | Beaumont 2025 (trotones: +6,8 % sanos, +13 % antes de lesionarse) |
| `FATIGA_SESION` | último rápido de ≤ 14 d con `FS_600_PCT`/`FS_200_PCT` POR_DEBAJO de su par (VF2) o A7/A8 activas | [I] no validado | Butcher 2007, Thorpe 2014 (plausible) |

Cada componente sale `PRESENTE`, `AUSENTE` o `SIN_DATO` (nunca se inventa). **Banda** por recuento [I]: < 3 evaluables
`SIN_DATOS_SUFICIENTES`; 0 presentes `BAJA`; 1–2 `MODERADA`; ≥ 3 `ALTA`. `banda_maxima_posible` es la banda que saldría
si todos los `SIN_DATO` fueran presentes: dice qué falta anotar.

**TA1/TA2 (orden de presentación):** en árabes `orden_presentacion.orden = [TENDON, HUESO]` (TA1); en PSI y raza
desconocida `[HUESO, TENDON]` (TA2, `origen: POR_DEFECTO` si no hay raza). Yıldırım & Karaarslan 2025 [E]: tendón
63,7 % de las 216 lesiones de árabes y fractura 61,5 % de las 337 de PSI (serie hospitalaria de İzmir). No cambia
umbrales.

| Opción (`indice_tendinoso`) | Defecto | Etiqueta |
|---|---|---|
| `activo` | true | — |
| `antecedente_tfds` | null (sin dato) | [E-r] |
| `ecografias_tfds` | [] (`{fecha, csa_mm2 20–400, extremidad}`) | — |
| `edad_min_psi` / `edad_min_arabe` / `edad_pico_arabe_hasta` | 3 / 3 / 4 | [I] |
| `dias_suelo_firme` / `fraccion_suelo_firme` | 30 / 0,5 | [I] |
| `meses_verano` | [6, 7, 8, 9] (hemisferio sur: p. ej. [12, 1, 2, 3]) | [I] |
| `csa_subida_pct` / `csa_dias_min` / `csa_dias_max` / `csa_antiguedad_max_dias` | 10 / 28 / 90 / 60 | [E-r] / [I] |
| `dias_fatiga` | 14 | [I] |
| `min_evaluables` / `presentes_alta` | 3 / 3 | [I] |
| `raza` | — (de las sesiones o de `prior_poblacional.raza`) | — |

**Ejemplo (prueba `tendon.arabe_all_components_high_and_ta1`):** árabe de 3 años, 15/07/2026, vuelve al trabajo
rápido tras 100 d (A6 activa), 2 de 3 rápidos en going firme (0,667 ≥ 0,5), antecedente anotado, CSA 80 → 90 mm² en
60 d (+12,5 % ≥ 10 %) y velocidad final sin caída → 6 presentes de 7 evaluables → **ALTA**, orden TA1. Un PSI de 4 años
en diciembre sin going, ecografías ni antecedente da EDAD presente, REENTRADA y VERANO ausentes → 1 de 3 → **MODERADA**
con `banda_maxima_posible` **ALTA** (4 sin dato).
Evidencia: `knowledge/estudios/2026-12-05_motor_indice_tendinoso_ta1_ta2.md`.

## 5 duodecies. Persistencia NV1 de A7/A8 y SO1 con el comportamiento (TRAINING 1.15.0, motor 2.0.0-dev51)
`src/training/persistence.cpp` → `estado.persistencia` y cambio de nivel de A7/A8 en `kb_drift_flags`.

**NV1 [E-r/I].** A7 (zancada a la velocidad de referencia) y A8 (últimos 600 m) solo suben a **VIGILAR** si la caída se
repite en las N = 3 últimas sesiones comparables **seguidas**. Con la serie `x` de la métrica en las comparables (mismos
criterios que A7/A8: superficie, franja, going, pendiente, peso del jinete ±3 kg, mismo jinete):
- línea base `B` = mediana de las ≤ 12 comparables anteriores a las N últimas (≥ 5);
- umbral `U = B − δ` con δ = 0,10 m (A7, [E] unidad de Wong 2023, corte [I]) o 0,20 m/s (A8, [I]);
- `bajo_umbral` = nº de las N últimas con x ≤ U; `racha` = nº seguidas con x ≤ U contando desde la última;
- `persistente` = racha ≥ N. Sin persistencia, A7/A8 salen **INFO** con «NV1: racha de r de N…».
A8 sigue necesitando además umbral y CUSUM para VIGILAR. Base: Hall 2026 (StrideSAFE, 42.623 carreras): VPP de una
sola carrera ≈ 0,08–0,09 frente a 0,74 (OR 133, IC 23,5–753) con media > 3 en 3 salidas seguidas [E-r, reseña]; pasar
de 3 salidas de carrera a 3 sesiones comparables de trabajo es diseño [I]. **Nunca una predicción de lesiones.**

**SO1, tercera señal [I].** Cuenta las señales de sobrecarga que coinciden a la fecha: A9 activa, bajada de peso
persistente (PE2) y **comportamiento**: ≥ 2 sesiones con valoración CANSADO / RARO / MAL / IRRITABLE / NO_COMPLETA en
14 días. Irritabilidad, resistencia al ejercicio y no completar el trabajo son el signo más precoz en los estudios
longitudinales (Bruin 1994, Tyler-McGowan 1999, McGowan & Whitworth 2008 [E-r/I-raza]; de Graaf-Roelfsema 2009 [E]); el
apetito no (ingesta sin cambio, Tyler-McGowan 1999). Con ≥ 2 señales: AVISO informativo «n señales coinciden»; **nunca
cambia el estado** ni es un diagnóstico.

| Parámetro (opción `persistencia`) | Defecto | Etiqueta |
|---|---|---|
| `activo` | true | — (false = A7/A8 como antes de dev51) |
| `sesiones_minimas` (2–6) | 3 | [E-r/I] |
| `so1_comportamiento` | true | [I] |
| `dias_comportamiento` (3–60) | 14 | [I] |
| `min_comportamiento` (1–10) | 2 | [I] |

**Ejemplo (prueba `persistence.nv1_gates_a7_a8_in_training`).** Zancada en 10 comparables 6,37–6,43 m → B = 6,405 m,
U = 6,305 m. Últimas tres 6,40 / 6,22 / 6,22: bajo_umbral 2, racha 2, faltan 1 → A7 INFO (antes VIGILAR). Con una
cuarta sesión a 6,22 m: racha 3 → PERSISTENTE y A7 VIGILAR.

## 5 terdecies. SO3: peso del potro frente a su tendencia de crecimiento (TRAINING 1.16.0, motor 2.0.0-dev52)
`src/training/body_weight.cpp`. Un potro de 2 años **sigue creciendo** mientras entrena (Wijnberg 2008: 392 → 427 kg
en ambos grupos [E, I-raza trotón]; en PSI japoneses el peso de carrera sube de 2 a 4 años, Tozaki 2017 [E]) y lo hace
a saltos (crecimiento compensatorio de primavera hacia los 26 meses, Onoda 2013 [E]). La mediana plana de 7 d de PE2
va por detrás de esa subida: una pérdida real puede quedar por debajo del 2 % frente a la mediana y, sin embargo, ser
mayor del 2 % frente a lo que el potro **debería** pesar. SO3 añade esa comparación. **Sin calibrar**: marca INFO o
AVISO informativa, nunca cambia el estado del caballo; no es un diagnóstico.

    se aplica si edad de carreras ≤ crecimiento_edad_max_anos (2) — fecha_nacimiento o edad_anos —
    L = último pesaje válido (PE1, PE3); ajuste = pesajes válidos de [L − 7 − 56 + 1, L − 7]
    recta por mínimos cuadrados kg = a + b·(día − fin del ajuste); si b < 0 → b = 0 y a = media (no se «espera» perder)
    requisitos: ≥ 6 pesajes, que abarquen ≥ 21 d, y L − último pesaje del ajuste ≤ 21 d (sin extrapolar más)
    esperado(d) = a + b·(d − fin); desvío_tendencia(d) = 100·(kg − esperado)/esperado
    persistencia y cortes de PE2: ≥ 3 mañanas seguidas (≤ 3 d entre ellas) con |desvío| ≥ 2 % → AVISO; las tres ≥ 4 % → ALTO
    BAJA → marca SO3 AVISO y cuenta como señal de peso de SO1; SUBE → marca INFO

| Parámetro (`peso_corporal`) | Defecto | Etiqueta |
|---|---|---|
| `crecimiento` | true | — |
| `crecimiento_edad_max_anos` | 2 | E (siguen creciendo) / I (corte) |
| `crecimiento_dias_ajuste` | 56 | I |
| `crecimiento_dias_hueco` | 7 (= ventana de PE2) | I |
| `crecimiento_min_pesajes` | 6 | I |
| `crecimiento_min_dias` | 21 | I |
| `crecimiento_max_extrapolacion_dias` | 21 | I |
| cortes y persistencia | los de PE2 (2 %, 4 %, 3 mañanas) | I |

**Ejemplo (calculado a mano y en `tests/test_growth_weight.cpp`).** Potro de 2 años pesado cada mañana: 400 kg el día 0
y +0,5 kg/d hasta el día 41 (420,5 kg); los días 42, 43 y 44 pesa 412, 412,5 y 413 kg. Ajuste: días 0–37 (38 pesajes),
recta exacta de **3,5 kg/semana** y 418,5 kg el día 37. Esperado: 421, 421,5 y 422 kg → desvíos **−2,14 %, −2,14 % y
−2,13 %** → 3 mañanas: SO3 **AVISO**, BAJA. PE2, en cambio, compara 413 kg con la mediana de los días 37–43 (419 kg):
−1,43 % → NORMAL. Si el potro ya perdía 0,2 kg/d en el ajuste, la pendiente se recorta a 0: esperado = media del ajuste
(446,3 kg) y 430 kg da −3,65 % (AVISO, con una nota).

**Límite conocido:** con el hueco de 7 d, un estancamiento puro del crecimiento solo separa ≈ 7·b kg de la tendencia
(3,5 kg ≈ 0,8 % con 0,5 kg/d): SO3 ve pérdidas frente a la tendencia, no un frenazo. Faltan curvas de ganancia de PSI y
árabes de 2 años en entrenamiento por estación para pasar de la tendencia propia a un esperado poblacional.

Salida: `estado.peso.crecimiento` (ver `docs/FORMATO_RESULTADOS.md`) y, en `estado.peso.serie[]`, `tendencia_kg` y
`desvio_tendencia_pct` (solo en los pesajes posteriores al ajuste). Evidencia: `knowledge/estudios/2026-12-07_motor_peso_crecimiento_so3.md`.

## 5 quaterdecies. Going y estado del terreno GO2–GO4 (TRAINING 1.17.0, motor 2.0.0-dev53)
`src/training/going.cpp` → `estado.going`. GO1 (el estrato de going como criterio de comparables de A7, A8, A9 y la
cinética de la FC) existe desde TRAINING 1.7.0; esta pieza añade las otras tres reglas. **Sin calibrar**: todo es INFO,
nunca cambia el estado del caballo y nunca es una predicción de lesiones.

**GO2 — zancada con el going como covariable.** A igual velocidad, el caballo da más zancadas por 200 m cuanto más
blando está el suelo (Morrice-West 2020, PSI en césped, tabla 3 [E]): una zancada corta en blando no es fatiga.

    sesión = la última ≤ referencia con datos de carrera, dentro de dias_aguda; L = zancada a la 1.ª velocidad de referencia (A7)
    comparables = misma superficie, franja y velocidad de referencia, en los 120 d anteriores, con zancada y going (o penetración)
    x = índice del going (FIRME 1, BUENO_FIRME 2, BUENO 3, BUENO_BLANDO 4, BLANDO 5, PESADO 6)
        o la penetración medida, si la sesión la trae y ≥ 8 comparables también
    x_ref = mediana de x en las comparables; línea base bruta = mediana de L (≥ 5 comparables)
    modelo PROPIO (≥ 8 comparables y ≥ 2 niveles): L = a + b·x por mínimos cuadrados; efecto(x) = b·(x − x_ref)
    si no, en césped, PRIOR_CESPED: Δn(x) = zancadas de más por 200 m frente a BUENO (tabla), L'(x) = 200 / (200/L₀ + Δn(x)),
        efecto(x) = [L'(x) − L₀] − [L'(x_ref) − L₀], con L₀ = línea base bruta
    si no: SIN_MODELO (no se ajusta; fuera del césped no hay prior publicado)
    ajustada = L − efecto(x); línea base ajustada = mediana de las comparables ajustadas
    caída bruta ≥ 0,10 m (A7) y ajustada < 0,10 m con x > x_ref → EXPLICADA_POR_GOING («no indica fatiga»)
    caída ajustada ≥ 0,10 m → PERSISTE_TRAS_AJUSTE (ver A7 y NV1); si no → SIN_CAIDA

| Prior GO2 (`prior_zancadas_200m`, frente a BUENO) | Valor | Origen (frente a sintética, Morrice-West 2020 tabla 3) | Etiqueta |
|---|---|---|---|
| FIRME | −0,052 | Firm 2 −0,005 (IC −0,257 a 0,246, ns) − Good 4 0,047 | E (impreciso) |
| BUENO_FIRME | −0,026 | Good 3 no publicado → punto medio | NV → I |
| BUENO | 0 | Good 4 +0,047 (referencia) | E |
| BUENO_BLANDO | +0,034 | Soft 5 +0,081 | E |
| BLANDO | +0,246 | Soft 7 +0,293 | E |
| PESADO | +0,495 | media de Heavy 8 +0,442 y Heavy 10 +0,642 | E / I |

La conversión a metros, la pendiente propia y los mínimos son diseño [I]. En tierra Pfau 2024 [E] midió hasta 0,186 m
entre preparaciones a 16,5 m/s y la zancada era **más larga** en la pista media que en la dura: fuera del césped el
sentido no está asegurado y solo se usa la pendiente propia (si sale positiva con el going, el texto lo señala).

**GO3 — fuente del going.** La ficha de campo admite `pista.going_fuente` (OFICIAL | JINETE | MEDIDO) y
`pista.penetracion` (penetrómetro o penetración del GoingStick, 0–30; **nunca** la cizalla). El going oficial coincide
con el deducido del rendimiento solo en el 51 % de las reuniones de llano (Northrop 2024 [E]); la penetración se
relaciona con la amortiguación (r = 0,41) y la cizalla no (Schmitt 2024 [E]). Con going OFICIAL sin medida sale un
aviso INFO; con `going.oficial_en_comparables: false`, ese going deja de contar como estrato en GO1.

**GO4 — mejora en firme.** Si el último trabajo rápido fue en FIRME o BUENO_FIRME y sus últimos 600 m superan en
≥ 0,20 m/s (corte de A8 [I]) la mediana de ≥ 3 trabajos rápidos en going BUENO o más blando (misma superficie y franja,
120 d): MEJORA_EN_FIRME — la mejora no implica mejor forma y la carga ósea por trabajo es mayor (Morrice-West 2022:
10,0 % de vida a fatiga subcondral por salida en Good 3 frente a 9,5 % en Soft 5 [E]; Rosanowski 2018: fractura distal
OR 1,31 en good to firm [E]). Se añade la carga en firme de 30 d (trabajos rápidos, cuántos en firme, metros rápidos).

| Opción (`going`, true/false u objeto) | Defecto | Etiqueta |
|---|---|---|
| `activo` | true | — |
| `dias_ventana` | 120 | I |
| `min_propias` / `min_niveles` | 8 / 2 | I |
| `prior_cesped` / `superficies_prior` | true / CESPED, HIERBA, TURF | E (solo césped) |
| `prior_zancadas_200m` (objeto por nivel) | tabla anterior | E / NV→I |
| `oficial_en_comparables` | true | I |
| `dias_firme` / `min_comparables_firme` | 30 / 3 | I |
| caída de zancada / mejora en firme | 0,10 m (A7) / 0,20 m/s (A8) | E/I · I |

**Ejemplo (a mano y en `tests/test_going.cpp`).** Arena, 8 comparables a 14 m/s: BUENO 6,40 · 6,42 · 6,38 · 6,41 m
(media 6,4025) y BLANDO 6,30 · 6,32 · 6,28 · 6,31 m (media 6,3025). Pendiente propia b = (6,3025 − 6,4025)/2 =
**−0,05 m por nivel** (r² = 0,92); x_ref = 4; línea base bruta 6,35 m. Última sesión en PESADO (x = 6) con 6,22 m:
caída bruta **0,13 m** (≥ 0,10). Efecto del going = −0,05 · (6 − 4) = −0,10 m → ajustada 6,32 m; comparables ajustadas
(BUENO −0,05, BLANDO +0,05) → mediana 6,355 m; caída ajustada **0,035 m** → EXPLICADA_POR_GOING. Con 6,10 m la caída
ajustada es 0,155 m → PERSISTE_TRAS_AJUSTE. En césped, con 5 comparables en BUENO (6,40 m) y 6,30 m en PESADO, el prior
da L' = 200 / (31,25 + 0,495) = 6,3002 m → efecto −0,0998 m: la caída de 0,10 m queda en 0,0002 m (explicada). GO4: 4
trabajos en BUENO/BLANDO con últimos 600 m de 15,78–15,85 m/s (mediana 15,81) y 16,10 m/s en FIRME → +0,29 m/s →
MEJORA_EN_FIRME, 2 de 6 trabajos rápidos de 30 d en firme (1300 m).

Evidencia: `knowledge/estudios/2026-12-08_motor_going_go2_go4.md` y el estudio del 20/11 21:08.

## 5 quindecies. Coste cardíaco CC1 (TRAINING 1.19.0, motor 2.0.0-dev56)
`estado.coste_cardiaco` (`src/training/cardiac_cost.cpp`): latidos por km al trote, a canter y a galope medio de la última
sesión con ECG y de las 3 últimas frente a la línea base propia, a la misma velocidad. INFO **sin calibrar**: nunca cambia
el estado. Opción `coste_cardiaco`. Fórmulas, parámetros, etiquetas y ejemplo: ficha 15, §7 quinquies.

## 5 sexdecies. Coeficientes propios TC5 y PC4 (TRAINING 1.20.0, motor 2.0.0-dev57)
`estado.coeficientes_propios` (`src/training/own_coefficients.cpp`). TC2/TC3 y PC2 solo filtran comparables; aquí se
**estima** cuánto mueve la temperatura y el peso del jinete las métricas de **este** caballo, con su propia historia,
porque no hay coeficiente publicado en PSI ni árabes [NV]. Se **informa y nunca se aplica** a A7, A8 ni A9 hasta
calibrarlo y decidirlo con el usuario. INFO, **sin calibrar**, nunca cambia el estado.

**Modelo.** Por métrica, y = a + b·x + c·t por mínimos cuadrados (x = covariable, t = día; la fecha separa la estación de
la forma). EE(b) = √(SSE/(n − 3) · [(X'X)⁻¹]₁₁); IC 95 % = b ± t₀,₉₇₅(gl)·EE. «Efecto claro» si el IC no cruza 0.
Aviso de confusión si |r(x, t)| ≥ 0,8. Grupo: superficie y franja de la última sesión con la métrica, y su going y
pendiente si las dos sesiones los tienen; un año de historia.

| Regla | Métrica (y) | Covariable (x) | Signo esperado | Etiqueta |
|---|---|---|---|---|
| TC5 | ln(V200), mismo método; b → % por °C = 100·(eᵇ − 1); V200 de la última llevada a 15 °C (solo texto) | temperatura (o WBGT por opción) | negativo (Hargreaves 1999 [E-r]; Ebisuda 2023 [E]) | I |
| TC5 | FC media del canter llevada a la velocidad de referencia (mediana del grupo): FC + 6·(v_ref − v), solo con \|v − v_ref\| ≤ 10 % | temperatura (o WBGT) | positivo (≈ +12 lpm a 7 m/s con calor, Hargreaves 1999 [E-r]) | E-r / I |
| PC4 | v de los últimos 600 m (A8) | peso del jinete con equipo | negativo (Lee & Park 2011 [E]; confundido con la calidad, Bugislaus 2004 [E]) | E / I |
| PC4 | zancada a la velocidad de referencia 1 (A7) | peso del jinete con equipo | ninguno (Schrurs 2022 [E]) | E / I |
| PC4 | diferencia de medias entre los dos jinetes con más sesiones (≥ 3 cada uno; el de la última, primero); IC de Welch | jinete | — | I |

Mínimos [I] (opción `coeficientes_propios`): `min_sesiones` 6, `min_por_extremo` 3 (sesiones en cada tercio extremo del
rango), `rango_temperatura_c` 8, `rango_peso_kg` 4, `dias_ventana` 365, `tendencia_temporal` true, `temperatura_ref_c`
15, `covariable` TEMPERATURA | WBGT, `min_sesiones_jinete` 3, `colinealidad_r` 0,8. Estados: SIN_DATOS,
RANGO_INSUFICIENTE, ESTIMADO.

**Ejemplo (prueba `own_coef.history_by_hand_and_never_changes_level`).** Seis sesiones en arena a 5, 25, 7, 23, 9 y 21 °C
con V200 = 11·e^(−0,008·(T − 15)): b = −0,008 → −0,797 % por °C, pendiente temporal 0; la última (21 °C, 10,48 m/s)
llevada a 15 °C = 11,00 m/s. FC del canter a 8 m/s = 150 + 0,8·(T − 15) (una a 8,4 m/s con 2,4 lpm más) → +0,8 lpm/°C.
Jinetes ANA (54–56 kg) y BEA (58–60 kg), v600 = 16 − 0,05·(kg − 54): b = −0,05 m/s por kg; ANA − BEA = 0,20 m/s, EE
0,0408, gl 4, IC 0,087–0,313. El estado del caballo es el mismo con el bloque activado y desactivado.

## 5 vicies. Error típico propio del peso PE4 (TRAINING 1.23.0, motor 2.0.0-dev63)
`estado.peso.error_tipico` (`src/training/body_weight.cpp`). Los cortes de PE2 (2 % y 4 %) son [I] y no hay error típico
publicado del peso matinal en PSI ni árabes [NV]; el contenido digestivo (agua, heno, heces) mueve el peso varios puntos
(ayuno de 24 h ≈ −3,5 % en ponis, revisión de Duren, KER [E-r/I-raza]). PE4 mide **el ruido propio** de la rutina de
pesaje de este caballo y dice si el aviso del 2 % queda dentro de él. INFO, **sin calibrar**: nunca cambia el grado de
PE2 ni el estado del caballo.

| Elemento | Fórmula / criterio | Defecto (opción `peso_corporal`) | Etiqueta |
|---|---|---|---|
| Pares | pesajes VÁLIDOS (PE1 y PE3 ya aplicados) consecutivos separados 1–`te_max_dias_par` días, el primero dentro de los últimos `te_dias_ventana` días | 2 d, 60 d | I |
| Mínimo | `te_min_pares` | 6 | I |
| Error típico | TE = DE(d_i)/√2, d_i = kg₂ − kg₁ (DE con n − 1: quita la deriva media de crecimiento o estación) | — | E (Hopkins 2000) |
| TE % | 100·TE / media de los pares (media de (kg₁ + kg₂)/2) | — | — |
| Cambio mínimo detectable | CMD = z·√2·TE %, z = 1,96 (95 %) | 1,96 | E (estadística) |
| Aviso dentro del ruido | `aviso_pct` de PE2 < CMD → marca INFO PE4 | 2 % | I |

Desactivar con `peso_corporal.error_tipico: false`.

**Ejemplo (prueba `peso.pe4_typical_error_hand_values`).** Pesajes 500, 502, 498, 500, 501, 500, 499 y 501 kg en 8
mañanas seguidas → 7 pares con d = {+2, −4, +2, +1, −1, −1, +2}: media 1/7, DE = √(30,857/6) = 2,268 kg, **TE = 1,604 kg**
= 0,321 % de 500,07 kg, **CMD = 1,96·√2·0,321 = 0,889 %** < 2 % → el aviso de PE2 se puede leer. Con una rutina ruidosa
(500, 512, 490, 510, 492, 508, 491, 509) TE = 13,57 kg = 2,71 % y CMD = 7,51 % > 2 % → INFO «el aviso queda dentro del
ruido propio»; el grado de PE2 y el estado no cambian.

Falta: ≥ 14 mañanas de pesaje en ayunas a la misma hora con la báscula de la cuadra (PROTOTIPO) para fijar el TE real y
decidir con el usuario si los cortes de PE2 pasan a múltiplos del CMD propio. **NO VERIFICADO** con caballos reales.

## Zancada por tramos a la misma velocidad ZT2 (TRAINING 1.24.0, KB-1 1.52.0)
`estado.zancada_tendencia`: tendencia propia de la longitud de zancada por tramos de ZT1 por aire, llevada a la velocidad
de la última sesión. Fórmula, parámetros, etiquetas y ejemplo en la ficha 13 («Tendencia propia de la zancada por tramos
ZT2»). INFO sin calibrar; opción `zancada_tendencia`.

## Modelo óseo B con reparación OB2–OB3 (TRAINING 1.28.0, KB-1 1.57.0)
`estado.modelo_oseo_b`: lo acumulado frente a lo reparado en 28 días y proyección de seguir igual, solo canter o descansar.
En sombra, INFO y sin calibrar. Fórmulas, parámetros y ejemplo en la ficha 14 §3 septvicies.

## SY1: simetría de la señal de la cincha al trote en la historia (TRAINING 1.34.0, KB-1 1.63.0, motor 2.0.0-dev76)
Código `src/training/symmetry_trend.cpp`; pruebas `tests/test_symmetry_trend.cpp`; salida `estado.simetria_tendencia`.
- **Por sesión:** grupo `TROTE` del bloque `simetria` del análisis (ficha 09, IMU de menor id): mediana de ln(A1/A2) y de
  la asimetría temporal (d1 − d2)/(d1 + d2). Apta con ≥ `min_ventanas` (5 [I]) ventanas regulares.
- **Comparables de la sesión j:** aptas anteriores en `dias_ventana` (60 d [I]; la variación crece con el intervalo,
  Pfau 2025 [E-r]), misma superficie (`misma_superficie`, Hardeman 2019 [E-r]), sin la primera sesión apta del caballo
  (`excluir_primera`, habituación, Hardeman 2019 [E-r]), las `max_comparables` (8 [I]) más recientes, ≥ `min_comparables` (3 [I]).
- **Por métrica:** línea base = mediana; dispersión = max(1,4826·MAD, suelo) (suelo 0,03 en ln(A1/A2) y 0,01 en la
  temporal [I]); z = (x − línea base)/dispersión; CAMBIO con |z| ≥ k (2 [I], del orden del percentil 90–95 de las
  diferencias entre días en PSI, Sepulveda Caviedes 2018 [E-r]).
- **Estado:** ESTABLE; CAMBIO_PUNTUAL; CAMBIO_PERSISTENTE si ≥ 2 de las 3 últimas aptas evaluables (`persistencia_min`
  de `persistencia_de`, [I], como NV1) tienen |z| ≥ k en el mismo sentido. `coincide_valoracion` si esa sesión trae
  valoración RARO (u otra de alerta) o una incidencia. INFO: nunca cambia el estado, no da lado ni extremidad (Rhodin
  2018 [E]) y la colocación de la cincha o el suelo también la mueven.
- **Ejemplo (a mano y en la prueba):** comparables ARENA ln(A1/A2) = 0,10, 0,12, 0,08 y 0,11 (la primera sesión, 0,50,
  excluida) → mediana 0,105, 1,4826·MAD = 0,0148 < 0,03 → dispersión 0,03; la última, 0,30 → z = 6,5 → CAMBIO_PUNTUAL
  (la anterior tenía z = 0,33). Si la siguiente da 0,28 → mediana 0,11, z = 5,67 y la anterior también ≥ 2 →
  CAMBIO_PERSISTENTE.

| Opción `simetria_tendencia` | Defecto | Etiqueta |
|---|---|---|
| `dias_ventana` | 60 | I (E-r Pfau 2025) |
| `dias_ultima`, `min_ventanas` | 14, 5 | I |
| `min_comparables`, `max_comparables` | 3, 8 | I |
| `k` | 2 | I (E-r Sepulveda Caviedes 2018) |
| `suelo_amplitud`, `suelo_temporal` | 0,03, 0,01 | I |
| `persistencia_de`, `persistencia_min` | 3, 2 | I |
| `misma_superficie`, `excluir_primera` | true, true | E-r (Hardeman 2019) |

Estudio: `knowledge/estudios/2026-12-27_motor_simetria_trote_sy1.md`. Calibración: protocolo de campo §6 untricies.

## FF1: respuesta propia a la carga, modelo forma–fatiga de Banister (TRAINING 1.36.0, KB-1 1.65.0, motor 2.0.0-dev78)
Código `src/training/fitness_fatigue.cpp`; pruebas `tests/test_fitness_fatigue.cpp`; salida `estado.respuesta_carga`.
- **Modelo** (Banister; ecuación 1 de Sports Med Open 2022 y Scarf 2019 [I-especie]):
  F(d) = Σ_{j: día_j < d} w_j·e^(−(d − día_j)/τ1), G(d) = Σ_{j: día_j < d} w_j·e^(−(d − día_j)/τ2) y
  V200(d) = p0 + k1·F(d) − k2·G(d). La carga del mismo día de la V200 no entra.
- **Carga w:** TRIMP de CG1 (FC del ECG de la cincha, recalculado con la FC de referencia de la historia) si ≥ 80 % de
  las sesiones lo tiene (`min_fraccion_trimp`, [I]); las que no, con la carga externa × mediana propia TRIMP/externa [I].
  Si no, carga externa por aires (GNSS). Opción `fuente` = AUTO | TRIMP | EXTERNA.
- **Ajuste:** τ1 = 42 d y τ2 = 7 d fijas (valores humanos habituales [I-especie]; en caballos [NV]); p0, k1 y k2 por
  mínimos cuadrados lineales con ≥ 8 V200 utilizables (ECG BUENA o UTILIZABLE) en ≥ 28 d [I]. AJUSTADO solo con k1 > 0,
  k2 > 0 y |r(F, G)| ≤ 0,95 [I]; si no, NO_IDENTIFICABLE (la carga no varía lo bastante para separar forma y fatiga).
  Se informan los errores estándar de k1 y k2, R² y RMSE.
- **Hoy y pico sin carga:** V200 prevista mañana = p0 + k1·F − k2·G con F, G de hoy. Proyección sin carga a 1–21 días
  (`horizonte_dias`): V200(t) = p0 + k1·F·e^(−(t−1)/τ1) − k2·G·e^(−(t−1)/τ2); el día de la más alta es el «pico sin
  carga» (continuo: t* = τ1·τ2/(τ1 − τ2)·ln(k2·G·τ1/(k1·F·τ2))). Orienta el afinamiento; no es una predicción de carrera.
- **Ejemplo (a mano):** p0 9 m/s, k1 0,0004, k2 0,0012, F 1000 y G 300 → mañana 9 + 0,4 − 0,36 = 9,04 m/s;
  t* = 8,4·ln(0,0012·300·42/(0,0004·1000·7)) = 8,4·ln 5,4 = 14,17 d → el pico entero sale el día 15 con 9,24 m/s (+0,20).
  En la prueba, datos sintéticos que cumplen el modelo devuelven p0 = 9, k1 = 0,002 y k2 = 0,006 exactos (R² = 1).
- INFO **sin calibrar**: nunca cambia el estado ni la propuesta del planificador. Scarf 2019 [I-especie] avisa de que las
  constantes cambian mucho entre individuos y que el modelo discreto no sirve para optimizar el calendario: por eso el
  pico es orientativo y τ quedan como opción.

| Opción `respuesta_carga` | Defecto | Etiqueta |
|---|---|---|
| `tau_forma_d`, `tau_fatiga_d` | 42, 7 | I-especie |
| `dias_ajuste`, `dias_carga` | 365, 365 | I |
| `min_v200`, `min_dias` | 8, 28 | I |
| `r_max` | 0,95 | I |
| `horizonte_dias` | 21 | I |
| `min_fraccion_trimp`, `fuente` | 0,8, AUTO | I |

Estudio: `knowledge/estudios/2026-12-29_motor_respuesta_carga_ff1.md`. Calibración: protocolo de campo §6 tertricies.

## FF2: τ propias de forma y fatiga y validación cruzada del pico (TRAINING 1.37.0, KB-1 1.66.0, motor 2.0.0-dev79)
Código `src/training/fitness_fatigue.cpp`; pruebas `tests/test_fitness_fatigue_ff2.cpp`; salida
`estado.respuesta_carga.validacion_cruzada`, `.tau_propias` y `.tau_usadas`.
- **Validación cruzada dejando una fuera** del ajuste de FF1, sin reajustar n veces (fórmula cerrada del PRESS [I]):
  e_(i) = e_i/(1 − h_ii), con h_ii = 1/n + (S_GG·ΔF_i² − 2·S_FG·ΔF_i·ΔG_i + S_FF·ΔG_i²)/det (ΔF, ΔG centrados; det =
  S_FF·S_GG − S_FG²); RMSE_LOO = √(Σ e_(i)²/n). Se compara con la media propia dejando una fuera,
  RMSE_LOO,media = √(S_yy/n)·n/(n − 1). `pico_validado` = AJUSTADO y mejora ≥ `mejora_minima_pct` (5 % [I]); si no, el
  texto de FF1 añade «el pico no pasa la validación cruzada».
- **τ propias** (con ≥ 20 V200, `min_v200` [I]): rejilla τ1 = 14–84 d (paso 7) × τ2 = 2–21 d (paso 1) con τ2 < τ1
  (211 parejas). Para cada pareja, ajuste de FF1 y PRESS; válidas solo con k1 > 0, k2 > 0 y |r| ≤ `r_max`. Se elige el
  PRESS mínimo; la zona con PRESS ≤ mínimo·(1 + 5 %) (`zona_pct` [I]) da el intervalo de τ1 y τ2 (cuánto se sabe).
  Estados: PROPIAS (no está en el borde y mejora el RMSE_LOO de 42/7 en ≥ 5 %), SIN_MEJORA, EN_BORDE (la mejor cae en
  un extremo: la τ real puede estar fuera), SIN_AJUSTE, POCOS_DATOS, DESACTIVADO.
- **En sombra:** las τ propias solo entran en el ajuste, la V200 prevista y la proyección con `aplicar` = true y estado
  PROPIAS (`tau_usadas.origen` = PROPIAS). Las amplitudes de la rejilla salen de la variabilidad humana (Scarf 2019:
  forma ≈ 16–201 d; Hellard 2006: τ de la fatiga 19 d, IC 6–32) [I-especie]; en caballos [NV].
- **Ejemplo (a mano):** un residuo e = 0,020 m/s con palanca h = 0,30 da e_(i) = 0,020/0,70 = 0,0286 m/s. Si el
  RMSE_LOO del modelo es 0,040 m/s y el de la media 0,060 m/s, la mejora es (0,060 − 0,040)/0,060 = 33,3 % ≥ 5 % →
  pico validado. Con τ propias 28/4 y RMSE_LOO 0,031 frente a 0,047 con 42/7, la mejora es 34,0 % → PROPIAS. En la
  prueba, datos generados con τ 28/4 dan la pareja 28/4 con PRESS 0, intervalo [28, 28] × [4, 4], y con `aplicar`
  el ajuste recupera p0 9, k1 0,002 y k2 0,006 exactos; la fórmula cerrada coincide con 24 reajustes (≤ 1e-9).

| Opción `respuesta_carga.tau_propias` | Defecto | Etiqueta |
|---|---|---|
| `activo` | true | — |
| `min_v200` | 20 | I |
| `tau_forma_min_d`, `tau_forma_max_d`, `paso_forma_d` | 14, 84, 7 | I-especie / I |
| `tau_fatiga_min_d`, `tau_fatiga_max_d`, `paso_fatiga_d` | 2, 21, 1 | I-especie / I |
| `mejora_minima_pct` (también fija `pico_validado`) | 5 | I |
| `zona_pct` | 5 | I |
| `aplicar` | false | I |

Estudio: `knowledge/estudios/2026-12-30_motor_tau_propias_ff2.md`. Calibración: protocolo de campo §6 quattuortricies.

## Parámetros (opciones JSON)
| Opción | Defecto | Opción | Defecto |
|---|---|---|---|
| `factor_paso` / `factor_trote` / `factor_galope` | 1 / 3 / 6 | `dias_linea_base` | 60 |
| `alta_velocidad_m_s` / `factor_alta_velocidad` | 11 / 1 | `min_sesiones_linea_base` | 4 |
| `dias_aguda` / `dias_cronica` | 7 / 28 | `z_vigilar` / `z_revisar` | 2 / 3 |
| `acwr_alto` / `acwr_bajo` | 1,5 / 0,8 | `min_segundos_aire` | 60 |
| `monotonia_alta` | 2 | `dias_tendencia` / `min_sesiones_tendencia` | 56 / 5 |
| `dias_descanso_aviso` | 10 | | |

## Validación y límites
- **IMPLEMENTADO** y probado con datos sintéticos: fechas, resumen, carga estable (ACWR ≈ 1), pico de carga,
  desvío del tranco (z ≈ −6), dirección de la regularidad, valoración del entrenador, tendencia exacta de
  0,1 m/s por semana, duplicados y fechas futuras, API C y determinismo. Todo con ASan y UBSan.
- TRAINING 1.1.0: ficha de campo (ida y vuelta y valores no válidos), incidencias, A4 con fechas previstas y con
  sesión TRIAL, planificador (P1, P3, días que faltan) y comparables por franja, con ASan y UBSan.
- TRAINING 1.3.0: planificador de la semana siguiente (fase normal, potro con carrera, vuelta P4/P7, P5 con y sin el
  último mes, P6, DM2–DM4, árabes y opciones) con ASan y UBSan.
- **NO VERIFICADO** con sesiones reales. Los factores de carga y los umbrales son valores de partida y hay que
  ajustarlos con la historia real de cada cuadra.
- Las tendencias con pocas sesiones son orientativas. El intervalo p10–p90 no es un intervalo de confianza formal.

## Ampliación trabajo en pista (entrenamiento de caballos de carreras, ficha 13)
- Con el bloque `trabajo_pista` del análisis, el resumen guarda la raza, la carga VeDBA, la mano, los trabajos, las fases, las series, la recuperación, la zancada a las velocidades de referencia, el índice de caída y los eventos.
- La distancia a alta velocidad usa el umbral de la raza.
- La historia añade la carga VeDBA (aguda, crónica semanal y ACWR) y las líneas base y tendencias `TRABAJO.*` y `CINCHA.*`.
- Los impactos atípicos suben a VIGILAR.

## Base científica KB-1 (ficha 14)
- El resumen guarda `trabajo_pista.base_cientifica`. La historia añade `estado.base_cientifica` y `sesiones[].base_cientifica` con las ventanas de 7, 30 y 60 días y las reglas A1–A6 y de fatiga ósea. Las reglas VIGILAR suben el estado.

## ECG de la cincha: V200, VHRmax y ectopia (ficha 15, motor 2.0.0-dev29)
- El resumen guarda `cardio` (V200 y su método, V200 por regresión, VHRmax y su método, FC pico, recuperación a 1, 2, 4,
  5, 10 y 15 min y ectopia). Sin ECG utilizable no hay V200.
- Reglas: `A9_PERDIDA_FORMA` (V200/VHRmax bajo la línea base propia, misma superficie y método, TE por defecto del 3 %
  NO VALIDADO), `A9_V200_SALTO` (cambio > 5 % en ≤ 31 d: posible artefacto) y `A11_ECG` (candidatos a revisar, nunca un
  diagnóstico). Opciones en `base_cientifica`: `te_v200_pct`, `swc_v200_pct`, `salto_v200_pct`, `dias_salto_v200`.
