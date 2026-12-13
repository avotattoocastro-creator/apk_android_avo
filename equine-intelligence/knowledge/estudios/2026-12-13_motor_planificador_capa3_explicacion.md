# Motor nocturno 13/12/2026: capa 3 del planificador (explicación y confianza) y auditoría dominical

**Motor 2.0.0-dev59 · KB-1 1.49.0 · TRAINING 1.22.0 · domingo (incluye la auditoría de fuentes).**
Probado en local (ASan/UBSan y Release) y en CI; **NO VERIFICADO con caballos reales**. No es una predicción de
lesiones ni cambia el estado del caballo.

## 1. Qué se implementó y por qué

El planificador semanal (capa 2, motor 2.0.0-dev35) proponía la semana, pero no decía por qué cada día ni con cuánta
seguridad. La capa 3 del estudio ampliado de 18/11/2026 pedía esto: cada recomendación con su regla, sus números y una
confianza que dependa de las semanas de datos comparables. La interfaz debía distinguir la evidencia [E] de los
umbrales propios [I], y ninguna mejora de la V200 debía autorizar por sí sola una subida de la carga de alta velocidad.
Era lo que faltaba del punto c) de la prioridad nocturna. Lo demás de a)–g) ya está hecho o PARCIAL a la espera de
datos de campo, y VC1–VC4 espera la aprobación del usuario.

`src/training/plan_explain.cpp` añade `estado.planificador.semana_siguiente.explicacion` y, por día propuesto,
`evidencia`, `por_que` y `dias_desde_esfuerzo`.

| Pieza | Fórmula | Parámetros por defecto | Etiqueta |
|---|---|---|---|
| EX2 confianza | semanas con datos (de 8) = semanas con ≥ 1 sesión con bloque de carga; cobertura = sesiones de 28 d con bloque / sesiones de 28 d. ALTA: ≥ 6 y ≥ 0,8; MEDIA: ≥ 3 y ≥ 0,5; si no BAJA. Sin edad o árabe → como mucho MEDIA; tope MEDIA sin calibrar | 8, 6, 3, 0,8, 0,5, MEDIA | [I] |
| EX1 proyección | ventana de 30 d que acaba el último día de la semana: hecho + rápidos × (tope o mediana de 60 d) + canter por día (mediana del canter de los días rápidos o lentos de 30 d); SUPERA > umbral, CERCA ≥ aviso | A1 44 km (aviso 40), A2 6 km (aviso 90 %) | umbrales [E-r]; proyección y 90 % [I] |
| EX3 V200 | última V200 de 30 d / mediana de las del mismo método en los 60 d anteriores (≥ 3) − 1; SUBE si > TE | TE 3 % | TE [E-r/I]; regla [I] |
| Por día | etiqueta de cada regla, días desde el último esfuerzo, mínimo de separación, rápido k de n, tope o mediana | — | según la regla |

**Ejemplo numérico** (prueba `plan_explain.projection_near_and_over` y fixture del iPad): PSI de 5 años con 700 m
rápidos cada 4 días y 1000 m de canter diarios durante 41 días. La semana propuesta es SUAVE, LENTO, RAPIDO, SUAVE,
LENTO, RAPIDO, LIBRE. Galope de 30 d (20/11–19/12): 6 × 700 = 4200 m hechos + 2 × 700 = 1400 m propuestos = 5600 m,
≥ 5400 m → **CERCA** y pauta EX1. Canter: 23 000 + 4 × 1000 = 27 000 m → DENTRO. Hay 6 de 8 semanas con datos y
cobertura 1,0, así que los datos dan ALTA, y la confianza queda en **MEDIA** por el tope `SIN_CALIBRAR`. La V200 pasa
de 10,0 m/s (mediana de 10,0, 10,2 y 9,9) a 10,6 m/s: +6 % > 3 % → SUBE y pauta EX3, sin subir la carga.

## 2. Evidencia usada esta noche

