# Motor nocturno 25/12/2026: error típico propio de la cinética de la FC (RB1-CF) y FC basal en pista (CG1-FB)

**KB-1 1.61.0 · motor 2.0.0-dev74 · training 1.32.0 · cardio 1.6.0 · reglas `REPETIBILIDAD_BLOQUE_RB1` y `CARGA_CG1`
(siguen PARCIAL)**. Probado en local (ASan/UBSan y Release) y en CI; **no verificado con caballos reales**. Informativo:
no cambia el estado del caballo, no es un diagnóstico y no predice lesiones.

## Por qué estas dos piezas
Casi toda la lista orientativa de la sesión nocturna (playa, carga, planificador, cinética, going, peso, Verheyen, índice
tendinoso, modelo óseo, mano de galope) ya está implementada al menos como PARCIAL. De lo que queda, se eligieron dos
pendientes explícitos que usan solo lo que graba el PROTOTIPO (ECG de la cincha 0.5.0 y GNSS de la espalda):

1. **RB1-CF** — la ficha 15 §8 decía «faltan el TE propio de τ y THR100». Las marcas CF2 (τ +25 %), RC1 (THR100 +25 %)
   y FW1 (+8 lpm) saltaban sin saber si el cambio cabía en la variación normal del caballo. Es lo que más valor da al
   entrenador con estos datos: separa «se recupera peor» de «ruido de medida». Y la evidencia leída esta noche indica que
   el umbral del 25 % de CF2 está **por debajo** del cambio mínimo detectable que se deduce del CV de τ publicado en
   personas, así que el aviso era necesario.
2. **CG1-FB** — la regla `CARGA_CG1` decía «FC de reposo propia (no se graba)». El ECG sí graba al caballo parado en la
   pista antes y después del trabajo; ahora el motor saca esa FC basal y la propone, en sombra, como FC de reposo del TRIMP.

Descartadas esta noche: SO2 (necesita lactato, que el PROTOTIPO no mide), ES2 (el sexo como covariable no aporta con la
historia de un solo caballo), FA y complejos multiformes del ECG (cerca de lo clínico; fuera de las apps).

## RB1-CF: qué se implementó (`src/training/hr_kinetics.cpp`, `typical_error.cpp`)
- **TE por métrica sobre sus comparables.** Para la última sesión y para cada marca de los últimos 14 días, las mismas
  comparables que ya usa CF2/RC1/FW1 (misma superficie y franja, condiciones TC/GO, vuelta a la calma y calentamiento ±20 %
  para τ y THR100; |Δv| ≤ 0,3 m/s para el tramo fijo; ≤ 10 sesiones en 90 d) se agrupan en bloques de RB1 (≥ 3 sesiones,
  ≤ 7 d entre ellas, ≤ 21 d en total, temperatura anotada y |ΔT| ≤ 5 °C). La sesión evaluada no entra.
- **Fórmulas** (Hopkins 2000 [E], como en RB1):
  - s² = Σ_b Σ_k (ln x − media_b)² / Σ_b (n_b − 1); TE % = 100·(e^s − 1) (τ y THR100, cambio en %);
  - TE en unidades = DE intra-bloque agrupada de x (FC del tramo fijo, cambio en lpm); TE mínimo 1 % [I];
  - CMD95 = 1,96·√2·TE = 2,772·TE (Hopkins 2000 [E]; usado también por Poinsard 2026 [E-r]);
  - `DENTRO_DEL_RUIDO` si |cambio| < CMD95; si no, `FUERA_DEL_RUIDO`.
- **Sin TE propio** (menos de un bloque), τ usa un TE de referencia del **13,5 %** → CMD95 = **37,4 %**: es el CV de la
  constante τ de la recuperación de la FC tras sprints repetidos medido en personas (Bonato 2018 [I-especie]). THR100 y
  el tramo fijo no tienen TE de referencia publicado que hayamos leído [NV] → `SIN_TE`, sin clase.
- **Salida:** `estado.cinetica_fc.ultima.metricas[].error_tipico` (origen, bloques, TE, CMD95, ruido, marca suprimida,
  etiqueta), `marcas_suprimidas_ruido`, y las tres métricas en `estado.error_tipico`. El texto de cada marca añade
  «dentro del ruido propio / de referencia (cambio mínimo detectable …)».
- **Opciones:** `cinetica_fc.error_tipico` (true), `te_tau_referencia_pct` (13,5; 0 la quita; 0–50),
  `suprimir_marcas_en_ruido` (false: por defecto la marca se mantiene y solo se anota).

**Ejemplo numérico** (prueba `rb1_cf.own_typical_error_and_noise_class`): τ 90, 100 y 110 s en los días 1, 3 y 5 a 15 °C
→ ln = 4,4998 · 4,6052 · 4,7005; media 4,6018; s = √(0,020151/2) = 0,10038; TE = 10,56 %; CMD95 = 29,27 %. La sesión del
día 8 con τ = 125 s (+25 % sobre la mediana de 100 s) dispara CF2 (≥ 25 %), pero queda **dentro del ruido**; con 135 s
(+35 %) queda fuera. THR100 150 · 160 · 140 s → TE 6,91 %, CMD95 19,14 %: 190 s (+26,7 %) marca RC1 fuera del ruido.
Tramo fijo 100 · 102 · 98 lpm → TE 2 lpm, CMD95 5,54 lpm: +5 lpm, sin marca, dentro del ruido. Sin temperatura en la
ficha no hay bloques: τ usa la referencia (CMD95 37,4 %) y el +25 % también queda dentro.

