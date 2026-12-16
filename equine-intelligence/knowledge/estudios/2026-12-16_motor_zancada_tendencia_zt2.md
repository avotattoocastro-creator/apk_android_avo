# Motor nocturno 16/12/2026 — Tendencia propia de la longitud de zancada por tramos (ZT2)

**Motor:** 2.0.0-dev64 · **KB-1:** 1.52.0 · **Training:** 1.24.0 · **Rama:** `claude/motor-noche-2026-12-16`
**Estado:** IMPLEMENTADO y probado con datos sintéticos (local y CI). **NO VERIFICADO** con caballos reales.

## 1. Qué se implementó y por qué
ZT1 (14/12) da la longitud de zancada (L) promediada por tramos de ≥ 200 m, con un error de medida de ≈ 1–1,5 % [I]. Su
pendiente era «tendencia propia de la longitud a velocidad estandarizada en la historia». ZT2 la cierra:
`estado.zancada_tendencia` en la historia compara la L de la última sesión con la del propio caballo **a la misma
velocidad y en las mismas condiciones**, por aire (TROTE y GALOPE). Un acortamiento sostenido a igual velocidad es una
señal práctica para el entrenador (terreno, herraje, equipo, cansancio acumulado). Es INFO y sin calibrar: nunca cambia el
estado del caballo ni es una predicción de lesiones.

## 2. Fórmulas
- Dato por sesión (bloque `zancada_tramos.por_aire` del análisis): L, v, incertidumbre relativa u, tramos usados (≥ 2 [I]).
- Ajuste de velocidad: **L' = L + b·(v_última − v)**.
  - b propia: mínimos cuadrados de L frente a v entre las sesiones del aire (90 d, misma superficie y franja), si hay
    ≥ 8 sesiones, DE de v ≥ 0,5 m/s y 0 < b ≤ 1,5 m por m/s [I].
  - b publicada: galope **0,359 m por m/s** [E]; trote **0,46 m por m/s** [E, I-raza].
- Comparables: misma superficie y franja, condiciones mecánicas (peso del jinete, jinete, going, pendiente; `conditions.cpp`),
  |Δv| ≤ 10 % [I], 90 d [I]. Línea base = mediana de ≤ 10 anteriores, con ≥ 3 [I].
- Ruido: **CMD95 = 1,96·√2·TE** [E]. TE propio por bloques RB1 (≥ 3 sesiones en ≤ 7 d); sin él, 2 % [I]; nunca por debajo
  de la u de ZT1 de la última sesión.
- Sostenido: media de las 3 últimas frente a la mediana de las anteriores, las 3 en la misma dirección y
  |cambio| ≥ 1,96·TE·√(1/3 + (π/2)/n) [I] (error de una media de 3 y de una mediana de n; como CC1).

**Ejemplo numérico** (prueba `stride_trend.sustained_shortening_by_hand`): galope a 15 m/s; base 6,50, 6,52 y 6,48 m (la
de 6,879 m a 16 m/s se lleva a 15 m/s: 6,879 − 0,359 = 6,520); últimas 6,30, 6,31 y 6,29 m. Media reciente 6,30 m frente a
la mediana 6,50 m: −20 cm, −3,08 %. Con TE 1,5 %, límite = 1,96 × 1,5 × √(0,3333 + 0,5236) = 2,72 % → MAS_CORTA_SOSTENIDA.
Con el 2 % por defecto el límite es 3,63 % → DENTRO_DEL_RUIDO: con el TE por defecto hace falta un acortamiento mayor.

## 3. Evidencia (cada cifra con su fuente)
| Cifra | Valor | Fuente | Etiqueta |
|---|---|---|---|
| Pendiente L–v al galope | +0,359 m por m/s; 6,69 m a 16,48 m/s | Pfau 2024, Sensors 24:2441, doi 10.3390/s24082441 (12 PSI castrados de outriders, tierra) | [E]; uso en PSI de carreras y árabes [I] |
| Pendiente L–v al trote | +0,460 m por m/s (Franches-Montagnes), +0,521 (Warmblood), R² 0,98, 3,25–5,5 m/s | Gmel et al. 2024, J Equine Vet Sci 133:105005, doi 10.1016/j.jevs.2024.105005 (texto completo en el repositorio de Utrecht; cinta rodante) | [E, I-raza] |
| Repetibilidad de la duración de zancada al galope | ICC 0,48 (2 años), ≈ 0,2 (3 años); −11,78 ms por m/s a los 2 años | Parkes et al. 2019, Animals 9:466, doi 10.3390/ani9070466 (PMC6680649; 40 PSI) | [E]; no es TE entre días [NV] |
| Precisión de la frecuencia por tramo de 100 m | 0,0091 Hz | Pfau et al. 2022, J Biomech 111364, doi 10.1016/j.jbiomech.2022.111364 (solo resumen) | [E-r]; población [NV] |
| Longitud en carrera | 7,08 ± 0,39 m; −1,134 zancadas/200 m por m/s | Morrice-West et al. 2020, EVJ, doi 10.1111/evj.13370 (manuscrito de autor) | [E] (ya en la KB) |
| CMD95 = 1,96·√2·TE | — | Hopkins 2000, Sports Med 30:1–15, doi 10.2165/00007256-200030010-00001 | [E] |
| TE entre días de la longitud de zancada | no publicado (búsqueda 16/12) | — | [NV]; 2 % por defecto [I] |

Comprobación cruzada de la pendiente de galope: con Morrice-West 2020 (28,32 zancadas/200 m a 16,63 m/s y −1,134 zancadas
por m/s), dL/dv = 200 × 1,134 / 28,32² ≈ 0,28 m por m/s (cálculo nuestro [I]), del mismo orden que 0,359.

## 4. Lo que falta calibrar (PROTOTIPO)
- TE propio con ≥ 2 bloques de 3 sesiones estandarizadas (≤ 7 d, mismo jinete, pista y trabajo) por caballo.
- Pendiente de trote propia en arena o playa (la publicada es de cinta rodante y de razas no de carreras).
- Sensibilidad real: fotocélulas o conos cada 200 m y vídeo ≥ 120 fps para comprobar que 10–20 cm se detectan.
- Protocolo: `docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md` § 6 tervicies.

## 5. Apps
- iPad: tarjeta «Zancada a la misma velocidad» en la historia del caballo (`TrainingStrideTrend.swift`,
  `StrideTrendCard.swift`, prueba `StrideTrendTests` con fixture escrita por el motor).
- Android y Windows: pendiente de mostrar `estado.zancada_tendencia`.
