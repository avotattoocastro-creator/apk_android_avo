# Motor nocturno 08/12/2026 — GO2–GO4: going y estado del terreno

**Base:** AVO_KB_1 1.43.0 → **1.44.0** · **Motor:** 2.0.0-dev52 → **2.0.0-dev53** · **TRAINING:** 1.16.0 → **1.17.0** ·
**Rama:** `claude/motor-noche-2026-12-08` (desde `develop/avo-performance-horse`; no había PR de motor abiertos).

Etiquetas: **[E]** leído en la fuente primaria (texto completo); **[E-r]** leído solo en el resumen; **[I]** inferencia o
diseño propio; **[I-raza]** dato de otra raza aplicado por analogía; **[NV]** sin verificar. Cifras parafraseadas.

## 1. Qué se implementó y por qué

- **Elección:** de la lista nocturna, a)–d) y la mayor parte de e)–g) están hechos o PARCIALES a la espera de datos de
  campo; VC1–VC4 siguen esperando la aprobación del usuario. En e), GO1 estaba hecho (estratos de going como criterio
  de comparables) pero **GO2–GO4 seguían sin implementar** desde el 20/11. Son tres reglas pequeñas que usan datos que
  ya graba el PROTOTIPO (zancada a velocidad de referencia de la cincha y la espalda RTK, últimos 600 m, going de la
  ficha de campo) y responden a una pregunta directa del entrenador: «¿ha acortado la zancada porque está cansado o
  porque la pista estaba blanda?» y «¿ha mejorado o es que la pista estaba dura?».
- **Qué hace:** bloque `estado.going` en la historia con GO2 (zancada ajustada por el going), GO3 (fuente del going y
  penetración en la ficha) y GO4 (mejora en firme y carga en firme de 30 d).
- **Sin calibrar:** INFO; nunca cambia el estado del caballo y nunca es una predicción de lesiones.

## 2. Fórmulas y parámetros

    GO2  x = índice del going (FIRME 1 … PESADO 6) o penetración medida (si ≥ 8 comparables la traen)
         PROPIO (≥ 8 comparables y ≥ 2 niveles): b = Σ(x−x̄)(L−L̄) / Σ(x−x̄)²; efecto(x) = b·(x − x_ref)
         PRIOR_CESPED: L'(x) = 200 / (200/L₀ + Δn(x)); efecto(x) = L'(x) − L'(x_ref)
         ajustada = L − efecto(x); comparar medianas brutas y ajustadas con el umbral de A7 (0,10 m)
    GO3  aviso si going_fuente = OFICIAL y no hay penetración; opción para sacar ese going de los estratos de GO1
    GO4  último rápido en FIRME/BUENO_FIRME: mejora = v600 − mediana(v600 de ≥ 3 rápidos en BUENO o más blando) ≥ 0,20 m/s

Parámetros, defectos y etiquetas en la ficha 12, § 5 quaterdecies, y en `parametros.going_go2_go4` de la KB.

## 3. Evidencia

