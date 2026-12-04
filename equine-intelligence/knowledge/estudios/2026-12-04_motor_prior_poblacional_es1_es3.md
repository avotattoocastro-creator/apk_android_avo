# Motor nocturno 04/12/2026 — Prior poblacional ES1 (V200 por raza y edad) y ES3 (FC máxima común)

**Motor:** 2.0.0-dev49 · **KB-1:** 1.40.0 · **training:** 1.13.0
**Estado:** IMPLEMENTADO, **sin calibrar**. Probado con datos sintéticos (local, ASan/UBSan); **NO VERIFICADO** con
caballos reales.

## 1. Por qué ES1 y ES3 esta noche
- Las prioridades a)–f) del plan nocturno están hechas o PARCIALES a la espera de datos de campo; VC1–VC4 (cambia
  severidades) espera la aprobación del usuario.
- ES1–ES3 llevaban PROPUESTA desde la KB 1.29.0 (23/11) y la función de contracción `kb_shrink_mean` (Efron & Morris)
  estaba programada y probada desde la KB 1.x, pero **ningún módulo la usaba**.
- Aporta al entrenador algo que hoy no tiene: con 1–3 sesiones con ECG (lo normal al empezar a usar el PROTOTIPO), no
  hay línea base propia (A9 pide ≥ 4) y la V200 aislada no dice si es alta o baja para un potro de su edad. ES1 la sitúa
  frente a la población (percentil) y da una línea base estabilizada; ES3 detecta FC pico imposibles (artefactos del ECG
  de la cincha 0.5.0) que hoy podrían acabar como «FC máxima propia» en FM1/CG1.
- Usa solo datos que ya existen: V200 y FC pico del bloque `cardio` (cincha 0.5.0), raza del perfil de `trabajo_pista`
  y fecha de nacimiento / edad que ya usa el planificador (DM1–DM4).

## 2. Qué se implementó (`src/training/prior.cpp` → `estado.prior_poblacional`)
**Estrato (ES1):** por raza y edad de carreras, **nunca por sexo** (ES2 sigue PROPUESTA; `usa_sexo: false`).
- PSI: `PSI_2` (≤ 2 años), `PSI_3`, `PSI_4_MAS` (edad pico 4,45 años, Gramm & Marksteiner 2010 [E]).
- Árabes: `ARABE_3` (≤ 3), `ARABE_4`, `ARABE_5_MAS` (primer arranque ≈ 3,3 años frente a ≈ 2,6 en PSI, Sobczyńska
  2010 [E-r]; descarga de 5–6 kg de los de 4 años en Qatar, QREC 2025–26 [OFICIAL] → maduración ≈ 1 año más tardía [I]).

**V200 contraída (ES1):**
1. V200 propias del mismo método que la última (MV1), con ECG no POBRE, en los 60 d anteriores [I] → n, x̄, DE propia.
2. Ruido dentro del caballo σ = TE de V200 de `estado.error_tipico` (propio de los bloques RB1 o por defecto TE2: 3 % /
   4,5 %) × x̄; si no hay métrica de TE, 3 % (`v200_te_pct`).
3. Prior del estrato (μ_pop, DE). τ² = DE² × 2 en `PSI_2` y `ARABE_3` (ES1: × 1,5–2; la V200 sube ≈ +11 % en 5 meses en
   potros de 2 años, Kobayashi 2000 [E-r]) para contraer menos [I].
4. μ* = (n·x̄/σ² + μ_pop/τ²)/(n/σ² + 1/τ²) (Efron & Morris 1975 [E]); peso propio = (n/σ²)/(n/σ² + 1/τ²);
   n½ = σ²/τ² (sesiones con las que el dato propio pesa la mitad).
5. Posición: z = (x̄ − μ_pop)/√(τ² + σ²/n), percentil = 100·Φ(z): BAJA < P10, ALTA > P90, DENTRO en medio [I].
6. Prior por defecto **solo** `PSI_2`; el resto se carga con la media y la DE de la cuadra (`prior_poblacional.estratos`,
   `fuente: CUADRA`, etiqueta [I]). Sin prior, el bloque da la media propia y el motivo; todos los demás campos `null`.

**FC máxima común (ES3):** población 220 ± 8 lpm, siempre «no propia».
- FC pico máxima propia de todas las sesiones con ECG no POBRE.
- > μ + 3·DE (244 lpm): `POR_ENCIMA_DE_LO_PLAUSIBLE` → «revisar posible artefacto del ECG» [I].
- < μ − 2,5·DE (200 lpm) con ≥ 3 trabajos rápidos (el mismo mínimo de FM1): `POR_DEBAJO` → «quizá aún no ha alcanzado su
  FC máxima» [I]; con menos rápidos `BAJA_POCOS_RAPIDOS`.
