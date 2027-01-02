# 14 · Base científica de la cuadra (KB-1) 1.57.0

Código: `include/avo_eq/knowledge.h`, `src/knowledge/knowledge.cpp`. Se calcula en Track Work (`src/racing/racing.cpp`,
bloque `trabajo_pista.base_cientifica`) y se evalúa en Training Analytics (`src/training/training.cpp`, bloques
`estado.base_cientifica` y `sesiones[].base_cientifica`). Pruebas: `tests/test_knowledge.cpp` (suite `kb`) y
`pista.base_cientifica_kb1` en `tests/test_racing.cpp`.

Fuentes, parámetros, nivel de evidencia y pendientes, en formato legible por máquina: `knowledge/base_cientifica.json`.
Estudios completos: `knowledge/estudios/`.

**Objetivo:** el «modelo de la cuadra» parte de lo publicado sobre PSI y árabe de carreras en llano, no de cero.
Cada caballo se sigue comparando consigo mismo (Training Analytics). KB-1 añade la carga que la literatura relaciona con
lesión y rendimiento, y reglas con su evidencia. Las etiquetas son **[E]** publicado, **[I]** inferencia propia y
**[NV]** sin verificar.

## 1. Fatiga del hueso subcondral por zancada (`SBFL_MORRICE_WEST_2022`)
```
F(v) = 2,778 + 2,1376·v − 0,0535·v²      N/kg; saturada en 24,13 por encima de 19,98 m/s [E; saturación I]
σ    = σ_max · F / 24,13                  MPa; σ_max = 90 por defecto (rango publicado 54–90) [E]
Nf   = 10^((σ0 − σ) / 14,1)               σ0 = 134,2 MPa (Martig 2013, curva de sensibilidad, R² 0,72) [E]
%SBFL = 100 · Σ 1/Nf                      regla de Miner, sin reparación [E]
zancadas por época GNSS = f(v)·dt,  f(v) = 1,7052 + 0,0305·v + 0,0004·v² Hz [E, Witte 2006 fig. 5; reutilizada por Anwar 2026]
```
- Rango de cálculo de 12,57 a 21 m/s. **KB 1.9.0:** en Morrice-West 2022 son los criterios de exclusión de datos, no un
  rango validado [E]; la ecuación de fuerza se ajustó en Witte 2006 solo entre 9 y 17 m/s, y la saturación en el
  vértice (19,98 m/s) es elección nuestra [I]. Entre 4 y 12,57 m/s el daño se suma aparte en
  `pct_extrapolado_lento`, porque el modelo sobrestima el trabajo lento (calculado 1,2–3,3 % por canter frente a 0,41 %
  de mediana en Hong Kong).
- Huecos GNSS de más de 5 s no cuentan.
- **σ0 (estudio nocturno del 18/11):** 134,2 MPa es la curva in vitro de sensibilidad de Martig 2013, la que usa
  Morrice-West 2022 con Miner sin reparación; 139,0 MPa es la calibración in vivo de Pan 2025 para el modelo B (con
  reparación). El modelo A se queda en 134,2. Los 54–90 MPa son los niveles del ensayo de Martig, no un rango de σ_max.
- Es un **índice relativo de carga**, no una probabilidad de fractura. En árabes usa parámetros de PSI y la salida dice
  `calibrado: false`.

Valores de prueba (σ_max 90, σ0 134,2): 1.200 m a 16,7 m/s = **8,64 %** (publicado 9,34 % de media por carrera);
600 m a 16 m/s = 3,77 %; 2.000 m a 12 m/s = 3,27 % (extrapolado); σ_max 54 = 0,028 %; σ0 139,0 = 3,94 %.

## 2. Bandas relativas al ritmo de carrera
`v_carrera`: PSI 16,7 m/s [E, media de 25.259 salidas]; árabe 14,5 m/s [I, Gr1 de Longchamp 2024 a 14,70 m/s].
La opción `v_carrera_m_s` fija el ritmo propio de un caballo. GENERICO no tiene `v_carrera`: todo va a B1 y no hay
contadores de Verheyen.

| Banda | Fracción | PSI | Árabe |
|---|---|---|---|
| B1 trabajo | v_trabajo – 0,80 | 11 – 13,36 m/s | 10 – 11,6 m/s |
| B2 intermedia | 0,80 – 0,93 | 13,36 – 15,53 | 11,6 – 13,49 |
| B3 alta | ≥ 0,93 | ≥ 15,53 | ≥ 13,49 |
| Canter (Verheyen) | 0,40 – 0,838 | 6,7 – 14 | 5,8 – 12,2 |
| Galope rápido (Verheyen) | > 0,838 | > 14 | > 12,2 |

El corte de 14 m/s es de Verheyen 2006 en PSI [E]; su escalado al árabe es [I]. La zancada del árabe se compara ahora a
**13 y 14 m/s** (antes 13 y 15): 15 m/s queda por encima del ritmo de muchos árabes [I].

## 3. Reglas sobre la historia
| Regla | Umbral por defecto | Acción | Evidencia |
|---|---|---|---|
| A1_CANTER_30D | canter > 40 km en 30 d (aviso) / > 44 km (límite) | AVISO / LIMITAR | Verheyen 2006 [E]; aviso al 90 % [I] |
| A2_GALOPE_30D | galope rápido > 6 km en 30 d | LIMITAR | Verheyen 2006 [E-r]; **KB 1.9.0:** el umbral publicado es conjunto con A1 y el galope acumulado fue protector en añojos: A1 y A2 por separado son derivadas [I] |
| VC1_COMBINADA_30D (KB 1.55.0, en sombra) | canter > 44 km **y** galope > 6 km en los mismos 30 d | INFO / AVISO «no validada» | Verheyen 2006 [E-r] (interacción en 3 secundarios); OR [NV]; no cambia A1 ni A2 (§3 quinvicies) |
| A3_RAMPA | galope rápido 30 d > 1,4 × los 30 d anteriores (≥ 1 km; 60 d de historia) | LIMITAR | Estberg 1996, OR 3,9 [E]; ventanas [I] |
| A5_VUELTA_DESCANSO | primera sesión rápida tras ≥ 60 d sin ella: 21 d vigilados | LIMITAR | Carrier 1998, RR 71 a 10 d [E] |
| A6_VUELTA_TENDON | igual tras ≥ 90 d: sugiere ecografía del TFDS | LIMITAR | Choi & Parkin 2025, OR 3,10 [E] |
| A6B_POCO_GALOPE_60D | ≤ 2 días con sesión rápida en los 60 d previos, con sesiones en los últimos 7 d (60 d de historia) | AVISO (INFO) | Choi & Parkin 2025, OR 1,84 (1,07–3,16) de TFDS [E]; día de galope = sesión rápida [I] |
| A4_CARGA_BAJA_PRECARRERA (KB 1.26.0) | < 2 días con sesión rápida en los 28 d previos a una carrera (fecha de `carreras_previstas` o sesión de tipo CARRERA/TRIAL); se juzga el día de la carrera y, por adelantado, cuando faltan ≤ 14 d | AVISO (INFO) | Morrice-West 2025 (Tasmania), carga muy baja antes de correr, HR 2,89 frente a carga media [E]; allí «baja» = fatiga ósea < 0,25 en las 4 salidas previas, así que el corte en sesiones y el aviso a 14 d son [I] |
| KB_FATIGA_OSEA_7D | fatiga ósea 7 d > 1,5 × mediana semanal propia (≥ 4 semanas) | AVISO | Morrice-West 2025, Hong Kong [E]; umbral [I] |
| KB_SIN_RAPIDO_30D | canter sin trabajo rápido en 30 d | AVISO (INFO) | Morrice-West 2025 [E]; aplicación [I] |

Sesión rápida = al menos 100 m de galope rápido. Las reglas VIGILAR suben el estado a VIGILAR y añaden el motivo
«base científica (regla, acción): …». Nunca diagnostican.

Opciones de Training Analytics (`base_cientifica`: `true`/`false` u objeto): `activa`, `canter_30d_aviso_km`,
`canter_30d_limite_km`, `galope_30d_limite_km`, `rampa_ratio`, `rampa_min_m`, `galope_sesion_min_m`,
`fatiga_osea_ratio`, `dias_descanso_vuelta`, `dias_ventana_vuelta`, `dias_descanso_tendon`, `semanas_min_fatiga_osea`, `dias_galope_60d_max` (0–24, por defecto 2).
A4 (KB 1.26.0): `carreras_previstas` (lista de `AAAA-MM-DD`, en la raíz de las opciones) y, dentro de
`base_cientifica`, `dias_precarrera` (7–90, 28), `min_dias_rapidos_precarrera` (1–20, 2) y `dias_aviso_precarrera`
(0–90, 14). Cada comprobación sale en `base_cientifica.carreras[]` (`fecha`, `origen` PREVISTA|SESION, `dias_hasta`,
`dias_rapidos_28d`, `sesiones_sin_datos`, `ventana_cubierta`, `aviso`). Sin la historia de los 28 días previos no se
juzga. El día de la carrera no cuenta para su propia ventana. Fecha prevista y sesión CARRERA el mismo día: una sola
comprobación (origen SESION).
Opciones del análisis de sesión: `v_carrera_m_s` (8–20), `sigma_max_mpa` (30–120), `sigma0_mpa` (100–180).

Los análisis anteriores sin el bloque cuentan como «sesiones sin datos» y no se juzgan.

## 3 bis. Velocidad de los últimos 600 m (KB-1 1.1.0)
`kb_final_speed(t, d, 600)`: 600 m divididos por el tiempo de los últimos 600 m de cada trabajo, con el tiempo
interpolado sobre la distancia acumulada (Schrurs 2024 [E], «average speed over the last 600 m»; la velocidad puntual
en la marca de 600 m no predice). Sale en `trabajo_pista.trabajos.lista[].v_ultimos_600m` y `ultimos_600m_s`, solo en
trabajos de al menos 600 m. Valor de prueba: 1.000 m a 14 m/s + 400 m a 17 m/s → 37,815 s y 15,867 m/s.
La regla A8 (caída frente a la línea base) sigue pendiente: no hay umbral publicado. **KB 1.9.0:** Wong 2023 (texto completo, Tasmania) usó el último parcial de 200 m de carrera (HR 1,18 por cada 0,1 m/s de caída); los 600 m en trabajo y el umbral de 0,20 m/s son [I]. **KB 1.10.0:** reconfirmado que el riesgo sube al **bajar** la velocidad absoluta del último 200 m a lo largo de las salidas del caballo (A8, que vigila la caída frente a la línea base, tiene el sentido correcto). El «Finishing Speed %» de Timeform (v final / v media frente al par de pista y distancia) no tiene umbrales publicados: en AVO será solo descriptivo con par propio [I]. Modelo óseo B: dt y solver siguen sin publicarse; f_BM(0) 0,61 y D*(0) 0 [E]; usar 0,911 (tabla 7) y no 0,852 (Discusión) del preprint de Anwar (estudio 2026-11-20 08:09).

## 3 ter. Pocos días de galope en 60 días (KB-1 1.2.0, regla A6B)
Choi & Parkin 2025 (EVJ 58:31–39, Seúl, 101 casos y 304 controles) [E]: en el modelo final, **≤ 2 días de galope en
los 60 días previos** (frente a 3–24) tiene OR 1,842 (IC 95 % 1,073–3,162) de tendinopatía del TFDS. La KRA solo
anota si el día fue de galope o de canter, sin velocidad ni distancia, así que «día de galope» = día con sesión rápida
del motor (≥ 100 m por encima de 0,838·v_carrera) es [I]. El estado lleva `dias_galope_60d`. Solo informa (INFO,
AVISO); no cambia el estado a VIGILAR.

**Regla A6C_COCIENTE_GALOPE (KB-1 1.9.0, motor 2.0.0-dev11).** Choi & Parkin 2025, sección 2.3 (fórmula leída en el
texto completo) [E]: cociente = (días de galope en los 60 d / días de galope en los 90 d) + 1, con el +1 fuera de la
fracción, recuentos brutos y las dos ventanas anidadas acabando en el **último trabajo rápido**. Va de 1 a 2; ≤ 1,6
(frente a > 1,6) tiene OR 2,190 (1,227–3,910) de tendinopatía del TFDS en el modelo final (tabla 2) [E]. ≤ 1,6 quiere decir
que menos del 60 % de los galopes de 90 días caen en los 60 últimos: el galope se está espaciando. En el motor [I]:
el día del último trabajo rápido entra en las dos ventanas; hace falta historia de 90 días antes de él, alguna sesión
en los últimos 7 días y que el último trabajo rápido sea de los últimos 30 días (`dias_vigencia_cociente_galope`).
Opciones: `cociente_galope_max` (1–2, por defecto 1,6). Salida: `cociente_galope {valor, dias_galope_60d,
dias_galope_90d}` o `null`. INFO · AVISO; es un factor asociado en casos y controles, no una predicción de lesión.

## 3 quater. Herramientas de línea base (KB-1 1.3.0, estudio extra del 19/11)
Funciones de `knowledge.h` para comparar a cada caballo consigo mismo. **Todavía no las usa ninguna regla** (faltan el
TE propio de cada métrica y la superficie anotada, incluida la playa por franja); la salida JSON no cambia.

| Función | Qué hace | Evidencia |
|---|---|---|
| `kb_robust_baseline(x, 12)` | mediana y MAD_s = 1,4826·MAD de las últimas 12 válidas (NaN se saltan) | 1,4826 = 1/Φ⁻¹(0,75) [E] |
| `kb_robust_z(x, b, min_scale)` | (x − m)/max(MAD_s, min_scale); atípico si > 3,5 (`KB_ROBUST_Z_OUTLIER`) | z modificado de Iglewicz & Hoaglin (NIST) [E] |
| `kb_shrink_mean(n, x̄, σ², μ_pop, τ²)` | media encogida hacia la cuadra (σ² dentro del caballo, τ² verdadera entre caballos) | Efron & Morris 1975 [E] |
| `kb_change_threshold(TE, n, SWC)` | max(2·TE·√(1 + 1/n), SWC) | 1,5–2·TE de Hopkins 2000 [E]; √(1 + 1/n) [cálculo] |
| `kb_cusum_upper(z, {k, h, fir, min_samples})` | S_t = max(0, S_{t−1} + z_t − k), alarma si S_t > h | ARL recalculados = NIST [E]; uso en caballos [I] |

