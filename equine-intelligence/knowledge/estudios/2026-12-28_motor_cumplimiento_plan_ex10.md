# Motor nocturno 28/12/2026 — Cumplimiento del plan semanal, propuesto frente a hecho (EX10)

**Motor 2.0.0-dev77 · training 1.35.0 · KB-1 1.64.0 · rama `claude/motor-noche-2026-12-28`**
Estado: IMPLEMENTADO y probado en local (ASan/UBSan y Release). **NO VERIFICADO con caballos reales.**

## 1. Por qué esta pieza
Del orden de prioridad de la sesión nocturna, a)–g) ya están implementados (playa PL2–PL6, carga CG/ACWR/monotonía,
planificador P1–P7, RT y DM, cinética de la FC, going, peso, Verheyen, velocidad final, índice tendinoso, modelo óseo B,
ML1, RB1/TE2/VT). Lo que queda pendiente en todos ellos es **calibrar con datos de campo**. La regla
`PLANIFICADOR_EXPLICACION_EX1_EX3` lo dice explícitamente: «calibrar los cortes de confianza … con ≥ 8 semanas de práctica
real por caballo del PROTOTIPO (propuesto frente a hecho)», y EX8 repite «propuesto frente a hecho». El motor no tenía
ninguna forma de medir eso: la propuesta se calcula para la semana en curso y se pierde. EX10 la rehace para las semanas
pasadas y la compara con lo grabado. Para el entrenador es una lectura directa («¿la propuesta se parece a lo que
hacemos?») y para el motor es la medida que hace falta para calibrar EX2 y los parámetros del planificador.

## 2. Qué se implementó
`src/training/plan_adherence.cpp` → `estado.planificador.semana_siguiente.cumplimiento`.

Para k = 1…N (N = 8) semanas naturales cerradas antes de la semana de la referencia (lunes W, domingo W+6):
1. Historia truncada al domingo W−1 (sesiones y bloques de carga) y base científica a esa fecha (`kb_evaluate`).
2. Propuesta de los 7 días siguientes con el mismo planificador (`training_plan_week` con `semana_calendario` false,
   `dias_horizonte` 7, sin capa 3): fase, objetivo, rápidos propuestos, tope y separación de la pauta.
3. Lo realizado: CARRERA (sesión de carrera o trial), RAPIDO (≥ 100 m de galope rápido, mismo corte que el planificador),
   LENTO (sesión sin rápido), LIBRE (sin sesión).
4. Comparación:
   - coincidentes: emparejamiento voraz de cada rápido propuesto con el hecho más cercano a ±1 día, sin repetir;
   - **cumplimiento_pct = 100 · coincidentes / máx(propuestos, hechos)** (100 si ambos son 0);
   - sobre el tope: metros del rápido > tope propuesto × 1,10;
   - separaciones cortas: días desde el rápido anterior (también de la semana previa) < separación de la pauta.
5. Estado por semana: SIGUE (≥ 75 %, sin topes ni separaciones cortas) | DIFIERE | INCOMPLETA (< 80 % de sesiones con
   bloque de carga) | SIN_SESIONES | SIN_PLAN.
6. Global (semanas SIGUE o DIFIERE): SIN_DATOS, POCAS_SEMANAS (< 4), SIGUE (≥ 75 % de semanas SIGUE) o DIFIERE; práctica
   MAS_RAPIDOS / MENOS_RAPIDOS si la mediana de rápidos/semana hechos difiere ≥ 1 de la del objetivo. Con DIFIERE o
   práctica distinta, pauta `PLANIFICADOR_EX10`.

Es INFO: no cambia la propuesta, no sube el estado del caballo, no juzga al entrenador y no predice lesiones.

