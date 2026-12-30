# Motor nocturno 30/12/2026 — τ propias de forma y fatiga y validación cruzada (FF2)

**Motor** 2.0.0-dev78 → 2.0.0-dev79 · **KB-1** 1.65.0 → 1.66.0 · **training** 1.36.0 → 1.37.0 ·
**Regla** `RESPUESTA_CARGA_TAU_PROPIAS_FF2` (PARCIAL) · **Estado:** probado en local y en CI con datos sintéticos;
**NO VERIFICADO con caballos reales**.

## 1. Por qué esta pieza
El orden de prioridad de la sesión nocturna (playa, carga, planificador, cinética, going, Verheyen, índice tendinoso…)
está implementado y solo espera datos de campo. FF1 (29/12) dejó dos pendientes explícitos en su regla: «ajustar τ1/τ2
propias por rejilla cuando haya ≥ 20 V200» y «validación cruzada (dejar una fuera) antes de dar por bueno el pico
previsto». Sin la validación cruzada, la tarjeta del iPad enseña un pico previsto aunque el modelo no prediga mejor que la
media del caballo; con ella, el entrenador sabe si fiarse. Se usan solo datos que ya graba el PROTOTIPO (V200 del ECG de
la cincha 0.5.0 y carga TRIMP o GNSS).

## 2. Qué se implementó
1. **Validación cruzada dejando una fuera** (LOO) del ajuste de FF1 con la fórmula cerrada del PRESS de la regresión
   lineal (estadística estándar [I]): e_(i) = e_i/(1 − h_ii), h_ii = 1/n + (S_GG·ΔF² − 2·S_FG·ΔF·ΔG + S_FF·ΔG²)/det.
   RMSE_LOO = √(PRESS/n) frente al de la media propia √(S_yy/n)·n/(n − 1). `pico_validado` si mejora ≥ 5 % [I].
2. **τ propias por rejilla** con ≥ 20 V200 [I]: τ1 14–84 d (paso 7), τ2 2–21 d (paso 1), τ2 < τ1 → 211 parejas. Mínimo
   PRESS entre los ajustes válidos (k1 > 0, k2 > 0, |r| ≤ 0,95); zona PRESS ≤ mínimo·1,05 → intervalo de τ [I]. Estados
   PROPIAS (interior y mejora ≥ 5 % frente a 42/7), SIN_MEJORA, EN_BORDE, SIN_AJUSTE, POCOS_DATOS.
3. **En sombra:** solo con `aplicar` = true y estado PROPIAS cambian el ajuste, la V200 prevista y la proyección.

Por qué elegir τ por validación cruzada y no por el ajuste: con más libertad (τ libres) el error dentro de la muestra
siempre baja; el error dejando una fuera penaliza el sobreajuste, que es el riesgo que señalan las revisiones del modelo
(Sports Med Open 2022 [I-especie]).

## 3. Cifras y fuentes
| Cifra | Valor | Fuente | Etiqueta |
|---|---|---|---|
| τ de la forma individuales | ≈ 16–201 d según ciclista y métrica, errores estándar grandes | Scarf 2019, arXiv:1902.02061 (texto completo) | I-especie |
| τ en nadadores de élite (mediana, IC 95 % por remuestreo) | forma 38 d (17–59); fatiga 19 d (6–32) | Hellard 2006, doi 10.1080/02640410500244697 (resumen) | I-especie |
| Correlación entre parámetros | algunos tan correlacionados que su interpretación no vale | Hellard 2006 (resumen) | I-especie |
| Riesgo de sobreajuste del modelo | señalado como límite | Sports Med Open 2022, doi 10.1186/s40798-022-00426-x | I-especie |
| Rejilla τ1 14–84 d, τ2 2–21 d | diseño que cubre los IC anteriores sin coste excesivo | — | I |
| ≥ 20 V200, mejora 5 %, zona 5 % | diseño | — | I |
| τ en PSI o árabes | sin publicar | búsqueda 30/12 (sin resultados en caballos) | NV |

Parafraseado; no se copia texto de las fuentes.

## 4. Pruebas (`tests/test_fitness_fatigue_ff2.cpp`, 6 casos)
- La fórmula cerrada coincide con 24 reajustes dejando cada V200 fuera (≤ 1e-9) y con la media dejando una fuera.
- Datos generados con τ 28/4: la rejilla da 28/4 (PRESS 0, intervalo [28, 28] × [4, 4], 211 parejas), PROPIAS y en
  sombra; con `aplicar`, p0 9, k1 0,002 y k2 0,006 exactos y proyección con τ 28/4.
- Datos con 42/7: SIN_MEJORA (mejora 0/0 → null); rejilla limitada a 35 d: EN_BORDE y nunca se aplica; 16 V200: POCOS_DATOS.
- V200 que no dependen de la carga: mejora < 5 % y `pico_validado` = false.
- Opciones (rangos, mínimo < máximo, rejilla ≤ 2000 parejas) y bloque en la historia.

## 5. Qué falta calibrar
- ≥ 20 V200 reales por caballo (protocolo de campo §6 quattuortricies); estabilidad de τ entre dos bloques de 8 semanas.
- Comparar el pico sin carga con τ propias frente a la mejor V200 tras una descarga de 7–10 días.
- Decidir con el usuario si `aplicar` pasa a true por defecto; tarjeta en Android y Windows; en iPad, mostrar
  `pico_validado` y las τ propias en la tarjeta «Respuesta a la carga».
- Leer Hellard 2006 en texto completo (hoy solo resumen: la regla no depende de sus cifras, solo de su conclusión
  cualitativa).