ARL con k = 0,5 (unilateral): h = 4 → ARL0 ≈ 335 y ARL1(δ = 1) ≈ 8,4; h = 5 → 931 y 10,4; FIR (S0 = h/2) baja el ARL1
a 5,3 con h = 4. Los 168/465 son del CUSUM bilateral. Con muchas cartas (caballos × métricas × sentidos) usar h = 5 [I].
Valores de prueba: {6,9; 7,0; 7,1; 7,05; 6,95; 7,2; 6,85; 7,0} → mediana 7,0 y MAD_s 0,1112; shrinkage (n 3, x̄ 10,
σ² 0,04, μ_pop 9,6, τ² 0,09) = 9,9484; CUSUM de {0,2; 1,2; 1,5; 0,8; 1,6; 1,4; 1,1} → alarma en la 7.ª muestra.

**CUSUM autoiniciado (KB-1 1.4.0, estudio extra 2 del 19/11).** Con μ y σ estimadas de 5–20 sesiones, el CUSUM con
h = 4/5 no tiene el ARL0 nominal por caballo (simulación propia: con 10 sesiones y h = 4 el P10 del ARL0 es 23).
`kb_self_starting_z(x)` tipifica cada sesión frente a las anteriores (Hawkins 1987: ξ = Φ⁻¹(T_{n−2}(√((n−1)/n)·V)),
V = (x_n − x̄_{n−1})/s_{n−1}, n ≥ 3) y sus ξ se pasan a `kb_cusum_upper` con k = 0,5, h = 5 y `min_samples` 8–10 [I];
ARL0 339/930 con h = 4/5 (simulación propia). Prueba: {10,0; 10,4; 9,8; 10,9; 10,1; 12,0} → ξ_6 = 2,3292 (scipy).

**Reglas A7 y A8 aplicadas (KB-1 1.5.0, motor 2.0.0-dev7).** `kb_drift_down(x, {delta, k, h, warmup})` juzga la última
sesión frente a las **comparables** (mismo `superficie` anotado; sin anotar es otra superficie) y Training Analytics
añade sus avisos a `base_cientifica.reglas` de la sesión (y al estado si la sesión es de los últimos 7 días):

| Regla | Métrica | Umbral | Nivel |
|---|---|---|---|
| `A7_CAIDA_ZANCADA` | `TRABAJO.l_v1_m`, `l_v2_m` (zancada a la velocidad de referencia) | ≥ 0,10 m bajo la mediana de las ≤ 12 anteriores (≥ 5) en la última y en 2 de las 3 últimas, **o** CUSUM autoiniciado | VIGILAR · AVISO |
| `A8_CAIDA_VELOCIDAD_FINAL` | `v_ultimos_600m` del trabajo rápido más veloz | ≥ 0,20 m/s, mismo criterio | INFO · AVISO; VIGILAR si umbral y CUSUM a la vez |

Evidencia: Wong 2023 (HR 1,11 por 10 cm menos de zancada) y Schrurs 2024 (últimos 600 m) [E]; umbrales, 2 de 3 y CUSUM
[I]. CUSUM: k 0,5, h 5, sin alarmas en las 8 primeras comparables; las sesiones con S > 0,8·h no entran en la base
(simulación propia: falsa alarma 11,4 % en 100 sesiones; deriva de 3 DE detectada en ≤ 6 sesiones el 91,5 %).
Opciones (`base_cientifica`): `reglas_linea_base`, `caida_zancada_m`, `caida_v_600m`, `cusum_h`,
`cusum_calentamiento`, `sesiones_min_linea_base`. **A9 (V200/VHRmax) y A11 (ectopia) implementadas en el motor
2.0.0-dev29 / KB-1 1.27.0** con el ECG de la cincha 0.5.x: ficha `15_ECG_V200.md` (TE por defecto del 3 % NO VALIDADO;
ectopia siempre «candidato a revisar»).

**Estudio extra 3 (KB-1 1.6.0, motor 2.0.0-dev8, sin cambios de lógica).** Dos especificaciones nuevas, **PENDIENTE**:
- **Planificador semanal (capa 2), restricciones P1–P6** (`reglas.PLANIFICADOR_RESTRICCIONES_P1_P6`): trabajos rápidos
  por semana según la práctica (≈ 2 en maduros, 1,7 en 2 años, Morrice-West 2020 [E]), día libre, carreras cada
  17–21 d, vuelta tras > 60 d, P75 propio de la distancia rápida de 60 d y descansos anuales. No hay evidencia publicada
  de los días entre trabajos rápidos ni datos de árabes de llano: esas partes son [I].
- **A11 y detector de QRS** (`reglas.A11_ECG.nota_1_6_0`): ancla en el pico S (Van Steenkiste 2020 [E], reposo),
  prematuro ≥ 5–6 % de acortamiento del RR (Navas de Solis 2026 [E]), fases con recuperación 0–2 min, puerta de calidad
  > 10 % no interpretable por fase y salida siempre como «candidato a revisar».
Detalle: `knowledge/estudios/2026-11-19_extra3_planificador_semanal_ecg_a11.md`.

**Estudio extra 4 (KB-1 1.7.0, motor 2.0.0-dev9, sin cambios de lógica ni de constantes).** Auditoría de acceso de 9
fuentes (campos `acceso`, `verificado_fecha`, `pais`, `idioma`, `raza_fuente` en `base_cientifica.json`):
- Morrice-West 2025 es de **Tasmania** y da **HR**; su «carga baja» es fatiga ósea acumulada < 0,25 en las 4 salidas
  previas, así que el corte de A4 (2 sesiones en 28 d) es [I].
- Carrier 1998 (A5): RR 71/45 **solo para fractura de húmero**. Estberg 1996 (A3): 35 frente a 25 furlongs entre
  caballos; la rampa propia es [I]. Martig 2013: σ0 134,2 confirmada (caso sin lesión avanzada).
- Vermeulen & Evans: «diferencia media ≤ 2 %», no CV. Frick 2019: −6,1/+5,4 % es canter en cinta; corte de
  recuperación 6 % (S 88 %, E 97 %).
- Índice tendinoso: sigue sin OR de árabes; edad 3–4 años con tres fuentes (Turquía, Qatar); la carga solo se asocia
  a la gravedad. A9: TE propio del caballo, nunca mezclar cinta y pista ([I-raza], trotones).
Detalle: `knowledge/estudios/2026-11-19_extra4_auditoria_fuentes_tendon_arabes_v200_trotones.md`.

**Estudio extra 5 (KB-1 1.8.0, motor 2.0.0-dev10, sin cambios de lógica).**
- **Modelo óseo B:** `modelo_B_constantes.b` se corrige a **−0,02** con S_v = a·√(1 − f)·[1 − b(1 − f)] (Anwar 2026,
  tabla 9, y Hitchens 2018 [E]); f_BM(0) = **0,61** sin entrenar (Pan 2025 [E]). Sigue PENDIENTE: el paso de integración
  no se publica y la tabla 4 de Anwar no se reproduce sin su código.
- **Playa por franja** (`reglas.PLAYA_LINEA_BASE_PL1_PL6`, PENDIENTE): en PSI al galope el suelo cambia la zancada hasta
  0,186 m a la misma velocidad (Pfau 2024 [E]), más que el umbral de A7, así que las comparables deben ser de la misma
  franja; registro de marea, lluvia, humedad y nota del jinete.
Detalle: `knowledge/estudios/2026-11-19_extra5_modeloB_signo_b_playa_franjas.md`.

**Estudio horario 20/11 09:09 (KB-1 1.11.0, motor 2.0.0-dev13, sin cambios de lógica).**
- **A11:** Flethøj 2016 [E] (árabes de raid, [I-raza]): los cortes 20/10/4 % son acortamientos del RR escalonados por FC
  (< 60, 60–100, > 100 lpm) y el 4 % en ejercicio sobredetecta; se mantiene ≥ 5–6 % con FC > 100 lpm y el pendiente
  añade 10 %/20 % [I] para FC baja (solo INFO) y la FC pico sin prematuros (Navas de Solis 2026 [E]).
- **A9:** sin texto completo nuevo; VHRmax < 14,5 m/s (Gramkow 2006 [E-r]) solo informativo; no hay V200 publicada en
  árabes de llano, así que en árabes A9 dependerá solo de la línea base propia.
Detalle: `knowledge/estudios/2026-11-20_0909_v200_a9_ecg_a11_umbrales.md`.

**Estudio horario 20/11 10:08 (KB-1 1.12.0, motor 2.0.0-dev14, sin cambios de lógica).**
- **Índice tendinoso:** las OR de Takahashi 2004 (*JAVMA*) y Lam 2007 (*AJVR*) siguen [NV] (AVMA 403 en la sesión). Solo
  se conoce el sentido de los factores [E-r], que confirma A6/A6B/A6C. Se proponen [I] dos entradas cualitativas: lesión o
  exploración tendinosa previa, y peso en carrera alto para la cuadra. No hay pesos numéricos.
- **Árabes de llano:** fuentes en texto completo de Polonia y Turquía con trabajo rápido a 12,5–13,9 m/s en 800 m,
  2 sesiones intensas por semana y ≈ 42 % de enfermedad dorsal del metacarpo a los 3 años. Esto respalda los cortes
  relativos por caballo. Sin zancada, FC de carrera ni V200 publicadas.
Detalle: `knowledge/estudios/2026-11-20_1008_tendon_or_arabes_llano.md`.

**Estudio horario 20/11 11:10 (KB-1 1.13.0, motor 2.0.0-dev15, sin cambios de lógica).**
- **Regreso tras layup (planificador):** la evidencia está en los primeros 10–21 d de trabajo rápido tras ≥ 60 d sin él
  y es de fractura de húmero. Carrier 1998, PMID 9604029, da RR 71 y 45 sin IC y su DOI no está confirmado. Choi 2026
  (Corea) da OR 13,5 (5,5–33,1) en los primeros 20 d tras un layup > 60 d. Las dos fuentes solo se han leído por
  resumen [E-r]. Se propone **P7**, una ventana de reincorporación de 21 d (prudente 30 d) [I], sin implementar. No es
  una predicción de lesión.
- **Sensores 2025–2026:** Poinsard 2026 da una repetibilidad baja de la V200 en campo (ICC 0,50, trotones), lo que
  apoya que A9 siga siendo informativa. Van den Broek 2025 mide el sesgo de la curva en la zancada (LZ −2,1 %), que es
  del orden de la señal de A8. Li 2026 (EVJ) sigue sin leerse. No hay datos nuevos de árabes de llano.
Detalle: `knowledge/estudios/2026-11-20_1110_regreso_layup_sensores_2025_2026.md`.

**Estudio horario 20/11 12:10 (KB-1 1.14.0, motor 2.0.0-dev16, sin cambios de lógica).**
- **Playa por franjas:** se corrige la atribución del parámetro `playa_franjas`.
  - La humedad del 19 % frente al 13,5 % es de Crevier-Denoix 2011 (doi 10.1111/j.2042-3306.2010.00202.x).
  - El −59 % de impacto y el −50 % de frenado de Chateau 2011 son deceleraciones del casco, no fuerzas. El DOI de
    Chateau 2011 no está confirmado.
  - No hay cifras absolutas por franja ni coste fisiológico medido. PL1–PL6 siguen como diseño.
  - Fuentes nuevas: Porzio 2025 (árabes de raid en arena, Dubái, [I-raza]) y Graydon 2023 (cómo medir el suelo).
- **Parcial final (A8):** Legg 2025 (Nueva Zelanda) y Morrice-West 2020 dan la escala de la velocidad final, de
  16,4–16,6 m/s.
  - El ruido residual entre carreras es de ≈ 0,66 m/s (CV ≈ 4 %). Es un cálculo propio [I].
  - Ese ruido es mucho mayor que el umbral de 0,20 m/s, así que A8 sigue leyendo tendencias y no sesiones aisladas.
    No cambia el umbral.
Detalle: `knowledge/estudios/2026-11-20_1210_playa_franjas_parcial_final_200m.md`.

**Motor nocturno 01/12 (KB-1 1.37.0, motor 2.0.0-dev46, training 1.10.0): error típico propio RB1, TE2 y MV1.**
- `estado.error_tipico`: TE propio por métrica en bloques de repetibilidad (≥ 3 sesiones comparables, ≤ 7 d entre ellas,
  ≤ 21 d en total, temperatura anotada y |ΔT| ≤ 5 °C en las de FC) [E-r/I]; TE = DE intra-bloque agrupada en log
  (Hopkins 2000 [E]); CMD95 = 1,96·√2·TE (Poinsard 2026 [E]); TE mínimo 1 % [I]. TE2: 3 % en sesiones estandarizadas y
  4,5 % en las demás [E-r/I]. MV1: solo dentro del mismo método. A9 usa el TE propio de su línea base; A7/A8 informan si su
  umbral fijo queda dentro del ruido propio. RB1 PARCIAL (falta coste cardíaco y V150), TE2 y MV1 IMPLEMENTADO. Sin
  calibrar, nunca sube el estado. Ficha 15, §7 quater. Detalle:
  `knowledge/estudios/2026-12-01_motor_error_tipico_rb1_te2_mv1.md`.

**Motor nocturno 30/11 (KB-1 1.36.0, motor 2.0.0-dev45, training 1.9.0): velocidad final relativa VF1–VF3.**
- Regla `VELOCIDAD_FINAL_VF1_VF3` implementada en `estado.velocidad_final`: FS % = v final / v media × 100 del trabajo
  rápido más veloz (último 200 m en trabajos ≥ 600 m; últimos 600 m en trabajos ≥ 1000 m), definición de la Finishing
  Speed % de Timeform [E]; par propio del caballo (mediana de ≥ 4 comparables por superficie, franja, tipo, distancia
  ±25 %, PC2/GO1) [I]; último parcial de 200 m (unidad de Wong 2023 [E]) junto a su DE propia, sin umbral fijo [I].
  Sin calibrar, nunca sube el estado. Cierra los pendientes «velocidad final relativa» y «A8 200 m». Ficha 13,
  § Velocidad final relativa. Detalle: `knowledge/estudios/2026-11-30_motor_velocidad_final_vf1_vf3.md`.

