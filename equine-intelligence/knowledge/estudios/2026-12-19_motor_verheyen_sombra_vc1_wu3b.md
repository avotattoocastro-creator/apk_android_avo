# Motor nocturno 19/12/2026: Verheyen combinada en sombra (VC1–VC4) e intensidad del calentamiento (WU3B)

**Motor 2.0.0-dev67 · KB-1 1.55.0 · TRAINING 1.26.0** · Rama `claude/motor-noche-2026-12-19` (desde `develop`
`661ea77`, sin PR de motor abiertos). Sesión sin supervisión; todo probado en local (ASan/UBSan) y en CI, **nada
verificado con caballos reales**.

## Por qué estas dos piezas
- Las prioridades a)–g) de la lista nocturna están hechas o PARCIALES a la espera de datos de campo del PROTOTIPO
  (playa, carga, planificador, cinética, condiciones, going, peso, velocidad final, índice tendinoso, ML1, RB1/TE2).
- **VC1–VC4** era la única regla de la base en estado PROPUESTO con evidencia ya auditada. Las noches anteriores la
  saltaban porque cambia severidades de A1/A2 y necesita la aprobación del usuario. Decisión de esta noche: implementarla
  **en sombra**, siguiendo el patrón de A4/A9/A11 (umbral no validado → INFO): se calcula y se muestra lo que propondría,
  junto a lo vigente, **sin tocar la severidad de A1 ni de A2**. El usuario puede decidir viendo los datos reales.
- **WU3B** cierra la parte de WU3 anotada en `falta` («por intensidad y no solo por distancia», Mukai 2010) usando la
  velocidad media del calentamiento que WU2 ya calculaba y no se usaba en la historia.

## 1. VC1–VC4 en sombra (`src/knowledge/knowledge.cpp`, `kb_evaluate`)
Con contadores de Verheyen (raza con `v_carrera`) y `vc1_shadow` (por defecto true), en la ventana de 30 d:

- `fraccion_canter = canter_km / canter_30d_limit_km` (44 km) y `fraccion_galope = galope_km / gallop_30d_limit_km` (6 km).
- Estado: `AMBOS_SUPERAN` (canter > 44 **y** galope > 6), `SOLO_CANTER`, `SOLO_GALOPE`, `CERCA_AMBOS` (las dos fracciones
  ≥ `vc1_near_fraction`, 0,90 [I]) o `DENTRO`. Comparaciones estrictas (> ), como A1 y A2.
- Acción vigente: A1 = LIMITAR (> 44) / AVISO (> 40) / ninguna; A2 = LIMITAR (> 6) / ninguna.
- Acción propuesta [I]: VC1 = LIMITAR solo con `AMBOS_SUPERAN`; VC2: A1 aislada = AVISO (> 40 km); VC3: A2 aislada = INFO.
- Con `AMBOS_SUPERAN`: marca `VC1_COMBINADA_30D` nivel INFO, acción AVISO, con el texto de VC4 («patrón asociado a más
  riesgo en una cohorte del Reino Unido; regla combinada NO VALIDADA, solo informativa»). Nunca predicción de lesiones.

Ejemplo numérico (prueba `vc1.verheyen_combined_shadow_states`): 30 d con 1600 m de canter y 250 m de galope diarios →
48 km (48/44 = 1,0909) y 7,5 km (7,5/6 = 1,25) → `AMBOS_SUPERAN`; vigente A1 LIMITAR, A2 LIMITAR; propuesta VC1 LIMITAR,
A1 AVISO, A2 INFO. 1350 y 185 m/d → 40,5 km (0,9205) y 5,55 km (0,925) → `CERCA_AMBOS` (A1 vigente AVISO). 1466 y 200 m/d
→ 43,98 km y 6,0 km exactos: ninguno supera → `CERCA_AMBOS`.

