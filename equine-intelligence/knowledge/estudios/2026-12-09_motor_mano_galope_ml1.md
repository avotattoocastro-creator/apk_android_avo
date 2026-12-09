# Motor nocturno 09/12/2026: ML1, mano de galope por sentido de la curva y tendencia propia con el signo fijado

**Motor:** 2.0.0-dev53 → 2.0.0-dev54 · **KB-1:** 1.44.0 → 1.45.0 · **Training:** 1.17.0 → 1.18.0 · **Autor:** Claude
(sesión nocturna, sin supervisión) · **Estado:** IMPLEMENTADO en el código, probado en local; **NO VERIFICADO** con
caballos reales.

## Por qué ML1
De la lista de prioridades a)–h), a)–f) están hechas o PARCIALES a la espera de datos de campo, y VC1–VC4 espera la
aprobación del usuario porque cambia severidades. De g), ML1 era lo único sin código que se puede calcular con lo que ya
graba el PROTOTIPO (cincha XIAO ESP32-C6 + BNO085 y espalda RTK): LEAD_V1 ya clasifica la mano por zancada desde la
cincha, pero el motor solo daba un % global de mano de fuera en curva, mezclando curvas de los dos sentidos, sin el
sentido de la pista y con un problema de fondo: con la autocalibración en curvas ese % queda acotado por construcción.

## Qué se implementó
1. **Por sesión** (`src/racing/lead_ml1.cpp`, bloque `trabajo_pista.mano.ml1`):
   - curvas a izquierda (giro > 0) y a derecha (giro < 0): zancadas con mano conocida, en mano de fuera y su %;
     % total en curva; **asimetría** = % fuera izquierda − % fuera derecha (pp);
   - recta: zancadas por mano y % en la mano contraria a la de dentro de la pista;
   - tiempo por mano (suma de duraciones de zancada) y su %;
   - **sentido de la pista**: opción `sentido_pista` o deducido si ≥ 70 % de ≥ 180° girados en galope van a una mano;
   - `apto_tendencia` solo con el signo de la mano fijado (`signo_mano`, calibración OPCION).
2. **En la historia** (`src/training/lead.cpp`, `estado.mano_galope`):
   - última sesión apta (signo fijado, ≥ 12 zancadas en curva) frente a la **mediana** de sus comparables anteriores
     (120 d, mismo sentido de pista, ≥ 3); cambio en pp; MAS/MENOS_MANO_DE_FUERA con |cambio| ≥ 10 pp, si no SIN_CAMBIO;
     también la asimetría frente a su mediana;
   - **signo sugerido** a partir de las sesiones autocalibradas (≥ 3 con ≥ 80 % del mismo signo), para fijarlo tras
     confirmarlo con vídeo;
   - ficha de campo `pista.sentido` (ANTIHORARIO | HORARIO), que manda sobre el deducido.
3. Siempre **INFO** y **experimental**: nunca cambia el estado del caballo, no es un riesgo de lesión ni un diagnóstico.

### Por qué solo con el signo fijado
LEAD_V1, sin signo, elige el signo del rasgo lateral que más coincide con la mano de dentro en las curvas y exige ≥ 65 %
de acuerdo. Por tanto el % de mano de fuera en curva de una sesión autocalibrada es ≤ 35 % siempre, y un caballo que
galopa casi siempre por fuera sale «por dentro» (la prueba `lead_sign_option` ya lo documentaba). Comparar esos % entre
sesiones mide sobre todo el ruido del rasgo, no el caballo. Con el signo fijado por una sesión etiquetada el % deja de
estar acotado y sí puede seguirse.

## Fórmulas
- `fuera_curva_izq_pct = 100 · fuera_izq / zancadas_curva_izq`; ídem derecha; total con las sumas.
- `asimetria_pp = fuera_curva_izq_pct − fuera_curva_der_pct`.
- `recta_contraria_pct = 100 · zancadas_recta_derecha / zancadas_recta` en antihoraria (izquierda en horaria).
- `tiempo_izquierda_pct = 100 · Σ dur(izq) / (Σ dur(izq) + Σ dur(der))`.
- Sentido deducido: `f = grados_izq / (grados_izq + grados_der)`; ANTIHORARIO si `f ≥ 0,70`, HORARIO si `1 − f ≥ 0,70`,
  con `grados ≥ 180`.
