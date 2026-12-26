# Motor nocturno 26/12/2026: saturación de la cincha en la historia (SAT2) y desviación frente a la línea base de A7/A8 en el plan (EX9)

**Motor 2.0.0-dev75 · KB-1 1.62.0 · training 1.33.0 · rama `claude/motor-noche-2026-12-26`**
Probado solo con datos sintéticos (pruebas locales y CI). **NO VERIFICADO con caballos reales.**

## Por qué estas dos piezas

Las prioridades a)–g) de la sesión nocturna están implementadas o PARCIALES, a la espera de datos de campo o de una
decisión del usuario (VC2/VC3 ya activadas el 22/12; SO2 necesita lactato; ES2 no mejora nada que vea el entrenador). Quedaban
dos pendientes pequeños y concretos que se pueden calcular con lo que ya graba el PROTOTIPO:

1. **SAT2**: el `falta` de `CINCHA_SATURACION_SAT1` pedía «llevar la fracción a la historia». El protocolo de campo
   (§6 duovicies) ya fijaba el criterio de decisión del hardware (más de 1 de cada 3 trabajos rápidos con algún tramo no
   fiable ⇒ ±16 g en la BETA), pero había que contarlo a mano sesión por sesión. Ahora lo cuenta el motor, justo antes de
   pedir la PCB de la cincha BETA.
2. **EX9**: el `falta` de `PLANIFICADOR_EXPLICACION_EX1_EX3` pedía la «desviación frente a la línea base por métrica
   (A7/A8) en el texto de cada día». El entrenador ve el rápido propuesto junto a cómo salió la última sesión frente a lo
   habitual del caballo, sin buscarlo en otra tarjeta.

## Qué se implementó

### SAT2 (`src/training/saturation_trend.cpp`, `estado.saturacion_cincha`)

- Resumen de sesión: `trabajo_pista.saturacion_galope` = [muestras de galope, saturadas, tramos, tramos no fiables,
  peor tramo %, zancadas con pico no fiable], solo si SAT1 se evaluó.
- Ventana de 60 d [I]; sesión **rápida** si su v_max ≥ 15 m/s [I] (el galope rápido del protocolo; en árabes [I-raza]).
- Por banda (rápidas / resto): % conjunto = 100·Σ saturadas / Σ muestras; fracción p = k/n de sesiones con algún tramo no
  fiable; límite superior de **Wilson** al 95 %: (p + z²/2n + z·√[p(1−p)/n + z²/4n²]) / (1 + z²/n), z = 1,96 [E, método].
- Estado: POCOS_DATOS (< 3 rápidas [I]) | FRECUENTE (p > 1/3 [I], protocolo) con `sugerir_16g` | DESPRECIABLE (ninguna
  rápida con tramos no fiables y % conjunto < 0,1 % [I]) | OCASIONAL.
- Opción `saturacion_cincha`. INFO, indicador del sensor, nunca cambia el estado.

Ejemplo (prueba `saturation_trend.sat2_reference_by_hand`): rápidas con 5/10 000, 40/8000 y 3/12 000 muestras saturadas,
una con un tramo no fiable → 48/30 000 = 0,16 %, p = 1/3 → OCASIONAL, Wilson 0,792. Con 2 de 3 → FRECUENTE (Wilson
0,939). Sin tramos no fiables → DESPRECIABLE, pero Wilson de 0/3 = 0,562: con 3 sesiones aún no se puede descartar que la
saturación sea frecuente; el protocolo pide seguir hasta ≥ 6 rápidas antes de dar por bueno el ±8 g.

### EX9 (`src/training/plan_explain.cpp`, `semana_siguiente.explicacion.desviacion_linea_base`)

- Última sesión con datos de pista de ≤ 14 d [I]. Para la zancada a la 1.ª y 2.ª velocidad de referencia (A7) y la v de
  los últimos 600 m (A8): mismas comparables que A7/A8 (`training_drift_series`) y misma línea base (`kb_drift_down`:
  mediana de hasta 12 sesiones anteriores a las 3 últimas).
- cambio = última − línea base. ALERTA_ACTIVA si A7/A8 saltan (2 de 3 o CUSUM); BAJO_UMBRAL si cambio ≤ −0,10 m (A7, Wong
  2023 [E]) o ≤ −0,20 m/s (A8, Schrurs 2024 [E]); POR_ENCIMA si sube lo mismo; DENTRO; SIN_LINEA_BASE con < 5 comparables.
- El porqué de cada rápido propuesto lleva la frase; con BAJO_UMBRAL o ALERTA_ACTIVA, «revisar al caballo antes de este
  rápido» y la pauta `PLANIFICADOR_EX9`. No cambia la propuesta.

Ejemplo (prueba `plan_ex9.below_threshold_in_fast_day_text`): zancada 6,50 m y 6,35 m en la última → −0,15 m →
BAJO_UMBRAL (1 de 3: A7 no salta); 600 m 16,10 frente a 16,00 → +0,10 → DENTRO.

## Fuentes (solo lo necesario esta noche; búsqueda de ≈ 5 min)

| Cifra | Valor | Fuente | Acceso | Etiqueta |
|---|---|---|---|---|
| Rango del acelerómetro de la cincha | ±8 g | Hillcrest 2017, BNO080 Data Sheet rev 1.3 (ya en la KB, `HILLCREST_BNO080_DATASHEET`) | oficial | E |
| Umbral 7,9 g y 0,1 % por tramo | — | diseño (KB 1.51.0) | — | I |
| Criterio «más de 1 de cada 3 rápidas» y 15 m/s | — | `docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md` §6 duovicies (diseño AVO) | — | I |
| Intervalo de Wilson | (p + z²/2n ± z·√[p(1−p)/n + z²/4n²]) / (1 + z²/n) | Wilson EB 1927, JASA 22:209–212, doi:10.1080/01621459.1927.10502953 (no leído); fórmula leída en la ec. 1 de Lyles RH, Weiss P, Waller LA 2019, J Stat Comput Simul 90:75–89, doi:10.1080/00949655.2019.1672695 (PMC7531056) | texto completo (Lyles) | E (método) |
| Buen comportamiento de Wilson con n pequeño | — | Brown LD, Cai TT, DasGupta A 2001, Stat Sci 16:101–133, doi:10.1214/ss/1009213286, citado por Statistics Canada 2017 (https://www150.statcan.gc.ca/pub/12-001-x/2017002/article/54872/01-eng.htm) | secundaria | E-r |
| Umbral de A7 | 0,10 m de zancada (HR 1,11 por cada 10 cm menos) | Wong 2023 (ya en la KB) | — | E |
| Umbral de A8 | 0,20 m/s en los últimos 600 m | Schrurs 2024 (ya en la KB) | — | E/I |
| Pico del tronco de PSI al galope en g | no publicado | — | — | NV |

## Qué falta calibrar

- **SAT2:** ≥ 6 trabajos rápidos por caballo con la cincha del PROTOTIPO (recta y curva); si sale FRECUENTE, decidir con el
  usuario ±16 g para la BETA antes de pedir la PCB; 15 m/s en árabes; separar recta y curva por tramo.
- **EX9:** ≥ 8 semanas por caballo con lo propuesto y lo hecho, y si el entrenador revisó al caballo cuando se pedía, para
  decidir si BAJO_UMBRAL debe recortar el rápido; añadir el TE propio de la zancada (ZT2) y de los 600 m (RB1) al texto.
- Apps: iPad, Android y Windows no muestran todavía ninguno de los dos bloques.

Ninguna de las dos piezas es una predicción de lesiones ni un diagnóstico.
