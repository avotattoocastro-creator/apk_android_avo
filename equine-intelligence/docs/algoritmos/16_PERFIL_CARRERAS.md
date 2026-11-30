# 16 · Perfil de carreras y nota 1–10 (AVO Race Profile 1.0.0, motor 2.0.0-dev42)

**Estado:** IMPLEMENTADO y probado con datos sintéticos (`tests/test_race_profile.cpp`). **NO VERIFICADO** con caballos
reales: los pesos y umbrales son valores de partida que hay que contrastar con el entrenador.

**Código:** `include/avo_eq/race_profile.h`, `src/racing/race_profile.cpp`, API C `avo_eq_race_profile` (`src/capi/race_capi.cpp`).
**Quién lo usa:** iPad, Cuadra › «Análisis de carreras» y la nota de cada fila de «Carreras de …» (boceto del 28/11/2026).

## Entrada
Carreras del caballo transcritas del PDF «Statistiques Tracking» (France Galop / McLloyd): todos los participantes con
puesto, cuerda, tiempo, últimos 600 m, metros frente al ganador y parciales cada 200 m (acumulado y posición). El estado
de la pista (escala France Galop) lo escribe el usuario. Opcional: entrenamientos del caballo (fecha, km, velocidad
máxima y mejor 200 m del motor). Formato exacto en `avo_eq_c.h`.

## Nota de cada carrera (1–10)
`nota = 1 + 9 · (0,40 · puesto + 0,35 · margen + 0,25 · final)`, cada parte entre 0 y 1:

| Parte | Cálculo | Por qué |
|---|---|---|
| Puesto | `1 − (puesto − 1) / (participantes − 1)` | El resultado, normalizado por el tamaño del campo |
| Margen | `exp(−s al ganador / 2 s)` (2 s ≈ 10 cuerpos → 0,37) | Un 2.º a un cuello vale más que un 2.º a 10 cuerpos |
| Final | `0,5 + (mediana del campo en los últimos 600 m − los suyos) / mediana / 0,06`, entre 0 y 1 | Cómo terminó frente a todos (±3 %) |

Si falta una parte (PDF sin últimos 600 m, por ejemplo), su peso se reparte entre las demás. Sin puesto no hay nota.
Texto: ≥ 8,5 Excelente, ≥ 7 Buena, ≥ 5 Correcta, ≥ 3 Floja, < 3 Mala.

## Condiciones de cada carrera
- **Ritmo** (cabeza del grupo en cada punto): `v últimos 600 m / v hasta los 600 m finales`. ≥ 1,04 LENTO (final rápido,
  carrera táctica); ≤ 0,98 RÁPIDO; en medio NORMAL. La salida parada baja la velocidad inicial: por eso el umbral de
  LENTO está por encima de 1. **Umbrales sin validar.**
- **Colocación**: posición media relativa `(pos − 1)/(campo − 1)` en los parciales de la primera mitad. EN_PUNTA ≤ 0,15,
  CERCA ≤ 0,40, MEDIO ≤ 0,70, ATRÁS. **Remontada**: posición a 600 m de meta − puesto final.
- **Terreno**: FIRME (très léger, léger, bon léger), BUENO (bon, bon souple), BLANDO (souple, très souple), PESADO
  (collant, lourd, très lourd).
- **Distancia**: SPRINT ≤ 1400 m, MILLA 1401–1900, MEDIA 1901–2400, FONDO > 2400.
- **Cuerda**: tercio interior, centro o exterior del campo. **Campo**: ≤ 8, 9–13, ≥ 14.
- **Descanso** desde su carrera anterior: ≤ 20 d, 21–45 d, > 45 d.
- **Preparación** (entrenamientos antes del día de la carrera; trabajo rápido = v. máx. ≥ 43,2 km/h, 12 m/s como el
  perfil PSI de Track Work): días desde el último trabajo rápido (≤ 7, 8–14, ninguno en 14), km en 14 días, trabajos
  rápidos y mejor 200 m en 30 días. Sin entrenamientos en los 60 días anteriores: SIN_DATO.

## Perfil del caballo
Por cada factor, nota media de cada grupo. Hay **preferencia** cuando la media del mejor grupo supera a la del resto en
`diferencia_nota` (1,0). **Confianza**: ALTA con ≥ 4 carreras a cada lado, MEDIA con 2–3, BAJA con 1. Resumen: nota
media, media de las 3 últimas frente a las anteriores (MEJORA / ESTABLE / EMPEORA) y conclusiones en lenguaje llano.
Con menos de 4 carreras con nota se avisa de que el perfil es solo orientativo.

## Opciones
`pesos` {puesto, margen, final}, `margen_tau_s`, `final_rango`, `ritmo_lento`, `ritmo_rapido`, `umbral_rapido_kmh`,
`diferencia_nota`. La salida repite los valores usados en `metodo`.

## Pendiente
Validar pesos y umbrales con carreras reales y el criterio del entrenador; añadir la clase de la carrera (C1…C7) cuando
se confirme su escala; usar la velocidad de referencia de raza (PSI / árabe) en la preparación.
