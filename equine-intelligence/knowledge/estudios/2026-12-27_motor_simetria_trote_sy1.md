# Motor nocturno 27/12/2026 — Simetría de la cincha al trote en la historia (SY1) y auditoría dominical

**Motor:** 2.0.0-dev76 · **KB-1:** 1.63.0 · **Training:** 1.34.0 · **Rama:** `claude/motor-noche-2026-12-27`
**Validación:** pruebas locales y CI; **NO VERIFICADO** con caballos reales. INFO, sin calibrar.

## 1. Por qué SY1
Casi todo el orden de prioridad de la sesión nocturna (playa PL2–PL6, carga, planificador, cinética de la FC, going,
peso, Verheyen, índice tendinoso, modelo óseo, mano de galope, repetibilidad) ya está implementado, al menos en parte, y
lo que falta depende de calibrar con datos de campo o de que el usuario lo apruebe. En cambio, la simetría de la cincha
(ficha 09) se calculaba en cada sesión pero **no pasaba a la historia**: el entrenador veía una cifra suelta sin
referencia. La cincha del PROTOTIPO (XIAO + BNO085) ya la graba en cada trote, así que SY1 aprovecha un dato que ya
existe: avisa cuando la señal cambia frente a lo habitual de ese caballo, que es lo útil para mirar al caballo antes de un
trabajo exigente.

## 2. Qué se implementó
- **Por sesión** (resumen compacto `simetria_trote`): grupo TROTE del bloque `simetria` (IMU de menor id), con la mediana
  de ln(A1/A2) y de la asimetría temporal (d1 − d2)/(d1 + d2) entre ventanas. La sesión es apta con ≥ 5 ventanas regulares.
- **Historia** (`estado.simetria_tendencia`): la última sesión apta (≤ 14 d) frente a la línea base de sus comparables.
  - Comparables: sesiones aptas anteriores en 60 d, de la misma superficie, sin la primera sesión del caballo, las 8 más
    recientes y al menos 3.
  - Por métrica: línea base = mediana; dispersión = max(1,4826·MAD, suelo), con suelo 0,03 en ln(A1/A2) y 0,01 en la
    asimetría temporal; z = (x − mediana)/dispersión.
  - Estados: hay CAMBIO con |z| ≥ 2. Es CAMBIO_PERSISTENTE si ≥ 2 de las 3 últimas sesiones aptas superan k en el mismo
    sentido; si no, CAMBIO_PUNTUAL. Los demás estados son ESTABLE, POCOS_DATOS y SIN_DATOS.
  - Además, `coincide_valoracion` marca si esa sesión trae una valoración de alerta o una incidencia.
  - Todo es INFO: nunca cambia el estado del caballo ni da lado, extremidad o diagnóstico.
- **Ejemplo:** comparables 0,10, 0,12, 0,08 y 0,11 (la primera sesión, 0,50, queda fuera) → mediana 0,105;
  1,4826·MAD = 0,0148, por debajo del suelo, así que la dispersión es 0,03. Una última sesión de 0,30 da z = 6,5 →
  CAMBIO_PUNTUAL. Si la siguiente da 0,28 (mediana 0,11, z = 5,67) → CAMBIO_PERSISTENTE.

