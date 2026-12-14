# Motor nocturno 14/12/2026 — Longitud de zancada por tramos de ≥ 200 m (ZT1, completa GN1)

**Motor 2.0.0-dev62 · KB-1 1.50.0 · zancada_tramos 1.0.0 · rama `claude/motor-noche-2026-12-14`**
Probado solo con datos sintéticos (pruebas locales y CI). **NO VERIFICADO con caballos reales.**

## Por qué esta pieza

De la lista de pendientes, a)–g) están hechos o PARCIALES a la espera de datos de campo, y VC1–VC4 espera la decisión del
usuario. GN1 (estudio 20/11 17:09) dejaba abierta una parte que se puede implementar con lo que ya graba el PROTOTIPO
(espalda RTK + cincha): **la longitud de zancada solo debe compararse promediada por tramos de ≥ 100–200 m, nunca
zancada a zancada**. Hoy el análisis da la mediana de velocidad/cadencia por ventana (`longitud_tranco_m`) y, dentro de
los trabajos rápidos, la zancada por marcas de la IMU (STRIDE_V2, 10/12). Ninguno de los dos da tramos de distancia fija
con su incertidumbre, su confianza GNSS ni un filtro de plausibilidad, y STRIDE_V2 no cubre el trote ni el canter fuera
de los trabajos. Al entrenador le sirve un valor de zancada por aire que pueda comparar de un día a otro.

## Qué se implementó

`src/gnss/stride_segments.cpp` → bloque `zancada_tramos` del análisis (ficha 13, `docs/FORMATO_RESULTADOS.md`).

1. **Ventanas útiles:** ventanas fusionadas OK (cadencia válida y sincronía), TROTE o GALOPE, v ≥ 3 m/s [I], una IMU.
2. **Rachas:** mismo aire, huecos entre centros ≤ 3 s [I].
3. **Tramos:** cortes consecutivos en cuanto la distancia RTK acumulada llega a 200 m [I]; el resto corto se une al último.
4. **Zancadas:** n = ∫ f(t) dt con la cadencia interpolada entre centros de ventana (trapecio). **L = d / n**.
5. **Incertidumbre:** √(e_v² + e_f²); e_v = 1 % [I]; e_f = (σf/f) / √(T / ventana).
6. **Confianza:** geometría y confianza GN1 del tramo; en el resumen por aire solo tramos ALTA (opción `incluir_reducida`).
7. **Plausibilidad [E]:** a galope con v ≥ 12,57 m/s, L fuera de 5,3–9,2 m → FUERA_DE_RANGO («revisar la sincronía o la
   cadencia») y fuera del resumen.
8. **Contraste STRIDE_V2 [I]:** si las zancadas marcadas por la IMU cubren ≥ 90 % del tramo, n_marcas (solape por
   fracción de duración) y L_marcas = d / n_marcas; la diferencia dice si los dos contadores coinciden.

Siempre **INFO**, `calibrado: false`; nunca cambia el estado del caballo y no es un indicador de lesión.

### Ejemplo numérico (a mano, igual en `tests/test_stride_segments.cpp`)

60 s a 15 m/s en recta, cadencia 2,0 Hz (σf 0,02), ventanas cada 2 s (t = 2…58). Corte en t = 16 s (d = 210 m): cuatro
tramos de 14 s y 210 m; n = 28; **L = 7,50 m**; e_f = 0,01 / √(14/6) = 0,00655 → ± 1,20 % (0,090 m). Con marcas de 0,52 s
(1,923 Hz): n_marcas = 26,92, L_marcas = 7,80 m → contraste −3,85 %. Con 1,5 Hz a 15 m/s, L = 10 m → FUERA_DE_RANGO.
Motor completo con 120 s de trote sintético a 3,5 m/s y 1,45 Hz: L = 2,411 m frente a 2,414 m reales (−0,1 %).

## Evidencia (cada cifra con su fuente)

| Cifra | Uso en ZT1 | Fuente | Etiqueta |
|---|---|---|---|
| Error de L por ventana ≈ 1–1,5 % (1 % de velocidad, 2–3 ms de duración); comparar por tramos de ≥ 100–200 m | 200 m por defecto, 1 % de error de velocidad | Estudio KB 2026-11-20 17:09 (razonamiento propio sobre Witte 2006 y Parkes 2019) | [I] |
| Filtro de limpieza: velocidades < 12,57 o > 21 m/s, zancadas < 5,3 o > 9,2 m y duraciones < 0,37 o > 0,49 s se excluyen; GPS a 5 Hz, acelerómetro a 800 Hz; media 7,08 ± 0,39 m | Rango plausible a galope rápido (5,3–9,2 m a ≥ 12,57 m/s) | Morrice-West AV et al. 2020, *Equine Vet J*, doi [10.1111/evj.13370](https://doi.org/10.1111/evj.13370); manuscrito de autor leído hoy en [minerva-access](https://minerva-access.unimelb.edu.au/server/api/core/bitstreams/27f086c6-eb23-5494-9c86-6253673b2526/content) | [E] (el corte de velocidad es 12,57 m/s, no 12,6 como decía la ficha del 20/11) |
| Unidad de 10 cm de la caída de zancada (HR 1,11 por 10 cm) | Por qué el error por ventana (7–10 cm) no basta | Wong et al. 2023, *Equine Vet J* 55:194–204, doi [10.1111/evj.13581](https://doi.org/10.1111/evj.13581) | [E] (unidad del HR, no un umbral) |
| > 200 m de radio = recta; curvas y aceleraciones degradan la velocidad GNSS | Confianza GN1 del tramo | Parkes 2020 *PLoS One* doi [10.1371/journal.pone.0244105](https://doi.org/10.1371/journal.pone.0244105); Witte 2006 (ya en la KB) | [E] / umbral [I] |
| Hueco 3 s, v ≥ 3 m/s, cobertura de marcas 90 % | Diseño | — | [I] |

El rango de Morrice-West es un **filtro de limpieza de datos de carrera de PSI** (StrideMASTER), no un rango fisiológico
de referencia: aquí solo sirve para detectar un tramo con la sincronía o la cadencia mal. En árabes de llano no hay
cifra [NV]; se aplica igual porque el filtro es amplio, y se puede cambiar por opción.

## Qué falta calibrar (PROTOTIPO)

- Fotocélulas o conos cada 200 m en recta y vídeo lateral ≥ 120 fps contando zancadas a mano, a trote, canter y galope
  (≥ 13 m/s), dos pasadas por velocidad con RTK FIX (`docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md`, § 6 unvicies).
- Si el error medio es < 1 % con 200 m, probar 100 m; si supera el 1,5 %, revisar σt de la cincha y la cadencia.
- Tendencia propia de la longitud a velocidad estandarizada en la historia (Training Analytics) y en A7.
- Mostrar el bloque en iPad, Android y Windows.
