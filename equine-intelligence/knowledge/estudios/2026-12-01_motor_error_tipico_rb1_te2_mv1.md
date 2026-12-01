# Motor nocturno 01/12/2026 — Error típico propio: RB1, TE2 y MV1

**Motor 2.0.0-dev46 · KB-1 1.37.0 · TRAINING 1.10.0** · Rama `claude/motor-noche-2026-12-01` · Autor: Claude (sesión
nocturna, sin supervisión).

## Por qué esta pieza
- Varias reglas implementadas (A9, A7, A8, CF2, FW1, VF2) dependen de un «TE propio» que el motor todavía no calculaba:
  A9 usaba un 3 % fijo marcado «NO VALIDADO hasta tener el TE propio con ≥ 3 pruebas» (VT1) desde el motor dev27.
- RB1, TE2 y MV1 estaban en PROPUESTA desde el 20–22/11; los datos que piden (V200 del ECG de la cincha 0.5.0, zancada y
  parciales de la espalda RTK, temperatura y jinete de la ficha de campo) ya los graban los PROTOTIPOS.
- Para el entrenador responde a una pregunta directa: «¿este cambio es real o es ruido de la medida?».
- a)–f) de la lista de prioridades ya estaban hechos o parciales a la espera de datos de campo; VC1–VC4 espera la
  decisión del usuario. Esta es la pieza de g) (repetibilidad y error típico propio) que más reglas desbloquea.

## Qué se implementó (`src/training/typical_error.cpp` → `estado.error_tipico`)
**RB1 — bloques de repetibilidad.** Por cada métrica (V200, VHRmax, recuperación de la FC a 1 min, zancada a la
velocidad de referencia, v de los últimos 600 m y del último 200 m) se toman las sesiones comparables con la última
(misma superficie, franja y método; condiciones TC2/TC3 o PC2/GO1) de los últimos 365 d y se agrupan en bloques: uno
nuevo si pasan > 7 d desde la anterior, > 21 d desde la primera del bloque o (FC) |ΔT| > 5 °C. En las métricas de FC la
temperatura es obligatoria. Solo cuentan los bloques de ≥ 3 sesiones.

- s² = Σ_b Σ_k (ln x_bk − media_b)² / Σ_b (n_b − 1) y **TE % = 100·(e^s − 1)**.
- TE en unidades: la DE intra-bloque agrupada de x.
- TE propio con gl ≥ 2. TE usado = max(TE propio, 1 % del último valor).
- **CMD95 = 1,96·√2·TE**.

**TE2 — TE por defecto.** Sin TE propio, V200 y VHRmax usan el 3 % si la sesión está estandarizada (superficie, jinete
y temperatura anotados y meseta tras calentamiento suficiente, WU1) y el 4,5 % si no. La recuperación de la FC queda
`SIN_TE`.

**MV1.** Comparables y TE solo dentro del mismo método de V200/VHRmax.

**A9.** Su umbral max(2·TE·√(1 + 1/n), SWC) usa el TE propio de los bloques de **su línea base** (sin las 3 sesiones
evaluadas, para que la caída no infle el ruido) o, si no hay, el de TE2; el texto dice cuál. El nivel de A9 no cambia.

**A7/A8.** Si el umbral fijo (10 cm, 0,20 m/s) es menor que el CMD95 con el TE propio, `DENTRO_DEL_RUIDO` con una nota.
No se toca el umbral.

**Ejemplo** (`tests/test_typical_error.cpp`): V200 de 9,00 · 9,18 · 9,09 m/s (0, 3, 6 d; 15–16 °C): un bloque, Σ(x − x̄)²
= 0,0162, gl 2, TE = 0,09 m/s; en log 0,995 % → se usa el 1 % (0,0909 m/s), CMD95 = 2,77 % (0,252 m/s). Con otro bloque
9,2 · 9,0 · 9,1 · 9,3: gl 5, TE = √(0,0662/5) = 0,115 m/s (1,27 %). Sin temperatura ni jinete: TE2 4,5 % = 0,41 m/s.
En A9, nueve V200 regulares (≈ 9,0 m/s, TE < 1 %) y tres a 8,595 m/s (−4,5 %): umbral con el TE propio ≈ 0,19 m/s →
aviso; con el 3 % fijo ≈ 0,57 m/s → sin aviso por umbral.

## Fuentes y etiquetas
| Cifra o criterio | Valor en AVO | Etiqueta | Fuente |
|---|---|---|---|
| TE = DE de las diferencias / √2; log para expresarlo como CV; ≥ 3 pruebas; cambio real 1,5–2·TE | fórmula del TE | [E] (método) | Hopkins 2000, Sports Med 30:1–15, doi:10.2165/00007256-200030010-00001 (PDF del autor leído en la auditoría del 23/11) |
| MDC95 = 1,96·√2·SEM; bloques de ≥ 3 sesiones con ≤ 7 d; temperatura registrada | CMD95, 7 d, ≥ 3 sesiones | [E] fórmula / [E-r] diseño / [I-raza] trotones | Poinsard, Anson & Billat 2026, Animals 16:1598, https://www.mdpi.com/2076-2615/16/11/1598 |
| Recuperación 60 s: CMD95 22–26 lpm en trotones | solo contexto (sin TE por defecto) | [I-raza] | Poinsard 2026 |
| V200 entre días: diferencias medias ≤ 2 % | TE2 estandarizada 3 % | [E-r] | Vermeulen & Evans 2006, Equine Vet J Suppl, doi:10.1111/j.2042-3306.2006.tb05525.x |
| Variabilidad < 5 % en regresión FC–velocidad (cinta, n 6) | techo de TE2 no estandarizada | [E-r] | Seeherman & Morris 1990, Equine Vet J Suppl 9:20–25, doi:10.1111/j.2042-3306.1990.tb04729.x |
| Retest a 1 semana, Spearman > 0,79 (trotones) | apoyo de los bloques de 7 d | [E-r] [I-raza] | Dubreucq et al. 1995, Equine Vet J Suppl 18:108–112, doi:10.1111/j.2042-3306.1995.tb04900.x |
| 21 d por bloque, ±5 °C, gl ≥ 2, TE mínimo 1 %, 4,5 % sin estandarizar, ventana 365 d | parámetros | [I] | diseño AVO |

No se buscaron fuentes nuevas: las cinco ya estaban en la KB-1 y auditadas (Hopkins y Poinsard en texto completo).
Ninguna cifra es nueva; no hay [NV] nuevos.

## Qué falta calibrar (PROTOTIPO)
- Bloques reales: 3 trabajos iguales en ≤ 7 días (misma pista, franja, jinete y distancia) con la cincha 0.5.0 y la
  espalda RTK, repetidos al mes (`docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md`, §6 octies).
- Temperatura y jinete en todas las fichas de campo; sin temperatura las métricas de FC no entran en los bloques.
- Con ≥ 3 bloques por caballo: comparar el TE propio de V200 con el 3 % por defecto, decidir si el mínimo del 1 % y los
  21 d sirven, y ver si los 10 cm de A7 y los 0,20 m/s de A8 quedan por encima del CMD95 propio.
- Falta el TE del coste cardíaco y de la V150 (el ECG aún no los calcula) para cerrar RB1.

## Límites
Probado solo en local (ASan/UBSan) y en CI; **NO VERIFICADO** con caballos reales. Descriptivo: no sube el estado, no es
un diagnóstico ni una predicción de lesiones.
