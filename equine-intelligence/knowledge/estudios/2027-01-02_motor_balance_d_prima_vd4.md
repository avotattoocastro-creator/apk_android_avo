# Motor nocturno 02/01/2027 — Balance de D′ dentro de la sesión (VD4)

**KB-1 1.69.0 · motor 2.0.0-dev82 · velocidad_duracion 1.1.0 · regla `BALANCE_D_PRIMA_VD4` (PARCIAL)**

## Qué se implementó
VD3 (01/01) medía cuánto se apretó cada sesión con la curva de velocidad media máxima (VD1), que no ve la
recuperación entre rápidos. Su `falta` pedía el balance de D′ con la serie de velocidad. VD4 lo calcula en el
**análisis** (`velocidad_duracion.balance_d_prima`) con la velocidad GNSS de la espalda RTK y con la CS y D′ propias del
caballo (las de `estado.velocidad_critica` de la historia), que la app pasa por opción.

## Fórmulas
Con v = Δd/Δt entre épocas utilizables consecutivas:
- v > CS: D′bal ← D′bal − (v − CS)·Δt.
- v ≤ CS: D′ − D′bal ← (D′ − D′bal)·exp(−(CS − v)·Δt/D′).

Es la forma diferencial de Skiba: la recuperación es proporcional a lo que queda por recuperar y a lo que la
velocidad queda por debajo de la CS. Se integra el paso de forma exacta (la exponencial), así que el resultado no
depende de la frecuencia del GNSS (prueba: 1 Hz y 0,5 Hz dan lo mismo). Los huecos > 2 s no cambian el balance y los
intervalos > 21 m/s se descartan.

Clase por D′ usada máx. = 100 − mínimo %: SUAVE < 25 % ≤ MODERADO < 60 % ≤ FUERTE < 90 % ≤ CERCA_DEL_MAXIMO (los
cortes de VD3 [I]); SUPERADO si el balance baja de 0.

Ejemplo: CS 14 m/s, D′ 300 m; 60 s a 10, 20 s a 17 y 60 s a 10 m/s → mínimo 240 m (80 %, SUAVE) en t = 80 s; final
300 − 60·e^(−0,8) = 273,04 m (91,0 %).

## Evidencia (parafraseada)
| Cifra o idea | Fuente | Etiqueta | Acceso |
|---|---|---|---|
| Se compararon tres modelos en carrera intermitente sobre suelo llano en 9 varones. El integral de Skiba 2012 subestimó el tiempo hasta el agotamiento: 848 ± 91 s frente a 968 ± 117 s reales (P = 0,001). El diferencial no difirió del real: 938 ± 84 s (P > 0,1). Los τ medidos fueron de 119 a 336 s según la intensidad de la recuperación | Vassallo 2019, Eur J Appl Physiol 120:219–230, doi:10.1007/s00421-019-04266-8, PMC6969867 | E-r, personas [I-especie] | texto completo (PMC) |
| El balance de D′ se puede llevar a velocidad y distancia. En 13 nadadores, D′ al final fue −10,8 ± 35,8 m y −2,6 ± 7,4 m. En las series 2:1 el tiempo hasta el agotamiento salió muy subestimado (261 frente a 653 s). El CV intraindividual de τD′ fue del 306 % | Raimundo 2022, Front Physiol 13:952818, doi:10.3389/fphys.2022.952818 | E-r, personas [I-especie] | texto completo (editor); ecuaciones exactas [NV] |
| Solo lo que va por encima de la CS gasta D′ y por debajo se recupera | Jones & Vanhatalo 2017 (PMC5371646, ya en la KB) | E-r | texto completo |
| Balance de W′ (origen del modelo) | tesis de Skiba, Exeter (ya en la KB) | E-r | resumen |
| Recuperación de D′ en caballos | — | NV | — |
| Tramo mínimo de 3 s y cortes de 25/60/90 % | diseño AVO | I | — |

No se leyó el artículo original de Skiba 2015 (Eur J Appl Physiol 115:703–713, doi:10.1007/s00421-014-3050-3): el
editor no cargó. Por eso la forma diferencial se cita a través de Vassallo 2019, que la escribe y la prueba.

## Decisiones
- El balance va en el análisis y no en la historia, porque necesita la serie de velocidad y no solo la curva. La CS y
  D′ entran por opción, como ya hacen la FC basal y la FC máxima propias del TRIMP.
- Es INFO sin calibrar: no cambia el estado del caballo ni el planificador, y nunca es una predicción de lesiones.
  SUPERADO indica que la CS/D′ aparentes se quedan cortas, no que el caballo esté agotado.
- No se usa el τ de Skiba 2012, que viene de ciclismo y está en vatios; la forma diferencial no necesita unidades.

## Qué falta calibrar
Protocolo §6 sexatricies: series de rápidos con recuperaciones cronometradas, ECG de la cincha y valoración del
jinete. Con eso se comprobará si el balance mínimo sigue a la FC de pico y a la valoración, se decidirán los cortes y se
verá si hace falta un τ propio. Pendiente en las apps: pasar la CS y D′ de la historia al analizar, y añadir la
tarjeta en iPad, Android y Windows. Pendiente en la historia: que VD3 use el balance mínimo de cada sesión.
NO VERIFICADO con caballos reales.
