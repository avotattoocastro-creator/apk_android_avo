# Motor nocturno 23/12/2026: proyección de 60 d de la semana propuesta (EX4–EX6) y carreras previstas con distancia (EX7)

**KB-1 1.59.0 · motor 2.0.0-dev72 · training 1.30.0 · regla `PLANIFICADOR_EXPLICACION_EX1_EX3` (sigue PARCIAL, ahora
EX1–EX7)**. Probado en local (ASan/UBSan y Release) y en CI; **no verificado con caballos reales**. Informativo: no cambia
la propuesta de la semana ni el estado del caballo, y no predice lesiones.

## Por qué esta pieza
El planificador (capa 2) propone la semana siguiente y la capa 3 (EX1) ya proyectaba A1/A2 (30 d) con lo propuesto. La
ficha de la regla dejaba pendiente la **proyección de 60 d (A3, P5) y de A6** y la **distancia de las carreras previstas**.
Es lo que más le sirve al entrenador **antes** de dar la semana: saber si los rápidos propuestos harían saltar la rampa
de A3, si mantienen una acumulación de 60 d por encima de lo habitual del caballo (P5), si el galope sigue espaciado
(A6C) o si el primer rápido abre una ventana de vuelta tras descanso (A5/A6). Usa solo datos que ya graba el PROTOTIPO
(bloque de carga GNSS de la espalda por sesión) y las fechas de carrera que ya se metían a mano. No hace falta evidencia
nueva: los umbrales son los de reglas ya IMPLEMENTADAS; lo nuevo (proyección, márgenes de CERCA, fracción de la carrera)
es diseño propio [I], configurable y sin calibrar.

## Qué se implementó (`src/training/plan_explain.cpp`, `training_plan_project_long`)
Días propuestos con galope = días `RAPIDO` (metros = tope de la semana o, si no hay, mediana propia de 60 d, igual que
EX1) y días `CARRERA` (metros = distancia de la opción × fracción). «Hecho» = galope rápido (> 14 m/s en PSI) de las
sesiones con bloque de carga hasta la referencia. `hasta` = último día de la semana propuesta.

| Pieza | Fórmula | Estados | Umbral y etiqueta |
|---|---|---|---|
| EX4 · A3 | cociente = (hecho + propuesto en `hasta−29 … hasta`) / (hecho en `hasta−59 … hasta−30`); `margen_m` = 1,4·anterior − hecho (≥ 0) | SUPERA > 1,4; CERCA ≥ 0,9·1,4 = 1,26; DENTRO; sin galope anterior o < 1000 m → DENTRO con motivo; < 60 d de historia → SIN_DATOS | 1,4 Estberg 1996 [E]; ventanas 30/30 d, proyección y 90 % [I] |
| EX5 · P5 | media = (hecho + propuesto en 60 d) / 60 frente al P75 propio de P5; media fuera del último mes = hecho en `hasta−59 … hasta−30` / 30; `margen_m` = P75·60 − hecho (≥ 0) | SUPERA si media > P75 **y** fuera del último mes > P75; CERCA si solo el último mes lo pasa o media ≥ 0,9·P75; sin P75 (< 180 d) → SIN_DATOS | 60 d > P75 Estberg 1998 [E-r]; el último mes no cuenta, Hitchens 2018 [E]; P75 propio [I] |
| EX6 · A6C | al último rápido propuesto L: g60 = días de galope en `L−59 … L`, g90 en `L−89 … L` (reales ≥ 100 m + propuestos); cociente = g60/g90 + 1 | SUPERA ≤ 1,6; CERCA ≤ 1,6 + 0,05; DENTRO; < 90 d de historia o sin rápidos propuestos → SIN_DATOS | 1,6 Choi & Parkin 2025 [E]; margen 0,05 [I] |
| EX6 · A5/A6 | días = primer rápido propuesto − último galope real (o primera sesión con carga) | SUPERA ≥ 90 (A6); CERCA ≥ 60 (A5); DENTRO | Carrier 1998 [E]; Choi & Parkin 2025 [E] |
| EX7 · carreras | `carreras_previstas` acepta `{"fecha":"AAAA-MM-DD","distancia_m":1600}`; los metros × `carrera_fraccion_galope` (1,0) entran como galope en EX1, EX4 y EX5 | sin distancia: `carreras_sin_distancia` true y A3/P5 SIN_DATOS | Estberg 1996 sumaba distancia de carrera y trabajos oficiales [E-r]; fracción 1,0 [I] |

