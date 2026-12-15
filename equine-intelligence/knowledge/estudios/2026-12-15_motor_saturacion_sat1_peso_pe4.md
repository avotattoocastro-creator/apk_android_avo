# Motor nocturno 15/12/2026 — Saturación de la cincha en galope (SAT1) y error típico propio del peso (PE4)

**Motor 2.0.0-dev63 · KB-1 1.51.0 · trabajo_pista 1.3.0 · training 1.23.0 · rama `claude/motor-noche-2026-12-15`**
Probado solo con datos sintéticos (pruebas locales y CI). **NO VERIFICADO con caballos reales.**

## Por qué estas dos piezas

Las prioridades a)–g) de la sesión nocturna están hechas o PARCIALES a la espera de datos de campo; VC1–VC4 cambia
severidades y espera la aprobación del usuario; el modelo óseo B sigue sin paso de integración publicado; SO2 necesita
lactato, que el PROTOTIPO no mide. Quedaban dos pendientes pequeños que se pueden implementar con lo que ya graba el
PROTOTIPO y que protegen la lectura de métricas que el entrenador ya ve:

1. **Contador de saturación de la cincha** (pendiente del 20/11 16:10, KB 1.18.0): umbral 7,9 g por eje e invalidar los
   picos del tramo si las saturadas superan el 0,1 % en galope. El motor contaba las muestras saturadas de la sesión,
   pero no invalidaba nada: un pico recortado por el rango de ±8 g entraba en el pico vertical mediano y en los
   impactos atípicos.
2. **Error típico propio del peso** (lo único que faltaba de PE1–PE3, KB 1.35.0): los cortes de 2 % y 4 % de PE2 son
   [I] y nadie sabe si el 2 % está por encima del ruido de la rutina de pesaje de cada cuadra.

## Qué se implementó

### SAT1 (`src/racing/racing.cpp`, `trabajo_pista.cincha.saturacion_galope`)

- Muestra saturada: algún eje **bruto** (con la gravedad) con |a| ≥ 7,9 g [I]; sin escala BNO085, el límite de int16.
- Por cada tramo de galope seguido (aire GALOPE de la IMU): % de muestras saturadas. Si supera el 0,1 % [I], las zancadas
  del tramo llevan `pico_recortado: true`, salen de `pico_vertical_mediano_g` y de la detección de IMPACTO_ATIPICO, y se
  añade un aviso SAT1.
- `muestras_saturadas` y los eventos SATURACION usan el mismo umbral (antes 0,98·8 = 7,84 g).
- Opción `sat1` {`activa`, `umbral_g` 7–8, `limite_tramo_pct` 0–10}.

Ejemplo (prueba `pista.sat1_gallop_saturation`): 10 750 muestras de galope a 125 Hz y un golpe de +10 g que satura 3
muestras → 3/10 750 = 0,028 % < 0,1 %: picos fiables, el golpe sale como impacto atípico. Con el límite en 0,01 % el
tramo queda no fiable y el golpe deja de contar.

### PE4 (`src/training/body_weight.cpp`, `estado.peso.error_tipico`)

- Pares de pesajes VÁLIDOS consecutivos (después de PE1 y PE3) separados ≤ 2 d [I], el primero en los últimos 60 d [I];
  mínimo 6 pares [I].
- **TE = DE(d)/√2** con d = kg₂ − kg₁ (Hopkins 2000 [E]); la DE quita la deriva media (crecimiento, estación).
- TE % = 100·TE / media de los pares; **CMD = 1,96·√2·TE %** (95 %).
- Si el `aviso_pct` de PE2 (2 %) < CMD → marca INFO PE4 «el aviso queda dentro del ruido propio del peso». Nunca cambia
  el grado de PE2 ni el estado.
- Opciones `peso_corporal.error_tipico`, `te_dias_ventana`, `te_max_dias_par`, `te_min_pares`.

