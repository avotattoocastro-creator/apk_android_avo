# Motor nocturno 11/12/2026 — TC5 y PC4: coeficientes propios de temperatura y de peso del jinete

**Motor** 2.0.0-dev57 · **KB-1** 1.47.0 · **TRAINING** 1.20.0 · Rama `claude/motor-noche-2026-12-11`.
Estado: IMPLEMENTADO y probado con datos sintéticos (ASan/UBSan); **NO VERIFICADO** con caballos reales.

## Por qué esto esta noche

De la lista de prioridades a)–g) quedan sobre todo partes que esperan datos de campo, y VC1–VC4 cambia severidades y
espera la aprobación del usuario. En d) («efecto de la temperatura y del peso cargado en los comparables») faltaban
TC5 y PC4: los filtros TC2/TC3 y PC2 (motor dev41) ya separan sesiones, pero el entrenador no sabe **cuánto** le mueve el
calor la V200 a su caballo, ni si con otro jinete hace otros parciales. Se calcula con lo que ya graban los PROTOTIPOS
(ECG de la cincha 0.5.0, RTK de la espalda, IMU de la cincha y la ficha de campo con temperatura, humedad, jinete y su
peso).

## Qué se implementó

`src/training/own_coefficients.cpp` → `estado.coeficientes_propios` en la historia (opción `coeficientes_propios`).

