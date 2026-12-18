# Motor nocturno 18/12/2026 — Perfil aceleración–velocidad in situ (PA1) y su tendencia propia (PA2)

**Motor:** 2.0.0-dev66 · **KB-1:** 1.54.0 · **perfil_aceleracion:** 1.0.0 · **training:** 1.25.0
**Estado:** IMPLEMENTADO (PARCIAL), INFO sin calibrar · probado en local con datos sintéticos · NO VERIFICADO con caballos reales.

## Por qué esta pieza
Los puntos a)–g) de la cola de la noche están hechos o PARCIALES a la espera de datos de campo del PROTOTIPO; VC1–VC4
espera la decisión del usuario y el modelo óseo B sigue sin paso de integración publicado. El motor ya mide la
aceleración longitudinal de la trayectoria GNSS (filtro Kalman + RTS, con su σ) pero solo da picos y eventos sostenidos.
La capacidad de aceleración (salidas, cambios de ritmo) es una cualidad que el entrenador de PSI y árabes de llano
trabaja y que hoy no se resume por sesión ni se sigue en el tiempo. Con los datos que ya graba la espalda RTK del
PROTOTIPO se puede describir sin una prueba específica.

## Qué se implementó
### PA1 — bloque `perfil_aceleracion` del análisis (`src/gnss/accel_profile.cpp`)
1. Puntos: épocas utilizables con v ≥ 3 m/s [I-raza], a > 0, σ_a ≤ 0,5 m/s² [I], a ≤ 15 m/s² [I].
2. Envolvente: bandas de 0,5 m/s [I]; en cada banda las 2 mayores aceleraciones [I-raza] separadas ≥ 0,5 s [I].
3. Modelo lineal: a = A0 + b·v (mínimos cuadrados); se quitan |residuo| > 1,96·DE y se reajusta [I-raza];
   S0 = −A0/b (extrapolada).
4. Modelo de potencia: p = a·v (W/kg de caballo + jinete, sin aire ni pendiente); p_envolvente = mediana de los 3
   mayores a·v con v ≥ 5 m/s [I-raza]; meseta de cabeceo = máxima a con v < 5 m/s.
5. Válido con ≥ 6 bandas [I], rango ≥ 4 m/s [I] y b < 0; avisos si R² < 0,5 [I] o S0 > 25 % sobre la v máxima.

Ejemplo (prueba `pa1_reference_linear_envelope`): envolvente a = 6 − 0,4·v entre 3,25 y 11,75 m/s → A0 = 6 m/s²,
b = −0,4 s⁻¹, S0 = 15 m/s, R² = 1; p_envolvente = 6·7,25 − 0,4·7,25² = 22,475 W/kg; meseta 4,7 m/s².

### PA2 — `estado.perfil_aceleracion` de la historia (`src/training/accel_trend.cpp`)
Última sesión con perfil válido frente a la mediana de ≥ 3 comparables (misma superficie y franja, v máxima observada a
±15 % [I], 90 d [I], hasta 10). Cambio de p y de A0 en %; CMD95 = 1,96·√2·TE (Hopkins 2000 [E]) con TE por defecto 6 % [I]
no propio. Estados SIN_DATOS | SIN_LINEA_BASE | DENTRO_DEL_RUIDO | MAYOR | MENOR. Ejemplo (prueba
`pa2_reference_by_hand`): base 20, 21, 19 W/kg (mediana 20), última 18,5 → −7,5 %, dentro de la CMD95 de 16,6 %; con TE
2 % (CMD95 5,5 %) → MENOR.

## Evidencia (parafraseada)
- **Williams et al. 2009** [I-raza, ponis de polo montados]: con GPS e inerciales en 5 ponis, la aceleración máxima a baja
  velocidad ronda 6 m/s² y la limita el cabeceo; por encima de ≈ 5 m/s los máximos son compatibles con una potencia
  constante; potencia específica ≈ 30 W/kg de masa del caballo (85 W/kg de músculo); frenada ≈ −23 W/kg de caballo +
  jinete. Texto completo en PMC. Fundamenta usar a·v como métrica principal y separar la banda < 5 m/s.
- **Morin et al. 2021** [I-raza, futbolistas]: perfil aceleración–velocidad in situ con GPS; método leído en la
  descripción de Alonso-Callejo 2022 (3 m/s, bandas de 0,2 m/s, 2 puntos por banda, IC 95 %, A0, S0 y pendiente). Las
  cifras de fiabilidad del original no se leyeron [NV].
- **Alonso-Callejo et al. 2022** [I-raza, futbolistas]: aplicación del método con GPS de 18 Hz; texto completo en PMC.
- **Hopkins 2000** [E] (ya en la base): CMD95 = 1,96·√2·TE.
- Perfil A–V publicado en PSI o árabes y TE entre días: no encontrados [NV].

| Fuente | Etiqueta | Uso | DOI / URL |
|---|---|---|---|
| Williams SB, Tan H, Usherwood JR, Wilson AM 2009, Biol Lett 5:610–613 | I-raza | límite de cabeceo y de potencia, v_potencia 5 m/s, ≈ 30 W/kg de contexto | 10.1098/rsbl.2009.0360 · https://pmc.ncbi.nlm.nih.gov/articles/PMC2781967 |
| Morin JB et al. 2021, J Biomech 123:110524 | I-raza (método por fuente secundaria) | perfil lineal, 2 puntos por banda, IC 95 % | 10.1016/j.jbiomech.2021.110524 |
| Alonso-Callejo A et al. 2022, Sci Rep 12:19266 | I-raza | descripción paso a paso del método | 10.1038/s41598-022-23790-w · https://pmc.ncbi.nlm.nih.gov/articles/PMC9649751 |
| Hopkins 2000 | E | CMD95 | (en la base) |

## Qué falta calibrar (PROTOTIPO, `docs/PROTOCOLO_PRUEBAS_CAMPO_PROTOTIPO.md`)
- Sesiones con 2–3 arrancadas a fondo (desde paso o salida de cajón) en arena y en hierba, repetidas en ≤ 7 días
  (bloque RB1) para el TE propio de p_envolvente y A0; sustituir el 6 % por defecto.
- Comparar la aceleración GNSS suavizada con la de la cincha en los arranques (los picos reales son mayores).
- Banda de 0,5 m/s, 2 puntos por banda, 6 bandas y 4 m/s de rango con sesiones reales; ±15 % de v máxima para comparar.
- Masa del caballo + jinete (ficha de campo) para dar W/kg del caballo como Williams 2009.
- Apps: iPad, Android y Windows no muestran todavía el bloque.

Nunca cambia el estado del caballo; no es una predicción de lesiones.
