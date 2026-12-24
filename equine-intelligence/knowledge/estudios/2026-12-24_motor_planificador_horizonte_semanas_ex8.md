# Motor nocturno 24/12/2026: horizonte de varias semanas repitiendo la semana tipo (EX8)

**KB-1 1.60.0 · motor 2.0.0-dev73 · training 1.31.0 · regla `PLANIFICADOR_EXPLICACION_EX1_EX3` (sigue PARCIAL, ahora
EX1–EX8)**. Probado en local (ASan/UBSan y Release) y en CI; **no verificado con caballos reales**. Informativo: no cambia
la propuesta de la semana ni el estado del caballo, y no predice lesiones.

## Por qué esta pieza
La ficha de la regla dejaba pendiente la **«proyección a más de una semana y de A6B»** (estudio del 23/12). EX1 y EX4–EX6
dicen qué pasa con las ventanas al final de la semana propuesta, pero el entrenador planifica bloques de 3–6 semanas: lo
que le interesa es **cuánto margen le queda** si mantiene la progresión («si repito esta semana, ¿en qué semana me salta
A3 o A2?»). EX8 responde con una sola cifra por regla (la primera semana CERCA y SUPERA) y usa solo datos que el
PROTOTIPO ya graba (bloque de carga GNSS de la espalda por sesión y fechas y distancias de carrera de la ficha). No hace
falta evidencia nueva: los umbrales son los de reglas ya IMPLEMENTADAS; lo nuevo es el supuesto de repetición, el
horizonte y el CERCA de A6B, todo diseño propio [I], configurable y sin calibrar. Se eligió frente a otras piezas
pendientes (SO2 necesita lactato que el PROTOTIPO no mide; ES2 no aporta al entrenador con un solo caballo; SAT1 y RI1 en
la historia esperan datos de campo) porque desbloquea una pantalla de planificación en las apps con lo que ya hay.

## Qué se implementó (`src/training/plan_explain.cpp`, `training_plan_project_horizon`)
**Semana tipo** (los 7 días de la semana actual): días ya hechos con su carga real (galope > 14 m/s y canter de las
sesiones con bloque de carga); días propuestos como en EX1: RAPIDO = tope de la semana o mediana propia de 60 d de galope
+ canter mediano de los días rápidos de 30 d; LENTO = canter mediano de los días lentos; SUAVE y LIBRE = 0. Una CARRERA de
la semana propuesta suma su distancia × `carrera_fraccion_galope` en la semana 1 y no se repite (cuenta como LENTO); las
carreras previstas que caen en las semanas 2…N suman su distancia (EX7).

**Horizonte**: N = `horizonte_semanas` (4 por defecto, 0 apaga, máximo 12) [I]. Para cada semana k, `hasta` = último día:

| Regla | Valor | Estados | Umbral y etiqueta |
|---|---|---|---|
| A1 | canter de `hasta−29 … hasta` | SUPERA > 44 km; CERCA ≥ 40 km | Verheyen 2006 [E-r]; 40 km [I] |
| A2 | galope rápido de 30 d | SUPERA > 6 km; CERCA ≥ 5,4 km | Verheyen 2006 [E-r]; 90 % [I] |
| A3 | 30 d / 30 d anteriores | SUPERA > 1,4; CERCA ≥ 1,26 | Estberg 1996 [E]; ventanas y 90 % [I] |
| P5 | media diaria de 60 d frente al P75 propio | SUPERA si también fuera del último mes; CERCA si solo por el último mes o ≥ 90 % | Estberg 1998 [E-r]; Hitchens 2018 [E]; P75 propio [I] |
| A6B | días de galope (≥ 100 m) en 60 d | SUPERA ≤ 2; CERCA ≤ 3 | Choi & Parkin 2025 [E]; CERCA +1 día [I] |
| A6C | g60/g90 + 1 al último galope ≤ `hasta` (vigencia 30 d) | SUPERA ≤ 1,6; CERCA ≤ 1,65 | Choi & Parkin 2025 [E]; margen [I] |

Salida `estado.planificador.semana_siguiente.explicacion.proyeccion_semanas` con `semana_tipo`, `semanas[]` (galope,
canter y las seis reglas), `primera_semana[]` (`cerca`, `supera`, `supera_hasta`), `estado` y `texto`. Pauta
`PLANIFICADOR_EX8` cuando una regla llega a SUPERA en la semana 2 o después (la semana 1 ya la explican EX1 y EX4–EX6) o
cuando A6B llega a SUPERA (no estaba en EX4–EX6).

### Ejemplo numérico (prueba `plan_horizon.repeated_week`)
Rápido de 500 m cada 4 días (días 0–88), 1000 m de canter diarios; referencia día 89; semana tipo con rápidos de 800 m los
días 91 y 94.
- A2: 4600 → 5200 → 5800 (CERCA) → 6900 m (SUPERA en la semana 4).
- A3: 4600/3500 = 1,31 → 5200/4000 = 1,30 → 5800/4000 = **1,45 (SUPERA en la semana 3)** → 6900/3500 = 1,97.
- P5 con P75 de 120 m/día: semana 1 135 m/día con 116,7 fuera del último mes (CERCA); semana 2 153,3 y 133,3 → SUPERA.
- A1 30 km, A6B 15 días, A6C 1,67–1,71 → DENTRO.
Lectura para el entrenador: mantener dos rápidos de 800 m da dos semanas antes de que salte la rampa; o bien se baja la
distancia (con 300 m nada salta en 4 semanas, prueba `w3`) o se espacia.

## Fuentes (todas ya en `base_cientifica.json`; no se añadió ninguna)
| Id | Cifra usada | Etiqueta | DOI | Acceso |
|---|---|---|---|---|
| VERHEYEN_2006 | > 44 km de canter y > 6 km de galope en 30 d (dados juntos) | [E-r] | 10.1016/j.bone.2006.05.025 | resumen |
| ESTBERG_1996 | +40 % de trabajo rápido en 2 meses, OR 3,9 | [E] | 10.2460/ajvr.1996.57.11.1549 | resumen |
| ESTBERG_1998 | media de 60 d por encima del P75 | [E-r] | 10.1016/S0167-5877(97)00047-0 | agregador |
| HITCHENS_2018 | el último mes no cuenta como acumulación | [E] | 10.3389/fvets.2018.00217 | texto completo |
| CHOI_PARKIN_2025 | ≤ 2 días de galope en 60 d, OR 1,84 (1,07–3,16); (g60/g90) + 1 ≤ 1,6, OR 2,19 (1,23–3,91) | [E] | 10.1111/evj.14493 | texto completo |

Paráfrasis propia. No se buscó evidencia nueva (la noche no la necesitaba: ninguna cifra externa nueva). No se conoce
una fuente publicada que valide proyectar la carga repitiendo la semana en PSI o árabes [NV]: el supuesto es [I].

## Qué falta calibrar (protocolo de campo del PROTOTIPO, §6 vicies)
- ≥ 8 semanas reales por caballo: guardar cada lunes `primera_semana` y comprobar 4 semanas después si la regla saltó en
  la semana anunciada (± 1); % de aciertos y de falsos avisos.
- Cuántas semanas repite de verdad el entrenador el patrón (mismo nº de rápidos y distancia ± 20 % [I]) para fijar el
  horizonte por defecto (hoy 4 [I]).
- CERCA de A6B (+1 día [I]).
- Android y Windows: mostrar `proyeccion_semanas` (en iPad ya sale en la tarjeta del plan semanal).
