# Motor nocturno 05/12/2026: índice tendinoso heurístico por bandas y orden TA1/TA2

**Base:** AVO_KB_1 1.40.0 → **1.41.0** · **Motor:** 2.0.0-dev49 → **2.0.0-dev50** · **TRAINING:** 1.13.0 → **1.14.0** ·
**Rama:** `claude/motor-noche-2026-12-05` (desde `develop/avo-performance-horse`; no había PR de motor abiertos).

Etiquetas: **[E]** leído en la fuente primaria (texto completo); **[E-r]** leído solo en el resumen; **[I]** inferencia o
diseño propio; **[I-raza]** dato de otra raza aplicado por analogía; **[NV]** sin verificar. Cifras parafraseadas.

## 1. Qué se implementó y por qué

- **Elección:** los puntos a)–f) de la lista nocturna están hechos o PARCIALES a la espera de datos de campo, y VC1–VC4
  esperan la aprobación del usuario (cambian severidades). El índice tendinoso llevaba **PENDIENTE** desde el 19/11 y es
  el único resumen de riesgo del tendón que falta junto a la fatiga ósea; en árabes de llano el tendón es el problema
  principal. TA1/TA2 (orden de presentación tendón/hueso por raza) es pequeño y va con él.
- **Decisión de diseño:** bandas por **recuento** de componentes, sin pesos. No hay curva S-N ni exponente de daño del
  tendón equino (Thorpe 2014 [E]) y las OR de los estudios no se pueden sumar (poblaciones, desenlaces y modelos
  distintos). Cada componente sale PRESENTE / AUSENTE / SIN_DATO y la banda máxima posible dice qué falta anotar.
- **Sin campos nuevos en la ficha:** el antecedente y las ecografías entran por opción de la historia; el going y la
  nota del suelo ya están en la ficha de campo (GO1, PL2).

## 2. Fórmulas y parámetros

    componente ∈ {EDAD, REENTRADA, ANTECEDENTE_TFDS, SUELO_FIRME, VERANO, ECOGRAFIA_CSA, FATIGA_SESION}
    presentes = #PRESENTE ; evaluables = #PRESENTE + #AUSENTE
    banda = SIN_DATOS_SUFICIENTES si evaluables < 3; BAJA si presentes = 0; MODERADA si 1–2; ALTA si ≥ 3   [I]
    fracción firme = rápidos(30 d) en FIRME/BUENO_FIRME o nota DURO / rápidos(30 d) con going o nota     (≥ 0,5) [I]
    subida CSA = 100·(CSA_última / CSA_base − 1), misma extremidad, base a 28–90 d (la más cercana a 60 d),
                 última ≤ 60 d; PRESENTE con ≥ 10 %                                              [E-r, I-raza] / [I]

| Parámetro | Valor | Etiqueta | Base |
|---|---|---|---|
| Edad PSI | ≥ 3 años | [E-r] dirección / [I] corte | Perkins 2005: IRR 6,76 (4 años) y 15,26 (≥ 5) frente a 2 años |
| Edad árabe | ≥ 3; 3–4 = grupo con más casos | [E-r] / [I] | Çalışkan 2020a, Pap 2026 (ya en la base) |
| Reentrada | A6, A6B o A6C activas | [E] | Choi & Parkin 2025: OR 3,098 (1,737–5,526) |
| Antecedente del TFDS | opción | [E-r] | Reardon 2012 (vallas) |
| Suelo firme | ≥ 50 % de los rápidos de 30 d | [E-r] / [I] | Reardon 2012 y 2013 |
| Verano | jun–sep | [E-r] / meses [I] | Reardon 2012 y 2013 («verano», sin meses [NV]) |
| Subida de CSA | ≥ 10 % en 28–90 d | [E-r, I-raza] / [I] | Beaumont 2025 (trotones) |
| Fatiga en la sesión | velocidad final bajo su par o A7/A8 | [I] no validado | Butcher 2007, Thorpe 2014 (plausible) |
| TA1/TA2 | árabe: tendón primero; PSI: hueso primero | [E] / [I] | Yıldırım & Karaarslan 2025 |