## 3. Evidencia (cifras leídas, parafraseadas)
| Fuente | Acceso | Cifras usadas | Uso | Etiqueta |
|---|---|---|---|---|
| Sepulveda Caviedes, Forbes, Pfau 2018, EVJ 50:513, doi:10.1111/evj.12802 | texto completo (manuscrito aceptado, repositorio del RVC) | 14 PSI en entrenamiento, nuca y pelvis; mediana de las diferencias 4–7 mm entre días; el 90 % cabe en 9–16 mm; ICC 0,73 entre días frente a ≥ 0,89 dentro del día | la referencia es la dispersión entre sesiones; k = 2 ≈ p90–95 | E-r (sin tronco) |
| Hardeman et al. 2019, EVJ 51:831, doi:10.1111/evj.13075 | texto completo (PMC6850282) | 12 caballos, 3 días en ≈ 42 d; cruz con intervalo de predicción de 3 mm; menos variación en suelo duro que en blando; el día 1 varía más | misma superficie; sin la primera sesión; línea base propia | E-r [I-raza] |
| Pfau et al. 2025, Animals 15:2449, doi:10.3390/ani15162449 | texto completo (MDPI) | 256 PSI, 1.376 pares mensuales; p95 de 17–33 mm, mayor que entre días o semanas; cambio de signo cerca de cero en el 27–34 % | ventana reciente (60 d); usar \|z\| y no el signo absoluto | E-r |
| Rhodin et al. 2017, PLoS ONE 12:e0176253, doi:10.1371/journal.pone.0176253 | texto completo (repositorio del RVC) | 161 de 222 caballos tenidos por sanos (72,5 %) superan algún umbral | solo cuenta el cambio propio | E-r [I-raza] |
| Rhodin et al. 2018, EVJ 50:818, doi:10.1111/evj.12844 | texto completo (PMC6175082) | en la cruz, misma dirección que la cabeza en las manos (0,05–0,10 mm/mm) y contraria a la pelvis en los pies (−0,35 a −0,55) | nunca lado ni extremidad | E [I-raza] |
| Bosch et al. 2018, Sensors 18:850, doi:10.3390/s18030850 (ya en la KB) | texto completo parcial | lleva un sensor esternal en la cincha; cifras del esternón [NV] | la cincha lleva la señal | contexto |

**[NV]:** no hay error típico, CMD ni repetibilidad entre días publicados para un IMU en el esternón o la cincha.
Ninguna fuente usa ln(A1/A2) de aceleración, así que los mm no se trasladan. En árabes no hay nada. Por eso k, los
suelos, las ventanas y la persistencia son de diseño [I].

## 4. Auditoría dominical (6 fuentes de reglas IMPLEMENTADAS)
| Fuente | Acceso conseguido | Resultado |
|---|---|---|
| HADA_2007_EVJ_TAU | agregador (MadBarn, PMID 17402409); Scilit bloqueado | confirmado r = 0,43 con el VO₂max; se añaden n (5 en la prueba aguda y 7 entrenados); τ en s [NV] |
| IMPELLIZZERI_2020_ACWR | resumen (repositorio OPUS de la UTS); DOI bloqueado | sin efectos causales del ACWR y con problemas estadísticos; refuerza CG3 «nunca riesgo» |
| DUBREUCQ_1995 | agregador (Scilit) | CORREGIDO el diseño: dos experimentos (11 caballos a 7 d en la misma pista y 8 a 9 d en dos pistas); Spearman > 0,79 en V200, V4, V2 y HR2; HR4 no llega |
| FONSECA_2011 | agregador (MadBarn, PMID 21058982) | PRECISADO: los índices sin cambio son de Vmax; V200 y VHRmax eran covariables; no prueba que la V200 no cambie |
| SEEHERMAN_MORRIS_1990 | agregador (MadBarn, PMID 9259801) | < 5 % en FC pico y en las regresiones FC–velocidad confirmado; se añaden PCV > 16 % y recuperación < 10 % |
| YILDIRIM_2025 | agregador (resumen por IA); DOI bloqueado | confirmadas 553 lesiones y los porcentajes; se añaden fisuras 9,8 % y el patrón por superficie |

Ningún umbral del motor cambia. Propuesta para otra noche [I]: estudiar la distancia total como covariable de los
comparables de la V200 (Fonseca 2011).

## 5. Qué falta calibrar
- Con el PROTOTIPO (protocolo §6 untricies), ≥ 5 sesiones de trote en recta por caballo en la misma pista en ≤ 3
  semanas, recolocando la cincha cada día. Así se miden la dispersión propia y el efecto de la colocación, y se fijan
  `k`, `suelo_amplitud` y `suelo_temporal`.
- Comprobar con un IMU en la cruz o con vídeo que el cambio de la cincha sigue al de la cruz.
- Mostrarlo en Android y Windows (el iPad ya tiene la tarjeta «Simetría al trote (cincha)» en esta rama).