- No cambia la FC máxima por defecto de FM1/CG1 (213 lpm) ni el TRIMP.

Todo es **INFO**, `validado: false`, `cambia_estado: false`: no sube el estado del caballo ni cambia A9.

## 3. Ejemplo numérico (tests/test_prior.cpp)
- PSI de 2 años, una V200 de 9,0 m/s sin temperatura: σ = 4,5 % (TE2 no estandarizada) = 0,405 m/s; τ² = 0,995² × 2 =
  1,98005; n/σ² = 6,0966; 1/τ² = 0,50504; peso propio 0,9235; μ* = 9,149 m/s; z = −1,95/√(1,98005 + 0,164025) =
  −1,332 → percentil 9,1 → **BAJA**.
- Bloque de 3 V200 (11,5 · 11,6 · 11,4; TE propio 0,87 % → mínimo 1 % → σ = 0,115): peso propio 0,9978, μ* = 11,499,
  z = 0,390, percentil 65,2 → DENTRO. n½ = 0,0067: con el ruido de la V200 del 1–4,5 %, una sola sesión ya pesa más que
  el prior; la contracción solo se nota en caballos con V200 muy alejada y ruido alto.
- PSI de 3 años con prior de cuadra 11,2 ± 0,8 m/s: μ* = 11,498, percentil 64,6.
- FC pico 250 lpm → z = 3,75 → posible artefacto; 225 lpm → z = 0,625, percentil 73,4.

## 4. Evidencia (solo la necesaria; cifras parafraseadas)
| Cifra | Valor | Fuente | Etiqueta | DOI / URL |
|---|---|---|---|---|
| V200 PSI de 2 años, antes y después de 5 meses | 623 ± 55 → 691 ± 64 m/min | Kobayashi, Kuribara y Amada 2000, EVJ Suppl 30:159 (resumen; releído esta noche en un agregador: «5 a 112» potros en 4 años) | [E-r] | 10.1111/j.2042-3306.1999.tb05208.x |
| μ y DE del prior PSI_2 | 657 m/min = 10,95 m/s; √((55² + 64²)/2) = 59,7 m/min = 0,995 m/s | cálculo sobre Kobayashi 2000 | [E-r/I] | — |
| ± de Kobayashi como DE | con n ≈ 112 un EE de 55 m/min daría una DE de cientos de m/min, imposible | razonamiento | [I] | — |
| Edad pico PSI | 4,45 años | Gramm & Marksteiner 2010, J Equine Sci 21:73 | [E] | 10.1294/jes.21.73 |
| Primer arranque PSI / árabes | ≈ 2,6 / ≈ 3,3 años | Sobczyńska 2010, Arch Tierz 53:639 | [E-r] | 10.5194/aab-53-639-2010 |
| Árabes de 4 años con 5–6 kg menos | maduración ≈ 1 año más tarde | QREC, programa 2025–26 | [OFICIAL/I] | ya en la KB |
| FC máxima en potros PSI | 221 ± 8 → 226 ± 7 lpm; sin efecto del sexo | Massie et al. 2024, BMC Vet Res 20:159 | [E] | 10.1186/s12917-024-03997-x |
| DE de la FC pico entre caballos | 213,6 ± 1,7 (EE, n 23) ⇒ DE ≈ 8,2 lpm | Mukai et al. 2007, J Equine Sci 18:153 | [E-r, cálculo] | 10.1294/jes.18.153 |
| Contracción hacia la media de la población | μ* ponderado por precisiones | Efron & Morris 1975 | [E] | ya en la KB |
| Factor τ² × 2, ventana 60 d, P10/P90, cortes 3 y 2,5 DE | — | diseño | [I] | — |

Búsqueda de esta noche: no se encontró en abierto ningún prior de V200 por edad para PSI de 3 o 4+ años ni para árabes
de carreras [NV]. Ohmura et al. 2002 (EVJ 34:634, V200 de potros PSI en entrenamiento convencional) solo está como
resumen sin cifras en el agregador → [NV], no se usa.

## 5. Qué falta calibrar (PROTOTIPO)
- μ_pop y DE de la cuadra por estrato con ≥ 5 caballos y ≥ 3 V200 por caballo (CRUCE_200_10S, misma pista, temperatura
  anotada); procedimiento en `docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md` § 6 undecies.
- El prior PSI_2 viene de otro método de prueba (`mismo_metodo: false`): sustituirlo por el de la cuadra cuando exista.
- Los cortes de FC (244 / 200 lpm) contra trazados revisados a mano.
- Decidir si A9 usa la línea base contraída en caballos con < 4 sesiones (hoy no).
- ES2 (sexo como covariable pequeña de la velocidad de carrera) sigue PROPUESTA.

## 6. Límites
Descriptivo: no es una predicción de lesiones ni un diagnóstico; no usa el sexo; probado solo con datos sintéticos.