**Motor nocturno 29/11 (KB-1 1.35.0, motor 2.0.0-dev43, training 1.8.0): peso corporal PE1–PE3 y SO1.**
- PE1–PE3 implementados en `estado.peso`: solo pesajes matinales en ayunas y nunca < 12 h tras un rápido [E-r/I-raza/I];
  desvío frente a la mediana propia de 7 d persistente ≥ 3 mañanas: AVISO ≥ 2 %, ALTO ≥ 4 % [I]; gracia de 3 d tras un
  transporte con pérdida esperada 0,5 %/h (Oikawa & Maeda 2011, PSI [E]). SO1 parcial: coincidencia de A9 con una
  bajada de peso persistente (Hamlin 2002, trotones [E-r/I-raza]). Sin calibrar, nunca sube el estado. Ficha 12,
  §5 septies.
- Auditoría dominical de 8 fuentes de reglas implementadas (Estberg 1996, Carrier 1998, Morrice-West 2025, Schrurs 2024,
  Vermeulen & Evans 2006, Hamlin 2002, Boston & Nunamaker 2000, Hyyppä 1997): ninguna cifra de umbral cambia; se precisan
  contextos (los HR de Morrice-West 2025 son de la tasa de fatiga ósea; en Hyyppä 1997 el glucógeno solo vuelve al basal
  a 72 h en uno de los dos ensayos, así que RT1 es un mínimo, no una garantía). Detalle:
  `knowledge/estudios/2026-11-29_motor_peso_corporal_pe1_pe3_so1.md`.

**Motor nocturno 28/11 (KB-1 1.34.0, motor 2.0.0-dev41, training 1.7.0): comparables por condiciones.**
- TC1–TC4 implementados: WBGT medido o estimado (aproximación del Bureau of Meteorology [E-r/I]), A9 y la cinética de la
  FC solo con |ΔT| ≤ 5 °C, «no comparable por calor» con WBGT ≥ 28 °C o ≥ 30 °C y humedad ≥ 70 %, y aclimatación de
  10 días (INFO). PC1–PC3: A7/A8 con |Δpeso del jinete| ≤ 3 kg y el mismo jinete si hay ≥ 8 comparables; peso cargado
  > 13 % como INFO. GO1: estratos de going en A7, A8, A9 y la cinética de la FC. Todo [I], sin calibrar, nunca sube el
  estado; sin coeficiente (TC5, PC4). Ficha 12, §5 sexies. Detalle: `knowledge/estudios/2026-11-28_motor_condiciones_tc_pc_go1.md`.

**Estudio horario 20/11 13:12 (KB-1 1.15.0, motor 2.0.0-dev17, sin cambios de lógica).**
- **Temperatura y humedad:** no hay coeficiente publicado en lpm/°C. El calor húmedo sube la FC submáxima (≈ +12 lpm
  a 7 m/s, Hargreaves 1999 [E-r]) sin cambiar la FC de pico (Ebisuda 2023 [E]), así que la V200 baja en calor sin
  pérdida de forma. Se propone TC1–TC5 [I]: comparables de A9 con |ΔT| ≤ 5 °C, «no comparable por calor» con
  WBGT ≥ 28 °C y transición de aclimatación de 10–14 d.
- **Peso cargado:** no hay coeficiente válido de peso a velocidad. En carrera, el peso está confundido con la calidad
  (Bugislaus 2004 [E]) y casi no cambia la zancada (Morrice-West [E]). Se propone PC1–PC4 [I]: comparables de A7/A8
  con |Δpeso| ≤ 3 kg y mismo jinete preferente, sin corrección.
- Árabes de carreras en llano: sin datos en ninguno de los dos temas.
Detalle: `knowledge/estudios/2026-11-20_1312_temperatura_peso_comparables.md`.

**Estudio horario 20/11 14:10 (KB-1 1.16.0, motor 2.0.0-dev18, sin cambios de lógica).**
- **Verheyen 2006 (A1/A2):** tres fuentes secundarias en texto completo (Morrice-West, manuscrito aceptado; Anwar,
  arXiv; Rosanowski 2018, con Verheyen como coautora) describen el hallazgo como **interacción**: canter (≤ 14 m/s)
  > 44 km **y** galope (> 14 m/s) > 6 km en un mes; el galope acumulado es protector en añojos [E-r]. Se propone
  VC1–VC4 [I]: combinada como LIMITAR, A1 aislada como AVISO, A2 aislada a INFO. No implementado: OR [NV] y cambia
  severidades (requiere aprobación).
- **V200:** no hay TE numérico publicado legible; Vermeulen & Evans 2006 dan diferencias medias ≤ 2 % [E-r] y
  Kobayashi 2000 +11 % en 5 meses en potros [E-r]. Se propone VT1–VT3 [I]: TE por defecto del 3 % «no validado»,
  aviso de artefacto si |ΔV200| > 5 % en un mes. Primera V200 de árabes adultos: 610 ± 26 m/min (Piccione 2004 [E],
  disciplina [NV]).
Detalle: `knowledge/estudios/2026-11-20_1410_verheyen_combinada_v200_te_japon.md`.

**Estudio horario 20/11 15:10 (KB-1 1.17.0, motor 2.0.0-dev19, sin cambios de lógica).**
- **Árabes de llano:** primer lactato publicado tras galope de entrenamiento de 1.200 m a 8–13 m/s: ≈ 2–22 mmol/L
  (Kędzierski 2007 [E], Polonia). Velocidad media en 1.400 m ≈ 13–14 m/s (Paksoy 2025 [E], Turquía; cálculo [I]).
  V200 9,5 m/s y V4 8,0–8,3 m/s en cinta de árabes no de carreras [E]. Todo queda como contexto, sin umbrales. La tabla
  S4 de Dąbrowska 2026 (BMC) sigue [NV].
- **Novedades 2026:** Anwar 2026 ya publicado en RSOS (versión final [NV]). Espil 2026 (pelvis, California [E-r])
  confirma más riesgo con poco trabajo desde el último layup (P7). Hall 2026 (StrideSAFE [E-r]): VPP bajo de una sola
  carrera y alto con 3 salidas seguidas; se propone NV1 [I], persistencia en 3 sesiones para subir severidad de
  A7/A8, sin implementar.
Detalle: `knowledge/estudios/2026-11-20_1510_arabes_lactato_novedades_2026.md`.

**Estudio horario 20/11 16:10 (KB-1 1.18.0, motor 2.0.0-dev20, sin cambios de lógica).**
- **Aceleración del tronco:** no hay ningún pico publicado en g a 16–18 m/s. Las referencias usan ±10–16 g en la cruz,
  el sacro o el sudadero (Pfau 2006 y Parsons 2008 [E]). Se estima ≈ 2,5–3,5 g en el cuerpo [I]: ±8 g bastaría, pero
  los golpes del montaje son [NV]. Contador de saturación: |a| ≥ 7,9 g e invalidar el tramo si > 0,1 % en galope [I].
  En la cincha BETA, ±16 g.
- **Cinética de la FC:** el descarte de 20–30 s en las mesetas de V200 es coherente (Mukai 2007 y Langsetmo 1997
  [E-r]). Se proponen CF1 (meseta ≥ 45–60 s cerca del galope de trabajo) y CF2 (τ de recuperación solo como tendencia
  propia; la de PSI de Hada 2007 es [NV] y solo hay τ de ponis), ambos [I].
Detalle: `knowledge/estudios/2026-11-20_1610_aceleracion_tronco_cinetica_fc.md`.

**Estudio horario 20/11 17:09 (KB-1 1.19.0, motor 2.0.0-dev21, sin cambios de lógica).**
- **Exactitud del GNSS/IMU a galope:** no hay ninguna cifra publicada de RTK a galope. La mejor referencia en carrera
  es ±0,15 m/s (TurfTrax, Spence 2008 [E-r]) y France Galop exige ≤ 25 cm de posición (Blache 2019 [E-r]). Las curvas y
  las aceleraciones degradan la velocidad GNSS (Parkes 2019 y Witte 2006 [E]). La longitud de zancada arrastra un error
  de ≈ 1–1,5 % [I], así que solo se compara por tramos de ≥ 100–200 m. Se propone GN1 [I].
- **Mano de galope** (corregido en KB 1.45.0: el 18,6 % es sobre todas las zancadas; en curva 17,3 % y en recta
  20,5 %): en curva, el 18,6 % de las zancadas va en mano incorrecta y el miembro interior pierde su mayor
  apoyo (Parkes 2020 [E]). En pistas antihorarias se fractura más la mano izquierda (RR 1,14, Peterson 2021 [E]). No hay
  ninguna exactitud publicada de detección con un solo sensor en el tronco: se propone ML1, experimental [I], y nunca
  como riesgo.
Detalle: `knowledge/estudios/2026-11-20_1709_exactitud_gnss_mano_de_galope.md`.

**Estudio horario 20/11 21:08 (KB-1 1.23.0, motor 2.0.0-dev25, sin cambios de lógica).**
- **Estado del terreno (going):** terreno firme = más riesgo (OR 1,29–1,73, Rosanowski 2018 y Morrice-West 2025 [E]) y
  más fatiga ósea por salida (Morrice-West 2022 [E]); blando = más zancadas a igual velocidad (Morrice-West [E]); el going
  oficial solo coincide el 51 % con el deducido del rendimiento (Northrop 2024 [E]); árabes de llano 14,45 m/s en césped
  frente a 13,52 en tierra (Yıldırım 2019 [E]). Propuesta GO1–GO4 [I] (estrato y covariable de comparables A7/A8).
- **Calentamiento y vuelta a la calma:** el calentamiento acelera la cinética del VO₂ y sube la FC a igual esfuerzo
  (Mukai 2010 en PSI [E-r]); su efecto en la V200 de campo no está publicado [NV]; la vuelta a la calma activa aclara antes
  el lactato con FC más alta. Propuesta WU1–WU4 [I] para A9 y CF2.
Detalle: `knowledge/estudios/2026-11-20_2108_going_terreno_calentamiento_vuelta_calma.md`.

**Estudio horario 20/11 22:09 (KB-1 1.24.0, motor 2.0.0-dev26, sin cambios de lógica).**
- **Lesiones de árabes de llano (Turquía):** en la serie del hospital de Şirinyer el tendón es el 63,7 % de las 216
  lesiones de árabes y la fractura el 61,5 % de las 337 de PSI (Yıldırım & Karaarslan 2025, TJVR [E]); es una serie
  hospitalaria, no un riesgo; la superficie y el punto de la carrera siguen [NV] (EVJ 2025 sin acceso). Duplicado
  fusionado y fuente reclasificada (AU1). Propuesta TA1–TA2 [I]: orden de presentación tendón/hueso por raza.
- **Repetibilidad de campo:** Poinsard 2026 estima la repetibilidad en bloques de ≥ 3 sesiones con ≤ 7 d entre ellas;
  el coste cardíaco y la recuperación de la FC son más repetibles que V180 [E-r, trotones]; sigue sin TE publicado de
  V200 en PSI/árabes. Propuesta RB1 [I] para el TE propio.
Detalle: `knowledge/estudios/2026-11-20_2209_lesiones_arabes_turquia_repetibilidad_v200.md`.

**Investigación nocturna 21/11 (KB-1 1.25.0, motor 2.0.0-dev27, sin cambios de lógica).**
- **Auditoría de 20 fuentes (14 mejoradas):** Poinsard 2026 en texto completo: su V200 es la velocidad en el **primer
  cruce** de 200 lpm mantenido ≥ 10 s, no una regresión FC–velocidad, y MDC95 = 1,96·√2·SEM (el SEM de recuperación
  9,4 lpm pasa de [I] a [E, trotones]). Pfau 2024 se midió en PSI castrados de outriders, no de carreras. En
  Morrice-West 2025 el HR 1,80 es de la carrera completa y la categoría media es la referencia (curva en U). Verkade
  2020 es mecánico (sin OR por raza) y Ter Woort 2023 publica κ (no sensibilidad/especificidad). Ningún umbral
  implementado cambia.
- **Árabes de llano:** FC ≥ 211–212 lpm en el galope de prueba a ~15,7 m/s (Polonia, Janczarek 2016 [E]); velocidades de
  carrera de 13,7–14,8 m/s (Turquía [E]); sigue sin V200 ni TE publicados de árabes de llano.
- **Cobertura mundial:** Japón, Corea, Golfo (sin datos de llano), Turquía, Polonia, Latinoamérica (lactato de PSI en
  Brasil), Sudáfrica (0,53–0,6 lesiones catastróficas por 1.000 salidas; < 1 semana entre carreras como riesgo), Nueva
  Zelanda (17 d entre salidas) y Hong Kong.
- Propuestas MV1 (método de V200 como atributo), FM1 (FCmax por defecto 210–215 lpm «no propia») y EC1 (arritmias del
  galope solo como «revisar»; prioridad a la recuperación) [I], sin implementar.
Detalle: `knowledge/estudios/2026-11-21_noche_auditoria_v200_metodo_fcmax_arabes_latam.md`.

**Investigación nocturna 23/11 (KB-1 1.29.0, motor 2.0.0-dev31, sin cambios de lógica).**
- **Auditoría de 9 fuentes (8 mejoradas):** las fuentes estadísticas de `kb_robust_z`, `kb_cusum_upper`,
  `kb_self_starting_z`, `kb_change_threshold` y `kb_shrink_mean` ya están leídas (NIST, Lombard & Hawkins, Hopkins 2000,
  Efron & Morris 1975). La tabla del NIST es del CUSUM unilateral (336 / 930; nuestra cadena de Markov da 335 / 931);
  los ARL bilaterales son cálculo nuestro. Davie 2026: ICC de la recuperación a 30 s 0,451 (no 0,42) y CV de la FC de
  galope ≈ 2,7 %. Spargo 2019: el 73,6 % es de las extremidades disecadas. Mukai 2007: los ± son EE.
- **Carga:** sin TRIMP ni ACWR validados en carreras; CG1–CG3 [I] solo descriptivos (TRIMP con FC propias, bandas
  GNSS de PSI, EWMA 7/28 d como «cambio relativo», nunca riesgo).
