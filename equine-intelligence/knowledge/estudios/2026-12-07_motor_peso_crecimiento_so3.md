# Motor nocturno 07/12/2026 — SO3: peso del potro frente a su tendencia propia de crecimiento

**Base:** AVO_KB_1 1.42.0 → **1.43.0** · **Motor:** 2.0.0-dev51 → **2.0.0-dev52** · **TRAINING:** 1.15.0 → **1.16.0** ·
**Rama:** `claude/motor-noche-2026-12-07` (desde `develop/avo-performance-horse`; no había PR de motor abiertos).

Etiquetas: **[E]** leído en la fuente primaria (texto completo); **[E-r]** leído solo en el resumen; **[I]** inferencia o
diseño propio; **[I-raza]** dato de otra raza aplicado por analogía; **[NV]** sin verificar. Cifras parafraseadas.

## 1. Qué se implementó y por qué

- **Elección:** los puntos a)–f) de la lista nocturna están hechos o PARCIALES a la espera de datos de campo; VC1–VC4
  siguen esperando la aprobación del usuario porque cambian severidades de A1/A2. De SO1–SO3 faltaba **SO3** (estudio
  20/11 19:08): en potros de 2 años el corte de peso no puede ser plano porque el caballo crece. Usa datos que ya
  existen (pesajes de la ficha de campo y de la opción `pesajes`, edad del planificador) y completa la señal de peso de
  SO1 para los potros, que son los que más se pesan y más cambian.
- **Qué hace:** en `estado.peso.crecimiento`, el último pesaje válido (PE1, PE3) se compara con la recta propia del potro
  y, si el desvío persiste ≥ 3 mañanas, sale una marca SO3 (AVISO si baja, INFO si sube). Una bajada frente a la
  tendencia cuenta como señal de peso de SO1 (`estado.persistencia.so1.peso`).
- **Sin calibrar:** nunca cambia el estado del caballo; no es un diagnóstico.

## 2. Fórmulas y parámetros

    aplica si edad de carreras ≤ 2 (fecha_nacimiento con el convenio del 1 de enero, o edad_anos)
    L = día del último pesaje válido; ajuste = pesajes válidos con día ∈ [L − 7 − 56 + 1, L − 7]
    b = (n·Σxy − Σx·Σy) / (n·Σx² − (Σx)²), a = (Σy − b·Σx)/n, x = día − (L − 7)
    si b < 0: b = 0, a = media(y)   (a un potro no se le «espera» perder peso)
    esperado(d) = a + b·(d − (L − 7)); desvío_tendencia(d) = 100·(kg(d) − esperado(d)) / esperado(d)
    persistencia: racha de pesajes válidos posteriores al ajuste, ≤ 3 d entre ellos, con el mismo signo y |desvío| ≥ 2 %
    racha ≥ 3 → grado AVISO (ALTO si las tres ≥ 4 %); BAJA → marca AVISO y señal de SO1; SUBE → marca INFO

| Parámetro (`peso_corporal`) | Defecto | Etiqueta | Base |
|---|---|---|---|
| `crecimiento_edad_max_anos` | 2 | E / I | los potros siguen creciendo en el entrenamiento (Wijnberg 2008 [I-raza], Tozaki 2017); el corte es diseño |
| `crecimiento_dias_ajuste` | 56 | I | 8 semanas: cubre un cambio de estación sin mezclar un año entero |
| `crecimiento_dias_hueco` | 7 | I | igual que la ventana de PE2: lo reciente no arrastra la recta |
| `crecimiento_min_pesajes` | 6 | I | — |
| `crecimiento_min_dias` | 21 | I | — |
| `crecimiento_max_extrapolacion_dias` | 21 | I | — |
| cortes 2 % / 4 % y 3 mañanas | los de PE2 | I | sin base publicada (estudio 20/11 19:08) |

**Ejemplo numérico (en `tests/test_growth_weight.cpp`).** 400 kg el día 0 y +0,5 kg/d hasta el día 41; 412 / 412,5 /
413 kg los días 42–44. Ajuste: días 0–37, b = 0,5 kg/d (3,5 kg/semana), a = 418,5 kg. Esperado 421 / 421,5 / 422 kg →
−2,14 / −2,14 / −2,13 % → **AVISO** BAJA. PE2: mediana de los días 37–43 = 419 kg → 413 kg = −1,43 % → NORMAL.

