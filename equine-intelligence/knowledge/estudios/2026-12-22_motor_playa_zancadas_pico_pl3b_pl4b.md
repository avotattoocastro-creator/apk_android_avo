# Motor nocturno 22/12/2026 — Playa por franjas con las zancadas de la cincha (PL3B) y el pico vertical en g (PL4B)

**Motor 2.0.0-dev71 · KB-1 1.58.0 · TRAINING 1.29.0 · regla `PLAYA_LINEA_BASE_PL1_PL6` (sigue PARCIAL)**
Probado en local (ASan/UBSan y Release) y en CI. **NO VERIFICADO con caballos reales.** Todo INFO, «no validado»; nunca
cambia el estado del caballo y no es una medida de la carga del miembro ni una predicción de lesiones.

## Por qué esta pieza
La playa por franjas es la prioridad (a) de la sesión nocturna y es donde entrena la cuadra (Laredo). PL2–PL6 estaban
implementadas desde dev39, pero la ficha dejaba pendientes dos huecos que se pueden cerrar con lo que **ya graba el
PROTOTIPO** (cincha XIAO ESP32-C6 + BNO085 y GNSS RTK de la espalda):
- PL3 estimaba la pendiente zancada~velocidad con solo 2 pares por sesión (las velocidades de referencia); el análisis
  ya trae cada zancada de galope con su velocidad (`trabajo_pista.zancadas.lista`, STRIDE_V2).
- PL4 contaba impactos atípicos por km; la cincha da el pico vertical de cada zancada en g, que describe el suelo de
  forma continua.

## Qué se implementó
1. **Estadísticos por sesión** (`training_stride_stats`): con las zancadas a v ≥ v_trabajo, n, medias y sumas centradas
   Sxx = Σ(v − v̄)², Sxl, Sxf, Sxp. Los picos recortados por saturación (SAT1) no entran; los atípicos (> mediana +
   6·1,4826·MAD, el mismo criterio que `IMPACTO_ATIPICO`) se descartan y se cuentan. Se guardan en el resumen
   (`zancadas_pares`, `zancadas_pico`), así la historia no necesita la lista de zancadas.
2. **PL3B:** b = Σ_s Sxl_s / Σ_s Sxx_s (regresión intra-sesión agrupada; el efecto fijo de la sesión absorbe suelo,
   marea y día). Con ≥ 60 zancadas en ≥ 2 sesiones y DE de v intra-sesión ≥ 0,5 m/s, sustituye a la de los pares
   (`origen_pendiente: PROPIA_ZANCADAS`). Si no, sigue la de los pares o la de Pfau 2024.
3. **PL4B:** p*_s = p̄_s + b_p·(v_c − v̄_s), v_c = mediana de las velocidades medias de las sesiones. b_p solo propia
   (no hay valor publicado); sin ella b_p = 0 y solo se comparan sesiones a ≤ 1 m/s de v_c. Mediana y MAD por franja,
   efecto frente a ORILLA_FIRME y última sesión frente a su franja (sin ella misma, ≥ 4 sesiones): marca INFO
   `PL4B_PICO_VERTICAL_FRANJA` con |cambio| ≥ 15 % y |z| ≥ 2.

Ejemplo numérico y tabla de parámetros: ficha `docs/algoritmos/14_BASE_CIENTIFICA.md`, §3 septies B.

## Evidencia (parafraseada)
| Cifra o afirmación | Fuente | Etiqueta | Uso |
|---|---|---|---|
| Longitud de zancada +0,359 m por m/s (IC 0,351–0,367) y frecuencia +0,018 Hz por m/s en galope sobre tierra | Pfau 2024, Sensors 24:2441, doi 10.3390/s24082441 (texto completo; tablas 2 y 3) | [E] PSI, pero *outriders*, no caballos de carreras | Previa de PL3 cuando no hay zancadas suficientes |
| La fuerza máxima estimada del miembro sube con la velocidad (≈ 16,8 → 24,7 N/kg en anteriores de 9 a 17 m/s) | Witte 2006, J Exp Biol 209:4389, doi 10.1242/jeb.02518 (texto completo; tabla 1) | [E] PSI | Indica que el pico puede depender de la velocidad → hay que estandarizar |
| El desplazamiento vertical de la cruz baja con la velocidad (≈ 0,103 m a 9 m/s y 0,091 m a 12 m/s en llano) | Parsons 2008, J Exp Biol 211:945, doi 10.1242/jeb.006692 (texto completo) | [E] PSI | El signo de la pendiente del pico no se puede suponer → solo propia |
| Picos de aceleración dorsoventral del tronco frente a la velocidad: solo en figuras | Pfau 2006, J Exp Biol 209:3742, doi 10.1242/jeb.02439; Parsons 2008 fig. 2C | [NV] | Pendiente publicada inexistente en lo leído |
| En playa la deceleración del casco en el impacto baja mucho en arena húmeda profunda frente a la húmeda firme (≈ 59 % a 25 km/h) | Chateau 2011, EVJ Suppl 38:488, doi 10.1111/j.2042-3306.2010.00277.x (solo resumen) | [I-raza] trotones al trote, casco | Dirección esperada del efecto de la franja, no su tamaño en la cincha |
| Impacto del casco 1,4–1,9 veces mayor en hierba que en pista artificial al galope | Horan 2022, Animals 12:2161, doi 10.3390/ani12172161 (texto completo parcial) | [E] PSI retirados, casco | Contexto: el suelo cambia el impacto; no da la aceleración del tronco |
| Pico del casco al aterrizar menor en sintética que en hierba | Setterbo 2009, Am J Vet Res 70:1220, doi 10.2460/ajvr.70.10.1220 (resumen) | [E] PSI, trote y medio galope | Contexto |
| Mínimos de zancadas (60, 20), DE 0,5 m/s, k = 6, 1 m/s sin pendiente, 15 % y 2 MAD | Diseño propio | [I] | Parámetros configurables en `playa` |

Fuente nueva en la KB: `HORAN_2022_ANIMALS`. Las demás ya estaban (`PFAU_2024`, `WITTE_2006`, `PARSONS_2008_PENDIENTE`,
`PFAU_2006_COM_GALOPE`, `CHATEAU_2011`, `SETTERBO_2009`). No consultado: PMC11054522 (permiso no concedido; se leyó la
versión del editor), texto completo de Chateau 2011, Setterbo 2009 y Barrey 2001.

## Qué falta calibrar (PROTOTIPO, Laredo)
- TE propio del pico por franja: 3 sesiones seguidas en la misma franja, velocidad y ventana de marea.
- Pendiente propia del pico: tramos a 2–3 velocidades por sesión, cincha en la misma posición marcada.
- Vídeo ≥ 120 fps de una sesión por franja para separar suelo de colocación de la cincha.
- Con esos datos, revisar el 15 %/2 MAD de la marca y el 1 m/s de la comparación sin pendiente.
Protocolo: `docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md`, §4.

## Pendiente en las apps
iPad: añadir a la tarjeta «Playa por franjas» la fila «Golpe en la cincha a la misma velocidad» por franja y la marca;
Android y Windows: mostrar `estado.playa.pl4b` y `pl3.zancadas` (hoy no muestran `estado.playa`).