- Historia: `cambio_pp = fuera_curva_pct(última) − mediana(comparables)`.

**Ejemplo** (pruebas `lead_ml1.*`): curvas izquierdas 2/10 fuera (20 %), derechas 2/5 (40 %) → 26,7 % y −20 pp;
recta 4 izq. / 2 der. → 33,3 % contraria en antihoraria; tiempo 7 / 3,5 s → 66,7 %. Historia: comparables 20, 25 y 30 %
(mediana 25 %), última 40 % → +15 pp → MAS_MANO_DE_FUERA.

## Parámetros y etiquetas
| Parámetro | Defecto | Etiqueta | Opción |
|---|---|---|---|
| Ventana | 120 d | [I] | `mano_galope.dias_ventana` |
| Zancadas en curva mínimas | 12 | [I] (= LEAD_V1) | `mano_galope.zancadas_curva_min` |
| Comparables mínimas | 3 | [I] | `mano_galope.comparables_min` |
| Cambio anotado | 10 pp | [I] sin calibrar | `mano_galope.cambio_pp` |
| Solo signo fijado | sí | [I] | `mano_galope.solo_signo_fijo` |
| Signo sugerido | ≥ 3 sesiones, ≥ 80 % | [I] | `sesiones_signo_min`, `consistencia_signo_min` |
| Sentido deducido | ≥ 70 % de ≥ 180° | [I] | análisis: `sentido_pista` (fija el sentido) |

## Evidencia
| Cifra | Valor | Fuente | Etiqueta |
|---|---|---|---|
| Zancadas en mano de fuera en curva | 195 de 1.130 = **17,3 %** (cálculo propio con los recuentos) | Parkes, Pfau, Weller & Witte 2020, *PLoS One* 15:e0244105, doi [10.1371/journal.pone.0244105](https://doi.org/10.1371/journal.pone.0244105), texto completo (PMC7771664) releído el 09/12 | [E] |
| Zancadas en mano de fuera en recta | 164 de 801 = **20,5 %** | Parkes 2020 | [E] |
| Total | 359 de 1.931 = 18,6 % | Parkes 2020 | [E] |
| Población y definición | 7 PSI en pista antihoraria (2–4 vueltas), 6,0–13,7 m/s; «recta» = radio > 200 m | Parkes 2020 | [E] |
| Apoyo del miembro interior | con la mano correcta el miembro interior apoya más; con la de fuera no hay diferencia; −0,61 % del duty factor por m/s² centrípeto | Parkes 2020 (resumen y texto completo) | [E] |
| Exactitud de la detección con un solo sensor en el tronco | no publicada | búsqueda del 20/11 | [NV] |
| Cortes de ML1 (10 pp, 12 zancadas, 3 comparables, 70 %/180°, signo 3/80 %) | diseño | — | [I] |

**Corrección:** la KB decía «en curva, el 18,6 % de las zancadas va en mano incorrecta». El 18,6 % es sobre todas las
zancadas; en curva es 17,3 %. El parámetro `mano_incorrecta_curva_fraccion` pasa de 0,186 a 0,173 (solo contexto; el
código no lo usa como umbral).

## Qué falta calibrar
- Validar LEAD_V1 zancada a zancada con vídeo ≥ 120 fps (protocolo § 6 sexdecies): exactitud por mano y en curva.
- Variación habitual del % de mano de fuera en curva con el signo fijado (≥ 6 sesiones iguales) para fijar el corte de
  10 pp.
- Mostrar `estado.mano_galope` y `trabajo_pista.mano.ml1` en iPad, Android y Windows, y `pista.sentido` en la ficha.

**Probado:** pruebas locales (ASan/UBSan y Release). **NO VERIFICADO** con caballos reales.
