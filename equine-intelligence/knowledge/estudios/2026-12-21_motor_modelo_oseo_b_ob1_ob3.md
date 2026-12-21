# Motor nocturno 21/12/2026 — Modelo óseo B con adaptación y reparación (OB1–OB3)

**Motor 2.0.0-dev69 · KB-1 1.57.0 · training 1.28.0.** Probado con datos sintéticos (local, ASan/UBSan, y CI). **NO
VERIFICADO con caballos reales.** El índice es una cantidad del modelo: nunca una predicción de lesiones.

## 1. Qué se implementó y por qué
El índice óseo oficial (modelo A, Morrice-West 2022) solo suma fatiga. El modelo de Pan 2025 y Anwar 2026 añade adaptación y
reparación, y es el único publicado para PSI que deja comparar trabajo con descanso. Llevaba un mes pendiente porque ninguna
fuente da el paso de integración. Esta noche se comprobó que **no hace falta**: las ecuaciones son suaves (cambios de
0,001–0,06 por día) y el resultado converge.

- **OB1 (sesión):** daño base y velocidad de estímulo (100 m más rápidos [I]), solo con GNSS.
- **OB2 (historia):** integra día a día las sesiones reales y compara lo formado con lo reparado en 28 d.
- **OB3 (proyección):** seguir igual 28 d, solo canter 28 d y descanso de 14, 28 y 42 d.

Fórmulas, parámetros y ejemplo numérico: ficha 14, §3 septvicies.

## 2. Decisiones propias [I]
1. **Estímulo de 7 días.** El modelo publicado reparte la distancia semanal por días y aplica cada día la tensión de la
   velocidad más rápida que se entrena en ese momento. Con sesiones reales, el equivalente es la más rápida de la última
   semana. Dos días rápidos por semana dan así el mismo índice (< 5 %) que los mismos metros repartidos (prueba
   `bone_b.history_trend_and_projection`).
2. **Tres puntos de partida.** El estado inicial del caballo no se puede medir en campo. Se integra desde sin entrenar, tras
   descanso y en forma, y se da el intervalo. El arranque tarda meses en olvidarse.
3. **Reposo a 30 MPa**, la aproximación de Pan. Anwar no define la carga en descanso.
4. **Días sin sesión = descanso.** Es la mayor fuente de error en campo si no se graba todo.

## 3. Reproducción de lo publicado
Calendario reconstruido: preparación de 26 semanas; 21 o 28 d de base (6 y 7,5 m/s); canter de 2000 m/día, que sale de
126 / 138 / 146 km en 63 / 69 / 73 d; reparto a partes iguales entre 13,8 y 16,0 m/s [I].

| Caso | Publicado | Motor | Diferencia |
|---|---|---|---|
| Tabla 4, D* máx (ligero / moderado / alto) | 0,813 / 0,913 / 1,016 | 0,838 / 0,915 / 1,040 | +3,1 / +0,2 / +2,4 % |
| Tabla 4, D* mín | 0,401 / 0,460 / 0,517 | 0,394 / 0,437 / 0,499 | −1,7 / −5,0 / −3,5 % |
| Tabla 4, f_BM máx | 0,926 / 0,931 / 0,935 | 0,917 / 0,918 / 0,918 | −0,009 / −0,013 / −0,017 |
| D* máx con 1733 / 2667 / 3787 / 4720 m por semana | 0,753 / 0,893 / 1,077 / 1,196 | 0,735 / 0,881 / 1,058 / 1,204 | −2,4 / −1,3 / −1,8 / +0,7 % |
| D* máx con descansos de 4 / 6 / 8 semanas | 0,992 / 0,833 / 0,713 | 1,028 / 0,881 / 0,771 | +3,6 / +5,8 / +8,1 % |
| Pan: fin de la primera preparación, f / D* | ≈ 0,85 / ≈ 0,90 | 0,845 / 0,932 | — |
| Tabla 7, D* máx con 1 / 2 / 3 descansos al año | 1,543 / 0,911 / 0,799 | 1,746 / 0,974 / 0,976 | +13 / +7 / **+22 %** |

La tabla 7 no se reproduce bien: el reparto de sus programas no está completo en lo leído y el orden entre 2 y 3 descansos
se pierde. **Por eso el motor no recomienda cuántos descansos dar al año**; solo compara opciones desde el estado de hoy.
Las pruebas del motor exigen ≤ 5 % (tabla 4 y volumen) y ≤ 10 % (duración del descanso).

## 4. Fuentes
| Fuente | Acceso | Uso | Etiqueta |
|---|---|---|---|
| Anwar et al. 2026, R Soc Open Sci 13:260818, doi 10.1098/rsos.260818; leído el preprint https://arxiv.org/html/2603.22680v1 | preprint (extracto automático) | ecuaciones, tabla 9, programas y tablas 4, 7 y 8 | [E], simulación, PSI de Victoria |
| Pan et al. 2025, https://www.biorxiv.org/content/10.1101/2025.04.06.646486.full.pdf | preprint (extracto automático) | σ0 139 MPa, reposo 30 MPa, estado inicial 0,61 / 0, primera preparación; el daño no se validó con medidas directas | [E], simulación, PSI |
| Hitchens et al. 2018, Biomech Model Mechanobiol 17:877, doi 10.1007/s10237-017-0998-z | texto completo (leído el 19/11) | superficie específica: a y b = −0,02 | [E] |
| Martig et al. 2013, Bone | resumen y citas | pendiente 14,1 MPa por década | [E-r] |
| Witte, Hirst & Wilson 2006, J Exp Biol 209:4389 | texto completo (leído el 20/11) | frecuencia de zancada | [E] |
| Versión de RSOS, PMC12483640 (Pan, versión final) y código de Zenodo 19173866 | no leídos (sin permiso o bloqueados) | — | [NV] |
| Constantes para árabes de llano | no encontradas | se usan las de PSI | [NV] → [I-raza] |

## 5. Qué falta calibrar
Protocolo §6 octovicies: grabar todas las salidas (también el canter) ≥ 12 semanas por caballo y anotar los descansos y el
punto de partida. Después: contrastar con el código de Zenodo, decidir con el usuario si el planificador usa OB3 para
proponer descansos y si se aplica el factor propio de cadencia (ZF2). No hay medida de campo del daño óseo: la calibración
solo puede comprobar coherencia, no riesgo.
