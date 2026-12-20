# Motor nocturno 20/12/2026 — Fatiga ósea con la zancada medida por la cincha (ZF1–ZF2) y auditoría dominical

**Motor 2.0.0-dev68 · KB-1 1.56.0 · training 1.27.0.** Probado con datos sintéticos (local, ASan/UBSan, y CI). **NO
VERIFICADO con caballos reales.** El índice óseo es un índice relativo de carga: nunca una predicción de lesiones.

## 1. Qué se implementó y por qué
El índice de fatiga ósea (SBFL, Morrice-West 2022) cuenta los ciclos de carga con la frecuencia de zancada del modelo de
Witte 2006, f(v) = 1,7052 + 0,0305·v + 0,0004·v². La base tenía anotado como pendiente «sustituir por la duración de
zancada medida por la cincha». La cincha del PROTOTIPO (XIAO ESP32-C6 + BNO085) ya detecta cada zancada de galope
(STRIDE_V2) y la espalda da la velocidad RTK. Esta noche se calcula, **en sombra**, el índice con esas zancadas:

- **ZF1 (sesión).** En las zancadas medidas con v en el rango validado del hueso (≥ 12,57 m/s):
  razón de ciclos = n medidas / Σ f(v)·duración; razón de daño = Σ 1/Nf / Σ f·dur·1/Nf; cobertura = tiempo cubierto /
  tiempo validado; %SBFL con zancada medida = 100·(SBFL − D_mod + D_med). Válida con ≥ 20 zancadas y cobertura ≥ 0,30 [I].
- **ZF2 (historia).** Factor propio = mediana de la razón de ciclos de ≤ 10 sesiones válidas en 120 d (≥ 3) [I];
  DISPERSO si la DE entre sesiones > 6 puntos [I]; fatiga ósea de 7 d con zancada propia = Σ7d × factor.

Ejemplo a mano: 60 s a 15 m/s (f_modelo 2,2527 Hz) y 100 zancadas medidas a 2,4 Hz → razón 1,0654 (+6,5 %,
MAS_CICLOS), índice con zancada medida +4,54 % sobre el oficial.

Por qué esta pieza: usa datos que el PROTOTIPO ya graba (cincha + RTK); el hueso es la métrica de carga central del
planificador, y el modelo de frecuencia viene de solo 9 PSI. Además, al revisar la fuente salió que los coeficientes
impresos dan 2,339 Hz a 17 m/s frente a los 2,41 Hz del texto de Witte (≈ 3 % menos ciclos a ritmo de carrera).

## 2. Cifras y fuentes
| Cifra | Uso | Fuente | Acceso | Etiqueta |
|---|---|---|---|---|
| f(v) = 1,7052 + 0,0305·v + 0,0004·v²; 2,02 Hz a 9 m/s y 2,41 Hz a 17 m/s en el texto; 9 PSI | modelo del índice oficial | Witte, Hirst & Wilson 2006, J Exp Biol 209:4389 (https://cob.silverchair.com/jeb/article-pdf/209/21/4389/1541743/4389.pdf) | texto completo | [E] |
| duración de zancada 0,43 ± 0,02 s a 16,63 m/s; DE del caballo 0,012 s (tabla 3), ICC 0,655 ⇒ ≈ 2,8 % | aviso 5 % ≈ 2 DE | Morrice-West et al. 2020, Equine Vet J, doi 10.1111/evj.13370 (manuscrito aceptado, minerva-access) | texto completo | [E], cálculo [I] |
| 2,34 → 2,21 Hz (≈ −5,6 %) al final de 2400 m con v 17,3 → 16,0 m/s | dispersión máxima 6 % | Takahashi, Takahashi, Mukai & Ohmura 2021, J Equine Vet Sci 101:103447, doi 10.1016/j.jevs.2021.103447 | resumen | [E-r] |
| sensor en la cruz frente a captura óptica: −0,002 Hz (IC95 −0,016 a 0,011), < 1 %, a canter 7–8 m/s | contexto del error de medida | Nankervis, Hodgins & Marlin 2008, Comp Exerc Physiol, doi 10.1017/S1478061508017027 | resumen | [E-r, I-raza] |
| 40 PSI de 2 años, IMU en el sacro: duración 0,46 ± 0,04 s, −11,8 ms por m/s; ICC ≈ 0,48 | contexto entre caballos | Parkes et al. 2019, Animals 9:466 (PMC6680649) | texto completo | [E] |
| 2,47 Hz a ≈ 16,5 m/s (RIC 2,38–2,55), +0,018 Hz por m/s; 12 PSI outriders, solo GNSS | contexto | Pfau et al. 2024, Sensors 24:2441, doi 10.3390/s24082441 | texto completo | [E] |
| validación de IMU en el tronco frente a vídeo a galope de carrera | — | no encontrada | — | [NV] |

Cortes de diseño [I]: 20 zancadas, cobertura 0,30, aviso 5 %, dispersión 6 %, ventana 120 d y 3–10 sesiones.

## 3. Auditoría dominical (7 fuentes de reglas implementadas)
| Fuente | Acceso conseguido | Resultado |
|---|---|---|
| TAKAHASHI_2017_PESO_ESTACIONAL (BMC Vet Res 13:257) | texto completo (PDF de PMC5563038) | confirmado 632.540 pesos; NUEVO: amplitud estacional 7 kg machos, 8 castrados, 6 hembras; meses corregidos (machos pico enero, castrados noviembre, hembras octubre); PE2 (2 %) no cambia |
| WILLIAMS_2017_EWMA | texto completo secundario (PMC6863659) | fórmula λ = 2/(N+1) confirmada; origen Hunter 1986; CG3 sin cambios |
| SOBCZYNSKA_2010 (Arch Tierz 53:639) | resumen del editor | 933,2 d PSI y ≈ 1.199 d árabes confirmados (primera temporada); n añadidos |
| MUKAI_2007_JES (J Equine Sci 18:153) | resumen J-STAGE | todas las cifras confirmadas (media ± EE, n 23, 1.200 m) |
| LUNGU_2026 (J Anim Sci 104:skag063) | resumen de agregador y de la ASAS | CORREGIDO: efecto acumulado con 48 h también en acondicionados; la excepción de 48 h de RT1 queda sin apoyo (el motor no la aplicaba) |
| HIRAGA_1995_PENDIENTE (J Equine Sci 6:55) | resumen J-STAGE | cualitativo confirmado; cifras [NV] |
| MORRICE_WEST_2025 (Vet J 314:106502) | solo agregador (resumen por IA) | HR y supervivencia anotados como [NV]; no se usan en el motor |

Ninguna corrección cambia un umbral del motor.

## 4. Qué falta calibrar
- Validar STRIDE_V2 con vídeo ≥ 120 fps en galope rápido (protocolo §6 septvicies).
- ≥ 6 sesiones rápidas por caballo para el factor propio; revisar los cortes [I].
- Decidir con el usuario si el factor propio corrige el índice oficial (hoy solo se informa).
- Mostrar `zancada_medida` y `estado.cadencia_osea` en iPad, Android y Windows.