## CG1-FB: qué se implementó (`src/cardio/cardio.cpp`, `src/training/training.cpp`)
- **Por sesión** (`cardio.carga_interna.fc_basal`): la media más baja de 60 s seguidos de épocas de 5 s válidas con
  velocidad GNSS < 0,5 m/s, con `t0_s` y `fase` ANTES / DESPUES del fin del esfuerzo (o SIN_ESFUERZO). Sin GNSS, `null`.
- **En la historia** (`estado.carga_cg.fc_referencia.fc_basal_pista`): mediana de ≥ 3 sesiones con ECG BUENA o
  UTILIZABLE en 60 d, la de la última sesión y si se aplica. Se aplica al TRIMP (FC de reposo recortada a 20–60 lpm, origen
  `PROPIA_BASAL_PISTA`) solo con `carga_cg.usar_fc_basal_propia: true` y si no hay `fc_reposo_lpm` manual.
- **Por qué en sombra:** con montura, en la pista y antes de trabajar, la FC del caballo parado está por encima de la de
  reposo en el box [I]; no hemos leído una cifra de esa diferencia en PSI o árabes [NV]. Usarla bajaría el TRIMP de todas
  las sesiones del caballo de golpe. Primero hay que medirla frente a la FC en cuadra.
- **Ejemplo** (prueba `cg1_fb.*`): 120 s parado a 60 lpm, trote a 100 lpm, galope a 180 lpm y recuperación al paso que no
  baja de 75 lpm → basal 60 lpm, fase ANTES. Historia con 58, 50 y 54 lpm → mediana 54 lpm, informada; con la opción, el
  TRIMP usa 54 lpm en lugar de 33.

## Parámetros y etiquetas
| Parámetro | Valor | Etiqueta | Fuente |
|---|---|---|---|
| CMD95 = 1,96·√2·TE | — | E | Hopkins 2000 |
| Bloques de RB1 (≥ 3 sesiones, ≤ 7 d) | heredados | E-r / I-raza / I | Poinsard 2026 (trotones) |
| TE de referencia de τ | 13,5 % | I-especie | Bonato 2018 (personas) |
| TE de referencia de THR100 y tramo fijo | — | NV | — |
| Quitar marcas dentro del ruido | no | I | diseño |
| Ventana parado / velocidad de parado | 60 s / 0,5 m/s | I | diseño |
| Sesiones mínimas / días (FC basal) | 3 / 60 d | I | diseño |
| Aplicar la FC basal al TRIMP | no | I | diseño |

## Cifras leídas esta noche (parafraseadas)
- **Bonato et al. 2018** (PLoS ONE 13:e0192231; texto completo en PMC): 14 varones entrenados, cuatro sesiones de 5 × 30 m
  separadas una semana. CV entre sesiones: FC pico 3,6 %, caída de la FC a 60 s 10,9 %, τ de la recuperación 13,5 %
  (ICC 0,96). [I-especie]: se usa solo como TE de referencia de τ hasta tener el propio.
- **Poinsard, Anson y Billat 2026** (Animals 16(11):1598; texto del editor): 18 trotones franceses, 36 bloques, 126
  sesiones. FC a 60 s de recuperación: ICC ajustado 0,60–0,66 y CMD95 de 26 lpm (bloque 1) y 22 lpm (bloque 2); coste
  cardíaco del bloque 1 ICC 0,67 y CMD95 0,04 latidos/m. El SEM está solo en la tabla S2 (no leída) [NV]. [E-r, I-raza]:
  contexto; confirma que la recuperación de la FC tiene un ruido grande entre días.

## Fuentes
| Id | Cita | DOI / URL | Acceso | Etiqueta |
|---|---|---|---|---|
| BONATO_2018_HRR | Bonato M et al. 2018, PLoS ONE 13(2):e0192231 | [10.1371/journal.pone.0192231](https://doi.org/10.1371/journal.pone.0192231) · [PMC5800600](https://pmc.ncbi.nlm.nih.gov/articles/PMC5800600) | texto completo | I-especie |
| POINSARD_2026 | Poinsard L, Anson C, Billat V 2026, Animals 16(11):1598 | [10.3390/ani16111598](https://www.mdpi.com/2076-2615/16/11/1598) | texto del editor (sin la tabla S2) | E-r / I-raza |
| HOPKINS_2000 | Hopkins WG 2000, Sports Med 30:1–15 (medidas de fiabilidad) | ya en la base | — | E |
| MORTON_BANISTER_1990_TRIMP | forma del TRIMP | ya en la base | — | E-r |

## Qué falta calibrar (PROTOTIPO; `docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md` §6 novovicies)
- TE real de τ, THR100 y FC del tramo fijo: bloques de ≥ 3 sesiones iguales en ≤ 7 d con la cincha 0.5.0, temperatura en
  la ficha, vuelta a la calma al paso y 10–15 min de recuperación grabada; repetir cada 4–6 semanas.
- Decidir con el usuario si las marcas dentro del ruido se quitan por defecto y si el umbral de CF2/RC1 (25 %) pasa a
  ser el CMD95 propio.
- FC basal en pista frente a la FC en cuadra el mismo día (≥ 2 min parado al llegar a la pista; pulso o ECG en el box),
  para decidir si se aplica al TRIMP.
- Android y Windows: mostrar la clase de ruido y la FC basal (el iPad ya lo hace).
