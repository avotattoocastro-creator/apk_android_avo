# Motor nocturno 03/12/2026 — Pendiente del recorrido PD1 desde la altitud RTK

**Motor:** 2.0.0-dev48 · **KB-1:** 1.39.0 · **pendiente:** 1.0.0 · **training:** 1.12.0
**Estado:** IMPLEMENTADO, **sin calibrar**. Probado con datos sintéticos (local, ASan/UBSan); **NO VERIFICADO** con
caballos reales.

## 1. Por qué PD1 esta noche
- Las prioridades a)–f) ya están hechas o PARCIALES a la espera de datos de campo. VC1–VC4 cambia severidades y espera la
  aprobación del usuario.
- PD1 llevaba PROPUESTA desde la KB 1.28.0 (22/11). Usa un dato que el PROTOTIPO de la espalda ya graba en cada época
  (hMSL y vAcc del ZED-F9P en NAV-PVT) y que el motor no usaba.
- Protege lo que ya está en marcha: A7 (zancada), A8 y VF (velocidad final), A9 (V200), RB1 (error típico) y la cinética
  de la FC comparaban trabajos en cuesta con trabajos en llano. Un trabajo en cuesta baja la V200 sin pérdida de forma.

## 2. Qué se implementó
**Análisis (`src/gnss/slope.cpp`, bloque `pendiente`):**
1. Altitud válida: hMSL de las épocas utilizables con RTK FIXED y vAcc ≤ 0,10 m [I].
2. Pendiente neta de un tramo: g = pendiente de la recta de mínimos cuadrados de la altitud frente a la distancia
   acumulada, × 100. La regresión promedia la oscilación vertical del jinete; no se usan diferencias punto a punto.
3. Pendiente sostenida: máximo de |g| en ventanas de 100 m (paso 25 m, ≥ 80 % de la ventana con altitud) [I].
4. Desnivel positivo y negativo: media móvil de ±10 m y umbral de histéresis de 0,5 m [I].
5. Perfil de un tramo de ≥ 200 m con ≥ 70 % de la distancia con altitud [I]:
   - SUBIDA si g ≥ +1 %;
   - BAJADA si g ≤ −1 %;
   - ONDULADO si |g| < 1 % pero alguna ventana de 100 m llega a |2 %|;
   - LLANO en el resto.
6. Perfil de la sesión: el del TRABAJO_RAPIDO de mayor v_max (el mismo que usan A8 y VF1); sin él, el del tramo entre la
   primera y la última época ≥ 4 m/s.
7. FC orientativa solo en SUBIDA: 5 lpm × g (rango 4–6 × g). **No** corrige la V200.

**Historia (training 1.12.0):**
- Perfil AUTO en el resumen (`pista.pendiente`) y «cuesta» de la ficha de campo (MANUAL, manda).
- Criterio PENDIENTE en `training_comparables`, que usan A7, A8, A9, VF2/VF3, RB1 y CF2/RC1/FW1. Si falta el perfil en
  alguna de las dos sesiones, se mantiene la comparación (como con el going).
- `estado.condiciones`: recuento `excluidas.pendiente`, perfil de la última sesión y marcas PD1 INFO.

## 3. Ejemplo numérico (tests/test_slope.cpp)
- 600 m con altitud h = 100 + 0,03·d y oscilación de ±0,1 m:
  - g = 3,0 %;
  - desnivel neto = 0,03 × 600 = 18 m;
  - SUBIDA;
  - FC orientativa 15 lpm (12–18).
- Loma simétrica de 4 m dentro de 600 m llanos: g ≈ 0, ventana de 100 m al 4 % → ONDULADO, desnivel +4 / −4 m.
- Historia con 9 trabajos LLANO (zancada 6,40 m) y 3 en SUBIDA (6,20 m):
  - A7 deja fuera 9 sesiones por pendiente y no salta;
  - sin perfil, la caída de 20 cm sí sale.