Ejemplo (prueba `peso.pe4_typical_error_hand_values`): 500, 502, 498, 500, 501, 500, 499, 501 kg → d = {+2, −4, +2, +1,
−1, −1, +2}, DE = 2,268 kg, TE = 1,604 kg = 0,321 %, CMD = 0,889 % < 2 %. Rutina ruidosa (500, 512, 490, 510, 492, 508,
491, 509): TE = 13,57 kg = 2,71 %, CMD = 7,51 % → INFO.

## Evidencia (solo la necesaria; subagente de búsqueda de ≈ 20 min, fuentes primarias y legales)

| Cifra | Valor | Fuente | Acceso | Etiqueta |
|---|---|---|---|---|
| Rango del acelerómetro del BNO080 (mismo documento base que el BNO085) | ±8 g, 12 bits; giróscopo ±2000 °/s | Hillcrest Laboratories 2017, BNO080 Data Sheet 1000-3927 rev 1.3, §1 — https://cdn.sparkfun.com/assets/b/e/e/7/4/BNO080.pdf | oficial (copia del distribuidor) | E (BNO085: NV) |
| Umbral de saturación | 7,9 g = 98,75 % del fondo | diseño | — | I |
| Límite por tramo | 0,1 % | estudio 20/11 16:10 | — | I |
| Pico del tronco de PSI al galope en g | no publicado | — | — | NV |
| IMU del RVC en el sacro de PSI al galope (11–20 m/s) | ±20 g | Parkes RSV et al. 2019, Animals 9:466, doi:10.3390/ani9070466 | texto completo | E (indicio indirecto) |
| IMU en el tronco a canter de caballos de salto | ±8 g, sin saturación informada | Schmutz A et al. 2020, Sensors 20:518, doi:10.3390/s20020518 | texto completo | E, I-raza |
| Picos en la caña al galope corto (no tronco) | 14,0 ± 0,9 g con sensores ±16 g | Fercher C et al. 2024, Sensors 24:8170, doi:10.3390/s24248170 | texto completo | E, I-raza (solo contraste) |
| Método del error típico | TE = DE de las diferencias / √2 | Hopkins WG 2000, Sports Med 30:1–15, doi:10.2165/00007256-200030010-00001 | texto completo | E |
| Ayuno parcial de 24 h | ≈ −3,5 % del peso en ponis entrenados (cita Duren 1990 [NV]) | Duren SE, «The Gut During Exercise», KER Advances in Equine Nutrition I, pp. 149–160 — https://ker.com/wp-content/uploads/The-Gut-During-Exercise.pdf | texto completo (revisión) | E-r, I-raza |
| Variación estacional del peso de PSI | machos más pesados en otoño–invierno; amplitud NV | Takahashi Y, Takahashi T 2017, BMC Vet Res 13:257, doi:10.1186/s12917-017-1184-3 | resumen | E-r |
| Error típico o CV diario del peso matinal en PSI o árabes | no encontrado | — | — | NV |
| Precisión de una báscula de caballos | 0,5 kg (≈ 0,1 % de 500 kg) | Górniak W et al. 2020, Animals 10:1750, doi:10.3390/ani10101750 | texto completo | E (el error del aparato es despreciable frente al biológico) |

Lo que no se pudo leer: texto completo de Takahashi 2017 (PMC, sin permiso desde la nube), Europe PMC (bloqueado por el
proxy) y la hoja propia del BNO085 de CEVA. No se esquivó ningún bloqueo.

## Qué falta calibrar (datos del PROTOTIPO, `docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md` §6 duovicies)

- **SAT1:** % de muestras ≥ 7,9 g en 3 trabajos rápidos por caballo (≥ 15 m/s, recta y curva). Si el peor tramo pasa del
  0,1 % en más de 1 de cada 3 trabajos, la BETA debe ir a ±16 g y el pico vertical del PROTOTIPO no vale a esas velocidades.
- **PE4:** ≥ 14 mañanas seguidas de pesaje en ayunas a la misma hora con la misma báscula. Con el TE real, decidir con el
  usuario si los cortes de PE2 pasan a múltiplos del CMD propio.
- Llevar la fracción saturada a la historia (tendencia por sesión) y mostrar las dos piezas en Android y Windows.

Fatiga ósea y picos de impacto: nunca una predicción de lesiones. Peso: no es un diagnóstico.
