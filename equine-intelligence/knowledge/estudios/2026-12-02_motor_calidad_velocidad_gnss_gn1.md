# Motor nocturno 02/12/2026: calidad de la velocidad GNSS (GN1)

**Base:** KB-1 1.37.0 → **1.38.0** · motor 2.0.0-dev46 → **2.0.0-dev47** · cardio 1.2.0 → 1.3.0 · trabajo_pista 1.0.0 →
1.1.0 · training 1.10.0 → 1.11.0 · calidad_velocidad 1.0.0 (nuevo) · rama `claude/motor-noche-2026-12-02` (desde
`develop/avo-performance-horse`; no había PR `claude/kb-*` ni `claude/motor-*` abiertos).

## Por qué GN1

- a)–f) de la lista de prioridades ya están implementados o PARCIALES a la espera de datos de campo (playa PL2–PL6,
  carga CG1–CG3, planificador, cinética de la FC, condiciones TC/PC/GO, peso PE1–PE3, velocidad final VF1–VF3, error
  típico RB1/TE2/MV1). VC1–VC4 cambian severidades de alertas existentes y esperan la aprobación del usuario.
- GN1 estaba propuesto desde el 20/11 y **afecta a casi todo lo que ya calcula el motor con la espalda RTK**: las mesetas
  de la V200 (A9, TE propio), el último 200 m (A8, VF3) y los comparables de la velocidad final. Usa solo datos que ya
  graba el PROTOTIPO (velocidad, rumbo y aceleración de la espalda Heltec + ZED-F9P), sin tocar ningún contrato binario.

## Qué se implementó

1. **Clasificación por época** (`src/gnss/speed_quality.cpp`): en movimiento (v ≥ 2 m/s), CURVA si \|κ\| ≥ 1/200 m y
   \|κ\| ≥ 2·σκ; ACELERACIÓN si \|a longitudinal\| ≥ 0,5 m/s²; baja confianza = cualquiera de las dos.
2. **Resumen de la sesión** (bloque `calidad_velocidad`): tiempos en movimiento, en curva, con aceleración alta y de baja
   confianza; lo mismo en el tramo rápido (v ≥ 70 % de la v máxima); geometría de cada parcial de 200 m por fracción de
   distancia en curva (RECTA < 20 %, CURVA ≥ 80 %, MIXTA entre ambos) y confianza (ALTA si < 20 % de baja confianza).
3. **V200** (cardio 1.3.0): cada meseta de la regresión FC–velocidad con ≥ 50 % de épocas de baja confianza se **marca**;
   solo se excluye con la opción `excluir_mesetas_v200` (por defecto `false`, para no cambiar la V200 hasta calibrar).
   También se marca si el cruce de 200 lpm (10 s) cae en baja confianza.
4. **Último 200 m** (trabajo_pista 1.1.0): geometría y confianza del último 200 m de cada trabajo; el resumen de la
   historia lo lleva en `velocidad_final.geometria_ultimos_200m`.
5. **VF2/VF3** (training 1.11.0): el par del último 200 m (FS_200_PCT y V_ULTIMOS_200M) solo usa trabajos con la misma
   geometría; los resúmenes anteriores sin geometría siguen contando. FS_600_PCT no cambia (600 m incluyen casi siempre
   curva). Opción `velocidad_final.misma_geometria_200m` (por defecto `true`).

Todo es **INFO sin calibrar**: no sube el estado del caballo, no es una predicción de lesiones.

## Fórmulas y ejemplo numérico

- κ = ω / v (1/m) de la espalda, σκ propagado de σv y σω (motor GNSS 2.0). Curva: \|κ\| ≥ 1/R_max ∧ \|κ\| ≥ k·σκ.
- Geometría de [t0, t1] = Σ d(épocas en curva) / Σ d(épocas), pesada por distancia (la última época se recorta a t1).
- Meseta marcada: (épocas de baja confianza en la ventana promediada de 15 s) / (épocas GNSS en la ventana) ≥ 0,5.