- **Modelo por métrica:** y = a + b·x + c·t por mínimos cuadrados, con x la covariable y t el día (la forma cambia con el
  tiempo y la estación arrastra la temperatura). EE(b) = √(SSE/(n − 3)·[(X'X)⁻¹]₁₁), IC 95 % = b ± t₀,₉₇₅(gl)·EE (tabla de
  la t de Student; interpolada para los gl no enteros de Welch). «Efecto claro» si el IC no cruza 0. Aviso de confusión
  si |r(x, t)| ≥ 0,8.
- **TC5:** ln(V200) (mismo método de V200) → % por °C = 100·(eᵇ − 1), y la V200 de la última sesión llevada a 15 °C
  (solo como texto). FC media del canter llevada a la velocidad de referencia del grupo (mediana): FC + 6·(v_ref − v),
  la misma pendiente de CC1, solo con |v − v_ref| ≤ 10 %. Covariable: temperatura o, por opción, WBGT (medido o
  estimado con la aproximación del Bureau of Meteorology de TC1).
- **PC4:** v de los últimos 600 m (A8) y zancada a la velocidad de referencia 1 (A7) frente al peso del jinete con
  equipo; y diferencia de medias entre los dos jinetes con más sesiones (≥ 3 cada uno; el de la última sesión primero)
  con IC de Welch (gl de Welch–Satterthwaite).
- **Grupo:** superficie y franja de la última sesión con la métrica, más going y pendiente cuando las dos sesiones los
  tienen; 365 días.
- **Mínimos para estimar:** n ≥ 6, rango ≥ 8 °C (≥ 4 kg) y ≥ 3 sesiones en cada tercio extremo del rango. Si no:
  SIN_DATOS o RANGO_INSUFICIENTE con el motivo.
- **Nunca se aplica:** `aplicado: false`, `cambia_estado: false`; A7, A8 y A9 siguen igual. INFO sin calibrar.

## Ejemplo numérico (prueba `own_coef.history_by_hand_and_never_changes_level`)

Seis sesiones en arena a 5, 25, 7, 23, 9 y 21 °C. V200 = 11·e^(−0,008·(T − 15)) → b = −0,008 por °C = −0,797 % por °C;
la última (21 °C, 10,48 m/s) llevada a 15 °C da 11,00 m/s. FC del canter a 8 m/s = 150 + 0,8·(T − 15), con una sesión
a 8,4 m/s y 2,4 lpm más → +0,80 lpm por °C. Jinetes ANA (54, 55, 56 kg) y BEA (58, 59, 60 kg) con v600 = 16 − 0,05·(kg −
54) → −0,05 m/s por kg; ANA − BEA = 15,95 − 15,75 = 0,20 m/s, EE = √(2·0,0025/3) = 0,0408, gl 4, t 2,776 → IC
0,087–0,313 m/s.

Salida (resumida):

```json
"coeficientes_propios": {"reglas": ["TC5","PC4"], "estado": "ESTIMADO", "nivel": "INFO", "validado": false, "aplicado": false,
  "coeficientes": [{"regla": "TC5", "metrica": "V200", "covariable": "TEMPERATURA", "estado": "ESTIMADO", "n": 6,
    "pendiente": -0.008, "pendiente_pct": -0.797, "efecto_claro": true, "signo_esperado": "NEGATIVO", "signo_coherente": true,
    "ultima": {"id": "K5", "valor": 10.485, "covariable": 21, "v200_a_temperatura_ref": 11}}, …],
  "jinetes": [{"metrica": "V_ULTIMOS_600", "jinete_a": "ANA", "jinete_b": "BEA", "diferencia": 0.2, "ic95": [0.0867, 0.3133]}]}
```

## Evidencia (solo para el signo esperado; el valor sale de los datos del caballo)

| Cifra | Fuente | Etiqueta | Acceso |
|---|---|---|---|
| FC a 7 m/s 135 ± 1 frente a 123 ± 1 lpm, mismos 10 caballos en julio (calor) y septiembre (fresco), 3 pruebas en cada mes | Hargreaves, Kronfeld & Naylor 1999, *EVJ* 31:314, doi 10.1111/j.2042-3306.1999.tb03823.x | E-r | AGREGADOR (resumen releído hoy en madbarn.com) |
| FC de pico igual con WBGT 12,5 °C y 29,5 °C (213 ± 3 frente a 214 ± 4 lpm), 15 PSI en cinta | Ebisuda et al. 2023, *Front Vet Sci* 10:1230212, doi 10.3389/fvets.2023.1230212 | E | TEXTO COMPLETO (releído hoy) |
| Mejores tiempos con peso cargado / peso corporal ≈ 12–12,7 % | Lee & Park 2011, *Arch Zootec* 60:281 | E | TEXTO COMPLETO (estudio 28/11) |
| En carrera el peso está confundido con la calidad del caballo | Bugislaus et al. 2004, *Arch Tierz* 47:505 | E | TEXTO COMPLETO (estudio 28/11) |
| El jinete no cambia la zancada en galope fuerte | Schrurs et al. 2022, *PLoS ONE* 17:e0273310, doi 10.1371/journal.pone.0273310 | E | TEXTO COMPLETO (estudio 28/11) |
| Medidas repetidas por caballo para separar señal y ruido | Hopkins 2000, *Sports Med* 30:1, doi 10.2165/00007256-200030010-00001 | E | ver KB |
| Revisión de los jinetes: «un jinete más ligero corre más» es una suposición de la industria, sin efecto medido por kg | Ryan & Brodine 2021, *Open Access J Sports Med* 12:87, doi 10.2147/OAJSM.S235143 | E (revisión) | TEXTO COMPLETO (PMC8276820, leído hoy) |

Lo que **no** existe en lo leído: ningún coeficiente de V200 o de FC por °C, ni de velocidad por kg de jinete, en PSI ni
en árabes de carreras en llano [NV]. El diseño de Hargreaves (mismos caballos en dos estaciones) es justo el que imita
TC5 con la historia de cada caballo. Método, mínimos (6 sesiones, 8 °C, 4 kg, 3 por extremo, 15 °C de referencia,
|r| 0,8) y la idea de no aplicarlo: [I].

## Qué falta calibrar (`docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md` §6 octodecies)

- TC5: el mismo trabajo de referencia en ≥ 3 mañanas frescas y ≥ 3 con calor (≥ 8 °C de diferencia), alternadas en el
  tiempo para que la fecha no se confunda con la estación; validar la aproximación del WBGT con un medidor.
- PC4: el mismo caballo con dos jinetes alternando (≥ 3 sesiones cada uno) y, si se puede, lastre de 4–6 kg con el
  mismo jinete.
- Con varios caballos: modelo mixto (pendiente común con efecto aleatorio por caballo) en lugar de una recta por caballo.
- Decidir con el usuario si, una vez calibrado, el coeficiente corrige A9 (V200) o A7/A8.

## Qué falta en las apps

- iPad: tarjeta «Calor y jinete» en el historial (esta noche, si da tiempo; ver PR).
- Android y Windows: mostrar `estado.coeficientes_propios`.

Fuentes consultadas hoy: [Ebisuda 2023, Frontiers](https://www.frontiersin.org/journals/veterinary-science/articles/10.3389/fvets.2023.1230212/full) ·
[Hargreaves 1999, resumen en MadBarn](https://madbarn.com/research/ambient-temperature-and-relative-humidity-influenced-packed-cell-volume-total-plasma-protein-and-other-variables-in-horses-during-an-incremental-submaximal-field-exercise-test) ·
[Ryan & Brodine 2021, PMC](https://pmc.ncbi.nlm.nih.gov/articles/PMC8276820).