- **Edad y sexo:** ES1–ES3 [I]: μ_pop por edad y raza (PSI 2 / 3 / 4+; árabe 3 / 4 / 5+), sexo solo en la velocidad
  de carrera (≈ −0,4 % hembras), FCmax común con DE ≈ 8 lpm. **ES1 y ES3 IMPLEMENTADOS en 2.0.0-dev49 (KB 1.40.0):**
  `estado.prior_poblacional` (V200 contraída hacia el prior del estrato, percentil, FC máxima común 220 ± 8 con clases
  de plausibilidad); ficha 12 § 5 decies. ES2 sigue PROPUESTA: el motor no usa el sexo.
- **Índice tendinoso y TA1/TA2 (KB 1.41.0, motor 2.0.0-dev50):** `estado.indice_tendinoso` con 7 componentes
  cualitativos (edad, reentrada A6/A6B/A6C, antecedente del TFDS, suelo firme, verano, subida de CSA ≥ 10 %, fatiga en
  la sesión), banda por recuento sin pesos (PARCIAL: antecedente y ecografía solo por opción, sin calibrar) y orden de
  presentación tendón/hueso por raza (TA1/TA2 IMPLEMENTADO); ficha 12 § 5 undecies. Auditoría 05/12: Reardon de
  obstáculos es *Vet J* 2013 (online 2012); el corte ≥ 9,84 % de Beaumont solo está en fuente secundaria [NV] y se usa
  el ≥ 10 % del resumen.
Detalle: `knowledge/estudios/2026-11-23_noche_auditoria_estadistica_trimp_acwr_edad_sexo.md`.

**Investigación nocturna 22/11 (KB-1 1.28.0, motor 2.0.0-dev30, sin cambios de lógica).**
- **Auditoría de 12 fuentes (9 mejoradas, 7 a texto completo):** Reef 2014 y Marr 2020 confirman que no hay umbral
  numérico de prematuros (A11 sin cambios; Marr da alteraciones del ritmo, no causas). Ikeda 2019 solo tiene OR
  univariables. En Nomura 2019 el WBGT 28–33 °C es una norma externa citada. Morrice-West 2020 da 1,7 / 2,0 trabajos
  rápidos por semana y 2 descansos al año de unas 6 semanas (P1, P3 y P6 pasan a [E]). Georgopoulos & Parkin 2017 es
  de Norteamérica. La r −0,565 de Evans 1993 es de una prueba en cinta y solo por resumen. Ningún valor del motor cambia.
- **TE de V200:** sigue sin cifra de PSI o árabe en texto completo. Propuesta TE2 [I]: 3 % en condiciones iguales y
  4–5 % si no están estandarizadas.
- **Asia:** la JRA (informes institucionales) da una V200 de campo de 11,9 m/s en PSI en activo, unos +4–6 lpm por
  cada 1 % de pendiente y la métrica THR100 (200 s). Corea añade la ventana de 120–180 días para las fracturas de
  sesamoideos. El Golfo sigue sin datos de árabes de llano.
- Propuestas PD1 (pendiente como criterio de comparables), RC1 (THR100 informativo) y FW1 (FC de un calentamiento
  fijo como tendencia diaria) [I], sin implementar.
Detalle: `knowledge/estudios/2026-11-22_noche_auditoria_ecg_carga_cuesta_jra_te_v200.md`.

**Ficha de campo, A4 y base del planificador (KB-1 1.26.0, motor 2.0.0-dev28, TRAINING 1.1.0; cambio de lógica).**
- **A4_CARGA_BAJA_PRECARRERA → IMPLEMENTADO** como AVISO informativo (tabla de la sección 3); no sube el estado.
- **PL1 parcial:** con la franja de playa anotada (`pista.franja`), A7 y A8 solo comparan sesiones de la misma
  superficie **y** franja. Sin franja se comporta como antes. PL2–PL6 siguen pendientes (lluvia, TDR, penetrómetro).
- **Base del planificador (P1, P3, RT1, RT3, A4):** `estado.planificador` de la historia da los días rápidos de 7 d,
  los días desde el último y entre los dos últimos, la próxima carrera prevista con los días rápidos que faltan y las
  pautas: P1 (0 o > 3 días rápidos en una semana activa), RT1 (< 72 h entre rápidos), P3/RT3 (< 14 d entre carreras).
  Son pautas informativas [I]; P2, P4–P6 y DM1–DM4 siguen pendientes (capa 2).
- La ficha (tipo de sesión, going, marea, temperatura, humedad y pesos) se guarda en el resumen para calibrar GO1, PE1–PE3,
  TC/PC y RB1 con los datos de campo del PROTOTIPO (`docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md`); todavía no cambia
  ninguna regla.

**Estudio horario 20/11 20:08 (KB-1 1.22.0, motor 2.0.0-dev24, sin cambios de lógica).**
- **Recuperación tras el trabajo rápido:** el glucógeno tarda 48–72 h en reponerse (revisión [E], Hyyppä/Lacombe
  [E-r]; Minami 2009 discrepa con 24 h); CK/AST normales en ≤ 24 h, también en árabes de llano; propuesta RT1–RT3 [I]
  (≥ 72 h entre trabajos rápidos, día siguiente suave, aviso si otra carrera < 14 d).
- **Peso corporal:** pérdida aguda ≈ 2,7 % tras carrera y ≈ 1–1,3 % a 24 h (otras razas/disciplinas); el 2 % de SO1
  no está validado; propuesta PE1–PE3 [I] (solo pesaje matinal, persistencia ≥ 3 d, ALTO ≥ 4 %).
Detalle: `knowledge/estudios/2026-11-20_2008_recuperacion_trabajo_rapido_peso_corporal.md`.

**Estudio horario 20/11 19:08 (KB-1 1.21.0, motor 2.0.0-dev23, sin cambios de lógica).**
- **DMD (bucked shins) en 2 años:** la distancia rápida corta acumulada se asocia a menos DMD (Crawford 2021 [E]: HR
  0,89 por km a ~15 m/s; Boston & Nunamaker 2000 [E-r]) y los picos cortos de canter o galope largo a más (Verheyen
  2005 [E-ag]). Propuesta DM1–DM4 [I] para el planificador; sin datos de árabes; nunca predicción de lesiones.
- **Sobreentrenamiento (A9/A10):** «14–19 %» corregido a 19 % de tiempo hasta la fatiga (Utrecht, trotones [E]);
  Tyler-McGowan es 1999; el umbral de peso del 2 % es diseño [I]; VHRmax/FCmax no cambian con sobrecarga (Hamlin
  [E-ag]). Propuesta SO1–SO3 [I].
Detalle: `knowledge/estudios/2026-11-20_1908_dmd_potros_auditoria_sobreentrenamiento.md`.

**Estudio horario 20/11 18:09 (KB-1 1.20.0, motor 2.0.0-dev22, sin cambios de lógica).**
- **Modelo óseo B:** el dt y el solver siguen [NV] (código de Zenodo sin leer). La tabla 4 exacta del preprint de
  Anwar queda como vector de validación (`modelo_b_tabla4_anwar_preprint`) [E]; se mantiene 0,911 (0,852 solo en la
  Discusión) y el signo de b queda por confirmar (Pan 0,02 sin signo, Anwar −0,02).
- **Auditoría de fuentes:** 15 obras duplicadas marcadas con `duplicado_de` y 52 fuentes con campos obligatorios
  ausentes completadas como `SIN_AUDITAR`/`[NV]`; AU1 [I]: ninguna regla nueva se apoya en fuentes sin auditar.
Detalle: `knowledge/estudios/2026-11-20_1809_modeloB_tabla4_auditoria_fuentes.md`.

## 3 quinquies. Carga de entrenamiento descriptiva CG1–CG3 y FC máxima FM1 (KB-1 1.30.0, motor 2.0.0-dev34)
Solo **descriptiva** y nivel **INFO**: no hay TRIMP ni ACWR validados en PSI ni en árabes de carreras (el único
equino es de completo, Munsters 2020 [I-raza]); Impellizzeri 2020 [E-r] desaconseja usar el cociente para gestionar
lesiones. Nunca sube el estado, nunca es un riesgo ni un semáforo de lesión. Estudio:
`knowledge/estudios/2026-11-24_motor_carga_trimp_bandas_ewma.md`.

**CG1 · carga interna (análisis, `cardio.carga_interna`; cardio 1.1.0).** Con las épocas de 5 s válidas del ECG:

    ΔFC = clamp((FC − FC_reposo)/(FC_máx − FC_reposo), 0, 1)                [forma E-r; recorte I]
    TRIMP = Σ Δt(min) · ΔFC · b · e^(c·ΔFC)     b = 0,64, c = 1,92          [NV en equinos]
    sin ponderar = Σ Δt(min) · ΔFC ;  s > 180 y > 200 lpm ; s sobre FC_máx

FC de reposo 33 lpm (Ohmura y Jones 2017, 32,9 ± 3,5 lpm en PSI de 3–7 años [E-r]) y FC máxima 213 lpm (FM1,
210–215 [I]) por defecto, marcadas `POR_DEFECTO`; opciones del análisis `fc_reposo_lpm` (20–60) y `fc_max_lpm`
(150–260) → `CABALLO`. Se guarda el **histograma de FC** (segundos por intervalo de 5 lpm) para que la historia
recalcule el TRIMP de todas las sesiones con la misma FC de referencia.
*Ejemplo:* 10 min a 123 lpm con 33/213 → ΔFC 0,5 → 10 · 0,5 · 0,64 · e^0,96 = **8,357** UA (sin ponderar 5,0).

**FM1 (historia).** FC máxima propia = máximo de la FC pico de ≥ 3 trabajos rápidos (galope Verheyen ≥ 100 m o un
`TRABAJO_RAPIDO`) con ECG `BUENA` o `UTILIZABLE` → `PROPIA_HISTORIA`; si no, 213 «no propia».

**CG2 · carga externa (análisis, `trabajo_pista.base_cientifica.carga_externa`).** Bandas de Morrice-West 2020 [E]:
`LENTO` < 10, `MEDIO` 10–13,3, `RAPIDO_1` 13,3–14,4, `RAPIDO_2` 14,4–15,5, `RAPIDO_3` 15,5–16,8, `RAPIDO_4`
≥ 16,8 m/s; «trabajo rápido» = ≥ 13,3 m/s (también Wong 2023 [E]). En árabes los bordes se multiplican por
v_carrera/16,7 (14,5 → 8,68 / 11,55 / 12,50 / 13,46 / 14,59 m/s) [I-raza]. Totales de 7 y 30 días en la historia.

**CG3 · agudo/crónico (historia, `estado.carga_cg`).** EWMA (Williams 2017 [E-r]):
`EWMA_d = λ·carga_d + (1 − λ)·EWMA_(d−1)`, λ = 2/(N + 1): **0,25** (7 d) y **2/29 ≈ 0,0690** (28 d), por separado
para los metros rápidos y para el TRIMP; EWMA = 0 antes del primer día de la historia [I]; días sin sesión = 0.
Cociente solo con historia ≥ 28 días y ≤ 20 % de sesiones sin dato en la ventana crónica [I]; si no, `null` con
`motivo`. Monotonía de Foster 1998 [E-r] = media diaria de 7 d / DE poblacional [NV]; strain = carga de 7 d ×
monotonía. *Ejemplo:* 400 m rápidos cada 2 días durante 40 días → aguda 171,4, crónica 181,8 m/día, cociente 0,943.

| Parámetro (`carga_cg`) | Defecto | Etiqueta |
|---|---|---|
| `fc_reposo_lpm` / `fc_max_lpm` | 33 / 213 (o FM1) | E-r / I |
| `trimp_b` / `trimp_c` | 0,64 / 1,92 | NV |
| `fc_zona1_lpm` / `fc_zona2_lpm` | 180 / 200 | E (trotones) |
| `cobertura_min` | 0,80 | I |
| `dias_ewma_aguda` / `dias_ewma_cronica` | 7 / 28 | E-r |
| `dias_total_corto` / `dias_total_largo` | 7 / 30 | E |
| `fraccion_max_sin_dato` | 0,20 | I |
| `min_sesiones_fc_max` | 3 | I |

**Calibración pendiente (PROTOTIPO):** FC de reposo en box con la cincha 0.5.0 (5 min parado antes de montar), FC
pico de ≥ 3 trabajos rápidos por caballo, y ≥ 8 semanas seguidas de sesiones con ECG y GNSS para ver la dispersión
del cociente propio. b y c solo se podrán ajustar con prueba estándar y lactato (fuera del alcance del PROTOTIPO).

## 3 sexies. Planificador semanal, capa 2 (KB-1 1.31.0, motor 2.0.0-dev35, TRAINING 1.3.0)
La historia propone la semana siguiente en `estado.planificador.semana_siguiente` con **P1, P2, P4, P5, P6, P7, RT1,
RT2, RT3 (vía las carreras) y DM1–DM4**. Detalle, fórmulas, parámetros y ejemplos: ficha 12, §5 ter; estudio
`knowledge/estudios/2026-11-25_motor_planificador_semanal_capa2.md`. Todo **sin calibrar**: la propuesta y sus pautas son
informativas, no suben el estado del caballo y no predicen lesiones (`validado: false`).
- Práctica [E] (Morrice-West 2020: 2,0 / 1,7 rápidos por semana, 1,9–2,1 descansos de 6,3–6,6 semanas, 4,0 semanas de
  trabajo lento tras el descanso; Wong 2023: descansos cortos y frecuentes en 2 años), riesgo de la vuelta [E-r] (Carrier
  1998), P75 de 60 d [E-r] (Estberg 1998) y escalones en potros [E] (Oliveira 2006, n = 42). Separaciones, días
  alrededor de la carrera, topes y cortes de DM2: [I]. Árabes: extrapolación del PSI [I-raza].
- Reglas en la KB: `PLANIFICADOR_RESTRICCIONES_P1_P6` y `PLANIFICADOR_DMD_DM1_DM4` pasan a **IMPLEMENTADO** (sin
  calibrar); `RECUPERACION_RT1_RT3` a **IMPLEMENTADO** (RT2 en el plan).

## 3 septies. Playa por franjas: línea base PL2–PL6 (KB-1 1.32.0, motor 2.0.0-dev39, TRAINING 1.5.0)
La historia añade `estado.playa` (`nivel` INFO, `validado: false`, nunca cambia el estado). Solo usa sesiones con franja
(anotada en la ficha o automática de AVO BEACH) en los últimos 180 días. Código: `src/training/beach_baseline.cpp`.

