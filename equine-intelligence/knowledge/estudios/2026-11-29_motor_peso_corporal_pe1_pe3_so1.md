# Motor nocturno 29/11/2026 — peso corporal PE1–PE3, coincidencia SO1 y auditoría dominical

**KB-1 1.35.0 · motor 2.0.0-dev43 · TRAINING 1.8.0** · Autor: Claude (sesión nocturna del motor, sin supervisión).
Nivel: IMPLEMENTADO y probado en local (ASan/UBSan). **NO VERIFICADO** con caballos reales. Nada de esto es un
diagnóstico ni una predicción de lesiones.

## 1. Qué se implementó y por qué

La ficha de campo ya guardaba `pesos.caballo_kg`, pero ninguna regla lo usaba. Las reglas PE1–PE3 (estudio del 20/11
20:08) estaban en PROPUESTA y son lo siguiente en el orden de prioridad de la noche (e), después de GO1 y de los
comparables por condiciones del 28/11. Con una báscula y la ficha del iPad el PROTOTIPO ya puede dar estos datos. SO1
(«severidad alta solo con 2 señales») necesitaba justo la señal de peso, así que se añade su parte de coincidencia con A9.

Código: `equine-intelligence/src/training/body_weight.cpp`. Salida: `estado.peso` de la historia. Pruebas:
`tests/test_body_weight.cpp` (7 casos). Ficha: `docs/algoritmos/12_ENTRENAMIENTO.md`, §5 septies.

## 2. Fórmulas y parámetros

- **Pesajes:** la opción `pesajes` (`fecha`, `kg`, `hora_utc` opcional, `momento` = MATINAL_AYUNAS por defecto) y
  `pesos.caballo_kg` de la ficha de cada sesión con `pesos.caballo_momento`. Si el mismo día hay de los dos, manda el de
  `pesajes`.
- **PE1:** solo cuentan los pesajes MATINAL_AYUNAS. Un pesaje a menos de 12 h de un trabajo rápido (galope ≥ 100 m a
  más de 14 m/s en el bloque de carga) o de una sesión CARRERA/TRIAL queda fuera (`TRAS_RAPIDO`). Si falta la hora, se
  supone el pesaje a las 06:00 UTC y la sesión a las 12:00 UTC [I].
- **PE2:** desvío_i = (kg_i − M_i) / M_i × 100, con M_i = mediana de los pesajes válidos de [d_i − 7, d_i − 1] (≥ 3).
  La señal es **persistente** si ≥ 3 pesajes válidos seguidos (separados ≤ 3 d) cumplen |desvío| ≥ 2 % en la misma
  dirección: grado **AVISO**; **ALTO** si los tres cumplen ≥ 4 %. Si hay menos mañanas, sale una marca INFO.
- **PE3:** los pesajes de los 3 días siguientes a un transporte (opción `transportes` o `transporte.horas` de la ficha)
  quedan fuera (`GRACIA_TRANSPORTE`). Pérdida esperada = horas × 0,5 %, y en kg sobre la mediana. Se compara con la
  observada en el primer pesaje de la gracia.
- **SO1 (parcial):** A9_PERDIDA_FORMA activa + bajada persistente de PE2 → `coincide_a9 = true` y marca SO1 (AVISO
  informativo).
- **Nunca** cambia `estado.nivel`. Todas las marcas llevan «sin calibrar». Toda la salida lleva `validado: false` y
  `cambia_estado: false`.

| Parámetro (`peso_corporal`) | Defecto | Etiqueta |
|---|---|---|
| `dias_referencia` / `min_pesajes_referencia` | 7 / 3 | I |
| `aviso_pct` / `alto_pct` | 2 / 4 | I |
| `mananas_persistencia` / `max_dias_entre_pesajes` | 3 / 3 | I |
| `horas_min_tras_rapido` | 12 | E-r / I-raza / I |
| horas supuestas (pesaje / sesión) | 06:00 / 12:00 UTC | I |
| `dias_gracia_transporte` | 3 | E / I |
| `perdida_transporte_pct_h` | 0,5 | E |

**Ejemplo numérico** (`tests/test_body_weight.cpp` y la fixture del iPad `weight_training_history_psi.json`):