## 4. Cifras y fuentes
| Cifra | Uso en el motor | Fuente | Etiqueta |
|---|---|---|---|
| FC +4–6 lpm por cada 1 % de pendiente desde el canter (cinta, n 5) | FC orientativa en SUBIDA (5 lpm/%) | JRA, Haneda, informe técnico n.º 115 (2014), blog JRA 22/11/2019, https://blog.jra.jp/shiryoushitsu/2019/11/post-e23a.html | E, OFICIAL (sin revisión por pares) |
| 5 PSI de 2 años en cinta al 0/3/6/10 %: la FC sube lineal con la velocidad y la pendiente; volumen sistólico sin cambio | base fisiológica | Hiraga A et al. 1995, J Equine Sci 6(2):55–60, doi 10.1294/jes.6.55 | E-r (resumen; sin cifras de FC [NV]) |
| Llano 0–2 % (media 1,1 %) frente a cuesta 8–12 % (media 9,7 %); frecuencia de zancada 2,01 → 2,08 /s a 9,5 m/s y 2,10 → 2,17 /s a 12,5 m/s (P < 0,001) a igual velocidad | zancada no comparable entre llano y cuesta (A7); 2 % de ONDULADO | Parsons KJ, Pfau T, Wilson AM 2008, J Exp Biol 211:935–944, doi 10.1242/jeb.006650 | E (texto completo en el editor) |
| La pendiente apenas cambia el movimiento del tronco; el trabajo extra es subir el centro de masas | contexto (la altitud es la del jinete) | Parsons, Pfau, Ferrari, Wilson 2008, J Exp Biol 211:945–956 (fuente canónica `PARSONS_2008_PENDIENTE`) | E-r |
| Exactitud RTK 0,01 m + 1 ppm (R50 vertical) en condiciones de hoja de datos | justifica la altitud RTK FIXED; vAcc ≤ 0,10 m | u-blox ZED-F9P-02B, UBX-21023276 (leída en una copia de distribuidor) y Product Summary UBX-17005151 | E (en movimiento [NV]) |
| Cuestas de Ritto (1.085 m, 32 m; tramos del 2,0 / 3,5 / 4,5 / 1,25 %) y Miho (1.200 m, 33 m) | perfil de referencia de una cuesta de entrenamiento | Fichas oficiales de la JRA (estudio 22/11) | OFICIAL |
| Cortes del 1 % y 2 %, 100 m, 200 m, 70 %, 0,5 m, 10 m y 4 m/s | todos los umbrales del perfil | diseño propio | I |

No se encontró ninguna fuente sobre la ventana o el tramo mínimo para calcular la pendiente con el ruido de la altitud
GNSS [NV]. Ammann 2016 (Sports Eng 19:283, doi 10.1007/s12283-016-0207-9) [E-r, I-raza] mide el desnivel acumulado
de relojes y su dependencia del filtrado, sin dar una ventana.

## 5. Lo que falta calibrar (`docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md` § 6 decies)
- Recorrer una cuesta de perfil conocido y un llano de referencia con la espalda RTK a velocidades fijas. Así se mide el
  ruido de la altitud en movimiento y se fijan los cortes del 1 % y 2 % y la ventana de 100 m.
- Medir la FC a igual velocidad en llano y en cuesta, con la cincha 0.5.0 y el ECG, para tener los lpm por 1 % propios.
- Decidir si los trabajos sin altitud suficiente forman un grupo «desconocido» aparte. Hoy se comparan con todos.

## 6. Pendiente en las apps
- **iPad:** hecho. Métrica «Pendiente» en la tarjeta «Condiciones del trabajo», recuento «por pendiente» y selector
  «CUESTA / PENDIENTE» en la ficha de campo.
- **Android y Windows:** falta. Hay que mostrar `pendiente.perfil` del análisis y `estado.condiciones.ultima.pendiente`, y
  añadir `pista.cuesta` a su ficha de campo.

La pendiente nunca es una predicción de lesiones ni cambia el estado del caballo.
