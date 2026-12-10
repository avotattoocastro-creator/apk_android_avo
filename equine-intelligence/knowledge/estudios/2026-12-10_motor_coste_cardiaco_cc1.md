# Motor nocturno 10/12/2026: CC1, coste cardíaco a velocidad submáxima como tendencia propia, y V150

**Motor:** 2.0.0-dev55 → 2.0.0-dev56 · **KB-1:** 1.45.0 → 1.46.0 · **Cardio:** 1.3.0 → 1.4.0 · **Training:** 1.18.0 →
1.19.0 · **Autor:** Claude (sesión nocturna, sin supervisión) · **Estado:** IMPLEMENTADO en el código, probado en local;
**NO VERIFICADO** con caballos reales.

## Por qué CC1
Las piezas a)–g) de la lista están hechas o PARCIALES a la espera de datos de campo, y VC1–VC4 espera la aprobación del
usuario. De RB1 faltaban el coste cardíaco y la V150. Responden a la pregunta más frecuente del entrenador («¿está más
en forma?») con cualquier trabajo suave: la V200 exige llegar a 200 lpm, y en los trotones de Poinsard 2026 fue menos
repetible (ICC 0,50) que el coste cardíaco (0,67) y que la V150 (0,59).

## Qué se implementó
1. **Por sesión** (`src/cardio/cardio.cpp`, bloques `cardio.coste_cardiaco` y `cardio.v150`):
   - latidos por metro en tres bandas: TROTE 3–6, CANTER 6–10 y GALOPE_MEDIO 10–13,3 m/s;
   - solo tramos estables (épocas seguidas a ±15 % de la media del tramo), sin los 30 s iniciales, con ≥ 60 s útiles por
     banda; la banda es la de la velocidad media del tramo, para no partir un canter que oscila junto a un borde;
   - solo antes del fin del esfuerzo y si no hubo antes ≥ 10 s a más de 1,25 veces su velocidad: después la FC arrastra el
     esfuerzo anterior (en Poinsard el 2.º bloque tuvo ICC 0,23);
   - V150: primer cruce de 150 lpm mantenido 10 s; si es a < 3 m/s sale `null` con el motivo (excitación, no esfuerzo).
2. **En la historia** (`src/training/cardiac_cost.cpp`, `estado.coste_cardiaco`): la última sesión y las 3 últimas frente
   a la línea base propia, a la misma velocidad; texto para el entrenador en lpm («−14 lpm a la misma velocidad»).
3. **Error típico:** la V150 entra en `estado.error_tipico` (RB1) y cada banda del coste usa su TE propio si lo hay.
4. **iPad:** tarjeta «Pulso a la misma velocidad».

Siempre **INFO**, sin calibrar: nunca cambia el estado del caballo ni es un diagnóstico.

## Fórmulas
- `CC = FC_media / (60 · v_media)` (latidos/m; lpm y m/s), igual que Poinsard (lpm entre m/min).
- Comparables: el valor de velocidad más parecida de cada sesión, aunque caiga en la banda vecina.
- Ajuste a la velocidad de la última sesión: `FC' = FC + 6·(v_ult − v)`, `CC' = FC' / (60·v_ult)`, con |v − v_ult| ≤ 10 %.
- Una sesión: SUBE o BAJA si |cambio| ≥ `1,96·√2·TE`, frente a la mediana de ≥ 3 (≤ 10) comparables anteriores.
- Sostenido: media de las 3 últimas frente a la mediana de las n anteriores, las 3 al mismo lado y
  |cambio| ≥ `1,96·TE·√(1/3 + (π/2)/n)`. π/2 es la varianza relativa asintótica de la mediana frente a la media en una
  normal; con n = 3 es algo mayor que la real (1,35), así que el límite es prudente.
- TE por defecto: 0,04 / 0,325 = 12,3 % de CMD95 → 12,3 / 2,772 = **4,4 %**.