| Cifra | Valor | Fuente | Acceso | Etiqueta |
|---|---|---|---|---|
| Canter en 30 d | > 44 km (≤ 14 m/s) | Verheyen 2006, Bone 39:1322, doi 10.1016/j.bone.2006.05.025 | resumen (U. de Bristol) | [E-r] |
| Galope en 30 d | > 6 km (> 14 m/s), dado junto al canter | ídem | ídem | [E-r] |
| TE de V200 | 3 % | Vermeulen & Evans 2006 (≤ 2 % entre sesiones), VT1 | agregador | [E-r/I] |
| Corazón en semanas, hueso y tendón en meses | dirección | estudio ampliado 18/11 (capa 3) | — | [I] |
| Cortes de confianza, 90 %, tope | 6/3 semanas, 80/50 %, 0,9, MEDIA | diseño propio | — | [I] |

## 3. Auditoría dominical (8 fuentes de reglas IMPLEMENTADAS)

Las leyó un subagente desde la nube. PubMed pidió captcha y la API de Europe PMC la cortó el proxy; no se esquivó
ninguna de las dos. Ninguna fuente se leyó en texto completo.

| Fuente | Regla | Acceso | Veredicto |
|---|---|---|---|
| Verheyen 2006, Bone 39:1322 (doi 10.1016/j.bone.2006.05.025) | A1, A2 | resumen, repositorio de la U. de Bristol | Confirma 44 y 6 km en 30 d (≈ 7.700 y 880 ciclos), 1.178 caballos, 148 fracturas. Los dos límites se dan juntos; OR/IC [NV]. Que A1 y A2 disparen por separado es diseño [I] (VC1–VC4) |
| Verheyen 2005, EVJ 37:442 (doi 10.2746/042516405774480085) | DM2 | agregador | Confirma la dirección (subidas bruscas en ≤ 1 mes), 335 caballos, 79 casos; OR [NV] |
| Gramkow & Evans 2006, EVJ Suppl 36:118 (doi 10.1111/j.2042-3306.2006.tb05526.x) | A9, MV1 | agregador | Confirma n = 25, r = 0,41 con VHRmax |
| Kobayashi 1999, EVJ Suppl 30:159 (doi 10.1111/j.2042-3306.1999.tb05208.x) | ES1 | agregador | **Precisión**: solo PSI de 2 años, 623 → 691 m/min (≈ 10,4 → 11,5 m/s) en 5 meses. El prior de 10,95 m/s es su punto medio (657 m/min): diseño [I], no un valor por edad publicado. El prior es INFO: sin cambio de código |
| Langsetmo 1997, J Appl Physiol 83:1235 (doi 10.1152/jappl.1997.83.4.1235) | CF1 | agregador | Confirma τ 10,0 ± 0,9 s y 20,7 ± 3,4 s (n = 5) |
| Hiraga 1995, J Equine Sci 6:55 (doi 10.1294/jes.6.55) | PD1 | resumen del editor (J-STAGE) | Confirma la dirección; cifras [NV] |
| Coleman 2002 (doi 10.1111/j.2042-3306.2002.tb05411.x) | PE1–PE3 | no accesible | [NV]: los cortes del 2 % y 4 % son [I] |
| Warren-Whelen 2002 (doi 10.1111/j.2042-3306.2002.tb05413.x) | PE1–PE3 | no accesible | [NV] |

**Ningún umbral del motor cambia.** Se anotan en `base_cientifica.json` (campo `auditoria_2026_12_13` de cada fuente y
notas de PRIOR_ES1 y PESO_PE1_PE3).

## 4. Lo que falta calibrar (PROTOTIPO, protocolo § 6 vicies)

- Cortes de confianza (6/3 semanas, 80/50 %) frente a si el entrenador sigue o cambia la semana propuesta, con ≥ 8
  semanas por caballo con la espalda RTK en todos los trabajos.
- Proyección: incluir la distancia de las carreras previstas, proyectar también 60 d (A3, P5) y A6, y medir el error
  de la proyección frente a lo hecho.
- EX3 con V200 propias (la V200 sigue NO VALIDADA).
- Leer en texto completo Verheyen 2006 (OR), Kobayashi 1999 y Coleman/Warren-Whelen 2002 (cola de investigación).
