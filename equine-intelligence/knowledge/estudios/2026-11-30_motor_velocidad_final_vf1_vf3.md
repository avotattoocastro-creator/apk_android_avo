# Motor nocturno 30/11/2026 — Velocidad final relativa VF1–VF3

**Motor:** 2.0.0-dev45 · **KB-1:** 1.36.0 · **Training:** 1.9.0 · **Rama:** `claude/motor-noche-2026-11-30`
**Estado:** IMPLEMENTADO y probado con datos sintéticos (local, ASan/UBSan). **NO VERIFICADO** con caballos reales.

## Qué se implementó y por qué
Las prioridades a)–e) de la noche ya están hechas o en PARCIAL con lo que falta pendiente de datos de campo. De la f),
la combinada de Verheyen (VC1–VC4) cambia las severidades de alertas que ya existen y necesita la aprobación del usuario;
P7 ya está hecho. Quedaban dos pendientes del motor que se pueden hacer con los datos que ya graba la espalda RTK:

1. **Velocidad final relativa propia de AVO** (pendiente desde el estudio extra 2 del 19/11).
2. **A8 con el último parcial de 200 m** mostrado solo junto a su dispersión propia (KB 1.9.0 y 1.14.0).

Se resuelven juntos en `src/training/final_speed.cpp` → `estado.velocidad_final` de la historia.

## Fórmulas
- **VF1.** Trabajo rápido de referencia = el `TRABAJO_RAPIDO` de mayor `v_max` de la sesión.
  FS % = 100 · v_final / v_media del trabajo, con v_final = último parcial de 200 m (trabajos ≥ 600 m) o últimos 600 m
  (trabajos ≥ 1000 m). Es la *Finishing Speed %* de Timeform: velocidad del tramo final frente a la media de la carrera,
  que Timeform interpreta solo frente al **par** de cada pista y distancia, sin umbrales.
- **VF2.** Par propio = mediana del FS % en los trabajos comparables anteriores (misma superficie y franja de playa,
  mismo tipo: trabajo frente a carrera/trial, distancia ±25 %, filtros de peso cargado, jinete y going de PC2/GO1),
  180 d, las 12 más recientes, ≥ 4. Diferencia en puntos y en DE propias: d = (FS − par) / max(DE, 1 punto).
  Clase: ≥ +1 DE POR_ENCIMA, ≤ −1 DE POR_DEBAJO, si no DENTRO_DEL_RANGO; marca INFO con d ≤ −1,5 DE en los últimos 14 d.
- **VF3.** v del último parcial de 200 m frente a su mediana y DE propias en las mismas comparables, con DE mínima
  0,10 m/s. Sin umbral fijo.

**Ejemplo** (`tests/test_final_speed.cpp`, fixture del iPad `fs_training_history_psi.json`): cinco trabajos de 1200 m a
15,00 m/s con último 200 m a 15,00 · 15,30 · 15,60 · 15,15 · 15,45 m/s → FS 100–104 %, par 102 %, DE √2,5 = 1,58. Sexto:
14,25 m/s → FS 95 %, −7 puntos = −4,43 DE → POR_DEBAJO, marca VF2; VF3: par 15,30 m/s, DE 0,237, −1,05 m/s. Estado del
caballo sin cambios (NORMAL).

## Cifras y fuentes
| Cifra o idea | Valor | Fuente | Etiqueta |
|---|---|---|---|
| Finishing Speed % = v del parcial final / v media × 100, comparada con el par de pista y distancia (Ascot milla ≈ 101 %, Epsom ≈ 108 %); sin umbrales | definición | Timeform, *An introduction to sectional timing, part 2* (fuente comercial; leída el 20/11) — https://www.timeform.com/horse-racing/features/sectionals/an_introduction_to_sectional_timing_part_2 | [E] (definición) |
| El último parcial de 200 m es la unidad de velocidad y zancada asociada a lesión: HR 1,18 (1,09–1,28) por cada 0,1 m/s menos | contexto, no umbral | Wong et al. 2023, Equine Vet J 55:194–204, doi 10.1111/evj.13581 (manuscrito aceptado en minerva-access) | [E] |
| Variación entre salidas del parcial final: ICC del caballo ≈ 0,66 (nº de zancadas y duración); sin DE intra-caballo publicada del último parcial | por eso par y DE propios | Morrice-West et al. 2020, Equine Vet J, doi 10.1111/evj.13370 | [E] |
| Ruido entre carreras del último parcial ≈ 0,66 m/s | razón para no usar un umbral fijo | KB 1.14.0 (estudio 20/11 12:10) | [I] |
| Los últimos 600 m del trabajo predicen el rendimiento en un establo | apoyo de usar 600 m | Schrurs et al. 2024, Animals 14:1342, doi 10.3390/ani14091342 | [E-r] |
| Ventana 180 d, ≥ 4 / ≤ 12 comparables, ±25 % de distancia, ±1 / −1,5 DE, DE mínimas 1 punto y 0,10 m/s, trabajos ≥ 600 / ≥ 1000 m | parámetros | diseño AVO | [I] |

No se ha encontrado ninguna fuente que dé un umbral de riesgo para el FS % ni la DE propia del FS % en PSI o árabe en
entrenamiento: [NV]. Búsqueda de la noche sin fuentes nuevas (Morrice-West 2020 y Wong 2023 ya estaban en la KB).

## Lo que falta calibrar (protocolo §6 septies)
- DE propia del FS % y del último 200 m con ≥ 4 trabajos comparables por caballo (misma pista, superficie y distancia).
- Separar lo que pidió el jinete («en mano», «a ritmo», «apretado»): hoy no hay campo en la ficha.
- Par por pista concreta cuando un caballo trabaje en dos pistas de la misma superficie.
- Importador de los PDF de tracking por 200 m (carreras de France Galop) como serie informativa.
- Android y Windows: mostrar `estado.velocidad_final` (el iPad ya la muestra).