| Regla | Cálculo | Parámetro (por defecto) | Etiqueta |
|---|---|---|---|
| PL2 | Ficha: `pista.humedad_suelo_pct`, `lluvia_48h_mm`, `nota_suelo`. Clase SECA ≤ 13 %, MEDIA, HUMEDA > 19 %. Marca `PL2_LLUVIA_RECIENTE` con ≥ 5 mm en 48 h | `playa.humedad_seca_max_pct` 13, `humedad_humeda_min_pct` 19, `lluvia_reciente_mm` 5 | cortes [E] en tierra (Pfau 2024), [I] en playa; lluvia [I] |
| PL3 | Pares (v_ref, zancada, frecuencia) de las 2 velocidades de referencia. Pendiente común dentro de franja b = Σ(v − v̄_f)(l − l̄_f) / Σ(v − v̄_f)². Zancada ajustada l*_f = l̄_f + b·(v_c − v̄_f), con v_c = mediana de las v. Efecto = l*_f − l*_ref (ref: ORILLA_FIRME si es utilizable). Igual con la frecuencia | `min_pares_pendiente_propia` 8, `dispersion_v_min_m_s` 0,5; sin ellos, b = 0,359 m y 0,018 Hz por m/s | pendientes [E] Pfau 2024 (PSI en tierra); efecto fijo [I] |
| PL4 | Impactos atípicos de la cincha por km de galope de trabajo; relativo = última / mediana de su franja (con ≥ 4 sesiones) | — | [I] |
| PL5 | Línea base por franja utilizable con ≥ 4 sesiones (zancada, frecuencia, v 600 m, V200, impactos/km, humedad: mediana y MAD). **A9 compara la V200 solo con sesiones de la misma franja** | `min_sesiones_franja` 4 | [I] (4–6 sesiones, sin dato publicado) |
| PL6 | Marcas INFO de los últimos 14 días: `PL6_RAPIDO_ORILLA_COMPACTA` (rápido en orilla firme con humedad ≤ 13 % o nota DURO), `PL6_CAMBIO_FRANJA_EN_GALOPE` (franja AUTO dominante < 70 % del trabajo), `PL6_CAMBIO_FRANJA` (rápido en otra franja que el rápido anterior de ≤ 7 días) | `humedad_compacta_max_pct` 13, `franja_dominante_min_pct` 70, `dias_cambio_franja` 7, `dias_marcas` 14 | [E] White Paper 2012 (humedad y cambio de superficie); cortes [I] |

**Ejemplo (prueba `entreno.beach_baseline_pl3_pl6`).** 4 sesiones en seca profunda con pares (13 m/s; 5,90 m) y
(15; 6,60) y 5 en orilla firme con (14; 6,60) y (16; 7,30). Pendiente propia b = 0,70/2 = 0,35 m por m/s (18 pares);
v_c = 14,5 m/s. Orilla: 6,95 + 0,35·(−0,5) = 6,775 m; seca: 6,25 + 0,35·0,5 = 6,425 m → efecto de la seca profunda
−0,35 m (frecuencia +0,065 Hz). Con la pendiente de Pfau (0,359): 6,7705 y 6,4295 m. Impactos de la orilla 1; 1,5;
1,5; 2; 3 /km → mediana 1,5; la última (3/km) es × 2,0 de su franja.

Lo que falta calibrar (protocolo de campo, §4): ≥ 4 sesiones por franja y caballo en Laredo, humedad con sonda TDR,
el TE propio por franja y el penetrómetro (PL2). La velocidad por zancada en PL3 (PL3B) y los picos en g (PL4B) están
en el §3 septies B (motor 2.0.0-dev71).
Detalle: `knowledge/estudios/2026-11-26_motor_playa_franjas_pl2_pl6.md`.

### 3 septies B. PL3B y PL4B: zancadas y pico vertical de la cincha por franja (KB-1 1.58.0, motor 2.0.0-dev71, TRAINING 1.29.0)
Cierra dos de los pendientes de PL3 y PL4 con datos que ya graba el PROTOTIPO (cincha XIAO + BNO085 y GNSS RTK de la
espalda). Por sesión, el resumen guarda los estadísticos suficientes de las zancadas de galope a v ≥ v_trabajo
(`training_stride_stats`, `src/training/beach_baseline.cpp`): n, medias y Sxx = Σ(v − v̄_s)², Sxl, Sxf, Sxp.

| Regla | Cálculo | Parámetro (por defecto) | Etiqueta |
|---|---|---|---|
| PL3B | Pendiente intra-sesión agrupada b = Σ_s Sxl_s / Σ_s Sxx_s (efecto fijo de la sesión; la sesión queda dentro de su franja). Sustituye a la de los pares en PL3 si hay ≥ 60 zancadas en ≥ 2 sesiones, DE de v intra-sesión √(ΣSxx / (N − S)) ≥ 0,5 m/s y 0 ≤ b ≤ 1 m por m/s (frecuencia −0,1…0,2 Hz por m/s). Origen `PROPIA_ZANCADAS` | `playa.pl3_zancadas` true, `min_zancadas_pendiente_propia` 60, `dispersion_v_zancadas_min_m_s` 0,5 | mínimos [I]; previa Pfau 2024 +0,359 m/s⁻¹ [E] |
| PL4B | Pico de la sesión p̄_s = media de los picos verticales no recortados (SAT1) y sin atípicos (> mediana + 6·1,4826·MAD, como IMPACTO_ATIPICO), con ≥ 20 zancadas. Pendiente propia b_p = ΣSxp / ΣSxx (≥ 60 zancadas, ≥ 2 sesiones, DE ≥ 0,5 m/s, \|b_p\| ≤ 1 g por m/s); sin ella b_p = 0 y solo sesiones con \|v̄_s − v_c\| ≤ 1 m/s. p*_s = p̄_s + b_p·(v_c − v̄_s), v_c = mediana de las v̄_s. Por franja mediana y MAD; efecto = mediana − la de ORILLA_FIRME (o la franja con más sesiones). Última sesión frente a su franja sin ella misma (≥ 4): marca INFO `PL4B_PICO_VERTICAL_FRANJA` con \|cambio\| ≥ 15 % y \|z\| ≥ 2 (z con 1,4826·MAD) | `pl4_pico_g` true, `min_zancadas_pico_sesion` 20, `pico_atipico_k` 6, `min_zancadas_pendiente_pico` 60, `pico_pendiente_max_g_por_m_s` 1, `pico_dv_max_sin_pendiente_m_s` 1, `pico_cambio_pct` 15, `pico_z` 2 | pendiente publicada **[NV]** (solo propia); cortes [I]; dirección del efecto del suelo [I-raza] Chateau 2011 (casco, trotones al trote) |

**Por qué no hay pendiente publicada del pico.** Ninguna fuente primaria leída da el pico vertical del tronco al galope
frente a la velocidad: Witte 2006 [E] estima que la fuerza máxima del miembro sube con la velocidad (tabla 1), pero
Parsons 2008 y Pfau 2006 [E] ven que el desplazamiento vertical de la cruz baja; el signo no se puede suponer. Por eso
la pendiente es solo la propia y, sin ella, solo se comparan sesiones a velocidades parecidas.

**Ejemplo (prueba `playa_pl4b.pl3b_pl4b_baseline_by_hand`).** 5 sesiones en orilla firme (v̄ 14 m/s; picos 2,00 2,10
2,05 1,95 2,00 g) y 5 en húmeda profunda (v̄ 13; 1,60 1,70 1,65 1,70 2,10 g), 40 zancadas cada una con Sxx 40 y
pendientes 0,38 m y 0,05 g por m/s. PL3B: b = 0,38 (400 zancadas, DE √(400/390) = 1,01 m/s). PL4B: v_c = 13,5;
orilla −0,025 g → mediana 1,975 g; húmeda +0,025 g → 1,725 g; efecto de la húmeda −0,25 g. La última (2,125 g) frente a
1,70 g (MAD 0,025) = +25 %, z = 11,5 → marca INFO.

Lo que falta calibrar: TE propio del pico por franja (≥ 3 sesiones seguidas en la misma franja y velocidad), la
pendiente propia del pico con arrancadas a varias velocidades, y comprobar con vídeo que los cambios vienen del suelo y
no de la colocación de la cincha. Nunca cambia el estado ni es una medida de carga del miembro.
Detalle: `knowledge/estudios/2026-12-22_motor_playa_zancadas_pico_pl3b_pl4b.md`.

## 3 octies. Cinética de la FC: CF1, CF2, WU1–WU4, FW1 y RC1 (KB-1 1.33.0, motor 2.0.0-dev40, cardio 1.2.0, TRAINING 1.6.0)
Regla nueva `CINETICA_FC_CF1_CF2` (IMPLEMENTADO); `RECUPERACION_RC1` pasa a IMPLEMENTADO; `CALENTAMIENTO_WU1_WU4` y
`CALENTAMIENTO_FW1` a PARCIAL; parámetro `cinetica_fc`. Fórmulas, parámetros, etiquetas y ejemplo numérico en la ficha
15, §7 ter. Evidencia: Langsetmo 1997 (τ del VO2 10,0 y 20,7 s) [E-r], Rugh 1992 (ponis, biexponencial) [E-r], Hada
2007 (τ de la FC en PSI baja con el entrenamiento; sin cifra leída) [E-r], Yamanobe 1993 (FC del calentamiento fijo)
[E-r], JRA informe 134 (THR100, 200 s) [OFICIAL]; todos los cortes y umbrales son [I]. Todo INFO: no sube el estado.
Estudio: `knowledge/estudios/2026-11-27_motor_cinetica_fc_cf_wu_rc1.md`.

## 3 nonies. Calidad de la velocidad GNSS GN1 (KB-1 1.38.0, motor 2.0.0-dev47)
GN1 pasa a **PARCIAL** (regla `GNSS_CALIDAD_GN1`, parámetro `calidad_velocidad`): épocas en curva (R < 200 m con
\|κ\| ≥ 2σκ) o con \|a\| ≥ 0,5 m/s² = velocidad de confianza reducida; geometría RECTA/CURVA/MIXTA de cada parcial y del
último 200 m de cada trabajo; mesetas de la V200 en baja confianza marcadas (excluirlas es opción); VF2/VF3 comparan el
último 200 m solo con la misma geometría. 200 m es la definición de recta de Parkes 2020 [E]; el resto de cortes es [I] y
está sin calibrar. Detalle, fórmulas y ejemplo en la ficha 13 (§ Calidad de la velocidad GNSS GN1). Falta: zancada solo
por tramos ≥ 100–200 m, velocidad solo-IMU como relleno de cortes, geometría en la línea base de A8 y en el TE del último
200 m, y la calibración con fotocélulas.

## 3 decies. Pendiente PD1 (KB-1 1.39.0, motor 2.0.0-dev48)
PD1 pasa a **IMPLEMENTADO sin calibrar** (regla `PENDIENTE_PD1`, parámetro `pendiente`): perfil LLANO / SUBIDA / BAJADA /
ONDULADO del trabajo rápido de referencia desde la altitud RTK FIXED (regresión altitud–distancia, tramos ≥ 200 m con ≥ 70 %
de cobertura; cortes 1 % y 2 % [I]), «cuesta» en la ficha de campo, comparables por perfil en A7, A8, A9, VF, RB1 y la
cinética de la FC, y FC orientativa +4–6 lpm por 1 % en subida (JRA [E, OFICIAL]). Fuentes nuevas: Parsons 2008 parte I
[E] (zancada en 8–12 % frente a 0–2 %) y la hoja de datos del ZED-F9P [E]. Sin corrección de la V200. Detalle, fórmulas y
ejemplo en la ficha 13 (§ Pendiente del recorrido PD1). Falta calibrar con una cuesta de perfil conocido.

## 3 undecies. Persistencia NV1 y SO1 con comportamiento (KB-1 1.42.0, motor 2.0.0-dev51)
NV1 pasa a **IMPLEMENTADO sin calibrar** (regla `PERSISTENCIA_NV1`, parámetro `persistencia`): A7/A8 solo VIGILAR con la
caída en las 3 últimas comparables seguidas (Hall 2026 [E-r]; traslado a sesiones de trabajo [I]). SO1 suma la señal de
comportamiento (≥ 2 valoraciones CANSADO/RARO/MAL/IRRITABLE/NO_COMPLETA en 14 d [I]) y el recuento de señales
coincidentes; sigue PARCIAL (faltan SO2, SO3 y calibrar). Fuente nueva: Bruin 1994 [E-ag]. **Auditoría dominical
(06/12):** Hall 2026 (reseña; 53 fracturas frente a 23 + 31 caballos sin resolver; no confundir con Mc Sweeney 2025),
Tyler-McGowan 1999 (conducta distinta; ingesta sin cambio), Hamlin 2002 (sin % de V200 ni de peso en el resumen),
McGowan & Whitworth 2008 (ningún marcador aislado; conducta como signo precoz), Tyler 1996 (VO2max igual en control y
sobrecarga; bajan VCO2 y RER), Schrurs 2024 (texto completo: velocidad EN los últimos 600 m, p < 0,008) y Espil 2026
(sin OR en el resumen). Ningún umbral del motor cambia. Detalle en la ficha 12 (§ 5 duodecies) y en
`knowledge/estudios/2026-12-06_motor_persistencia_nv1_so1.md`.

## 3 duodecies. SO3: peso del potro frente a su tendencia de crecimiento (KB-1 1.43.0, motor 2.0.0-dev52)
SO3 pasa a **PARCIAL sin calibrar** (regla `SOBREENTRENO_SO1_SO3`, parámetro `peso_crecimiento_so3`): en potros
(edad ≤ 2) el último pesaje válido se compara con su tendencia propia (recta de 56 d que acaba 7 d antes; ≥ 6 pesajes en
≥ 21 d; pendiente negativa recortada a 0) con la persistencia y los cortes de PE2 [I]. La bajada frente a la tendencia
cuenta como señal de peso de SO1. Fuentes nuevas: Onoda 2013 [E] (crecimiento compensatorio de primavera hacia los 26
meses), Tozaki 2017 [E] (peso de carrera 468,8 → 473,9 → 478,8 kg de 2 a 4 años, transversal) y Takahashi 2017 [E-r]
(≈ 30 kg en la vida deportiva y variación estacional). Faltan SO2 y calibrar. Detalle en la ficha 12 (§ 5 terdecies) y
en `knowledge/estudios/2026-12-07_motor_peso_crecimiento_so3.md`.