**Límite conocido:** con el hueco de 7 d, un frenazo puro del crecimiento solo se separa ≈ 7·b de la tendencia
(≈ 0,8 % a 0,5 kg/d): SO3 detecta pérdidas, no estancamientos. Para eso hace falta un esperado poblacional por estación.

## 3. Cifras, fuentes y etiquetas

| Cifra | Fuente | Etiqueta |
|---|---|---|
| Los caballos jóvenes de Utrecht ganaron peso durante el estudio (392 → 427 kg) en los dos grupos | Wijnberg et al. 2008, J Appl Physiol 105:1746, doi [10.1152/japplphysiol.01272.2007](https://doi.org/10.1152/japplphysiol.01272.2007) (ya en KB-1) | [E, I-raza trotón] |
| Crecimiento de PSI japoneses de 0 a ≈ 1.100 días: se frena en invierno y repunta en primavera (periodos compensatorios hacia ≈ 432 y ≈ 797 días); 271 machos y 237 hembras, Hidaka 1999–2009 | Onoda et al. 2013, J Equine Sci 24:63, doi [10.1294/jes.24.63](https://doi.org/10.1294/jes.24.63), [PMC4013990](https://pmc.ncbi.nlm.nih.gov/articles/PMC4013990) | [E] |
| Peso en la última carrera JRA: 2 años 468,8 ± 26,1 kg (n 535), 3 años 473,9 ± 28,0 (n 851), 4 años 478,8 ± 27,6 (n 734) | Tozaki et al. 2017, J Equine Sci 28:127, doi [10.1294/jes.28.127](https://doi.org/10.1294/jes.28.127), [PMC5735309](https://pmc.ncbi.nlm.nih.gov/articles/PMC5735309) | [E] |
| ≈ 5 kg/año entre edades (datos transversales, no seguimiento) | cálculo propio sobre Tozaki 2017 | [I] |
| ≈ 30 kg de ganancia en la vida deportiva, sobre todo hasta los 5 años; machos más pesados en otoño–invierno y más ligeros en verano | Takahashi & Takahashi 2017, BMC Vet Res 13:257, doi [10.1186/s12917-017-1184-3](https://doi.org/10.1186/s12917-017-1184-3) (registro AGRIS; el editor no se abrió desde la nube) | [E-r] |
| Amplitud estacional en kg y ganancia semanal de potros de 2 años en entrenamiento | — | [NV] |
| Ventana de 56 d, hueco de 7 d, mínimos, extrapolación, recorte de la pendiente negativa, cortes | diseño propio | [I] |

Árabes: no se encontró una curva de crecimiento de árabes de carreras de 2–3 años en entrenamiento; SO3 usa la tendencia
propia y vale igual para ambas razas. El corte de edad 2 es el de PSI; en árabes (que empiezan más tarde) puede subirse
por opción a 3 [I].

## 4. Lo que falta calibrar

- Ganancia semanal propia por estación de ≥ 10 potros-temporada del PROTOTIPO (protocolo § 6 quaterdecies) y error
  típico de la báscula.
- Si el 2 % frente a la tendencia es ruido o señal en potros; si 56 d y 7 d son las ventanas adecuadas.
- Leer Takahashi 2017 en el editor (amplitud estacional) y buscar ganancias de PSI y árabes de 2 años en entrenamiento
  (cola de investigación).
- SO2 (lactato) sigue sin implementar: el PROTOTIPO no lo mide.

## 5. Apps

- **iPad, Android y Windows:** falta mostrar `estado.peso.crecimiento` en la tarjeta «Peso del caballo» (esperado,
  desvío frente a la tendencia y pendiente en kg/semana) y la línea de tendencia en la gráfica de la serie
  (`tendencia_kg`). Los campos nuevos no rompen el parseo actual (claves añadidas).

**Probado en local (ASan/UBSan y Release); NO VERIFICADO con caballos reales.** No es un diagnóstico.