### Ejemplo numérico (prueba `plan_ex10.more_fast_days_than_plan`)
Rápidos de 300 m lunes, miércoles y viernes durante 6 semanas; referencia el lunes de la 7.ª. Para la semana W, el
domingo anterior el último rápido fue el viernes W−3 → la propuesta pone rápido el lunes W (3 días después) y el jueves
W+3. Hechos W, W+2, W+4 → W↔W (mismo día) y W+3↔W+2 (1 día): 2 coincidentes, 3 hechos → 66,7 % < 75 %; separaciones 3,
2 y 2 → 2 cortas → DIFIERE. Global: 5 semanas evaluadas, 0 SIGUE → DIFIERE; mediana de hechos 3 frente a objetivo 2 →
MAS_RAPIDOS y pauta EX10. Con martes y viernes: 100 % y SIGUE en las 5 semanas.

## 3. Parámetros y etiquetas
| Parámetro (`planificador.cumplimiento`) | Defecto | Etiqueta | Justificación |
|---|---|---|---|
| `semanas` | 8 | I | las 8 semanas que pide la calibración de EX2 |
| `tolerancia_dias` | 1 | I | mover un rápido un día por tiempo o pista es práctica habitual; sin dato publicado [NV] |
| `tolerancia_tope_pct` | 10 | I | error de la distancia GNSS por tramos y redondeo del jinete |
| `umbral_sigue_pct` | 75 | I | 3 de 4 rápidos en su sitio; diseño |
| `cobertura_min` | 0,8 | I | sin bloque de carga no se sabe si hubo rápido |
| `semanas_min` | 4 | I | igual que la mediana mínima de otras tendencias propias |
| `fraccion_semanas_sigue` | 0,75 | I | diseño |
| `diferencia_objetivo` | 1 | I | un rápido por semana es la unidad mínima del planificador |

## 4. Evidencia (solo contexto; ningún umbral sale de aquí)
- Inoue A, dos Santos Bunn P, do Carmo EC, Lattari E, da Silva EB 2022, *Sports Medicine - Open* 8:35,
  doi:10.1186/s40798-022-00420-3 (texto completo, PMC8897524). Revisión sistemática con metaanálisis (27 estudios) en
  humanos: en conjunto, la carga interna planificada por el entrenador y la percibida por el deportista no difieren de
  forma significativa, pero en las sesiones suaves el deportista percibe más de lo previsto; certeza muy baja.
  [E, I-especie]. Uso: lo planificado hay que medirlo frente a lo realizado, no suponerlo.
- Brink MS, Frencken WGP, Jordet G, Lemmink KAPM 2014, *Int J Sports Physiol Perform* 9(3):497-502,
  doi:10.1123/ijspp.2013-0009 (resumen en PubMed 24235774). 33 futbolistas juveniles, 2.446 sesiones: concordancia débil
  entre la dosis prevista y la percibida (r 0,24–0,49). [E-r, I-especie].
- Caballos de carreras: no se encontró ningún estudio que compare el plan semanal con lo realizado en PSI ni árabes
  [NV]. La práctica semanal de referencia del planificador sigue siendo Morrice-West 2020 (P1) [E].

| Fuente | Acceso | Etiqueta | Uso |
|---|---|---|---|
| INOUE_2022_PLANIFICADO_PERCIBIDO | texto completo | E, I-especie | contexto |
| BRINK_2014_ENTRENADORES_JUGADORES | resumen | E-r, I-especie | contexto |

## 5. Qué falta calibrar
- Con el PROTOTIPO (protocolo de campo §6 duotricies): ≥ 8 semanas por caballo con todas las salidas grabadas con la
  espalda RTK y la causa de cada cambio de día anotada en la ficha; fijar ±1 día, 75 % y 80 %, y comprobar si los cortes
  de confianza de EX2 separan las semanas seguidas de las que no.
- Decidir con el usuario si, con práctica MAS_RAPIDOS o MENOS_RAPIDOS estable, se cambia `rapidos_semana_*`.
- Android y Windows: dibujar el bloque `cumplimiento` (iPad: tarjeta del plan semanal, esta misma noche).
