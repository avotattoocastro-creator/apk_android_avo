# Motor nocturno 01/01/2027: uso de la D′ aparente por sesión y distancias modeladas (VD3)

- **Base:** KB-1 1.68.0 · **motor:** 2.0.0-dev81 · **training:** 1.39.0
- **Regla nueva:** `USO_D_PRIMA_VD3` (PARCIAL) · **parámetro:** `vd_velocidad_critica.vd3`
- **Rama:** `claude/motor-noche-2027-01-01` (desde `claude/motor-noche-2026-12-31`, PR #190 sin fusionar)
- **Validación:** probado en local con datos sintéticos (Debug con sanitizers y Release). **NO VERIFICADO con caballos reales.**

## Por qué esta pieza
La lista orientativa (playa PL2–PL6, carga TRIMP/ACWR/monotonía/strain, planificador P2–P7/RT/DM, cinética de la FC,
going, peso, Verheyen, índice tendinoso, modelo óseo B, ML1, RB1/TE2/VT) ya está implementada, como mínimo en PARCIAL, a
falta sobre todo de calibrar con datos de campo del PROTOTIPO. La regla VC2/VC3 de Verheyen necesita la aprobación del
usuario y no se toca. VD2 (ayer) dejó la velocidad crítica aparente (CS) y D′ en la historia, pero sin traducirlas a algo
que el entrenador use a diario. VD3 responde a dos preguntas con datos que la espalda RTK del PROTOTIPO ya graba:
«¿cuánto apreté hoy al caballo frente a lo mejor que ha hecho en 42 días?» y «¿a qué media saldría una distancia dada
según su propio modelo?». Sin hardware nuevo, sin cambios de contrato.

## Qué se implementó
Con la CS y D′ **VALIDO** de VD2 (ventana de 42 d):

1. **D′ usada por sesión** = máx sobre la curva VD1 de la sesión de **(v_D − CS)·D**. Solo lo que va por encima de la CS
   gasta la capacidad finita D′ (y por debajo se reconstituye). % de D′ = D′ usada / D′ · 100.
2. **Clase:** SUAVE < 25 % ≤ MODERADO < 60 % ≤ FUERTE < 90 % ≤ CERCA_DEL_MAXIMO [I].
3. **Esfuerzo relativo** = máx v_D / (CS + D′/D) en 30–240 s con v ≥ 8 m/s.
4. **Sesiones fuertes recientes:** FUERTE o CERCA_DEL_MAXIMO en los últimos 7 d [I].
5. **Distancias modeladas** (400, 600, 800, 1000, 1200, 1600 y 2000 m [I]): t = (d − D′)/CS y v = d/t, solo si t cae en
   las duraciones que entraron de verdad en el ajuste (dentro de 30–240 s); fuera, FUERA_DEL_AJUSTE sin cifra; d ≤ D′,
   MENOR_QUE_D_PRIMA; v > 21 m/s, VELOCIDAD_NO_FISICA (por encima del p98 de 19,05 m/s de la v máxima en carreras de
   PSI, Spence 2012 [E]; el modelo de dos parámetros sobreestima la velocidad de los esfuerzos más cortos).
6. **Marca INFO `VD3`** si la última sesión con curva es CERCA_DEL_MAXIMO y de los últimos 14 d.

Todo INFO y sin calibrar: no cambia el estado del caballo ni el planificador, y los tiempos modelados no son una predicción
de carrera ni de lesiones.

## Ejemplo numérico (pruebas)
CS 14 m/s, D′ 300 m (envolvente v = 14 + 300/t):
- sesión con 16 m/s en 30 s, 15 en 60 s, 14,5 en 120 s y 12 en 240 s → (v − 14)·D = 60, 60, 60, −480 m → D′ usada
  **60 m = 20 % → SUAVE**; esfuerzo relativo 14,5 / 16,5 = **87,9 %**;
- 18 m/s en 60 s → 240 m = **80 % → FUERTE**; 18,5 m/s → 270 m = 90 % → CERCA_DEL_MAXIMO;
- 1000 m → t = 700/14 = **50 s, 20 m/s**; 1600 m → 92,86 s, 17,23 m/s; 800 m → 35,7 s pero 22,4 m/s →
  VELOCIDAD_NO_FISICA; 600 m → 21,4 s < 30 s → FUERA_DEL_AJUSTE.

## Fuentes
| Id | Fuente | Acceso | Etiqueta | Qué se usa |
|---|---|---|---|---|
| `JONES_VANHATALO_2017_CP_CONCEPTO` | Jones & Vanhatalo 2017, Sports Med 47(S1):65–78, DOI [10.1007/s40279-017-0688-0](https://doi.org/10.1007/s40279-017-0688-0), [PMC5371646](https://pmc.ncbi.nlm.nih.gov/articles/PMC5371646/) | texto completo (≈ 80 % leído) | E-r, I-especie (personas) | CP/CS es la mayor intensidad sostenible sin ir gastando W′/D′; W′ es una cantidad finita de trabajo por encima de la CP (D′ en metros al correr); trabajo–tiempo es una recta de pendiente CP y ordenada W′; solo el ejercicio por encima de la CP gasta W′ y por debajo se recupera; la CP y W′ sirven para prescribir intensidades y duraciones |
| `SKIBA_TESIS_EXETER_W_BAL` | Skiba PF, tesis doctoral, Universidad de Exeter, [ore.exeter.ac.uk/10871/15727](https://ore.exeter.ac.uk/repository/handle/10871/15727) | resumen | E-r, I-especie | el balance de W′ (gasto sobre la CP) estimó el gasto con −1,6 ± 1,1 kJ de error medio y, en campo, quedó en 0,5 ± 1,3 kJ al agotamiento (AUC 0,91 para distinguir esfuerzos hasta el agotamiento) |
| `BURNLEY_2023_VELOCIDAD_DURACION_ANIMALES` | (KB 1.67.0) | — | E | contexto de PSI: CS ≈ 14,4 m/s, D′ ≈ 297 m con récords; solo contexto |
| `LAUDERDALE_1999_HIPERBOLA_CABALLOS` | (KB 1.67.0) | resumen | E-r, I-raza | relación hiperbólica tiempo–intensidad en caballos (trotones en cinta, 30–240 s) |
| `SPENCE_2012_VELOCIDAD_PSI` | (KB 1.67.0) | texto completo | E | p98 de la v máxima en carreras de PSI 19,05 m/s → tope de 21 m/s para las velocidades modeladas |

No leído [NV]: cuánto de D′ se gasta realmente en caballos en trabajos de entrenamiento, y la constante de recuperación de
D′ en caballos (W′BAL no se aplica por eso). Los cortes 25/60/90 %, los 7 d y las distancias son de diseño [I].

## Qué falta (calibración con el PROTOTIPO)
- ≥ 3 trabajos a fondo de duraciones distintas por caballo (protocolo §6 quinquatricies) para tener una CS y D′ de
  referencia; hasta entonces, la CS y D′ aparentes hacen que un caballo sin trabajos fuertes parezca «apretar» mucho.
- Comparar la clase de VD3 con la valoración del jinete (ficha de campo del iPad) y con la FC de pico del ECG de la cincha.
- Comparar los tiempos modelados con trabajos reales a distancia fija cronometrados con la espalda RTK.
- Balance de D′ dentro de la sesión (varios rápidos con recuperación): necesita la serie de velocidad en la historia.
- Tarjeta en iPad, Android y Windows.