## 2. WU3B, intensidad del calentamiento (`src/training/hr_kinetics.cpp`)
- Intensidad = velocidad media del calentamiento (`cardio.cinetica.calentamiento.velocidad_media_m_s`, WU2), guardada en el
  resumen como `calentamiento_v_m_s`.
- Línea base: mediana de la velocidad de calentamiento de las comparables anteriores (misma superficie y franja,
  condiciones TC/GO comparables, distancia ±20 % (WU3), 90 d, máx. 10, mín. 3).
- `cambio_pct = 100·(v − mediana)/mediana`. `PARECIDA` si |v − mediana| ≤ 20 % de la mediana [I]; si no `MAS_INTENSA` /
  `MENOS_INTENSA`; `SIN_BASE` (< 3 comparables) o `SIN_DATO` (sin velocidad). Marca INFO `WU3B` «no validado».
- En τ (CF2) y THR100 (RC1) se cuentan las comparables cuya velocidad de calentamiento difiere > 20 % de la de la sesión
  juzgada (`comparables_intensidad_distinta`); con `filtrar_intensidad_calentamiento: true` se excluyen
  (`excluidas_intensidad`). Por defecto **no filtra** (corte sin calibrar).

Ejemplo (prueba `wu3b.warmup_intensity_inform_and_filter`): base 3,0 · 3,2 · 3,4 · 3,2 m/s (mediana 3,2), última 4,1 m/s
→ (4,1 − 3,2)/3,2 = +28,125 % → `MAS_INTENSA`. Para τ: |Δ| = 1,1; 0,9; 0,7; 0,9 m/s frente a 0,2·4,1 = 0,82 → 3
comparables distintas. Con filtro queda 1 (< 3): sin línea base.

## Fuentes (sin fuentes nuevas; evidencia ya auditada en la base)
| Cifra | Fuente | Acceso | Etiqueta | DOI / URL |
|---|---|---|---|---|
| > 44 km de canter (≤ 14 m/s) y > 6 km de galope (> 14 m/s) por mes, interacción | Verheyen et al. 2006, Bone 39:1322 | resumen | [E-r] | 10.1016/j.bone.2006.05.025 · research-information.bris.ac.uk |
| Descripción de la interacción canter × galope; medias UK 26,8 y 2,8 km/mes | Morrice-West et al. 2020, EVJ (manuscrito aceptado) | texto completo | [E-r] | 10.1111/evj.13156 |
| Hallazgo de Verheyen como interacción de ciclos de carga | Rosanowski et al. 2018, EVJ (manuscrito aceptado) | texto completo | [E-r] | 10.1111/evj.12968 |
| OR por categoría de la interacción | Verheyen 2006 | — | [NV] | — |
| Corte de cerca 90 %; VC1–VC3 como acciones | propuesta propia (estudio 20/11 14:10) | — | [I] | — |
| Calentamientos de igual distancia al 30, 60 o 100 % del VO2max cambian la FC y la cinética del VO2 del sprint (9 PSI) | Mukai et al. 2010, EVJ Suppl 38:33 | resumen | [E-r] | 10.1111/j.2042-3306.2010.00227.x |
| Corte de intensidad ±20 % de la velocidad media | diseño propio | — | [I] | — |

## Qué falta
- **VC2/VC3:** aplicar las severidades propuestas requiere la **aprobación del usuario**; idealmente con el texto completo
  de Verheyen 2006 (cola de investigación).
- **WU3B:** calibrar con el protocolo de campo §6 sexvicies (misma distancia, calentamiento suave frente a intenso,
  ×3); decidir si filtra por defecto y si se aplica a A9; alternativa por FC del calentamiento cuando no haya GNSS.
- **Apps:** iPad muestra la intensidad del calentamiento en la tarjeta «Calentamiento y recuperación (FC)» (pruebas
  con JSON); falta mostrar `verheyen_combinada` en la tarjeta de la base científica del iPad y todo en Android y Windows.
