# Motor nocturno 29/12/2026: respuesta propia a la carga, modelo forma–fatiga de Banister (FF1)

**Motor 2.0.0-dev78 · KB-1 1.65.0 · training 1.36.0** · Sesión nocturna, sin supervisión · Probado en local (ASan/UBSan
y Release); NO VERIFICADO con caballos reales.

## Por qué esta pieza
Lo que quedaba del orden de prioridad (a–h) ya está implementado y solo espera calibración con el PROTOTIPO. El motor ya
calcula la carga de cada sesión (TRIMP de CG1 con el ECG de la cincha, o la carga externa GNSS) y la V200 de cada
sesión, pero no relacionaba las dos cosas: la carga se describía (ACWR, monotonía, strain) sin decir cómo responde este
caballo. FF1 junta las dos series con el modelo impulso–respuesta clásico y da al entrenador una lectura propia del
caballo: «con esta carga, la V200 prevista para mañana es X; si afloja, la más alta llegaría dentro de N días». Sirve
para el afinamiento antes de una carrera y, sobre todo, para empezar a medir si las semanas de descarga funcionan.

## Qué se implementó
- `src/training/fitness_fatigue.cpp` → `estado.respuesta_carga` en la historia; opción `respuesta_carga`.
- Forma F(d) = Σ w_j·e^(−(d − día_j)/τ1) y fatiga G(d) = Σ w_j·e^(−(d − día_j)/τ2) con las sesiones de días
  anteriores; V200(d) = p0 + k1·F − k2·G.
- Carga: TRIMP de CG1 si ≥ 80 % de las sesiones lo tiene (relleno de las demás con la carga externa por la mediana
  propia TRIMP/externa) o carga externa por aires.
- τ fijas (42 y 7 d) y p0, k1, k2 por mínimos cuadrados lineales; ≥ 8 V200 en ≥ 28 d; AJUSTADO solo con k1 > 0, k2 > 0
  y |r(F, G)| ≤ 0,95.
- V200 prevista mañana, proyección sin carga de 21 días y día del pico (t* = τ1·τ2/(τ1 − τ2)·ln(k2·G·τ1/(k1·F·τ2))).
- INFO sin calibrar: no cambia el estado, la propuesta del planificador ni ninguna otra regla.

## Cifras y fuentes
| Cifra o idea | Valor | Fuente | Etiqueta |
|---|---|---|---|
| Ecuación del modelo (suma sobre i < n, dos exponenciales, ganancias k1 y k2) | — | Sports Med Open 2022, ec. 1 (doi 10.1186/s40798-022-00426-x), texto completo | I-especie |
| Límites: univariante, confusores ignorados, riesgo de sobreajuste | — | ídem | I-especie |
| Carga = duración × FC (base del TRIMP) y rendimiento como variable aleatoria | — | Scarf 2019, arXiv:1902.02061, texto completo | I-especie |
| τ de la forma ajustadas muy distintas entre ciclistas y métricas | ≈ 16–201 d | Scarf 2019 (tabla 2) | I-especie |
| El modelo discreto no sirve para optimizar el calendario | — | Scarf 2019 (conclusión) | I-especie |
| τ1 = 42 d y τ2 = 7 d por defecto | 42 / 7 d | valores docentes habituales (Clarke & Skiba 2013, doi 10.1152/advan.00078.2011, no leído) | I-especie, [NV] en esta lectura |
| TRIMP de Banister en caballos (solo como carga, no como modelo de rendimiento) | — | Munsters 2020 (ya en la base) | I-raza |
| Constantes del modelo en PSI, árabes o trotones | — | no encontradas (búsqueda 29/12) | NV |
| ≥ 8 V200, ≥ 28 d, r ≤ 0,95, 21 d, 80 % de TRIMP | — | diseño | I |

## Lo que falta calibrar (PROTOTIPO)
- ≥ 12 semanas por caballo con ECG de la cincha 0.5.0 en todas las salidas y una V200 de referencia cada 5–7 días, con
  al menos una descarga de 7–10 días (protocolo de campo §6 tertricies).
- τ1 y τ2 propias por rejilla con ≥ 20 V200 y validación dejando una fuera antes de dar por bueno el pico (hoy se muestra en el iPad como «sin calibrar»).
- Leer Clarke & Skiba 2013 en texto completo (cola de investigación) y seguir buscando un ajuste publicado en caballos.

## Apps
iPad: tarjeta «Respuesta a la carga» en la historia del caballo (modelo, V200 prevista mañana, «más alta si afloja» y
gráfica medida frente a modelo, con «sin calibrar»). Falta en Android y Windows.