## 3 terdecies. Going y estado del terreno GO2–GO4 (KB-1 1.44.0, motor 2.0.0-dev53)
La regla `GOING_GO1_GO4` pasa a **IMPLEMENTADO sin calibrar** (parámetro `going_go2_go4`): GO2 ajusta la zancada a la
velocidad de referencia por el going (pendiente propia o, en césped, prior de la tabla 3 de Morrice-West 2020, leída
el 08/12 en el manuscrito de autor [E]; conversión a metros [I]); GO3 registra la fuente del going y la penetración y
avisa del going oficial (51 %, Northrop 2024 [E]); GO4 marca la mejora de los últimos 600 m en firme (Morrice-West 2022,
Rosanowski 2018 [E]; corte [I]). Todo INFO; nunca cambia el estado ni predice lesiones. Se corrige la versión de la
entrada del historial del 07/12 (1.43.0). Detalle en la ficha 12 (§ 5 quaterdecies) y en
`knowledge/estudios/2026-12-08_motor_going_go2_go4.md`.

## 3 quaterdecies. Mano de galope ML1 (KB-1 1.45.0, motor 2.0.0-dev54)
Regla `MANO_GALOPE_ML1` (PARCIAL, [I], EXPERIMENTAL): `trabajo_pista.mano.ml1` reparte la mano de LEAD_V1 por sentido de
la curva, recta y tiempo, con el sentido de la pista por opción, ficha o deducido; `estado.mano_galope` compara la última
sesión con el signo fijado frente a la mediana de ≥ 3 comparables del mismo sentido (cambio ≥ 10 pp [I]) y sugiere el
signo a fijar. Contexto [E] (no umbral): Parkes 2020, 17,3 % en curva y 20,5 % en recta en mano de fuera (corrección
del 18,6 %, que es sobre el total). INFO, nunca cambia el estado ni es un riesgo de lesión. Detalle en la ficha 13,
§ C bis, y en `knowledge/estudios/2026-12-09_motor_mano_galope_ml1.md`.

## 3 quindecies. Coste cardíaco CC1 (KB-1 1.46.0, motor 2.0.0-dev56)
- Regla `COSTE_CARDIACO_CC1` (PARCIAL) y parámetro `coste_cardiaco_cc1`. Latidos por metro en trabajo submáximo como
  tendencia del propio caballo, y V150. Completa lo que faltaba de RB1.
- Evidencia: Poinsard 2026 [E, trotones I-raza] (ICC 0,67 en el primer bloque y 0,23 en el segundo; CMD95 0,04
  latidos/m); pendiente FC–velocidad de las medias de Lee 2019 en PSI [E medias, I uso]. En PSI y árabes de llano no se
  ha encontrado ni repetibilidad ni efecto del entrenamiento publicados [NV]. Cortes [I].
- INFO, nunca cambia el estado. Ficha 15, §7 quinquies; estudio `2026-12-10_motor_coste_cardiaco_cc1.md`.

## 3 sexdecies. Coeficientes propios TC5 y PC4 (KB-1 1.47.0, motor 2.0.0-dev57)
- Reglas `TEMPERATURA_TC1_TC5` y `PESO_CARGADO_PC1_PC4` (siguen PARCIAL) y parámetro `coeficientes_propios_tc5_pc4`.
  Coeficiente por caballo de ln(V200) y de la FC del canter a igual velocidad frente a la temperatura (TC5), y de la v
  de los últimos 600 m y de la zancada frente al peso del jinete, con la diferencia entre jinetes (PC4).
- Evidencia: solo para el signo esperado (Hargreaves 1999 [E-r]: mismos caballos en julio y septiembre, +12 lpm a
  7 m/s; Ebisuda 2023 [E]; Lee & Park 2011, Bugislaus 2004 y Schrurs 2022 [E]). Ningún coeficiente publicado en PSI ni
  árabes [NV]; método, mínimos y cortes [I].
- Se informa y nunca se aplica; INFO, nunca cambia el estado. Ficha 12, §5 sexdecies; estudio
  `2026-12-11_motor_coeficientes_propios_tc5_pc4.md`.

## 3 septdecies. Ectopia EC1 (KB-1 1.48.0, motor 2.0.0-dev58)
- Regla `ECG_EJERCICIO_EC1` pasa de PROPUESTA a PARCIAL; parámetro `ectopia_ec1`. Fiabilidad de lectura por fase y
  orden de lectura con la recuperación primero en `cardio.ectopia.ec1`; tendencia propia de candidatos por 1000 latidos
  en `estado.ectopia` (Poisson frente a la línea base del caballo, estratos con y sin fase MAXIMA).
- Evidencia: Trachsel 2011 [E-r, warmblood I-raza] releído en agregador (acuerdo 0–20 % en ejercicio, 18–82 % en la
  recuperación de 0–5 min, 55–100 % en la de 6–45 min); Ter Woort 2023 y van Erck-Westergren 2026 [E]. Estratos,
  Poisson y cortes [I].
- INFO; nunca cambia el estado ni el nivel de A11 ni es un diagnóstico. Ficha 15, §6 bis; estudio
  `2026-12-12_motor_ectopia_ec1.md`.

## 3 octodecies. Capa 3 del planificador EX1–EX3 y auditoría dominical (KB-1 1.49.0, motor 2.0.0-dev59)
- Regla nueva `PLANIFICADOR_EXPLICACION_EX1_EX3` (PARCIAL); parámetro `planificador_explicacion_ex1_ex3`. Explicación
  por día con etiquetas, confianza EX2, proyección de A1/A2 con la semana propuesta (EX1) y guarda de la V200 (EX3).
  Ficha 12, § 5 ter bis.
- Evidencia: umbrales de Verheyen 2006 [E-r] (auditado: la fuente da canter y galope juntos); TE de V200 3 % [E-r/I];
  cortes de confianza, 90 % y tope [I]. INFO; nunca cambia la propuesta ni el estado.
- Auditoría dominical (8 fuentes; ningún umbral cambia): Verheyen 2006 y 2005, Gramkow & Evans 2006, Langsetmo 1997
  y Hiraga 1995 confirman; Kobayashi 1999 no da V200 por edad → el prior PSI_2 de 10,95 m/s se documenta como punto
  medio [I] de 10,4 y 11,5 m/s; Coleman 2002 y Warren-Whelen 2002 inaccesibles → cortes de PE2 [I]. Estudio
  `2026-12-13_motor_planificador_capa3_explicacion.md`.

## 3 novodecies. Longitud de zancada por tramos ZT1 (KB-1 1.50.0, motor 2.0.0-dev62)
- Regla nueva `ZANCADA_TRAMOS_ZT1` (PARCIAL); parámetro `zancada_tramos_zt1`; completa la parte de zancada de GN1.
  Longitud = distancia RTK / zancadas integradas de la cadencia de la cincha en tramos de ≥ 200 m [I], con incertidumbre,
  confianza GN1, plausibilidad 5,3–9,2 m a ≥ 12,57 m/s [E] y contraste con las marcas STRIDE_V2 [I]. Ficha 13.
- Fuente revisada en texto completo: Morrice-West 2020 (manuscrito de autor): el corte de velocidad del filtro es
  12,57 m/s (la tabla del estudio 20/11 decía 12,6). INFO sin calibrar; nunca cambia el estado. Estudio
  `2026-12-14_motor_zancada_tramos_zt1.md`.

## 3 vicies. Saturación de la cincha SAT1 y error típico propio del peso PE4 (KB-1 1.51.0, motor 2.0.0-dev63)
- Regla nueva `CINCHA_SATURACION_SAT1` (PARCIAL): muestra saturada con |a| ≥ 7,9 g por eje bruto [I] (BNO085 ±8 g,
  hoja de datos BNO080 [E]); si un tramo de galope supera el 0,1 % [I], los picos de sus zancadas no son fiables. Cierra el
  pendiente del contador de saturación (estudio 20/11 16:10). Ficha 13.
- Regla nueva `PESO_ERROR_TIPICO_PE4` (PARCIAL): TE = DE de las diferencias entre pesajes válidos consecutivos (≤ 2 d,
  60 d, ≥ 6 pares) / √2 (Hopkins 2000 [E]); CMD = 1,96·√2·TE; INFO si el 2 % de PE2 queda por debajo. Ficha 12 §5 vicies.
- Fuentes nuevas: `HILLCREST_BNO080_DATASHEET` (OFICIAL) y `DUREN_KER_INTESTINO_EJERCICIO` (texto completo, revisión).
  Sin error típico publicado del peso matinal en PSI ni árabes [NV]. Estudio `2026-12-15_motor_saturacion_sat1_peso_pe4.md`.

## 3 duovicies. Tendencia propia de la zancada por tramos ZT2 (KB-1 1.52.0, motor 2.0.0-dev64)
- Regla nueva `ZANCADA_TENDENCIA_ZT2` (PARCIAL): longitud de zancada por tramos de ZT1 llevada a la velocidad de la última
  sesión con pendiente propia o publicada (galope 0,359 m por m/s, Pfau 2024 [E]; trote 0,46 m por m/s, Gmel 2024
  [E, I-raza]); CMD95 con TE propio o 2 % por defecto [I]; cambio sostenido en 3 sesiones. Cierra el pendiente de ZT1
  «tendencia propia de la longitud a velocidad estandarizada». Ficha 13.
- Fuente nueva `GMEL_2024_TROTE_CINTA` (texto completo, repositorio de Utrecht); nota nueva en `PARKES_2019_ANIMALS` (ICC de
  la duración de zancada 0,48 a los 2 años). Sin error típico entre días publicado para la longitud de zancada [NV].
  Estudio `2026-12-16_motor_zancada_tendencia_zt2.md`.

## 3 tervicies. Relleno de cortes cortos del GNSS con la cincha RI1 (KB-1 1.53.0, motor 2.0.0-dev65)
- Regla nueva `RELLENO_IMU_RI1` (PARCIAL) y parámetro `relleno_imu_ri1`: cortes de ≤ 3 s rellenados con v = f·L (cadencia
  de la cincha y longitud anclada en los bordes), con filtros de estabilidad [I] y el rango plausible de Morrice-West 2020
  [E]; solo informativo. Cierra la parte «velocidad solo-IMU como relleno de cortes» de GN1. Ficha 13.
- Fuentes nuevas `DARBANDI_2021_IMU_VELOCIDAD` (texto completo, PMC) y `HEGLUND_TAYLOR_1988` (editor, sin tablas); nota
  nueva en `SCHMUTZ_2020_IMU_VELOCIDAD`. Frecuencia de cortes de GNSS en hipódromos sin cifra publicada [NV]. Estudio
  `2026-12-17_motor_relleno_imu_ri1.md`.

## 3 quatervicies. Perfil aceleración–velocidad in situ PA1 (KB-1 1.54.0, motor 2.0.0-dev66)
- Regla nueva `PERFIL_ACELERACION_PA1` (PARCIAL) y parámetro `perfil_aceleracion_pa1`: envolvente superior (v, a) de cada
  sesión desde la trayectoria GNSS con modelo lineal (A0, S0; Morin 2021 [I-raza]) y de potencia (a·v; Williams 2009
  [I-raza]); solo informativo. Ficha 13.
- Fuentes nuevas `WILLIAMS_2009_ACELERACION` (texto completo, PMC), `MORIN_2021_PERFIL_AV` (método leído en la descripción
  de Alonso-Callejo 2022) y `ALONSO_CALLEJO_2022_PERFIL_AV` (texto completo, PMC). Perfil A–V publicado en PSI o árabes:
  no encontrado [NV]. Estudio `2026-12-18_motor_perfil_aceleracion_pa1.md`.

## 3 quinvicies. Verheyen combinada en sombra VC1–VC4 y WU3B (KB-1 1.55.0, motor 2.0.0-dev67)
- **VC1–VC4 en sombra** (`A1A2_VERHEYEN_COMBINADO` PROPUESTO → PARCIAL). En cada evaluación de la base, con contadores de
  Verheyen (raza con `v_carrera`), se calcula en la ventana de 30 d:
  `fraccion_canter = canter_km / 44` y `fraccion_galope = galope_km / 6` (umbrales de A1 y A2, [E-r]) y el estado
  `AMBOS_SUPERAN` (los dos > 1), `SOLO_CANTER`, `SOLO_GALOPE`, `CERCA_AMBOS` (los dos ≥ `vc1_fraccion_cerca` = 0,90 [I]) o
  `DENTRO`. Se escribe la acción **vigente** de A1/A2 y la que **propondrían** VC1 (combinada LIMITAR), VC2 (A1 aislada
  AVISO a partir de 40 km) y VC3 (A2 aislada INFO) [I]. Con `AMBOS_SUPERAN` sale la marca `VC1_COMBINADA_30D` (INFO,
  AVISO) con el texto de VC4 («patrón asociado a más riesgo en una cohorte del Reino Unido; NO VALIDADA»). **A1 y A2 no
  cambian de severidad**: aplicar VC2/VC3 necesita la aprobación del usuario. Opciones `base_cientifica.vc1_combinada`
  (true) y `vc1_fraccion_cerca` (0,5–1).
  Ejemplo (prueba `vc1.verheyen_combined_shadow_states`): 1600 m/d de canter y 250 m/d de galope durante 30 d → 48 km y
  7,5 km, fracciones 1,0909 y 1,25, `AMBOS_SUPERAN`; vigente A1 LIMITAR y A2 LIMITAR; propuesta VC1 LIMITAR, A1 AVISO, A2
  INFO. Con 1350 y 185 m/d → 40,5 km (0,9205) y 5,55 km (0,925): `CERCA_AMBOS`, A1 vigente AVISO.
- **WU3B** (intensidad del calentamiento, `CALENTAMIENTO_WU1_WU4`): ficha 15, §7 ter.
- Sin fuentes nuevas: la evidencia ya estaba auditada (Verheyen 2006 por resumen y 3 secundarios en texto completo;
  Mukai 2010 por resumen). Estudio `2026-12-19_motor_verheyen_sombra_vc1_wu3b.md`.

