# Motor nocturno 17/12/2026 — Relleno de cortes cortos del GNSS con la cadencia de la cincha (RI1)

**Motor:** 2.0.0-dev64 → 2.0.0-dev65 · **KB-1:** 1.52.0 → 1.53.0 · **Módulo:** `relleno_imu` 1.0.0
(`src/gnss/imu_gap_fill.cpp`) · **Regla:** `RELLENO_IMU_RI1` (PARCIAL) · **Estado:** INFO sin calibrar; probado con datos
sintéticos; **NO VERIFICADO** con caballos reales.

## Por qué esta pieza

Los puntos a)–g) de la sesión nocturna están hechos o PARCIALES a la espera de datos de campo, VC1–VC4 espera la decisión
del usuario y el modelo óseo B sigue sin paso de integración publicado. El último pendiente de GN1 (estudio 20/11 17:09)
era «velocidad solo-IMU únicamente como relleno de cortes cortos». Es útil ya con el PROTOTIPO: la distancia GNSS del motor
no puentea los cortes (`gnss.cpp`), así que cada pérdida de señal en movimiento acorta la distancia de la sesión, y la
cincha sigue midiendo la cadencia durante el corte.

## Qué se implementó

1. Hueco = dos épocas utilizables consecutivas con más de 0,5 s entre ellas [I].
2. En cada borde: velocidad GNSS, cadencia de la cincha interpolada (ventanas con cadencia VÁLIDA, también las marcadas
   HUECO_GNSS) y longitud de zancada L = mediana de v/f en 1 s de épocas hacia fuera [I].
3. Filtros para rellenar: duración ≤ 3 s; bordes ≥ 3 m/s con el mismo aire (trote o galope); |Δv| ≤ min(1 m/s; 10 %);
   |Δv|/Δt ≤ 1 m/s²; |ΔL|/L̄ ≤ 5 % (todo [I]); a galope rápido, L dentro de 5,3–9,2 m [E].
4. Relleno: L(t) lineal entre bordes, **v(t) = f(t)·L(t)**, d = ∫v dt y zancadas = ∫f dt (trapecio, 0,05 s); también la
   interpolación lineal de la velocidad y la cuerda entre bordes como contraste.
5. Incertidumbre relativa √(0,01² + (ΔL/2L̄)² + (σf/f)²) [I].
6. Resumen: huecos, rellenados, motivos de no relleno, tiempo, distancia GNSS sin puentear, distancia rellenada, distancia
   con relleno y % añadido. `aplicado: false`: ningún otro número del análisis cambia.

**Ejemplo (prueba de referencia):** galope a 15 m/s y 2,0 Hz (L = 7,5 m), corte de 2 s → 30 m, 4 zancadas, ± 1,41 %
(0,42 m); sesión de 40 s: 570 m GNSS → 600 m con relleno (+5,26 %). Motor completo con trote sintético a 3,5 m/s y
1,45 Hz y 2 s sin GNSS: relleno 7,005 m frente a 7 m reales (+0,07 %).

## Evidencia (parafraseada)

| Fuente | Acceso | Qué aporta | Etiqueta |
|---|---|---|---|
| Darbandi H et al. 2021, *Sensors* 21:798, DOI [10.3390/s21030798](https://doi.org/10.3390/s21030798) | Texto completo (PMC7865839) | Con un IMU en la cruz o el sacro y aprendizaje automático, error de la velocidad ≈ 0,3 m/s; **la frecuencia de zancada sola predice mal la velocidad** (RMSE ≈ 0,8 m/s). Por eso RI1 ancla la longitud en los bordes y no usa la cadencia sola. | [I-raza] islandeses y Franches-Montagnes |
| Schmutz A et al. 2020, *Sensors* 20:518, DOI [10.3390/s20020518](https://doi.org/10.3390/s20020518) | Texto completo (PMC7014525) | Velocidad por zancada con un IMU en el arzón al galope corto: RMSE ≈ 0,43 m/s (SVM). La velocidad solo-IMU sin anclaje tiene errores de 0,3–0,4 m/s. | [I-raza] caballos de salto |
| Heglund NC, Taylor CR 1988, *J Exp Biol* 138:301, DOI [10.1242/jeb.138.1.301](https://doi.org/10.1242/jeb.138.1.301) | Web del editor, sin tablas | Al trote la frecuencia sube casi linealmente con la velocidad; al galope sube poco y la longitud explica casi todo el aumento. Pendiente propia del caballo [NV]. | [I-raza] |
| Witte TH et al. 2006, *J Exp Biol* 209:4389 | Texto completo (ficha previa) | En PSI al galope en campo, la frecuencia sube poco con la velocidad (≈ 2,0 → 2,4 Hz de 9 a 17 m/s). | [E] PSI |
| Parkes RSV et al. 2019, *Animals* 9:466, DOI [10.3390/ani9070466](https://doi.org/10.3390/ani9070466) | Texto completo (PMC6680649) | La duración de zancada cambia solo unos ms por m/s en PSI de 2–3 años: al galope, casi todo el cambio de velocidad es longitud. | [E] PSI |
| Morrice-West AV et al. 2020, *Equine Vet J*, DOI [10.1111/evj.13370](https://doi.org/10.1111/evj.13370) | Manuscrito de autor (ficha del 14/12); hoy el repositorio pidió una comprobación antibots y no se esquivó | Filtro de plausibilidad 12,57–21 m/s y 5,3–9,2 m, usado en los bordes a galope rápido. | [E] PSI |

Sin cifra publicada de la frecuencia de cortes de GNSS en hipódromos o playas [NV]. Un artículo de 2025 sobre GNSS en
estadios (*Sports Engineering*, DOI 10.1007/s12283-025-00530-7) no se pudo leer (acceso denegado; no se esquivó) [NV].

## Qué falta calibrar

- Los cortes (3 s, 1 m/s, 10 %, 5 %, 1 m/s²) con cortes provocados en el análisis de sesiones reales con RTK FIX continuo
  del PROTOTIPO (protocolo, apartado 6 quatervicies), comparando con la distancia RTK real.
- La frecuencia real de cortes en Laredo y en la pista.
- Decidir con el usuario si la distancia con relleno sustituye a la GNSS (hoy nunca se aplica).
- Llevarlo a la historia y a Android y Windows.