## 3. Auditoría de fuentes de esta noche (subagente, 05/12)

| Fuente | Qué se comprobó | Resultado | Etiqueta |
|---|---|---|---|
| Perkins, Reid & Morris 2005, *NZ Vet J* 53(3):184–192, doi [10.1080/00480169.2005.36503](https://doi.org/10.1080/00480169.2005.36503) | 51 TFDS en 1.571 PSI; IRR 6,76 y 15,26; sin asociación con la distancia de 30 d | confirmado | [E-r] |
| Reardon et al., *Vet J* 195(3):325–330, doi [10.1016/j.tvjl.2012.06.033](https://doi.org/10.1016/j.tvjl.2012.06.033) | obstáculos: 648 casos en 102.894 salidas; suelo más firme, más edad, verano; menos con más salidas recientes | confirmado; **año 2013** (online 2012) | [E-r] |
| Reardon et al. 2012, *EVJ* 44(5):564–569, doi [10.1111/j.2042-3306.2012.00552.x](https://doi.org/10.1111/j.2042-3306.2012.00552.x) | vallas: 1.031 casos y 168.637 controles; suelo firme, edad en la primera carrera, lesión previa del TFDS, verano | confirmado; sin meses ni OR | [E-r] / [NV] |
| Beaumont et al. 2025, *AJVR* 86(8), doi [10.2460/ajvr.24.09.0249](https://doi.org/10.2460/ajvr.24.09.0249) | +6,8 % (sanos) y +13 % (antes de lesionarse) a los 2 meses; recomendación ≥ 10 % | confirmado por resumen; el corte ≥ 9,84 % (S 100 %, E 77,8 %) solo en un boletín secundario | [E-r] / [NV] |
| Yıldırım & Karaarslan 2025, *TJVR* 9(1):33–40, doi [10.47748/tjvr.1563380](https://doi.org/10.47748/tjvr.1563380) | árabes: tendón 137/216 (63,7 %); PSI: fractura 206/337 (61,5 %) | confirmado (PDF en DergiPark); la tabla 1 cuenta 208 y 43 fracturas | [E] |
| Choi & Parkin 2025, *EVJ*, doi [10.1111/evj.14493](https://doi.org/10.1111/evj.14493), PMC12699112 | 1–2 periodos ≥ 90 d sin rápido en 365 d: OR 3,098 (1,737–5,526) | confirmado | [E] |

Las lecturas se hicieron con WebSearch/WebFetch (el proxy de la sesión no deja abrir Europe PMC ni el DOI de Beaumont);
nada de sitios no autorizados.

## 4. Pruebas

`tests/test_tendon.cpp` (5 casos): bandas por recuento; PSI de 4 años en diciembre con datos mínimos (MODERADA, máxima
ALTA, TA2, mismo nivel con el índice desactivado); árabe de 3 años con los 7 componentes (6 presentes → ALTA, CSA
+12,5 %, fracción firme 2/3, TA1 y JSON); ecografías (+9 % AUSENTE, dos extremidades → la mayor, base más cercana a
60 d, última > 60 d, pareja fuera de 28–90 d, medidas futuras); sin datos, nota DURO, hemisferio sur por opción y
errores de opción. ASan/UBSan y Release: 202 casos, 0 fallos. **Probado en local; NO VERIFICADO con caballos reales.**

## 5. Qué falta calibrar

- Bandas y cortes (50 % de suelo firme, 10 % de CSA, 14 d de fatiga, 3 presentes = ALTA) con incidencias propias de la
  cuadra registradas durante al menos una temporada (protocolo de campo § 6 duodecies).
- OR del suelo firme, del antecedente y meses del verano de Reardon (texto completo) [NV]; OR de árabes [NV].
- Corte de Beaumont en texto completo; datos de CSA en PSI y árabes.
- Ficha del antecedente y de las ecografías en las apps (hoy solo por opción).
