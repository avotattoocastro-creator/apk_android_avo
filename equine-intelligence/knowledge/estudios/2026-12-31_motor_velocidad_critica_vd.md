# Motor nocturno 31/12/2026 — velocidad media máxima por duración y velocidad crítica aparente (VD1–VD2)

**Motor** 2.0.0-dev79 → 2.0.0-dev80 · **KB-1** 1.66.0 → 1.67.0 · **training** 1.37.0 → 1.38.0 · **velocidad_duracion** 1.0.0 (nuevo) ·
**Regla** `VELOCIDAD_CRITICA_VD1_VD2` (PARCIAL) · **Estado:** probado en local con datos sintéticos;
**NO VERIFICADO con caballos reales**.

## 1. Por qué esta pieza
Las prioridades a)–g) de la sesión nocturna ya están implementadas y solo esperan calibración con datos de campo. Faltaba
una métrica de **capacidad** que salga de los datos que ya graba la espalda RTK del PROTOTIPO sin una prueba específica:
el motor tenía el mejor tiempo por distancia dentro de cada trabajo (best splits), la velocidad final relativa (VF1–VF3) y
el perfil aceleración–velocidad (PA1–PA2), pero no la relación **velocidad–duración** entre sesiones. Para un entrenador
de PSI o árabes de llano, la velocidad que el caballo sostiene en 30–240 s (las duraciones de un trabajo rápido y de una
carrera de 1000–4000 m) y su «reserva» por encima de ella (D′) son lo que se quiere seguir semana a semana.

## 2. Qué se implementó
1. **VD1 — sesión** (`src/gnss/speed_duration.cpp`, bloque `velocidad_duracion` del análisis). Para cada duración D
   (10–300 s [I]): v_max(D) = máx [d(t0 + D) − d(t0)]/D sobre la distancia GNSS acumulada entre épocas utilizables,
   interpolada, sin huecos > 2 s [I]; ventanas > 21 m/s descartadas (artefacto).
2. **VD2 — historia** (`src/training/speed_duration_trend.cpp`, `estado.velocidad_critica`). Envolvente de 42 d [I];
   ajuste por mínimos cuadrados d = CS·t + D′ con los puntos de 30–240 s [I-raza] y v ≥ 8 m/s [I], ≥ 3 [E-r]; VALIDO con
   R² ≥ 0,98 [I], CS > 0 y D′ ≥ 0; tendencia frente a los 42 d anteriores (|Δ CS| ≥ 5 % [I]) con marca INFO.
3. Resumen de la sesión con la curva (`velocidad_duracion` [[D, v], …]) para que la historia funcione con resúmenes.

Ejemplo de las pruebas: envolvente v(t) = 14 + 300/t → CS = 14 m/s, D′ = 300 m, D′/CS = 21,4 s, R² = 1; ventana anterior
CS 13,3 → +5,26 % → MAYOR.

## 3. Cifras y fuentes
| Cifra | Valor | Fuente | Etiqueta |
|---|---|---|---|
| Relación tiempo–intensidad en caballos | hiperbólica; mejor que lineal o exponencial; 8 trotones, pruebas de 30–240 s en cinta; W′ ≈ 47 kJ, CP ≈ 2,5 kW | Lauderdale & Hinchcliff 1999, doi:10.1111/j.2042-3306.1999.tb05289.x (resumen) | E-r, I-raza |
| CS y D′ de récords de carreras de PSI (≈ 1–4 km, con jinete) | ≈ 14,4 m/s y ≈ 297 m (D′/CS ≈ 21 s) | Burnley 2023, doi:10.1016/j.cbpa.2023.111387 (texto parcial) | E (solo contexto) |
| Número de pruebas | ≥ 3 (ideal 4–6) | Burnley 2023; Lipková 2025, doi:10.3389/fspor.2025.1520914 | E-r |
| Rango en personas | 2–15 min (recomiendan 3–12) | Lipková 2025 (texto completo) | E-r, I-especie |
| CS con datos de entrenamiento | puede salir infraestimada (esfuerzos no verificados como máximos) | Smyth & Muniz-Pumares 2020, doi:10.1249/MSS.0000000000002412 (PMC7664951) | E-r, I-especie |
| Repetibilidad de campo | CS: CV ≈ 0,4 %; D′: CV ≈ 13 % | Galbraith 2014, doi:10.1123/ijspp.2013-0507 (resumen) | E-r, I-especie |
| Error de W′ en campo | ≈ 27 % (CP ≈ 2 %) | Karsten 2014, doi:10.1055/s-0033-1349844 (resumen) | E-r, I-especie |
| v máxima de PSI en carrera | p98 = 19,05 m/s (44 803 salidas) | Spence 2012, doi:10.1098/rsbl.2011.1120 (PMC3391435) | E |
| CS de PSI o árabes con GNSS de entrenamiento | — | no encontrado | NV |

Todas las cifras están parafraseadas. Las que vienen de un resumen se usan solo como contexto o para justificar un
parámetro de diseño, nunca como umbral del estado del caballo.

## 4. Decisiones de diseño
- Rango de ajuste 30–240 s (no 2–15 min como en personas): el de Lauderdale en caballos y el de las carreras de llano; un
  PSI no sostiene esfuerzos de 10 min por encima de la CS en entrenamiento. Configurable.
- v ≥ 8 m/s: el paso y el trote no informan sobre la CS de un caballo de carreras.
- Es una **CS aparente**: con trabajos de entrenamiento no máximos la CS sale baja y D′ poco fiable. Por eso es INFO, sin
  calibrar, y la nota del JSON lo dice; la tendencia solo es comparable si en las dos ventanas hubo esfuerzos parecidos.

## 5. Lo que falta
- **Calibrar** con el PROTOTIPO (protocolo §6 quinquatricies): bloque de tres trabajos a fondo (≈ 30, 60–90 y 150–240 s)
  en ≤ 14 d, repetido 4–6 semanas después → TE propio de CS y D′, corte de cambio y diferencia con la CS aparente.
- Separar playa y pista (hoy la envolvente mezcla superficies).
- Tarjetas en iPad, Android y Windows (CS, D′, curva y tendencia).
- Leer el texto completo de Lauderdale 1999 (R² y CS en m/s) y la figura de Burnley 2023 (tiempos exactos).
