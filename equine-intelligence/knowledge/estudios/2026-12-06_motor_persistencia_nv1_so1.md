# Motor nocturno 06/12/2026 — Persistencia NV1 de A7/A8 y SO1 con la señal de comportamiento

**Motor 2.0.0-dev51 · KB-1 1.42.0 · TRAINING 1.15.0 · domingo (incluye auditoría de fuentes)**

## Qué se implementó

1. **NV1 (`PERSISTENCIA_NV1`, IMPLEMENTADO sin calibrar).** A7 (zancada a la velocidad de referencia) y A8 (últimos
   600 m del trabajo rápido) solo suben el estado a VIGILAR cuando la caída se repite en las **3 últimas sesiones
   comparables seguidas**. Si no, salen INFO con la racha en el texto. Bloque nuevo `estado.persistencia` con la línea
   base, el umbral, las sesiones bajo el umbral, la racha y cuántas faltan para la persistencia.
2. **SO1 con la tercera señal (PARCIAL).** Se cuentan las señales coincidentes de sobrecarga: A9 activa, bajada de peso
   persistente (PE2) y comportamiento anotado por el entrenador (≥ 2 sesiones CANSADO / RARO / MAL / IRRITABLE /
   NO_COMPLETA en 14 días). Con ≥ 2 señales: AVISO informativo. Nunca cambia el estado.

## Fórmulas

- Serie `x` de la métrica en las sesiones comparables (criterios de A7/A8: superficie, franja, going, pendiente, peso
  del jinete ±3 kg, mismo jinete si hay suficientes).
- `B` = mediana de las ≤ 12 comparables anteriores a las N últimas (≥ 5); `U = B − δ`, δ = 0,10 m (A7) o 0,20 m/s (A8).
- `bajo_umbral` = #{últimas N con x ≤ U}; `racha` = nº de seguidas con x ≤ U desde la última; `persistente` ⇔ racha ≥ N.
- Ejemplo: 10 comparables 6,37–6,43 m → B 6,405, U 6,305; 6,40 / 6,22 / 6,22 → racha 2 → A7 INFO; una más a 6,22 →
  racha 3 → VIGILAR.

## Cifras, fuentes y etiquetas

| Cifra | Fuente | Etiqueta |
|---|---|---|
| 42.623 carreras de 15.755 caballos; 53 fracturas, 89 % en el grupo «rojo» (3–5) | Hall et al. 2026, JAVMA, doi [10.2460/javma.25.08.0556](https://doi.org/10.2460/javma.25.08.0556) (reseña MadBarn) | [E-r] |
| VPP de una sola carrera 0,09 (condílea) y 0,08 (sesamoidea) | ídem | [E-r] |
| Media > 3,0 en 3 salidas seguidas: VPP 0,74, OR 133 (IC 23,5–753) | ídem | [E-r] |
| N = 3 sesiones comparables de trabajo (traslado desde carreras) | diseño propio | [I] |
| δ = 0,10 m de zancada (unidad del HR 1,11) | Wong et al. 2023, EVJ, doi [10.1111/evj.13581](https://doi.org/10.1111/evj.13581) | [E] unidad / [I] corte |
| Conducta distinta de los controles; peso menor desde la semana 28; ingesta sin cambio | Tyler-McGowan et al. 1999, EVJ Suppl 30, [PubMed 10659331](https://pubmed.ncbi.nlm.nih.gov/10659331/) | [E-r, I-raza trotón] |
| Ningún marcador aislado; los cambios de conducta, signo precoz constante | McGowan & Whitworth 2008, Comp Exerc Physiol 5:57, doi [10.1017/S1478061508979202](https://doi.org/10.1017/S1478061508979202) | [E-r] |
| Irritabilidad e incapacidad de completar el trabajo sin caída del rendimiento | Bruin et al. 1994, J Appl Physiol 76:1908, doi [10.1152/jappl.1994.76.5.1908](https://doi.org/10.1152/jappl.1994.76.5.1908) | [E-ag, I-raza] |
| Irritabilidad y resistencia al ejercicio como signo precoz; los caballos intensificados no completan la prueba (15,8 ± 2,1 frente a 19,2 ± 1,6 min) | de Graaf-Roelfsema et al. 2009, [PMC4062293](https://pmc.ncbi.nlm.nih.gov/articles/PMC4062293) | [E, I-raza trotón] |
| 14 días y ≥ 2 anotaciones | diseño propio | [I] |

## Auditoría dominical (fuentes de reglas ya implementadas)

| Fuente | Acceso | Resultado |
|---|---|---|
| Hall 2026 (NV1) | AGREGADOR (editor y PubMed no abiertos desde la nube) | Cifras confirmadas en la reseña; 53 fracturas frente a 23 + 31 caballos sin resolver; no confundir con Mc Sweeney 2025 (doi 10.2460/javma.25.04.0268, escala 1–6, 74 lesiones mortales) |
| Schrurs 2024 (A8) | TEXTO_COMPLETO (PMC11083884) | Predice la velocidad **en los últimos 600 m** (p < 0,008), no la velocidad al paso por los 600 m (p 0,94); A8 ya usa los últimos 600 m: sin cambio |
| Tyler-McGowan 1999 (SO1, PE) | RESUMEN | Conducta distinta y peso menor desde la semana 28; ingesta sin cambio; magnitud [NV] |
| Hamlin 2002 (SO1, A9) | AGREGADOR | −4,0 % en los últimos 1.200 m y −6,9 % de velocidad pico; ni % de V200 ni de peso en el resumen ([NV]) |
| McGowan & Whitworth 2008 (SO1) | RESUMEN | Confirmado; añade conducta como signo precoz |
| Tyler 1996 (SO1, contexto) | AGREGADOR | VO2max 151 igual en control y sobrecarga; bajan VCO2 máx. (147 frente a 159) y RER (1,04 frente a 1,11) |
| Espil 2026 (P7) | AGREGADOR | Sin OR ni IC en el resumen; sigue igual |

Ninguna corrección afecta a un umbral del motor.

## Lo que falta calibrar

- N = 3 con ≥ 20 caballos-temporada del PROTOTIPO (protocolo § 6 terdecies): cuántas alertas INFO se convierten en
  persistentes y qué encontró el veterinario.
- Ventana de 14 d y mínimo de 2 anotaciones de conducta; una escala de conducta estructurada.
- SO2 (lactato, no lo mide el PROTOTIPO) y SO3 (A10) siguen sin implementar.
- Leer Hall 2026 en el editor o PubMed (cola de investigación).

**Probado en local (ASan/UBSan y Release) y en CI; NO VERIFICADO con caballos reales.** No es un diagnóstico ni una
predicción de lesiones.
