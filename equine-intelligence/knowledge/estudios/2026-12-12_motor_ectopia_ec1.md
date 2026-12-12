# Motor nocturno 12/12/2026 — EC1: ectopia por fase con la recuperación primero y tendencia propia

**Motor 2.0.0-dev58 · KB-1 1.48.0 · cardio 1.5.0 · training 1.21.0** · Autor: Claude (sesión nocturna)
Estado: **IMPLEMENTADO (PARCIAL), probado en local y en CI; NO VERIFICADO con caballos reales.**

## 1. Qué se implementó y por qué
La regla EC1 (KB 1.25.0) estaba PROPUESTA: «las arritmias del galope se presentan como "revisar por un veterinario",
con prioridad a la recuperación, donde aparecen más y la lectura es más fiable». El motor ya detectaba candidatos por
fase (A11), pero:
- no decía qué fase mirar primero ni cuánto fiarse de cada una;
- no comparaba con lo habitual en el propio caballo: un PSI sano puede tener varios ectópicos en el máximo, y un
  recuento suelto dice poco al entrenador.

Se implementan dos piezas:
1. **Análisis (cardio 1.5.0):** `fiabilidad_lectura`, `complejos` y `candidatos_por_1000_latidos` por fase, y
   `cardio.ectopia.ec1` con el orden de lectura (recuperación primero), la fase prioritaria y `solo_en_galope`.
2. **Historia (training 1.21.0):** `estado.ectopia`, tasa de candidatos por 1000 latidos en la recuperación (y aparte
   en el galope) frente a la tasa propia del caballo, con prueba de Poisson y persistencia.

## 2. Fórmulas
- Grupo RECUPERACION = RECUPERACION_0_2MIN + RECUPERACION_TARDIA (solo fases que pasan la puerta de calidad del 10 %).
- Sesión válida: ≥ 100 latidos interpretables en el grupo [I].
- Línea base: ≤ 10 sesiones anteriores en ≤ 120 d, mínimo 3, del mismo estrato (con fase MAXIMA o sin ella) [I].
- λ = (Σ candidatos + 0,5) / Σ latidos [I]; μ = λ · latidos de la sesión.
- POR_ENCIMA: k ≥ 3 y P(X ≥ k), X ~ Poisson(μ), < 0,01 [I]. REPETIDO: ≥ 2 de las 3 últimas por encima [I] (mismo
  criterio de persistencia que NV1).
- Razón de tasas = (k / latidos) / λ.

Ejemplo (prueba): 3 × (2 candidatos / 1000 latidos) → λ = 2,17 por 1000; sesión con 9/1000 → μ = 2,17,
P = 0,00042 → POR_ENCIMA (razón 4,15). Sesión siguiente con 8/1000 → λ = 3,875 por 1000, P = 0,044 → HABITUAL.

## 3. Cifras y fuentes
| Cifra | Uso en el motor | Fuente | Etiqueta |
|---|---|---|---|
| Acuerdo en detectar y clasificar arritmias: reposo 97 % intra, 96/92,6 % entre observadores | referencia de «lectura fiable» | Trachsel et al. 2011, Equine Vet J Suppl 38:208–215, doi 10.1111/j.2042-3306.2010.00172.x (resumen en agregador) | E-r, 10 warmblood [I-raza] |
| Ejercicio: 20 % intra, 0 % y 13 % entre observadores | MAXIMA = BAJA | ídem | E-r [I-raza] |
| Recuperación 0–5 min: 82 % intra, 23 % y 18 % entre observadores | RECUPERACION_0_2MIN = MEDIA | ídem | E-r [I-raza] |
| Recuperación 6–45 min: 100 % intra, 67 % y 55 % entre observadores | RECUPERACION_TARDIA = MEDIA_ALTA (nuestro corte es de 2 min [I]) | ídem | E-r [I-raza] / I |
| Arritmias en 21 de 38 caballos, sobre todo en la recuperación (11) | orden de lectura: recuperación primero | Ter Woort et al. 2023, Equine Vet J 55:336, doi 10.1111/evj.13565 (PMC10078706) | E |
| ≥ 1 ectópico en el máximo en el 57 % (buena actuación) y 70 % (mala); P90 de 5–10 latidos | justificar no alarmar por recuentos sueltos en galope; A11 sin cambios | van Erck-Westergren et al. 2026, J Vet Intern Med 40(2), doi 10.1093/jvimsj/aalag044 | E |
| Serie de 11 muertes súbitas sin controles | solo contexto: no se usa como riesgo | Navas de Solis et al. 2026, Equine Vet J, doi 10.1002/evj.70166 | E (descriptivo) |
| Estratos, Poisson, 0,5 candidatos previos, p 0,01, k ≥ 3, 100 latidos, 120 d, 3/10 sesiones, 2 de 3 | todos los cortes de la historia | diseño AVO | I |

Lectura de esta noche: el texto completo de Trachsel 2011 en ZORA (UZH) deniega el acceso a bots y no se ha
esquivado; las cifras salen del resumen publicado en el agregador MadBarn
(https://madbarn.com/research/observer-agreement-for-detection-of-cardiac-arrhythmias-on-telemetric-ecg-recordings-obtained-at-rest-during-and-after-exercise-in-10-warmblood-horses).
Corrección respecto a la KB: el año de publicación es 2011 (en línea 2010) y se añade la ventana de 6–45 min
(55–100 %), que antes no estaba anotada.

## 4. Lo que no hace
- No cambia el nivel de A11 ni el estado del caballo (decisión pendiente con el usuario: si los hallazgos **solo** en
  galope deberían bajar a INFO).
- No detecta FA ni latidos multiformes.
- No es un diagnóstico ni una predicción de riesgo: el texto dice siempre «revisar el ECG con un veterinario» y
  «sin calibrar».

## 5. Qué falta calibrar (PROTOTIPO)
Protocolo de campo §6 novodecies: 10–15 min de recuperación con la cincha puesta, ≥ 6 sesiones por caballo (≥ 3 con y
≥ 3 sin galope) y revisión manual de los candidatos de 3–5 sesiones por un veterinario, para ajustar `min_candidatos`
y `p_valor` y medir los falsos candidatos por fase. Sin cifras publicadas en árabes de llano [NV].