- Pesajes de 500, 502, 498, 500 y 501 kg, y después 490, 489 y 488 kg.
- Día 6: M = mediana{500, 502, 498, 500, 501} = 500, así que 490 kg da −2,0 %.
- Día 7: M = mediana{490, 498, 500, 500, 501, 502} = 500, así que da −2,2 %.
- Día 8: M = 500, así que da −2,4 %.
- Resultado: tres mañanas por debajo del −2 %, grado **AVISO** y dirección BAJA.
- Con 480, 479 y 478 kg (−4,0, −4,2 y −4,4 %), el grado es **ALTO**.
- Si hubo un galope a las 19:00 UTC del día anterior al pesaje del día 7 (11 h antes), ese pesaje queda fuera, la racha
  se queda en 2 y no hay aviso.
- Con un transporte de 6 h la víspera de la bajada: pérdida esperada de 3,0 % (15 kg sobre 500 kg), observada de
  −2,0 %, y sin aviso por la gracia.

Ejemplo de salida (recortado):

```json
"peso": {"reglas":["PE1","PE2","PE3","SO1"],"nivel":"INFO","validado":false,"cambia_estado":false,
 "referencia_kg":498,"ultimo":{"fecha":"2026-11-23","kg":488,"desvio_pct":-2.4},"grado":"AVISO",
 "persistencia":{"direccion":"BAJA","mananas":3,"desde":"2026-11-21"},"coincide_a9":false,
 "marcas":[{"fecha":"2026-11-23","regla":"PE2","nivel":"AVISO","texto":"peso por debajo de su mediana propia en un 2.4 % … sin calibrar: no cambia el estado del caballo"}]}
```

## 3. Evidencia de lo implementado

- **Coleman et al. 2002** (EVJ Suppl 34:165–167, DOI 10.1111/j.2042-3306.2002.tb05411.x). Resumen leído en el
  repositorio de la Universidad de Kentucky. 30 trotones (16 sin furosemida). Tras la carrera pierden −2,71 ± 0,66 %
  y a la mañana siguiente siguen −1,24 ± 0,35 %. Etiqueta [E-r/I-raza]. Justifica PE1: no se pesa justo después de un
  esfuerzo, y el corte de 2 % queda por encima de la caída normal de la mañana siguiente.
- **Warren & Whelen 2002** (EVJ Suppl 34:173–177, DOI 10.1111/j.2042-3306.2002.tb05413.x). Resumen en agregador. 40
  castrados PSI de **carreras de carros (chuckwagon)** durante 5 días: −3,5 kg por carrera (0,7 %) y como máximo
  −5,3 kg (1,0 %) a las 24 h. Etiqueta [E-r/I-raza]: no es carrera en llano.
- **Oikawa & Maeda 2011** (産業動物臨床医学雑誌 2(4):205, texto completo en AgriKnowledge). PSI transportados:
  pierden 0,45–0,55 % por hora de viaje y se recuperan en 3–7 días. Etiqueta [E]. Sostiene los 0,5 %/h y la gracia de
  3 días; esos 3 días son la cota baja y su elección es [I].
- **Friend 2000** (J Anim Sci 78:2568–2580, DOI 10.2527/2000.78102568x). Resumen del editor. 30 h de transporte en
  caballos de raza mixta: −10,3 % sin agua y −4,0 % con agua. Etiqueta [E-r/I-raza]. Es contexto de viaje largo; el
  cálculo por hora (≈ 0,34 %/h y 0,13 %/h) es propio [I].
- **van den Berg et al. 1998** (EVJ 30:316–323, DOI 10.1111/j.2042-3306.1998.tb04104.x). Resumen en agregador,
  paráfrasis automática. 6 PSI, 8 h por carretera, ≈ 3 % de deshidratación. Coherente con Oikawa. Etiqueta [E-r].
- **Hamlin et al. 2002** (EVJ 34(4):383–388, DOI 10.2746/042516402776249146). Resumen en agregador. En 10 trotones
  sobrecargados bajan juntos la V200 y el peso corporal; el resumen no da kg ni % [NV]. Etiqueta [E-r/I-raza]. Sostiene
  la coincidencia de SO1.