**Por qué hay que ajustar la velocidad:** con FC = a + b·v, CC = (a/v + b)/60 baja al correr más. Con la recta de Lee 2019
(a ≈ 117, b ≈ 6,1), pasar de 8 a 8,8 m/s baja el coste un 6 % sin cambio de forma. Un error de ±3 lpm por m/s en la
pendiente, con 0,8 m/s de diferencia, deja un error residual de 2,4 lpm (≈ 1,5 %).

**Ejemplo** (pruebas `cardiac_cost.*`): trote a 4 m/s con 110 lpm → 0,458 latidos/m; canter a 8 m/s con 160 lpm → 0,333.
Historia a canter, 8 m/s: base 150, 152 (155 lpm a 8,5 m/s) y 148 → mediana 312,5 latidos/km; últimas 136, 137 y 135 →
−9,33 % (−14 lpm), límite 7,98 % → **MEJORA_SOSTENIDA**. La última sola es −8,8 %, dentro de su CMD95 (12,2 %).

## Evidencia
| Cifra | Valor | Fuente | Etiqueta |
|---|---|---|---|
| Definición del coste cardíaco | FC media / velocidad media del bloque, latidos/m | Poinsard, Anson & Billat 2026, *Animals* 16:1598, doi [10.3390/ani16111598](https://doi.org/10.3390/ani16111598), texto completo en [PMC13255733](https://pmc.ncbi.nlm.nih.gov/articles/PMC13255733) | [E], trotones [I-raza] |
| Repetibilidad | ICC 0,67 (bloque 1), 0,23 (bloque 2); V150 0,59; V200 0,50 | Poinsard 2026 (18 caballos, 36 bloques, 126 sesiones) | [E], [I-raza] |
| CMD95 del coste | 0,04 latidos/m | Poinsard 2026. El texto lo traduce a ≈ 21 lpm a 35 km/h; 0,04 · 583 m/min da 23 | [E], [I-raza] |
| Valores medios | bloque 1: 0,329 → 0,320 latidos/m a ≈ 35,7 km/h | Poinsard 2026, tabla 3 | [E], [I-raza] |
| Edad | −0,005 latidos/m por año (EE 0,001) | Poinsard 2026. Solo contexto, el motor no lo usa | [E], [I-raza] |
| Pendiente FC–velocidad | V140 13,8 y V200 49,3 km/h → 6,08 lpm por m/s | Lee 2019, 11 PSI en Seúl, doi [10.17555/jvc.2019.02.36.1.62](https://doi.org/10.17555/jvc.2019.02.36.1.62) (leído el 20–21/11); cálculo propio sobre medias | medias [E], uso [I] |
| Descarte inicial | τ del VO₂ de 10 a 21 s | Langsetmo 1997 (resumen), como CF1 | [E-r] / [I] |
| Coste o FC a velocidad fija en PSI o árabe de llano, antes y después de entrenar | no encontrado | búsqueda del 10/12 | [NV] |
| Bandas, 60 s útiles, ±15 %, 1,25 ×, 10 s, Δv 10 %, 3 sesiones, 90 d, 3 m/s | diseño | — | [I] |

Leídas y descartadas: PMC11046817 (10 potros PSI, 12 semanas) solo da FC máxima y velocidad máxima; PMC11629100 (PSI,
6 semanas) no da FC a velocidad fija; Berkman 2015 (PSI) solo compara grupos de distancia; Lindner 2020 (árabes y
cruces) trata la FC de recuperación. Vermeulen & Evans 2006 no estaba accesible en el editor.

## Qué falta calibrar (PROTOTIPO, protocolo § 6 septdecies)
- TE propio por banda: ≥ 3 sesiones iguales en ≤ 7 d, con la temperatura anotada.
- Pendiente FC–velocidad propia: trote y canter a 2–3 velocidades estables el mismo día.
- Si los 30 s de descarte bastan al pasar de trote a canter.
- Efecto de la temperatura, el peso y la excitación.
- Mostrarlo en Android y Windows.

**Probado:** pruebas locales (ASan/UBSan y Release). **NO VERIFICADO** con caballos reales.