Ejemplo (tests/test_speed_quality.cpp): 200 m a 10 m/s, 100 m rectos y 100 m en curva de R = 100 m (κ = 0,01; σκ = 0,001)
→ fracción en curva 0,5 → MIXTA, REDUCIDA, radio mínimo 100 m. El tramo [0; 11,765 s] tiene 17,65 / 117,65 = 0,15 en curva
→ RECTA. Mesetas a 4, 8, 11 y 16 m/s con la de 11 m/s en curva: 4 puntos y 1 marcada; con la exclusión, 3 puntos.
VF3 con un trabajo anterior en CURVA y hoy en RECTA: par = mediana {15,30; 15,60; 15,15; 15,45} = 15,375 m/s (n = 4).

## Cifras y fuentes

No se hizo búsqueda nueva: la evidencia es la del estudio del 20/11 17:09 (`2026-11-20_1709_exactitud_gnss_mano_de_galope.md`),
leída entonces. El intento de releer Parkes 2020 en el editor quedó sin permiso de acceso en esta sesión desatendida y no
se esquivó.

| Dato usado | Valor | Fuente | Etiqueta | Uso en el motor |
|---|---|---|---|---|
| Recta = radio > 200 m | definición del estudio de curvas, 7 PSI, radios de 20 a > 120 m | Parkes, Pfau, Weller & Witte 2020, *PLoS One* 15:e0244105, doi [10.1371/journal.pone.0244105](https://doi.org/10.1371/journal.pone.0244105) | [E] (definición) / [I] (como umbral de confianza) | `radio_max_m` = 200 |
| GPS a 10 Hz infraestima la velocidad en curvas cerradas | cualitativo | Parkes, Weller, Pfau & Witte 2019, *Animals* 9:466, doi [10.3390/ani9070466](https://doi.org/10.3390/ani9070466) | [E] | justifica marcar la curva |
| GPS a 1 Hz inexacto en aceleraciones y frenadas rápidas (zancadas descartadas) | cualitativo, sin cifra | Witte, Hirst & Wilson 2006 (KB `WITTE_2006`) | [E] | justifica marcar la aceleración; 0,5 m/s² es [I] |
| Error de distancia 1,3–3,1 % en recta y 1,8–6,9 % con giros | humanos, GPS 1–5 Hz | Portas et al. 2010, *IJSPP* 5:448 | [I-raza] (otra especie) | orden de magnitud |
| Sesgo de −15 % de la velocidad por zancada en círculo | warmblood, GNSS ≈ 20 Hz + IMU | Guyard et al. 2023, *Sensors* 23:4196, doi [10.3390/s23094196](https://doi.org/10.3390/s23094196) | [I-raza] | orden de magnitud |
| Referencia de exactitud en carrera ±0,15 m/s | TurfTrax | Spence, Tan & Wilson 2008, *EVJ* 40:680, doi [10.2746/042516408X330338](https://doi.org/10.2746/042516408X330338) | [E-r] | objetivo de calibración |
| Exactitud de RTK a galope | — | — | [NV] | todos los cortes quedan sin calibrar |

Parámetros de diseño [I]: k = 2 (mismo criterio que el motor de curvas), 0,5 m/s², 2 m/s, 70 %, 20 %/80 % y 50 %.

## Lo que falta calibrar o implementar

- Fotocélulas cada 200 m en recta y curva con la espalda RTK (protocolo de campo §6 nonies) para fijar el radio y la
  aceleración de corte y decidir si las mesetas marcadas se excluyen por defecto.
- Longitud de zancada solo por tramos ≥ 100–200 m; velocidad solo-IMU como relleno de cortes; geometría en la línea base
  de A8 y en el TE propio del último 200 m (RB1); sentido de la pista como campo de comparables (ML1).
- Apps: mostrar `calidad_velocidad` (iPad, Android, Windows) y la geometría del último 200 m en la tarjeta «Velocidad final».

**Validación:** probado en local (ASan/UBSan) y en CI; **NO VERIFICADO** con caballos reales.