Pautas nuevas (solo texto, nivel informativo): `PLANIFICADOR_EX4` (A3 SUPERA, con los metros que aún caben),
`PLANIFICADOR_EX5` (P5 SUPERA), `PLANIFICADOR_EX6` (A6C SUPERA, o A5/A6 CERCA/SUPERA, con sugerencia de ecografía de los
flexores antes de un rápido tras ≥ 90 d, como A6).

### Ejemplo numérico (prueba `plan_projection.ramp_p5_ratio_return`)
Rápido cada 4 días: 500 m hasta el día 66 y 800 m desde el 67; referencia día 89; semana 90–96 con rápidos de 800 m los
días 91 y 94.
- A3: ventana 67–96 = 6 × 800 hechos + 1600 propuestos = 6400 m; anteriores 37–66 = 7 × 500 = 3500 m → 1,83 > 1,4 →
  **SUPERA**; caben 1,4 × 3500 − 4800 = **100 m** más.
- P5 con P75 de 60 m/día: (3500 + 4800 + 1600)/60 = 165 m/día y 116,7 m/día fuera del último mes → SUPERA. Con P75 de
  150 m/día → CERCA (solo el último mes).
- A6C al día 94: 16 días de galope en 60 d y 23 en 90 d → 16/23 + 1 = 1,70 → DENTRO. A5/A6: 3 días → DENTRO.

## Fuentes (todas ya en `base_cientifica.json`; no se añadió ninguna)
| Id | Cifra usada | Etiqueta | DOI / URL | Acceso |
|---|---|---|---|---|
| ESTBERG_1996 | +40 % de trabajo rápido (carrera + trabajos oficiales) en 2 meses, OR 3,9 | [E] / [E-r] para la suma de carreras | 10.2460/ajvr.1996.57.11.1549 | resumen |
| ESTBERG_1998 | media de 60 d por encima del P75 | [E-r] | ver ficha de la fuente | resumen |
| HITCHENS_2018 | el último mes no se asocia al riesgo; los meses 3–4 sí | [E] | ver ficha de la fuente | texto completo |
| CHOI_PARKIN_2025 | (g60/g90) + 1 ≤ 1,6, OR 2,19 (1,23–3,91); ≥ 90 d sin rápido, OR 3,10 | [E] | ver ficha de la fuente | texto completo |
| CARRIER_1998 | ≥ 60 d sin trabajo rápido, RR 71 en 10 d y 45 en 21 d | [E] | ver ficha de la fuente | resumen |

Paráfrasis propia; ninguna cifra nueva sin leer ([NV] no aplica porque no se añadió ninguna cifra externa).

## Qué falta calibrar (protocolo de campo del PROTOTIPO, §6 ter)
- ≥ 8 semanas por caballo con la semana propuesta y lo realmente hecho, para ver si la proyección acierta (error entre
  la distancia propuesta y la hecha) y si el 90 % de CERCA y el margen 0,05 de A6C avisan de más.
- Distancia real a > 14 m/s de las carreras de la cuadra (GNSS de la espalda en carrera o trial) para fijar
  `carrera_fraccion_galope` (la arrancada queda por debajo de 14 m/s unos cientos de metros [I]).
- Proyección de A1/A2 y A3 más allá de una semana (dos o cuatro semanas de plan) y A6/A6B en la proyección de 60 d.
- Apps: mostrar `proyeccion_60d` en iPad (Training Analytics), Android y Windows; meter la distancia de la carrera en la
  ficha de carreras previstas.