| Cifra | Uso en el motor | Fuente | Etiqueta |
|---|---|---|---|
| Zancadas por 200 m frente a sintética, a igual velocidad (modelo multivariable, tabla 3): Firm 2 −0,005 (IC −0,257 a 0,246); Good 4 +0,047 (0,013–0,081); Soft 5 +0,081 (0,045–0,117); Soft 7 +0,293 (0,236–0,349); Heavy 8 +0,442 (0,389–0,494); Heavy 10 +0,642 (0,510–0,774); −1,134 zancadas/200 m por m/s | Prior de GO2 en césped (frente a BUENO = Good 4) | Morrice-West AV et al. 2020, *Equine Vet J*, doi:10.1111/evj.13370; manuscrito de autor en Minerva Access (Universidad de Melbourne), leído el 08/12/2026 | [E]; Good 3 no publicado [NV] → interpolado [I]; conversión a metros [I] |
| Hasta 0,186 m de diferencia de zancada entre preparaciones de una pista de tierra a 16,5 m/s, más larga en la media que en la dura | Por qué fuera del césped solo se usa la pendiente propia | Pfau T et al. 2024, *Sensors* 24:2441, doi:10.3390/s24082441 | [E] (outriders PSI) |
| El going oficial coincide con el deducido del rendimiento solo en el 51 % en llano; CV 14,4 % entre puntos de un hipódromo | GO3 | Northrop AJ, Hobbs SJ et al. 2024, Ground and Going Study, UCLan eprint 53458 | [E] (verificado 20/11) |
| Penetración del GoingStick r = 0,41 con la amortiguación; cizalla sin correlación | GO3 (penetración sí, cizalla no) | Schmitt PR et al. 2024, *Animals* 14:38, doi:10.3390/ani14010038 | [E] (verificado 20/11) |
| Vida a fatiga subcondral consumida por salida: Good 3 10,0 %, Soft 5 9,5 %, Heavy 10 7,4 % | GO4 (más carga ósea en firme) | Morrice-West AV et al. 2022, *Sci Rep* 12:11528, doi:10.1038/s41598-022-14274-y | [E] (verificado 20/11) |
| Fractura distal en césped: good to firm OR 1,31 (1,04–1,65) frente a good | GO4 (contexto poblacional) | Rosanowski SM et al. 2018, *Equine Vet J*, doi:10.1111/evj.12968 | [E] (verificado 20/11) |
| Firm 2/Good 3 frente a Good 4: lesión OR 1,27 (1,14–1,41) | GO4 (contexto) | Morrice-West AV et al. 2025, *Front Vet Sci*, doi:10.3389/fvets.2024.1481016 | [E] (verificado 20/11) |
| Umbral de 0,10 m de zancada (A7) y de 0,20 m/s en los últimos 600 m (A8) | Cortes de GO2 y GO4 | Wong 2023 [E] y Schrurs 2024 [E]; los cortes son diseño | [E/I] · [I] |

**Nota de lectura (08/12):** el prior de GO2 se cotejó en la tabla 3 del manuscrito de autor (búsqueda web legal; Minerva
Access). Firm 2 sale ligeramente por debajo de Good 4 y con un intervalo muy amplio (pocas salidas en Firm 2): se usa
−0,052 frente a Good 4 pero se etiqueta como impreciso. Las demás cifras ya estaban en la KB desde el estudio del 20/11
21:08 y no se han vuelto a leer esta noche.

## 4. Pruebas

`tests/test_going.cpp` (7 casos, calculados a mano): índice y prior (BLANDO −0,04999 m, PESADO −0,09980 m con
L = 6,40 m); GO2 con pendiente propia (−0,05 m por nivel, r² 0,16/0,174, caída bruta 0,13 → ajustada 0,035:
EXPLICADA_POR_GOING; 6,10 m → PERSISTE_TRAS_AJUSTE); prior en césped y SIN_MODELO fuera del césped; penetración como
covariable (−0,025 m por unidad); GO3 (aviso, 25 % oficiales, opción sobre GO1, ficha de campo con valores no
válidos); GO4 (+0,29 m/s, 2 de 6 en firme, 1300 m; SIN_MEJORA, NO_FIRME, SIN_COMPARABLES); sin datos, desactivado,
JSON con `null` y opciones. ASan/UBSan y Release: 218 casos, 0 fallos. **NO VERIFICADO con caballos reales.**

## 5. Qué falta calibrar (PROTOTIPO)

- Pendiente propia de la zancada por going en **arena y playa** (el prior es solo de césped) con ≥ 8 sesiones del
  mismo trabajo en ≥ 2 goings por caballo; ver `docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md` § 6 quindecies.
- Escala y error típico del penetrómetro de la cuadra; going efectivo deducido del rendimiento propio (GO3 a futuro).
- Cortes de 0,10 m y 0,20 m/s frente a la fatiga y la cojera anotadas; cifra de Good 3 [NV].
- Llevar el going como covariable continua a la línea base de A7/A8 (hoy GO1 solo estratifica).
- Apps: mostrar `estado.going` en Android y Windows; selector de fuente del going y campo de penetración en la ficha de
  campo de las tres apps.

## Fuentes

- [Morrice-West et al. 2020, manuscrito de autor (Minerva Access)](https://minerva-access.unimelb.edu.au/server/api/core/bitstreams/27f086c6-eb23-5494-9c86-6253673b2526/content) · doi:10.1111/evj.13370
- [Pfau et al. 2024, Sensors](https://mdpi.com/1424-8220/24/8/2441)
- Northrop, Hobbs et al. 2024 (UCLan eprint 53458), Schmitt et al. 2024, Morrice-West et al. 2022 y 2025, Rosanowski et
  al. 2018: ver el estudio `2026-11-20_2108_going_terreno_calentamiento_vuelta_calma.md`.