- No se encontró ninguna fuente legal con el error típico o el CV del peso en báscula día a día. El candidato,
  PMC5563038, estaba tras un captcha. Por eso los cortes del 2 % y 4 % siguen [I] y sin calibrar.

## 4. Auditoría dominical (8 fuentes de reglas IMPLEMENTADAS)

Las fuentes se leyeron en resúmenes del editor, en fichas institucionales o en agregadores. PubMed, PMC y Europe PMC
pedían captcha o no dieron permiso, y no se esquivaron. Solo el artículo de Schrurs se leyó en texto completo (MDPI).
**Ninguna cifra que el motor usa como umbral cambia**, así que no hay cambios de código por la auditoría.

| Fuente | Regla | Acceso | Veredicto |
|---|---|---|---|
| Estberg 1996, AJVR 57:1549 (DOI 10.2460/ajvr.1996.57.11.1549) | A3 | resumen (agregador) + AGRIS | Confirma: 35 frente a 25 furlongs en 2 meses, RR 3,9 (2,1–7,1); 0,6 frente a 0,5 furlong/día, RR 1,8 (1,4–2,6) |
| Carrier 1998, JAVMA 212:1582 (PMID 9604029) | A5 | agregador | Confirma RR 71 (10 d) y 45 (21 d), solo húmero; IC y DOI [NV] |
| Morrice-West 2025, Vet J 314:106502 (DOI 10.1016/j.tvjl.2025.106502) | A4, fatiga 7 d | agregador + página de la U. de Melbourne | Confirma HR 3,37 (1,01–11,22) y 1,80 (1,53–2,11). Precisión: son HR de la **tasa de fatiga ósea estimada** (405 PSI, 71 lesiones, Tasmania) |
| Schrurs 2024, Animals 14:1342 (DOI 10.3390/ani14091342) | A8 | texto completo (MDPI) | Confirma. 474 caballos en el modelo. Predice ser relativamente rápido en los últimos 600 m de un test de referencia (p < 0,008). La recuperación de la FC a 1 min no predice (p = 0,21) |
| Vermeulen & Evans 2006, EVJ Suppl 36:113 (DOI 10.1111/j.2042-3306.2006.tb05525.x) | A9 | agregador | Confirma ≤ 2 % entre sesiones (n = 12), también para VHRmax y FCmax |
| Hamlin 2002, EVJ 34(4):383 | A9, SO1 | agregador | Confirma +4,0 % en los últimos 1.200 m y −6,9 % de velocidad pico. Añade que el peso baja con la sobrecarga |
| Boston & Nunamaker 2000, AJVR 61:602 (DOI 10.2460/ajvr.2000.61.602) | DM1–DM4 | agregador | Confirma log-HR −4,2 ± 1,5 por milla de breeze y +0,3 ± 0,1 por milla de galope. Que la unidad sea semanal es probable [NV] |
| Hyyppä 1997, AJVR 58:162 (PMID 9028482) | RT1–RT3 | agregador | Glucógeno despreciable a 24 h: se confirma. A 72 h solo vuelve al basal en uno de los dos ensayos (cifra de agregador [NV]). RT1 (≥ 72 h) se mantiene como **mínimo**, no como garantía |

## 5. Qué falta calibrar (PROTOTIPO, `docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md` §6 sexies)

- **Error típico propio del peso:** ≥ 14 mañanas seguidas sin trabajo rápido ni transporte, misma báscula y misma hora.
  Con ese dato se decide si el 2 % es ruido o señal y se sustituyen los cortes de 2 % y 4 %.
- **Caída tras un rápido o una carrera:** pesar la mañana siguiente y a las 48 h.
- **Transporte:** anotar las horas de viaje y pesar las 3 mañanas siguientes, para ajustar los 0,5 %/h y los 3 días.
- **SO1:** falta la tercera señal (comportamiento o valoración del jinete) antes de pensar en subir la severidad.
- **Apps:** el iPad muestra la tarjeta «Peso del caballo» y la ficha pide el momento del pesaje y las horas de
  transporte. Faltan una lista de pesajes diarios sin sesión (opción `pesajes`) y la tarjeta en Android y Windows.