## 3 sexvicies. Fatiga ósea con la zancada medida ZF1–ZF2 y auditoría dominical (KB-1 1.56.0, motor 2.0.0-dev68)
Regla nueva `FATIGA_OSEA_ZANCADA_MEDIDA_ZF1_ZF2` (**PARCIAL, EN SOMBRA, INFO sin calibrar**). Cierra el `pendiente` del
parámetro `frecuencia_zancada_modelo` («sustituir por la duración de zancada medida por la cincha») sin tocar el índice
oficial: A3, A5, el planificador y el estado siguen con la frecuencia del modelo.

**ZF1 (por sesión, `trabajo_pista.base_cientifica.fatiga_osea.zancada_medida`).** En las zancadas de galope que detecta la
cincha (STRIDE_V2) con velocidad en el rango validado del hueso (12,57–25 m/s):

```
n_med = nº de zancadas medidas            n_mod = Σ f(v_i)·dur_i        f(v) = 1,7052 + 0,0305·v + 0,0004·v² [E, Witte 2006]
D_med = Σ 1/Nf(v_i)                        D_mod = Σ f(v_i)·dur_i·1/Nf(v_i)
razon_ciclos = n_med / n_mod     razon_dano = D_med / D_mod     cobertura = Σ dur_i / tiempo validado de la sesión
pct_zancada_medida = 100·(SBFL_modelo − D_mod + D_med)            (lo no cubierto por la cincha sigue con el modelo)
```

| Parámetro (opción `zancada_medida_osea`) | Valor | Etiqueta |
|---|---|---|
| `min_zancadas` | 20 | [I] |
| `cobertura_min` | 0,30 | [I] |
| `aviso_pct` (COMO_EL_MODELO si \|razón − 1\| < aviso) | 5 % ≈ 2 DE entre caballos (2,8 %, Morrice-West 2020 EVJ) | [E] contexto, [I] corte |

Estados: `DESACTIVADO`, `SIN_ZANCADAS`, `POCAS_ZANCADAS`, `COBERTURA_BAJA`, `COMO_EL_MODELO`, `MAS_CICLOS`, `MENOS_CICLOS`.
**Ejemplo** (prueba `bone_cadence.zf1_reference_by_hand`): 60 s a 15 m/s (f_modelo 2,2527 Hz) y 100 zancadas medidas a
2,4 Hz → cubren 41,667 s (cobertura 0,694); el modelo pondría 93,86 zancadas → razón 1,0654 (+6,5 %, `MAS_CICLOS`);
índice con zancada medida +4,54 % sobre el oficial. En la sesión sintética de `pista.zf1_measured_strides_end_to_end`
(f = 1,75 + 0,04·v) la razón sale 1,0405 → `COMO_EL_MODELO`.

**ZF2 (historia, `estado.cadencia_osea`).** Factor propio = mediana de `razon_ciclos` de las ≤ 10 sesiones válidas de ZF1
en 120 d (≥ 3) [I]; DE entre sesiones en puntos %; `DISPERSO` si la DE > 6 [I] (≈ caída de la frecuencia por fatiga,
5–6 %, Takahashi 2021 [E-r]); si no, `COMO_EL_MODELO` / `MAS_CICLOS` / `MENOS_CICLOS` con el mismo 5 %. Con factor se
informa la fatiga ósea de 7 d «con zancada propia» = Σ7d %SBFL oficial × factor. Opción `cadencia_osea` (`aviso_pct`,
`dispersion_max_pct`, `dias_ventana`, `min_sesiones`, `max_sesiones`). **Ejemplo** (`bone_cadence.zf2_reference_by_hand`):
razones 1,04 / 1,08 / 1,06 / 1,07 → factor 1,065 (+6,5 %, `MAS_CICLOS`), DE 1,71 puntos; índice de 7 d 0,9 % → 0,9585 %.

Hallazgo de la noche: con los coeficientes impresos de Witte 2006 (fig. 5) el modelo da 2,339 Hz a 17 m/s, mientras el
texto da 2,41 Hz (≈ 3 % menos ciclos a ritmo de carrera; probable redondeo de b2). Es otra razón para comparar con la
zancada medida; el índice oficial no cambia sin aprobación del usuario.

Calibración pendiente (PROTOTIPO): validar STRIDE_V2 frente a vídeo ≥ 120 fps en galope rápido (no hay validación
publicada de IMU en el tronco a galope de carrera [NV]; a canter el error es < 1 %, Nankervis 2008 [E-r, I-raza]) y
≥ 6 sesiones rápidas (≥ 12,57 m/s) por caballo con cincha bien colocada.

**Auditoría dominical (7 fuentes, sin cambios de umbral).** `TAKAHASHI_2017_PESO_ESTACIONAL` pasa a texto completo:
amplitud estacional del peso 7 kg (machos), 8 (castrados) y 6 (hembras) y meses de pico corregidos (tabla 2); PE2 (2 %)
queda por encima de esa amplitud. `LUNGU_2026` corregido: con 48 h también hay efecto acumulado en caballos acondicionados
(la excepción de 48 h de RT1 queda sin apoyo; el motor ya no la aplicaba). `WILLIAMS_2017_EWMA` (fórmula de Hunter 1986),
`SOBCZYNSKA_2010`, `MUKAI_2007_JES`, `HIRAGA_1995_PENDIENTE` y `MORRICE_WEST_2025` (solo agregador; no se usa) revisadas.
Estudio `2026-12-20_motor_zancada_medida_fatiga_osea_zf1_zf2.md`.

## 3 septvicies. Modelo óseo B con adaptación y reparación OB1–OB3 (KB-1 1.57.0, motor 2.0.0-dev69)
Regla nueva `MODELO_OSEO_B_OB1_OB3` (**PARCIAL, EN SOMBRA, INFO sin calibrar**). El índice oficial (modelo A, §1) solo suma
fatiga. El modelo de Pan 2025 / Anwar 2026 añade que el hueso **se adapta** al trabajo y **se repara**, sobre todo en
descanso, y por eso sirve para comparar opciones de trabajo y descanso. A3, A5, el planificador y el estado no cambian.

**OB1 (sesión, `trabajo_pista.base_cientifica.fatiga_osea.modelo_b`).** Dos números por sesión, con las épocas GNSS de
4–25 m/s: `dano_base` = Σ 10^((σ(v) − 139)/14,1)·f(v)·dt y `v_estimulo_m_s`, la velocidad que se supera durante los 100 m
más rápidos (histograma de 0,5 m/s, interpolado). Una sesión solo al paso da 0; sin GNSS, `null`.

**OB2 (historia, `estado.modelo_oseo_b`).** Dos estados con el tiempo en días (código: `src/knowledge/bone_b.cpp`):

```
df/dt = (A_OBL − A_OCL)·α·S_v            dD/dt = (E_nom/E)·daño_base − [A_OBL + (F_s − 1)·A_OCL]·α·S_v·D/f
E = E0·ε̇^0,06·f³     ψ = σ²/(2E)     S_v = 11,42·√(1 − f)·[1 + 0,02·(1 − f)]     σ = 90·F(v)/24,13
A_OBL = 0,001094 + (0,00603 − 0,001094)·ψ/(7 + ψ)        A_OCL = 0,001 + (0,00358 − 0,001)/(1 + ψ²)
```

El daño entra el día de la sesión; σ y ε̇ salen de la mayor velocidad de estímulo de los últimos 7 días (reposo: 30 MPa).
Como el punto de partida del caballo no se conoce, se integra desde tres y se da el central con su intervalo.

| Parámetro (opción `modelo_oseo_b`) | Valor | Etiqueta |
|---|---|---|
| constantes del modelo, `sigma0_mpa` 139, `sigma_max_mpa` 90, `sigma_reposo_mpa` 30 | tabla 9 de Anwar; Pan 2025 | [E]; árabes [I-raza] |
| punto de partida (f / D): SIN_ENTRENAR 0,61 / 0 · TRAS_DESCANSO 0,864 / 0,460 (central) · EN_FORMA 0,931 / 0,913 | simulaciones publicadas | [E]; su uso, [I] |
| `metros_estimulo` (análisis) · `dias_estimulo` | 100 m · 7 d | [I] |
| `dias_tendencia` · `margen_equilibrio` · `margen_arranque` | 28 d · ±10 % · 0,25 | [I] |
| `canter_m_dia` · `canter_m_s` | 2000 m · 7,5 m/s | [E], cálculo [I] |
| `pasos_dia` | 10 | [I], convergencia comprobada |

Estados: `SIN_DATOS`, `INICIANDO` (< 28 d), `ACUMULA` (formado/reparado > 1,10), `EQUILIBRIO`, `REPARA` (< 0,90) y
`DESACTIVADO`. `tendencia_firme` = los tres puntos de partida dan la misma tendencia. Acumular durante una preparación es
**lo esperable** en el modelo (0,46 → 0,91 en el programa moderado publicado).

**OB3 (proyección).** Desde hoy: `SEGUIR_IGUAL` (repite 28 d), `SOLO_CANTER` 28 d y `DESCANSO` de 14, 28 y 42 d, con el
índice final y el cambio en %. Compara opciones; no dice cuál es segura.

**El paso de integración no publicado ya no bloquea:** con 1, 10 y 100 pasos/día el índice máximo cambia < 1 %.
Reproducción de lo publicado, con el calendario reconstruido (canter 2000 m/día, 21 o 28 d de base, reparto a partes iguales
entre 13,8 y 16,0 m/s [I]):

| Caso | Publicado (D* máx) | Motor |
|---|---|---|
| Tabla 4: ligero / moderado / alto volumen | 0,813 / 0,913 / 1,016 | 0,838 / 0,915 / 1,040 |
| Carrera a 1733 / 2667 / 3787 / 4720 m por semana | 0,753 / 0,893 / 1,077 / 1,196 | 0,735 / 0,881 / 1,058 / 1,204 |
| Descansos de 4 / 6 / 8 semanas | 0,992 / 0,833 / 0,713 | 1,028 / 0,881 / 0,771 |
| Fin de la primera preparación (Pan): f / D | ≈ 0,85 / ≈ 0,90 | 0,845 / 0,932 |
| Tabla 7: 1 / 2 / 3 descansos al año (**peor ajuste**, calendario incompleto) | 1,543 / 0,911 / 0,799 | 1,746 / 0,974 / 0,976 |

**Ejemplo** (`ipad/AVOiPadTests/Fixtures/bone_training_history_psi.json`): 12 semanas con canter 4 días y 900 m a 16 m/s dos
días por semana → índice 0,84 (0,84–1,14), en 28 d formado 0,229 y reparado 0,128 → `ACUMULA`; seguir igual +10 %, solo
canter −15 %, descanso de 28 d −24 % y de 42 d −37 %. A mano, un día desde f 0,8 y D 0,5 con 2000 m a 7,5 m/s y 600 m a
16 m/s: ψ 3,125, formado 0,0260 y reparado 0,0046 (`bone_b.one_step_by_hand`).

Límites: los días sin sesión grabada cuentan como descanso; el índice arrastra durante meses el punto de partida
(`arranque_olvidado`); el daño del modelo no se ha validado con medidas directas en caballos vivos (Pan 2025).
Estudio `2026-12-21_motor_modelo_oseo_b_ob1_ob3.md`.

## 4. Ciclo semanal de mejora (durante las pruebas de campo del PROTOTIPO)
1. **Estudio de la semana:** revisión de la `cola_investigacion` de `base_cientifica.json` y de estudios nuevos. Se
   guarda en `knowledge/estudios/AAAA-MM-DD_<tema>.md` con fuentes y etiquetas [E]/[I]/[NV].
2. **Datos de campo:** lo aprendido de las sesiones reales del PROTOTIPO (ruido, saturación de la cincha, umbrales
   que saltan de más o de menos) entra como hallazgo de la cuadra, con fecha y sesiones.
3. **Base:** se actualizan `parametros`, `reglas`, `pendiente_motor` e `historial`, y sube `version` (y
   `KNOWLEDGE_VERSION` si cambia el código).
4. **Motor:** cada pendiente implementado lleva sus pruebas con valores de referencia. Rama corta `claude/kb-<tema>`,
   PR a `develop` con registro de cambios y tabla de estado.
5. **Primera versión oficial:** la base que llegue a ella se congela con su versión y la tabla de errores medida con la
   cuadra (fases 0–2 del plan de validación del estudio ampliado).

## 3 quadragies. Balance de D′ dentro de la sesión VD4 (KB-1 1.69.0, motor 2.0.0-dev82)
Regla nueva `BALANCE_D_PRIMA_VD4` (**PARCIAL**) y parámetro `vd_velocidad_critica.vd4`. En el análisis se calcula el
balance de D′ con el modelo diferencial de Skiba sobre la velocidad GNSS de la espalda, usando la CS y D′ propias que
la app pasa por opción: por encima de la CS se gasta (v − CS)·Δt y por debajo se recupera con
exp(−(CS − v)·Δt/D′). Salen el mínimo, el final, el tiempo sobre la CS, los tramos y la clase (cortes de VD3 [I]).
SUPERADO quiere decir que el modelo se queda corto.
Fuentes nuevas:
- `VASSALLO_2019_W_BAL_CARRERA_SUELO` (texto completo, PMC6969867 [E-r, I-especie]): en carrera intermitente sobre suelo
  llano, el modelo diferencial no difirió del tiempo real hasta el agotamiento (938 ± 84 s frente a 968 ± 117 s) y el
  integral lo subestimó (848 ± 91 s).
- `RAIMUNDO_2022_D_PRIMA_NATACION` (texto completo [E-r, I-especie]): balance de D′ en metros; CV intraindividual de τD′
  del 306 %.
Recuperación de D′ en caballos [NV]. INFO sin calibrar. Detalle en [13_TRABAJO_PISTA.md](13_TRABAJO_PISTA.md) (VD4);
estudio `knowledge/estudios/2027-01-02_motor_balance_d_prima_vd4.md`.

## 3 novemtricies. Uso de la D′ aparente por sesión y distancias modeladas VD3 (KB-1 1.68.0, motor 2.0.0-dev81)
Regla nueva `USO_D_PRIMA_VD3` (**PARCIAL**) y parámetro `vd_velocidad_critica.vd3`: con la CS y D′ válidas de VD2, D′
usada por sesión = máx (v_D − CS)·D sobre la curva VD1, su % y clase SUAVE / MODERADO / FUERTE / CERCA_DEL_MAXIMO (cortes
25/60/90 % [I]), esfuerzo relativo, sesiones fuertes en 7 d y distancias modeladas t = (d − D′)/CS sin extrapolar fuera de
30–240 s. Fuentes nuevas `JONES_VANHATALO_2017_CP_CONCEPTO` (texto completo, PMC5371646 [E-r, I-especie]: solo el trabajo
por encima de la CS gasta D′; recta trabajo–tiempo de pendiente CP y ordenada W′) y `SKIBA_TESIS_EXETER_W_BAL` (resumen:
balance de W′, error −1,6 ± 1,1 kJ, AUC 0,91 para el agotamiento en campo). D′ usada en caballos [NV]. INFO sin
calibrar. Detalle en [13_TRABAJO_PISTA.md](13_TRABAJO_PISTA.md) (VD3); estudio
`knowledge/estudios/2027-01-01_motor_uso_d_prima_vd3.md`.

## 3 octotricies. Velocidad media máxima por duración y velocidad crítica aparente VD1–VD2 (KB-1 1.67.0, motor 2.0.0-dev80)
Regla nueva `VELOCIDAD_CRITICA_VD1_VD2` (**PARCIAL**) y parámetro `vd_velocidad_critica`: curva de velocidad media máxima
por duración de cada sesión con la trayectoria GNSS de la espalda (VD1) y, en la historia, ajuste d = CS·t + D′ sobre la
envolvente de 42 d con los puntos de 30–240 s (VD2), con tendencia frente a los 42 d anteriores. Modelo: Lauderdale 1999
(trotones en cinta, resumen [E-r, I-raza]); contexto de PSI con récords de carreras (Burnley 2023, CS ≈ 14,4 m/s,
D′ ≈ 297 m [E]); ≥ 3 duraciones y advertencias de esfuerzos no máximos (Lipková 2025, Smyth 2020, Galbraith 2014
[E-r, personas]); límite físico de 21 m/s (Spence 2012 [E]). CS **aparente**, INFO sin calibrar. Detalle en
[13_TRABAJO_PISTA.md](13_TRABAJO_PISTA.md) (VD1–VD2); estudio `knowledge/estudios/2026-12-31_motor_velocidad_critica_vd.md`.

## 3 septentricies. τ propias y validación cruzada FF2 (KB-1 1.66.0, motor 2.0.0-dev79)
Regla nueva `RESPUESTA_CARGA_TAU_PROPIAS_FF2` (**PARCIAL**), que cierra dos pendientes de FF1: validación cruzada dejando
una fuera del ajuste (PRESS en forma cerrada; `pico_validado` si mejora a la media propia en ≥ 5 % [I]) y τ propias por
rejilla (τ1 14–84 d, τ2 2–21 d) con ≥ 20 V200, intervalo de la zona casi igual de buena y estados PROPIAS / SIN_MEJORA /
EN_BORDE. En sombra: solo se aplican con la opción `aplicar`. Fuente nueva `HELLARD_2006_LIMITES_BANISTER` (resumen,
I-especie: IC de τ muy anchos y parámetros correlacionados); Scarf 2019 (texto completo) para la amplitud de la rejilla.
Detalle en [12_ENTRENAMIENTO.md](12_ENTRENAMIENTO.md) (FF2); estudio `knowledge/estudios/2026-12-30_motor_tau_propias_ff2.md`.

## 3 sexatricies. Respuesta propia a la carga FF1 (KB-1 1.65.0, motor 2.0.0-dev78)
Regla nueva `RESPUESTA_CARGA_FF1` (**PARCIAL**): modelo forma–fatiga de Banister ajustado a la V200 del propio caballo,
con el TRIMP de CG1 (ECG de la cincha) o la carga externa GNSS; τ1 42 d y τ2 7 d humanas [I-especie], mínimos [I] y
constantes en caballos [NV]. Da la V200 prevista mañana y el día del pico previsto sin carga (1–21 d). Fuentes nuevas
`SCARF_2019_BANISTER_CICLISMO` y `SPORTSMED_OPEN_2022_FFM_LIMITES` (texto completo) y `CLARKE_SKIBA_2013_MODELOS`
(SIN_AUDITAR, no sostiene lógica). INFO sin calibrar. Detalle en [12_ENTRENAMIENTO.md](12_ENTRENAMIENTO.md) (FF1);
estudio `knowledge/estudios/2026-12-29_motor_respuesta_carga_ff1.md`.

## 3 quinquatricies. Cumplimiento del plan EX10 (KB-1 1.64.0, motor 2.0.0-dev77)
`PLANIFICADOR_EXPLICACION_EX1_EX3` sigue **PARCIAL** y añade EX10: en cada una de las 8 semanas cerradas se rehace la
propuesta del domingo anterior y se compara con lo realizado (coincidentes a ±1 día, % sobre el máximo de propuestos y
hechos, rápidos sobre el tope y separaciones más cortas que la pauta), con estado por semana y global y la práctica real
de rápidos por semana frente al objetivo (`semana_siguiente.cumplimiento`). Cubre el «propuesto frente a hecho» que pedía
la calibración de EX2; todos los cortes son de diseño [I]; contexto en otras especies (Brink 2014 [E-r], Inoue 2022 [E],
I-especie, sin umbrales). INFO sin calibrar. Detalle en [12_ENTRENAMIENTO.md](12_ENTRENAMIENTO.md) (EX10); estudio
`knowledge/estudios/2026-12-28_motor_cumplimiento_plan_ex10.md`.

## 3 quatertricies. Simetría de la cincha al trote SY1 y auditoría dominical (KB-1 1.63.0, motor 2.0.0-dev76)
Regla nueva `SIMETRIA_TENDENCIA_SY1` (**PARCIAL**): la simetría de la señal vertical de la cincha al trote (ficha 09)
frente a la línea base propia de la misma superficie, sin la primera sesión, con z robusto (1,4826·MAD con suelo), k = 2 y
persistencia 2 de 3 (`estado.simetria_tendencia`). No hay error típico publicado para un IMU en el tronco [NV]: los
cortes son de diseño [I] apoyados en Sepulveda Caviedes 2018, Hardeman 2019, Pfau 2025 y Rhodin 2017 [E-r]; Rhodin 2018
[E] muestra que la cruz no localiza la extremidad, así que nunca se da lado ni extremidad. INFO sin calibrar. Auditoría
dominical: 6 fuentes (HADA_2007_EVJ_TAU, IMPELLIZZERI_2020_ACWR, DUBREUCQ_1995 con el diseño corregido, FONSECA_2011
con el alcance precisado, SEEHERMAN_MORRIS_1990, YILDIRIM_2025); ningún umbral cambia. Detalle en
[12_ENTRENAMIENTO.md](12_ENTRENAMIENTO.md) (SY1); estudio `knowledge/estudios/2026-12-27_motor_simetria_trote_sy1.md`.

## 3 tertricies. Saturación de la cincha en la historia SAT2 y desviación frente a la línea base EX9 (KB-1 1.62.0, motor 2.0.0-dev75)
`CINCHA_SATURACION_SAT1` sigue **PARCIAL** y añade SAT2: la saturación de cada sesión en la historia
(`estado.saturacion_cincha`), con las rápidas (v_max ≥ 15 m/s [I]) aparte, la fracción de rápidas con tramos no fiables y
su límite de Wilson al 95 % (Wilson 1927 [E], método; fórmula leída en Lyles 2019, PMC7531056), y el criterio del
protocolo §6 duovicies (más de 1 de cada 3 rápidas ⇒ valorar ±16 g en la BETA) como estado FRECUENTE [I]. Indicador del
sensor, INFO. `PLANIFICADOR_EXPLICACION_EX1_EX3` sigue **PARCIAL** y añade EX9: la desviación de la última sesión frente a
la línea base de A7/A8 (mismas comparables y umbrales: Wong 2023 y Schrurs 2024 [E]) en el porqué de cada rápido
propuesto, informativa. Fórmulas y ejemplos en [13_TRABAJO_PISTA.md](13_TRABAJO_PISTA.md) (SAT2) y
[12_ENTRENAMIENTO.md](12_ENTRENAMIENTO.md) (EX9); estudio `knowledge/estudios/2026-12-26_motor_saturacion_historia_sat2_desviacion_ex9.md`.

## 3 duotricies. Error típico propio de la cinética de la FC RB1-CF y FC basal en pista CG1-FB (KB-1 1.61.0, motor 2.0.0-dev74)
`REPETIBILIDAD_BLOQUE_RB1` sigue **PARCIAL** y añade RB1-CF: TE propio (bloques de RB1) de τ, THR100 y la FC del tramo
fijo, CMD95 = 1,96·√2·TE (Hopkins 2000 [E]) y clase `DENTRO_DEL_RUIDO`/`FUERA_DEL_RUIDO` de las marcas CF2, RC1 y FW1.
Sin TE propio, τ usa 13,5 % de referencia (Bonato 2018, personas [I-especie]) → CMD95 ≈ 37 %, por encima del umbral de
CF2 (25 % [I]); THR100 y tramo fijo sin referencia [NV]. `CARGA_CG1` sigue **PARCIAL** y añade CG1-FB: FC basal en pista
por sesión (60 s parado con la FC más baja) y su mediana de ≥ 3 sesiones como FC de reposo propia, en sombra (opción
`usar_fc_basal_propia`). Todo INFO sin calibrar. Detalle en [15_ECG_V200.md](15_ECG_V200.md) §7 bis y §7 quater bis;
estudio `knowledge/estudios/2026-12-25_motor_error_tipico_cinetica_fc_rb1cf.md`. Calibración: ≥ 3 sesiones iguales en
≤ 7 d con 10–15 min de recuperación grabada (TE real de τ/THR100) y FC en cuadra frente a la basal en pista.

## 3 undetricies. Horizonte de varias semanas EX8 (KB-1 1.60.0, motor 2.0.0-dev73)
La regla `PLANIFICADOR_EXPLICACION_EX1_EX3` sigue **PARCIAL** y añade EX8: repitiendo la semana tipo (lo hecho + lo
propuesto) durante 4 semanas (opción 0–12), dice en qué semana quedaría CERCA o SUPERA cada regla de carga: A1 y A2
(Verheyen 2006 [E-r]), A3 (Estberg 1996 [E]), P5 (Estberg 1998 [E-r], Hitchens 2018 [E]), A6B y A6C (Choi & Parkin 2025
[E]). Umbrales sin cambios; el supuesto de repetir la semana, el horizonte de 4 semanas y el CERCA de A6B (≤ 3 días)
son [I]. INFO sin calibrar: no cambia la propuesta ni el estado. Fórmulas, ejemplo y opciones en
[12_ENTRENAMIENTO.md](12_ENTRENAMIENTO.md) (capa 3) y estudio `knowledge/estudios/2026-12-24_motor_planificador_horizonte_semanas_ex8.md`.
Calibración: ≥ 8 semanas reales por caballo del PROTOTIPO comparando la semana en que el horizonte anunciaba el salto
con la semana en que saltó de verdad.

## 3 octovicies. Proyección de 60 d de la semana propuesta EX4–EX7 (KB-1 1.59.0, motor 2.0.0-dev72)
La regla `PLANIFICADOR_EXPLICACION_EX1_EX3` sigue **PARCIAL** y añade EX4 (A3 proyectada), EX5 (P5 proyectada), EX6 (A6C
al último rápido propuesto y A5/A6 hasta el primer rápido propuesto) y EX7 (carreras previstas con distancia). Los
umbrales son los de las reglas ya IMPLEMENTADAS (Estberg 1996 [E], Estberg 1998 [E-r], Hitchens 2018 [E], Choi & Parkin
2025 [E], Carrier 1998 [E]); la proyección, el 90 % de CERCA, el margen 0,05 de A6C y la fracción 1,0 de la carrera son
[I]. INFO sin calibrar: no cambia la propuesta ni el estado. Fórmulas, ejemplo y opciones en
[12_ENTRENAMIENTO.md](12_ENTRENAMIENTO.md) (capa 3) y estudio `knowledge/estudios/2026-12-23_motor_planificador_proyeccion_60d_ex4_ex7.md`.
Calibración: ≥ 8 semanas por caballo con lo propuesto frente a lo hecho y distancia real > 14 m/s de las carreras o
trials con el GNSS de la espalda.

## Validación y límites
- **IMPLEMENTADO** y probado con datos sintéticos con ASan/UBSan: valores de referencia del modelo óseo, bandas,
  contadores, reglas, ida y vuelta por JSON, opciones y cadena análisis → resumen → historia.
- **NO VERIFICADO** con caballos reales. Los umbrales son de partida y se ajustan con la cuadra.
- La frecuencia de zancada del índice oficial es la del modelo. La medida por la cincha se calcula en sombra (ZF1–ZF2, §3 sexvicies).


## Activación de VC1–VC3, ZF2 y OB2 (motor 2.0.0-dev70, 22/12/2026)
Decisión del usuario («Activa todo») sobre las tres reglas que estaban en sombra. Todas siguen **sin calibrar con caballos
propios** y se pueden volver a apagar con su opción.
| Regla | Qué cambia | Opción para apagarla |
|---|---|---|
| VC1–VC3 (Verheyen combinada) | Canter > 44 km **y** galope > 6 km en 30 d → `VC1_COMBINADA_30D` VIGILAR + LIMITAR. A1 aislado → solo AVISO (antes LIMITAR por encima de 44 km). A2 aislado → INFO + AVISO (antes VIGILAR + LIMITAR). | `base_cientifica.vc_aplicar: false` |
| ZF2 (zancada medida) | La fatiga ósea oficial de 7 d y la semana habitual se expresan con el factor propio de cadencia cuando ZF2 es fiable (`COMO_EL_MODELO`, `MAS_CICLOS`, `MENOS_CICLOS`). El cociente de `KB_FATIGA_OSEA_7D` no cambia (el factor escala todas las semanas por igual). | `cadencia_osea.indice_oficial: false` |
| OB2 (modelo óseo B) | `ACUMULA` con tendencia firme → `OB2_ACUMULA` VIGILAR + AVISO y motivo en el estado. Nunca LIMITAR. | `modelo_oseo_b.estado: false` |

**Consecuencia práctica de VC2/VC3:** con un solo contador por encima del límite, el planificador ya no recorta la semana
(antes A1 o A2 en LIMITAR la dejaban en un solo rápido). Solo limita cuando los dos superan a la vez.
