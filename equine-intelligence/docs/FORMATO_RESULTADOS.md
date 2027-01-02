# Formato de resultados y API — motor 1.1.0

## API C (versión 2) — `include/avo_eq/avo_eq_c.h`
| Función | Uso |
|---|---|
| `avo_eq_version()` / `avo_eq_api_version()` | "1.1.0-dev1" / 2 |
| `avo_eq_analyse_files(...)` | API 1, se mantiene |
| `avo_eq_analyse_ex(paths, n, opciones, cancel, &json)` | análisis con opciones, cancelación y persistencia |
| `avo_eq_compare_ex(a, na, b, nb, opciones, cancel, &json)` | comparación (`avo-equine-comparison`) |
| `avo_eq_cache_invalidate(dir)` | borra análisis de versiones antiguas |
| `avo_eq_free(p)` | libera cualquier texto devuelto |

Códigos: 0 ok · 1 entrada · 2 argumentos · 3 interno · 4 cancelado · 5 opciones. En error, `{"error":"…","codigo":N}`.
Opciones: `modo` (OFFLINE | TIEMPO_REAL), `series`, `procesado_utc`, `clasificador_rendimiento` (V1 | V2), `modelo_aires`,
`cache_dir`, `forzar`, `sensores_calibrados`; comparación: `seleccion_a`, `seleccion_b`, `mismo_recorrido`.
Textos UTF-8. JNI pasa `byte[]` UTF-8 (no «modified UTF-8»); C# usa `Marshal.PtrToStringUTF8`.

## JSON `avo-equine-analysis` versión 2
Se conservan **todas** las claves de la versión 1 (`sesion`, `parametros`, `metricas`, `rtk`, `aires`, `anomalias`, `calidad`, `series.t/velocidad/aceleracion`).
Añadidas: `aires.clasificador` y `segmentos[].codigo`; `procedencia` (huella, hash de parámetros, modo, `itow_inicial_ms`,
`algoritmos`, `unidades`, `tiene_cincha`, `tiene_gnss`); `advertencias`; `cinematica`; `curvas`; `aires_v2`; `rendimiento`
(`segmentos`, `por_aire`, `sesion`); `fusion` (estados y `relaciones`); `simetria` (`etiqueta`, `controles`, `grupos`,
`entre_sensores`); `eventos`; `cadencia_estado_ventanas`; con series: `series` (t, velocidad, sigmas, aceleración, lateral,
curvatura, distancia, lat, lon, calidad, aire) + `unidades_series` + `series_cincha` (por ventana: imu, t, σt, cadencia y σ, tranco,
regularidad, velocidad, estado). Con persistencia: `cache`, `fichero_resultado`.
Métricas nuevas: `distancia_puenteada` (regla del analizador Kotlin anterior, solo para comparar), `regularidad_amplitud_cv`,
`estabilidad_espectral`, `incertidumbre_media_ventana`, `ventanas_cadencia_validas`.
**Cambio de semántica:** `frecuencia_hz` de una ventana es 0 salvo estado VALIDA; GAIT_CLASSIFIER_V1 (1.0.1) solo recibe cadencias válidas.

## Bloque `ppk` (PPK aplicado 1.1.0, motor 2.0.0-dev61; 1.0.0 en la dev60)

Siempre presente. Sin la opción `ppk_fichero`: `{"aplicado":false}`. Con ella (resultado `avo-ppk` con épocas de la
sesión), las posiciones de las épocas de 8 Hz entre dos épocas PPK FIX/FLOAT (≤ 2,05 s) llevan la corrección PPK −
receptor suavizada (1.1.0) y su tipo de solución pasa a FIX o FLOAT; `rtk`, distancias, parciales, curvas y pendiente salen ya
con ellas. La velocidad sigue siendo la Doppler. Detalle en `docs/PPK.md` («Aplicación al análisis»).

| Clave | Contenido |
|---|---|
| `aplicado` | `true` si se corrigió al menos una época |
| `version`, `base`, `linea_base_km`, `huella` | versión del algoritmo, estación base, distancia a la base, huella del fichero PPK |
| `epocas_ppk`, `ppk_fix`, `ppk_float` | épocas del PPK y cuántas FIX y FLOAT |
| `anclas`, `anclas_descartadas` | épocas PPK FIX/FLOAT emparejadas con una época NAV-PVT (± 60 ms); descartadas por corrección > 50 m (1.1.0) |
| `suavizado_s` | ventana (±) de la media ponderada de la corrección (1.1.0: 5 s, núcleo de coseno, peso 1/σ²) |
| `epocas_gnss`, `epocas_corregidas`, `corregidas_fix`, `corregidas_float` | épocas NAV-PVT de la sesión y corregidas |
| `tiempo_real` | `{fix, float, dgnss, autonomo, sin_solucion}`: épocas por tipo de solución del receptor antes de aplicar |

## Bloque `cardio` (AVO Cardio 1.0.0, motor 2.0.0-dev29) — ficha 15
Siempre presente. Sin ECG en el RAW: `{"presente":false,"version","algoritmo"}`. Con el ECG de la cincha 0.5.x:
`fuente` (`CINCHA_MAX30003_FMT2`), `lotes`, `lotes_duplicados`, `muestras`, `muestras_no_validas`, `fs_hz`, `alineada_gnss`,
`duracion_s`, `polaridad_s`, `latidos`, `rr_validos`, `artefacto_pct`, `calidad` (BUENA | UTILIZABLE | POBRE | NO_UTILIZABLE),
`fc_pico_lpm`, `fc_max_epoca_lpm`, `fc_media_lpm`, `fin_esfuerzo_s`, `fc_bajo_120_tras_s`, `vuelta_calma`;
`fases.{CALENTAMIENTO,MAXIMA,RECUPERACION_0_2MIN,RECUPERACION_TARDIA}` (`t0`, `t1`, `duracion_s`, `artefacto_pct`,
`interpretable`, `latidos`, `ectopicos_candidatos`, `ectopicos_candidatos_fc_mayor_100`); `v200` (método `CRUCE_200_10S`,
`t_cruce_s`, `validada: false`, `calentamiento_suficiente`, `motivo`), `v200_regresion` (método `REGRESION_FC_VELOCIDAD`,
pendiente, intercepto, `r2`, `mesetas`), `vhrmax` (`metodo`), `recuperacion[]` (`min` 1, 2, 4, 5, 10, 15; `fc_lpm`,
`caida_lpm`), `ectopia` (`tipo: CANDIDATO_A_REVISAR`, `umbral_pct`, `candidatos`, `aislados`, `parejas`, `tripletes`,
`rachas`, `nivel` INFO | VIGILAR, `texto`, `diagnostico: false`), `avisos`. Con series: `epocas` ([t0, FC, v, artefacto]
cada 5 s) y `latidos_rr` ([t, RR, candidato]). Tiempos en s GNSS desde la primera época.

**Cardio 1.1.0 (motor 2.0.0-dev34, KB 1.30.0):** `carga_interna` (CG1, descriptiva): `regla` `CG1`, `algoritmo`
`TRIMP_BANISTER_EQUINO_CG1`, `validado: false`, `trimp` y `trimp_sin_ponderar` (UA; `null` con ECG NO_UTILIZABLE),
`minutos_con_fc`, `cobertura_pct`, `cobertura_baja` (< 80 %), `s_mas_180`, `s_mas_200`, `s_sobre_fc_max`,
`fc_reposo_lpm`/`fc_reposo_origen` y `fc_max_lpm`/`fc_max_origen` (POR_DEFECTO | CABALLO), `b`, `c`, `etiquetas`
(`formula`, `coeficientes`, `fc_reposo`, `fc_max`), `histograma_fc` (`ancho_lpm` 5, `s`: [[límite inferior lpm, segundos], …]
solo intervalos con tiempo) y `nota`. Opciones nuevas de `avo_eq_analyse_ex`: `fc_reposo_lpm` (20–60) y `fc_max_lpm` (150–260).

**Pendiente 1.0.0 (motor 2.0.0-dev48, KB 1.39.0, PD1) — ficha 13:** bloque nuevo `pendiente` en el análisis, siempre
presente: `presente`, `version`, `regla` PD1, `parametros` (`solo_fix`, `vacc_max_m`, `llano_pct`, `ondulado_pct`,
`ventana_m`, `distancia_min_m`, `cobertura_min`, `histeresis_m`, `suavizado_m`, `fc_lpm_por_pct`, `fc_lpm_por_pct_rango`,
`v_movimiento_m_s`, `etiquetas`, `calibrado: false`); sin altitud RTK solo `motivo`, `perfil: null` y `nivel`. Con datos:
`fraccion_altitud_valida`, `altitud_min_m`, `altitud_max_m`, `perfil` LLANO | SUBIDA | BAJADA | ONDULADO | null,
`perfil_origen` TRABAJO | SESION, `pendiente_pct`, `trabajo_referencia` (id o null), `fc_extra_orientativa_lpm` y
`fc_extra_rango_lpm` (solo SUBIDA; null en los demás), `sesion` y `trabajos[]` (`id`, `tipo`, `tramo`) con un tramo
(`t0`, `t1`, `distancia_m`, `cobertura_altitud`, `pendiente_pct`, `desnivel_neto_m`, `desnivel_positivo_m`,
`desnivel_negativo_m`, `pendiente_max_tramo_pct`, `perfil`, `motivo`), `parciales_pendiente_pct[]` (uno por parcial GNSS,
null sin datos), `nivel` INFO, `texto` y `nota`. `procedencia.algoritmos.pendiente` = 1.0.0. Opción nueva de
`avo_eq_analyse_ex`: `pendiente` (true/false u objeto con `activa`, `solo_fix` y las claves numéricas de `parametros`; fuera
de rango o `llano_pct` > `ondulado_pct` = error 5). **Training 1.12.0:** el resumen añade `pista.pendiente` (`perfil`,
`pendiente_pct`, `origen` AUTO | MANUAL; null sin dato) y la ficha de campo acepta `pista.cuesta` (LLANO | SUBIDA | BAJADA |
ONDULADO); `estado.condiciones` añade PD1 a `reglas`, `parametros.estrato_pendiente` (opción
`condiciones.estrato_pendiente`), `ultima.pendiente`, `excluidas.pendiente` en cada regla de `comparables` y marcas PD1.

**ZT2 (motor 2.0.0-dev64, KB 1.52.0, training 1.24.0) — ficha 13:** el resumen de sesión (`avo-training-session`) añade
`zancada_tramos` (solo si hay tramos): `[[tramos, L m, v m/s, incertidumbre_rel, distancia m] TROTE, [...] GALOPE]`; la
historia (`avo-training-analysis`) añade `estado.zancada_tendencia` {`regla` ZT2, `activo`, `disponible`, `nivel` INFO,
`validado` false, `cambia_estado` false, `estado` (SIN_DATOS | SIN_LINEA_BASE | DENTRO_DEL_RUIDO | MAS_LARGA | MAS_CORTA |
MAS_LARGA_SOSTENIDA | MAS_CORTA_SOSTENIDA | DESACTIVADO), `aire_principal`, `texto`, `parametros` (con `etiquetas`),
`aires` [{`aire`, `estado`, `ultima` {`fecha`, `sesion`, `superficie`, `franja`, `longitud_zancada_m`, `velocidad_m_s`,
`incertidumbre_rel`, `tramos`} | null, `pendiente` {`m_por_m_s`, `origen` PROPIA | PUBLICADA, `r2`, `sesiones`} | null,
`comparables`, `linea_base_m`, `linea_base_n`, `cambio_pct`, `cambio_cm`, `te_pct`, `te_origen` PROPIO | POR_DEFECTO,
`cambio_minimo_detectable_pct`, `sostenido` {`sesiones`, `linea_base_m`, `linea_base_n`, `cambio_pct`, `cambio_cm`,
`limite_pct`} | null, `serie` [{`fecha`, `sesion`, `longitud_zancada_m`, `ajustada_m`, `velocidad_m_s`, `tramos`}]}],
`notas`, `evidencia`, `nota`}. Sin dato = `null`.

**SAT1 y PE4 (motor 2.0.0-dev63, KB 1.51.0, trabajo_pista 1.3.0, training 1.23.0) — fichas 13 y 12:** el análisis añade
`trabajo_pista.cincha.saturacion_galope` {`regla` SAT1, `activa`, `evaluada`, `validado` false, `nivel` INFO, `base`
EJE_G | LIMITE_INT16, `umbral_g` (null sin escala BNO085), `umbral_lsb`, `limite_tramo_pct`, `muestras_galope`,
`saturadas_galope`, `saturadas_galope_pct`, `peor_tramo_pct`, `tramos_galope`, `tramos_no_fiables`,
`zancadas_pico_no_fiable`, `picos_galope_fiables` (null sin cincha), `etiquetas`, `nota`} y `pico_recortado` en cada
zancada de `trabajo_pista.zancadas.lista`; `pico_vertical_mediano_g` excluye las zancadas recortadas. Opción nueva de
`avo_eq_analyse_ex`: `sat1` (true/false u objeto con `activa`, `umbral_g` 7–8, `limite_tramo_pct` 0–10; fuera de rango =
error 5). La historia añade `estado.peso.error_tipico` {`regla` PE4, `activo`, `evaluado`, `validado` false, `nivel` INFO,
`cambia_estado` false, `motivo`, `pares`, `desde`, `hasta`, `media_kg`, `diferencia_media_kg`, `de_diferencias_kg`, `te_kg`,
`te_pct`, `cambio_minimo_detectable_pct`, `aviso_pct`, `aviso_dentro_del_ruido` (null sin evaluar), `parametros`
{`dias_ventana`, `max_dias_par`, `min_pares`, `z`}, `etiquetas`, `evidencia`}, PE4 en `estado.peso.reglas` y marcas PE4;
opciones `peso_corporal.error_tipico`, `te_dias_ventana`, `te_max_dias_par` y `te_min_pares`.

**KB 1.57.0 / Training 1.28.0 (motor 2.0.0-dev69, OB1–OB3 en sombra) — ficha 14 §3 septvicies:**
`trabajo_pista.base_cientifica.fatiga_osea` añade `modelo_b`, siempre presente: `regla` OB1, `algoritmo` OSEO_B_PAN_2025,
`activo`, `nivel` INFO, `en_sombra` true, `cambia_estado` false, `validado` false, `dano_base` (0 si solo hubo paso; null sin
GNSS), `v_estimulo_m_s` (null con < 100 m a ≥ 4 m/s), `tension_estimulo_mpa`, `distancia_m`, `parametros` {`sigma0_mpa`,
`sigma1_mpa`, `sigma_max_mpa`, `etiqueta_constantes`, `metros_estimulo`, `etiqueta_metros`, `calibrado` false}, `nota`.
`fatiga_osea.pct` no cambia. Opción nueva de `avo_eq_analyse_ex`: `modelo_oseo_b` (true/false u objeto con `activo` y
`metros_estimulo` 20–1000; fuera de rango = error 5). El resumen de sesión añade en `trabajo_pista.base_cientifica`
`modelo_b` [dano_base, v_estimulo_m_s]. La historia añade `estado.modelo_oseo_b` {`regla` OB2, `algoritmo`, `activo`,
`disponible`, `estado` DESACTIVADO | SIN_DATOS | INICIANDO | ACUMULA | EQUILIBRIO | REPARA, `nivel` INFO, `en_sombra` true,
`cambia_estado` false, `validado` false, `raza`, `sesiones`, `sesiones_sin_entrada`, `desde`, `dias`, `indice`,
`indice_min`, `indice_max`, `arranque_olvidado`, `fraccion_osea`, `ventana` {`dias`, `dias_con_sesion`, `formado`, `reparado`,
`razon`, `tendencia_firme`}, `proyeccion` {`regla` OB3, `escenarios[]` {`escenario` SEGUIR_IGUAL | SOLO_CANTER | DESCANSO,
`dias`, `indice`, `cambio_pct`, `fraccion_osea`}}, `serie_semanal[]` {`fecha`, `indice`, `fraccion_osea`}, `parametros`,
`notas[]`, `evidencia`, `texto`, `nota`}. Opción de la historia `modelo_oseo_b` (true/false u objeto con `activo`,
`sigma0_mpa` 100–180, `sigma_max_mpa` 54–110, `sigma_reposo_mpa` 5–60, `margen_equilibrio` 0–0,9, `margen_arranque` 0,01–1,
`fraccion_osea_inicial` 0,4–0,98, `indice_inicial` 0–2, `canter_m_dia` 0–10000, `canter_m_s` 4–14, `dias_ventana` 28–1825,
`dias_estimulo` 1–28, `dias_tendencia` 7–90, `max_semanas` 1–104, `pasos_dia` 1–100).

**KB 1.56.0 / Training 1.27.0 (motor 2.0.0-dev68, ZF1–ZF2 en sombra) — ficha 14 §3 sexvicies:**
`trabajo_pista.base_cientifica.fatiga_osea` añade `zancada_medida`, siempre presente: `regla` ZF1, `activa`, `estado`
(DESACTIVADO | SIN_ZANCADAS | POCAS_ZANCADAS | COBERTURA_BAJA | COMO_EL_MODELO | MAS_CICLOS | MENOS_CICLOS), `valido`,
`nivel` INFO, `en_sombra` true, `cambia_estado` false, `validado` false, `zancadas_medidas`, `zancadas_modelo_mismo_tiempo`,
`tiempo_cubierto_s`, `tiempo_validado_s`, `cobertura`, `frecuencia_medida_mediana_hz`, `frecuencia_modelo_mediana_hz`,
`razon_ciclos`, `razon_dano`, `pct_modelo` (= `pct`), `pct_zancada_medida` y `diferencia_pct` (null si no es válida),
`parametros` {`min_zancadas`, `cobertura_min`, `aviso_pct`, `etiqueta` I, `calibrado` false}, `evidencia`, `texto`, `nota`.
`fatiga_osea.pct` no cambia. Opción nueva de `avo_eq_analyse_ex`: `zancada_medida_osea` (true/false u objeto con
`activa`, `min_zancadas` 5–500, `cobertura_min` 0–1, `aviso_pct` 1–30; fuera de rango = error 5). El resumen de sesión
(`avo-training-session`) añade en `trabajo_pista.base_cientifica` `zancada_medida` [razón de ciclos, cobertura,
%SBFL con zancada medida, zancadas] solo si ZF1 es válida. La historia añade `estado.cadencia_osea` {`regla` ZF2, `activo`,
`disponible`, `estado` SIN_DATOS | SIN_LINEA_BASE | COMO_EL_MODELO | MAS_CICLOS | MENOS_CICLOS | DISPERSO, `nivel` INFO,
`en_sombra` true, `cambia_estado` false, `validado` false, `sesiones`, `factor_propio`, `desviacion_pct`,
`dispersion_pct`, `fatiga_osea_7d_pct`, `fatiga_osea_7d_zancada_propia_pct`, `serie[]` (`id`, `dia`, `razon_ciclos`,
`cobertura`, `zancadas_medidas`, `pct_modelo`, `pct_zancada_medida`, `usada`), `parametros` {`dias_ventana`,
`min_sesiones`, `max_sesiones`, `aviso_pct`, `dispersion_max_pct`, `etiqueta` I, `calibrado` false}, `evidencia`, `texto`,
`nota`}; opción de la historia `cadencia_osea`.

**KB 1.55.0 / Training 1.26.0 (motor 2.0.0-dev67, VC1 en sombra y WU3B) — fichas 14 y 15:** `base_cientifica` (por
sesión y en `estado`) añade `verheyen_combinada` (`null` sin contadores de Verheyen o con `vc1_combinada: false`):
`regla` VC1, `modo` SOMBRA, `validado` false, `canter_km`, `galope_km`, `fraccion_canter`, `fraccion_galope`, `estado`
(DENTRO | CERCA_AMBOS | SOLO_CANTER | SOLO_GALOPE | AMBOS_SUPERAN), `accion_vigente` {`A1`, `A2`} y `accion_propuesta`
{`VC1`, `A1`, `A2`} (INFO | AVISO | LIMITAR o `null`), `etiquetas` {`umbrales` E-r, `interaccion` NV, `cerca` I,
`propuesta` I} y `nota`; regla nueva `VC1_COMBINADA_30D` (INFO, AVISO). Opciones `base_cientifica.vc1_combinada` y
`vc1_fraccion_cerca`. El resumen añade `cardio.cinetica.calentamiento_v_m_s`. `estado.cinetica_fc` añade WU3B a
`reglas`; `parametros` añade `calentamiento_dif_intensidad_pct`, `filtrar_intensidad_calentamiento` y las etiquetas
`calentamiento_dif_intensidad` (I) e `intensidad_direccion` (E-r); `ultima` añade `calentamiento_intensidad` {`regla`
WU3B, `validado` false, `velocidad_media_m_s`, `fc_media_lpm`, `mediana_comparables_m_s`, `n`, `cambio_pct`, `estado`
PARECIDA | MAS_INTENSA | MENOS_INTENSA | SIN_BASE | SIN_DATO}; cada `metricas[]` añade
`comparables_intensidad_distinta` y `excluidas_intensidad`; marcas nuevas `WU3B` (INFO).

**Perfil aceleración–velocidad 1.0.0 (motor 2.0.0-dev66, KB 1.54.0, PA1) — ficha 13:** bloque nuevo `perfil_aceleracion`
en el análisis, siempre presente: `presente`, `version`, `regla` PA1, `fuente` TRAYECTORIA_GNSS, `parametros` (`v_min_m_s`,
`v_min_etiqueta` I-raza, `banda_m_s`, `puntos_por_banda`, `puntos_por_banda_etiqueta` I-raza, `separacion_min_s`,
`sigma_max_m_s2`, `a_fisica_max_m_s2`, `z_residuos`, `z_residuos_etiqueta` I-raza, `v_potencia_m_s`, `v_potencia_etiqueta`
I-raza, `bandas_min`, `rango_min_m_s`, `r2_aviso`, `etiqueta` I, `calibrado: false`); sin GNSS o desactivado `valido: false`,
`motivo`, `nivel` INFO y `texto` null. Con GNSS: `valido`, `motivo` (null si es válido), `candidatos`, `bandas`, `puntos`,
`quitados_ic95`, `v_min_observada_m_s`, `v_max_observada_m_s`, `a_max_observada_m_s2`, `lineal` {`a0_m_s2`, `s0_m_s`,
`pendiente_s_1`, `r2`, `de_residuos_m_s2`, `s0_extrapolacion_pct` (null si no es válido), `etiqueta` I-raza, `modelo`},
`potencia` {`p_envolvente_w_kg`, `v_p_envolvente_m_s`, `puntos`, `a_max_baja_velocidad_m_s2`, `masa` «caballo + jinete»,
`sin_rozamiento_ni_pendiente: true`, `etiqueta` I-raza, `modelo`}, `envolvente[]` (`t`, `v_m_s`, `a_m_s2`, `usado`),
`avisos[]`, `nivel` INFO y `texto`. `procedencia.algoritmos.perfil_aceleracion` = 1.0.0. Opción nueva de
`avo_eq_analyse_ex`: `perfil_aceleracion` (true/false u objeto con `activa` y los parámetros anteriores; fuera de rango =
error 5). Ningún otro número del análisis cambia. La historia (training 1.25.0, PA2) añade `estado.perfil_aceleracion`
{`regla` PA2, `activo`, `disponible`, `estado` SIN_DATOS | SIN_LINEA_BASE | DENTRO_DEL_RUIDO | MAYOR | MENOR, `nivel` INFO,
`cambia_estado` false, `validado` false, `ultima` {`id`, `dia`, `superficie`, `franja`, `p_envolvente_w_kg`, `a0_m_s2`,
`s0_m_s`, `v_max_observada_m_s`} o null, `comparables`, `linea_base` {`p_envolvente_w_kg`, `a0_m_s2`},
`cambio_potencia_pct`, `cambio_a0_pct`, `te_pct`, `te_propio` false, `cambio_minimo_detectable_pct`, `serie[]` (`id`, `dia`,
`p_envolvente_w_kg`, `a0_m_s2`, `s0_m_s`, `v_max_observada_m_s`, `comparable`), `parametros` {`dias_ventana`,
`min_comparables`, `max_comparables`, `dif_vmax_pct`, `te_defecto_pct`, `etiqueta` I, `calibrado` false}, `evidencia`,
`texto`}; el resumen de sesión (`avo-training-session`) añade `perfil_aceleracion` [A0, S0, p, v máxima] solo con perfil
válido; opción de la historia `perfil_aceleracion_tendencia`.

**Relleno de cortes del GNSS con la cincha 1.0.0 (motor 2.0.0-dev65, KB 1.53.0, RI1) — ficha 13:** bloque nuevo
`relleno_imu` en el análisis, siempre presente: `presente`, `version`, `regla` RI1, `parametros` (`hueco_min_s`,
`hueco_max_s`, `v_min_m_s`, `dv_max_m_s`, `dv_max_rel`, `a_max_m_s2`, `dl_max_rel`, `ventana_borde_s`,
`cadencia_hueco_max_s`, `error_velocidad_rel`, `rango_plausible_m` [mín, máx], `rango_plausible_v_min_m_s`,
`rango_plausible_etiqueta` E, `etiqueta` I, `calibrado: false`); sin GNSS o desactivado `motivo`, `nivel` INFO y `texto`
null. Con GNSS: `huecos`, `rellenados`, `no_rellenados` {`largos`, `parado`, `sin_cadencia`, `inestables`},
`tiempo_huecos_s`, `tiempo_rellenado_s`, `distancia_gnss_m` (sin puentear), `distancia_rellenada_m`, `cuerda_rellenada_m`,
`distancia_con_relleno_m`, `anadido_pct`, `aplicado: false`, `tramos[]` (`t0`, `t1`, `duracion_s`, `aire` TROTE | GALOPE |
null, `v_borde_m_s` [a, b], `cadencia_borde_hz` [a, b], `longitud_borde_m` [a, b], `cuerda_m`, `distancia_imu_m`,
`distancia_lineal_m`, `imu_frente_lineal_pct`, `zancadas`, `velocidad_imu_m_s`, `incertidumbre_rel`, `incertidumbre_m`;
null sin rellenar, `estado` RELLENADO | NO_RELLENADO, `motivo`), `nivel` INFO y `texto`.
`procedencia.algoritmos.relleno_imu` = 1.0.0. Opción nueva de `avo_eq_analyse_ex`: `relleno_imu` (true/false u objeto con
`activa` y los parámetros anteriores con nombre corto: `hueco_min_s` 0,1–5, `hueco_max_s` 0,5–30, `v_min_m_s`, `dv_max_m_s`,
`dv_max_rel`, `a_max_m_s2`, `dl_max_rel`, `ventana_borde_s`, `cadencia_hueco_max_s`, `error_velocidad_rel`, `rango_min_m`,
`rango_max_m`, `rango_v_min_m_s`; fuera de rango o mínimo ≥ máximo = error 5). Ningún otro número del análisis cambia.

**Longitud de zancada por tramos 1.0.0 (motor 2.0.0-dev62, KB 1.50.0, ZT1) — ficha 13:** bloque nuevo `zancada_tramos`
en el análisis, siempre presente: `presente`, `version`, `regla` ZT1, `parametros` (`distancia_min_m`,
`distancia_min_etiqueta` I, `hueco_max_s`, `v_min_m_s`, `error_velocidad_rel`, `error_velocidad_etiqueta` I,
`rango_plausible_m` [mín, máx], `rango_plausible_v_min_m_s`, `rango_plausible_etiqueta` E, `incluir_reducida`, `cobertura_marcas_min`, `etiqueta` I,
`calibrado: false`); sin tramos `motivo`, `nivel` INFO y `texto`. Con datos: `rachas`, `rachas_cortas_descartadas`,
`tramos_fuera_de_rango`, `tramos_confianza_reducida`, `por_aire[]` (`aire` TROTE | GALOPE, `tramos`, `tramos_usados`,
`distancia_m`, `longitud_zancada_m` (mediana de los tramos usados), `longitud_min_m`, `longitud_max_m`, `velocidad_m_s`,
`cadencia_hz`, `incertidumbre_rel`, `longitud_por_ventanas_m`, `diferencia_pct`, `contraste_marcas` {`tramos`,
`diferencia_pct`}; null sin tramos usados), `tramos[]`
(`aire`, `t0`, `t1`, `duracion_s`, `distancia_m`, `zancadas`, `longitud_zancada_m`, `incertidumbre_m`, `incertidumbre_rel`,
`cadencia_hz`, `velocidad_m_s`, `ventanas`, `longitud_por_ventanas_m`, `diferencia_pct`, `marcas` {`cobertura`, `zancadas`,
`longitud_zancada_m`, `diferencia_pct`} (contraste con STRIDE_V2; null sin marcas suficientes), `geometria`, `confianza_gnss`,
`plausibilidad` DENTRO | FUERA_DE_RANGO | null, `usado`, `motivo`), `nivel` INFO y `texto`.
`procedencia.algoritmos.zancada_tramos` = 1.0.0. Opción nueva de `avo_eq_analyse_ex`: `zancada_tramos` (true/false u objeto
con `activa`, `incluir_reducida`, `distancia_min_m` 100–1000, `hueco_max_s`, `v_min_m_s`, `error_velocidad_rel`,
`rango_min_m`, `rango_max_m`, `rango_v_min_m_s`, `cobertura_marcas_min` 0,5–1; fuera de rango o mínimo ≥ máximo = error 5).

**Calidad de la velocidad GNSS 1.0.0 (motor 2.0.0-dev47, KB 1.38.0, GN1) — ficha 13:** bloque nuevo
`calidad_velocidad` en el análisis, siempre presente: `presente`, `version`, `regla` GN1, `parametros` (`radio_max_m`,
`radio_max_etiqueta` E/I, `k_sigma_curvatura`, `aceleracion_max_m_s2`, `aceleracion_max_etiqueta` I, `v_min_m_s`,
`fraccion_rapida`, `fraccion_recta_max`, `fraccion_curva_min`, `fraccion_meseta_baja_confianza`, `excluir_mesetas_v200`,
`etiqueta` I, `calibrado: false`); sin movimiento solo `motivo`. Con datos: `en_movimiento_s`, `en_curva_s`,
`aceleracion_alta_s`, `baja_confianza_s`, `fraccion_baja_confianza`, `tramo_rapido` (`v_desde_m_s`, `duracion_s`,
`baja_confianza_s`, `fraccion_baja_confianza`), `parciales` (`recta`, `curva`, `mixta`, `lista[]` con `t0`, `t1`,
`geometria` RECTA | CURVA | MIXTA, `confianza` ALTA | REDUCIDA, `fraccion_curva`, `fraccion_aceleracion`, `radio_min_m`,
`aceleracion_abs_max_m_s2`), `v200` (`mesetas`, `mesetas_baja_confianza`, `mesetas_excluidas`, `cruce_baja_confianza`
true | false | null), `nivel` INFO y `texto`. `procedencia.algoritmos.calidad_velocidad` = 1.0.0. **Cardio 1.3.0:**
`cardio.v200.gn1` (`regla`, `mesetas`, `mesetas_baja_confianza`, `mesetas_excluidas`, `cruce_baja_confianza`, `etiqueta`,
`nota`). **Trabajo de pista 1.1.0:** cada trabajo añade `geometria_ultimos_200m` y `confianza_ultimos_200m` (`null` sin
último 200 m). Opción nueva de `avo_eq_analyse_ex`: `calidad_velocidad` (true/false u objeto con las claves de
`parametros` y `activa`; fuera de rango = error 5). **Training 1.11.0:** el resumen añade
`trabajo_pista.velocidad_final.geometria_ultimos_200m`; `estado.velocidad_final.ultima` añade `geometria_ultimos_200m` y
`excluidas_por_geometria`, y `parametros` añade `misma_geometria_200m` (opción `velocidad_final.misma_geometria_200m`).

## Análisis de entrenamientos (AVO Training Analytics 1.0.0) — ficha 12
API: `avo_eq_training_summary(analisis_json, extra_json, &json)` y `avo_eq_training_analyse(entrada_json, opciones_json, cancel, &json)`.
Mismos códigos de retorno; el texto se libera con `avo_eq_free`.
- **`avo-training-session` v1** (resumen de una sesión): `id`, `caballo`, `jinete`, `fecha_utc`, `tiempo_movimiento_s`,
  `distancia_m`, `velocidad_max`, `distancia_alta_velocidad_m`, `tiene_cincha`, `aires.{PASO,TROTE,GALOPE}`
  (`duracion_s`, `distancia_m`, `velocidad_media`, `velocidad_max`, `longitud_tranco_m`, `cadencia_hz`,
  `correlacion_ciclos`, `cv_intervalos`), `aceleraciones`, `calidad`, `valoracion` (`rpe`, `estado`, `nota`),
  `pista`, `avisos`.
- **`avo-training-analysis` v1** (historia): `caballo`, `fecha_referencia`, `sesiones_usadas`, `parametros`,
  `estado` (`nivel` NORMAL|VIGILAR|REVISAR, `motivos`, `dias_desde_ultima`, `carga`), `carga_diaria` (28 días),
  `lineas_base` (`metrica`, `mediana`, `mad`, `n`, `estado`), `tendencias` (`pendiente_semana`, `pendiente_p10`,
  `pendiente_p90`, `relativa_semana`, `n`, `direccion`), `sesiones[]` (`nivel`, `motivos`, `carga`, `desvios`, `resumen`),
  `avisos`.
- `carga`: `externa`, `srpe`, `aguda`, `cronica_semanal`, `acwr`, `aguda_srpe`, `cronica_semanal_srpe`, `acwr_srpe`,
  `monotonia`, `tension`, `dias_desde_anterior`.
- Métricas: `AIRE.velocidad_media`, `AIRE.longitud_tranco_m`, `AIRE.cadencia_hz`, `AIRE.correlacion_ciclos`,
  `AIRE.cv_intervalos`, más `carga_externa` y `distancia_m` en las tendencias.

**Training 1.2.0 (motor 2.0.0-dev34):** el resumen añade `trabajo_pista.base_cientifica.bandas_cg_m` (6), `rapido_m`,
`escala_cg` y `cardio.trimp`, `cardio.trimp_cobertura_pct`, `cardio.histograma_fc`. La historia añade
`estado.carga_cg` (CG1–CG3, `nivel` siempre INFO, `validado: false`): `parametros` (con `etiquetas`), `fc_referencia`
(`fc_reposo_lpm`, `fc_reposo_origen`, `fc_max_lpm`, `fc_max_origen` POR_DEFECTO | CABALLO | PROPIA_HISTORIA,
`trabajos_rapidos_con_fc`), `interna` y `externa` (`sesion`, `total_corto` 7 d, `total_largo` 30 d, `ewma_aguda`,
`ewma_cronica`, `cociente`, `monotonia`, `strain`, `sesiones_con_dato`, `sesiones_sin_dato`, `motivo`), `bandas`
(`escala`, `bandas[]`: `banda`, `v_min_psi`, `v_max_psi`, `total_corto_m`, `total_largo_m`), `diaria` (28 días:
`fecha`, `rapido_m`, `trimp`), `notas`, `nota`; y `sesiones[].carga_cg` (`trimp` recalculado, `rapido_m`). Opción
`carga_cg` (true/false u objeto; ficha 14, §3 quinquies).

**Cardio 1.2.0 / Training 1.6.0 (motor 2.0.0-dev40):** el bloque `cardio` del análisis añade `cinetica` (`validado:
false`): `calentamiento` (WU2: `origen` VELOCIDAD | FC, `t0`, `t1`, `duracion_s`, `distancia_m`, `fc_media_lpm`,
`velocidad_media_m_s`, `suficiente` (WU1), `s_fc_alta_sin_velocidad`, `fc_alta_sin_velocidad`, `umbrales`, `etiquetas`),
`tramo_fijo` (FW1: `t0`, `duracion_s`, `fc_media_lpm`, `velocidad_media_m_s`, `cv_velocidad_pct`, `banda_m_s`,
`etiquetas`, `fuente`), `recuperacion_tau` (CF2: `modelo`, `tau_s`, `asintota_lpm`, `amplitud_lpm`, `r2`, `epocas`,
`cobertura_pct`, `desde_s`, `hasta_s`, `vuelta_calma`, `motivo`, `etiquetas`, `nota`), `thr100` (RC1: `s`, `fc_lpm`,
`referencia_jra_s`, `etiqueta` OFICIAL, `nota`) y `cf1` (`activa`, `mesetas_afectadas`, `descarte_s`, `meseta_min_s`,
`fraccion_rapida`, `salto_m_s`, `etiquetas`). Sin dato, `null`. El resumen de entrenamiento añade `cardio.vuelta_calma` y
`cardio.cinetica` (`calentamiento_s`, `calentamiento_m`, `calentamiento_fc_lpm`, `s_fc_alta_sin_velocidad`,
`tramo_fijo_fc_lpm`, `tramo_fijo_v_m_s`, `tau_s`, `tau_r2`, `thr100_s`). La historia añade `estado.cinetica_fc`
(`nivel` INFO, `validado: false`): `reglas`, `disponible`, `motivo`, `parametros` (con `etiquetas`), `sesiones_ecg`,
`ultima` (`id`, `fecha`, `vuelta_calma`, `calentamiento_m`, `calentamiento_s`, `metricas[]`: `metrica`
TAU_RECUPERACION | THR100 | FC_TRAMO_FIJO, `regla`, `unidad`, `valor`, `mediana`, `mad`, `n`, `cambio`,
`cambio_unidad` % | lpm, `comparables`, `marcada`) o `null`, `marcas[]` (`fecha`, `id`, `regla`, `nivel`, `texto`,
`evidencia`), `notas` y `nota`. Opción `cinetica_fc` (true/false u objeto; ficha 15, §7 ter). A9 compara solo
calentamientos con distancia ±20 % (WU3).

**Cardio 1.5.0 / Training 1.21.0 (motor 2.0.0-dev58, EC1):** cada fase de `cardio.fases` añade `complejos` (parejas,
tripletes y rachas ≥ 4 que empiezan en la fase), `candidatos_por_1000_latidos` y `fiabilidad_lectura` (BAJA | MEDIA |
MEDIA_ALTA | NO_INTERPRETABLE | SIN_FASE). `cardio.ectopia` añade `ec1`: `regla` EC1, `validado: false`, `cambia_nivel:
false`, `orden_lectura` [RECUPERACION_0_2MIN, RECUPERACION_TARDIA, CALENTAMIENTO, MAXIMA], `fase_prioritaria` (o `null`),
`recuperacion_interpretable`, `candidatos_recuperacion`, `latidos_recuperacion`, `complejos_recuperacion`,
`candidatos_recuperacion_por_1000_latidos` (`null` sin recuperación interpretable), `candidatos_maxima`,
`candidatos_calentamiento`, `solo_en_galope`, `texto`, `etiquetas` y `evidencia`. El resumen `avo-training-session` lleva
`cardio.fases_ectopia` = [latidos, candidatos, complejos, interpretable 0/1/`null`] por fase. La historia añade
`estado.ectopia`: `regla` EC1, `algoritmo` AVO_EC1_TENDENCIA_V1, `activo`, `disponible`, `nivel` INFO, `validado: false`,
`cambia_estado: false`, `diagnostico: false`, `estado` (SIN_DATOS | SIN_LINEA_BASE | HABITUAL | POR_ENCIMA | REPETIDO |
SIN_RECUPERACION | DESACTIVADO), `grupo_principal` RECUPERACION, `texto`, `parametros` (con `etiquetas`), `grupos[]`
(`grupo` RECUPERACION | MAXIMA, `fiabilidad_lectura`, `estado`, `ultima` {`fecha`, `sesion`, `latidos`, `candidatos`,
`complejos`, `por_1000_latidos`, `con_fase_maxima`, `estado`} o `null`, `linea_base` {`sesiones`, `latidos`, `candidatos`,
`por_1000_latidos`} o `null`, `esperados`, `p_valor`, `razon_tasas`, `recientes` {`sesiones`, `por_encima`,
`con_complejos`}, `serie[]`), `notas`, `evidencia` y `nota`. Opción `ectopia_tendencia` (true/false u objeto) en la
historia; ficha 15, §6 bis.

**Training 1.20.0 (motor 2.0.0-dev57, TC5 y PC4):** la historia añade `estado.coeficientes_propios`: `reglas` [TC5, PC4],
`activa`, `disponible`, `estado` (ESTIMADO | SIN_DATOS | DESACTIVADO), `nivel` INFO, `validado: false`, `aplicado: false`,
`cambia_estado: false`, `parametros` (con `etiquetas`), `coeficientes[]` (`regla`, `metrica` V200 | FC_CANTER |
V_ULTIMOS_600 | ZANCADA_V_REF_1, `covariable` TEMPERATURA | WBGT | PESO_JINETE, `unidad`, `grupo`, `estado` SIN_DATOS |
RANGO_INSUFICIENTE | ESTIMADO, `motivo`, `n`, `n_extremo_bajo`, `n_extremo_alto`, `rango` [mín, máx], `velocidad_ref_m_s`
(FC_CANTER), `pendiente`, `ee`, `ic95`, `pendiente_pct` e `ic95_pct` (V200), `gl`, `r2`, `pendiente_tiempo_por_dia`,
`r_covariable_fecha`, `efecto_claro`, `confusion_fecha`, `signo_esperado` NEGATIVO | POSITIVO | NINGUNO, `signo_coherente`,
`ultima` {`id`, `valor`, `covariable`, `v200_a_temperatura_ref`} o `null`, `texto`, `evidencia`; `null` sin estimar),
`jinetes[]` (`metrica`, `jinete_a`, `n_a`, `media_a`, `peso_a_kg`, `jinete_b`, …, `diferencia` = a − b, `ic95`, `gl`,
`efecto_claro`), `notas` y `nota`. Opción `coeficientes_propios` (true/false u objeto) en la historia; ficha 12, §5 sexdecies.

**Cardio 1.4.0 / Training 1.19.0 (motor 2.0.0-dev56, CC1):** el bloque `cardio` añade `v150` (como `v200`, método
`CRUCE_150_10S`, más `v_min_m_s` y `etiquetas`) y `coste_cardiaco`: `regla` CC1, `algoritmo`, `activo`, `nivel` INFO,
`validado: false`, `bandas[]` (`banda` TROTE | CANTER | GALOPE_MEDIO, `v_desde_m_s`, `v_hasta_m_s`, `latidos_por_m`,
`latidos_por_km`, `fc_media_lpm`, `velocidad_media_m_s`, `cv_velocidad_pct`, `distancia_m`, `s_utiles`, `tramos`,
`motivo`; `null` sin dato), `parametros`, `etiquetas`, `fuente` y `nota`. El resumen añade `cardio.v150_m_s` y
`cardio.coste_cardiaco` (3 pares [FC media, velocidad media], en el orden de las bandas). La historia añade la métrica
`V150` en `estado.error_tipico` y el bloque `estado.coste_cardiaco`: `regla`, `algoritmo`, `activo`, `disponible`, `nivel`
INFO, `validado: false`, `cambia_estado: false`, `estado` (el de la banda principal: SIN_DATOS | SIN_LINEA_BASE |
DENTRO_DEL_RUIDO | SUBE | BAJA | SUBE_SOSTENIDO | MEJORA_SOSTENIDA | DESACTIVADO), `banda_principal`, `texto`,
`parametros` (con `etiquetas`), `bandas[]` (`banda`, `estado`, `ultima` {`fecha`, `sesion`, `superficie`, `franja`,
`latidos_por_km`, `fc_media_lpm`, `velocidad_media_m_s`} o `null`, `comparables`, `linea_base_latidos_por_km`,
`linea_base_n`, `cambio_pct`, `cambio_lpm`, `te_pct`, `te_origen` PROPIO | POR_DEFECTO_TROTONES,
`cambio_minimo_detectable_pct`, `sostenido` {`sesiones`, `linea_base_latidos_por_km`, `linea_base_n`, `cambio_pct`,
`cambio_lpm`, `limite_pct`} o `null`, `serie[]` con `latidos_por_km` y `ajustado_latidos_por_km`), `notas`, `evidencia` y
`nota`. Opción `coste_cardiaco` (true/false u objeto) en el análisis y en la historia; ficha 15, §7 quinquies.

**Training 1.9.0 (motor 2.0.0-dev45):** el resumen añade `trabajo_pista.velocidad_final` (trabajo rápido de mayor
`v_max`: `distancia_m`, `v_media`, `v_ultimos_200m`, `v_ultimos_400m`, `v_ultimos_600m`; ausente en resúmenes
anteriores). Opción nueva `velocidad_final` (true/false u objeto). La historia añade `estado.velocidad_final`
(`algoritmo` AVO_FINAL_SPEED_V1, `nivel` INFO, `validado: false`, `cambia_estado: false`): `reglas` (VF1, VF2, VF3),
`disponible`, `activa`, `motivo`, `parametros` (`dias_ventana`, `min_sesiones`, `max_sesiones`, `fs200_min_trabajo_m`,
`fs600_min_trabajo_m`, `distancia_comparable_pct`, `clase_de`, `marca_de`, `de_minima_pct`, `de_minima_v_m_s`,
`dias_marcas`, `dias_serie`, `etiquetas`), `ultima` (`fecha`, `sesion`, `superficie`, `franja`, `tipo` TRABAJO |
CARRERA_O_TRIAL, `distancia_trabajo_m`, `v_media`, `v_ultimos_200m`, `v_ultimos_400m`, `v_ultimos_600m`,
`fs_200_pct`, `fs_600_pct`, `comparables`, `excluidas` {`peso`, `going`, `jinete`}, `par[]` con `metrica` FS_200_PCT |
FS_600_PCT | V_ULTIMOS_200M, `regla` VF2 | VF3, `unidad`, `valor`, `par`, `de`, `de_usada`, `n`, `diferencia`,
`diferencia_de`, `clase` DENTRO_DEL_RANGO | POR_ENCIMA | POR_DEBAJO | SIN_PAR; `par`/`de` = `null` con menos de
`min_sesiones`) o `null`, `serie[]` (`fecha`, `sesion`, `superficie`, `franja`, `tipo`, `distancia_trabajo_m`, `v_media`,
`v_ultimos_200m`, `v_ultimos_600m`, `fs_200_pct`, `fs_600_pct`), `marcas[]` (`fecha`, `regla` VF2 | VF3, `nivel` INFO,
`texto`, `evidencia`), `notas`, `evidencia` y `nota`. Ficha 13, § Velocidad final relativa; ficha 12, §5 octies.

**Training 1.15.0 (motor 2.0.0-dev51, KB 1.42.0):** opción nueva `persistencia` (true/false u objeto: `activo`,
`sesiones_minimas` 2–6, `so1_comportamiento`, `dias_comportamiento` 3–60, `min_comportamiento` 1–10). **Cambio de
nivel:** A7_CAIDA_ZANCADA y A8_CAIDA_VELOCIDAD_FINAL salen `INFO` (no `VIGILAR`) si la caída no se repite en las 3
últimas comparables seguidas; su texto añade «NV1: racha de r de N…» o «persistente en las N últimas…». La historia
añade `estado.persistencia` (`reglas` NV1, SO1, `activa`, `nivel` INFO, `validado: false`, `cambia_estado: false`,
`limita_a7_a8`, `parametros` con `etiquetas`, `sesion`, `fecha`): `metricas[]` {`regla` A7 | A8, `metrica`
zancada_v1_m | zancada_v2_m | v_ultimos_600m, `valor`, `linea_base`, `linea_base_n`, `umbral`, `caida`, `ventana`,
`bajo_umbral`, `racha`, `faltan` (null sin línea base), `persistente`, `estado` PERSISTENTE | PARCIAL | SIN_CAIDA |
SIN_LINEA_BASE | SIN_DATO, `comparables`}; `so1` {`senales` 0–3, `a9`, `peso`, `comportamiento` (null si desactivado),
`sesiones_comportamiento`, `anotaciones[]` «AAAA-MM-DD ESTADO», `coinciden`, `nivel` AVISO | null, `texto`, `evidencia`};
`evidencia_nv1`, `notas`, `nota`. Ficha 12, § 5 duodecies.

**Training 1.14.0 (motor 2.0.0-dev50, KB 1.41.0):** opción nueva `indice_tendinoso` (true/false u objeto: `activo`,
`antecedente_tfds` true | false | null, `ecografias_tfds[]` {`fecha` AAAA-MM-DD, `csa_mm2` 20–400, `extremidad`?},
`meses_verano[]` 1–12, `raza` PSI | ARABE | GENERICO, `edad_min_psi`, `edad_min_arabe`, `edad_pico_arabe_hasta`,
`dias_suelo_firme`, `fraccion_suelo_firme`, `csa_subida_pct`, `csa_dias_min`, `csa_dias_max`, `csa_antiguedad_max_dias`,
`dias_fatiga`, `min_evaluables`, `presentes_alta`). La historia añade `estado.indice_tendinoso` (`reglas`
TENDON_INDICE_HEURISTICO, TA1, TA2, `activo`, `nivel` INFO, `validado: false`): `raza`, `raza_origen` OPCION | SESIONES,
`edad_anos` (o `null`), `componentes[]` {`componente` EDAD | REENTRADA | ANTECEDENTE_TFDS | SUELO_FIRME | VERANO |
ECOGRAFIA_CSA | FATIGA_SESION, `estado` PRESENTE | AUSENTE | SIN_DATO, `valor` (edad, fracción firme, mes, % de CSA,
1/0 del antecedente o `null`), `etiqueta`, `fuente`, `texto`}, `presentes`, `evaluables`, `sin_dato`, `banda` y
`banda_maxima_posible` (BAJA | MODERADA | ALTA | SIN_DATOS_SUFICIENTES), `orden_presentacion` {`regla` TA1 | TA2,
`origen` RAZA | POR_DEFECTO, `orden` [TENDON, HUESO] o [HUESO, TENDON], `evidencia`}, `parametros` (con `etiquetas`),
`notas` y `nota`. Con `activo: false` solo salen `reglas`, `activo`, `nivel` y `validado`. Ficha 12, § 5 undecies.

**Training 1.13.0 (motor 2.0.0-dev49, KB 1.40.0):** opción nueva `prior_poblacional` (true/false u objeto:
`activo`, `dias_ventana`, `factor_tau2_jovenes`, `raza` PSI | ARABE | GENERICO, `fcmax_media`, `fcmax_de`,
`fcmax_alta_de`, `fcmax_baja_de`, `percentil_bajo`, `percentil_alto`, `estratos[]` {`estrato` PSI_2 | PSI_3 | PSI_4_MAS |
ARABE_3 | ARABE_4 | ARABE_5_MAS, `metrica` V200, `media` 4–16 m/s, `de` 0–4 m/s, `metodo`?, `etiqueta`? (I),
`fuente`? (CUADRA)}, que sustituyen o se añaden por estrato y métrica). La historia añade `estado.prior_poblacional`
(`algoritmo` AVO_POPULATION_PRIOR_V1, `reglas` ES1, ES3, `nivel` INFO, `validado: false`, `cambia_estado: false`,
`usa_sexo: false`): `activo`, `raza`, `raza_origen` OPCION | SESIONES, `edad_anos`, `edad_origen` FECHA_NACIMIENTO |
EDAD_ANOS, `estrato` (`null` sin raza PSI/ARABE o sin edad), `joven`, `parametros` (con `estratos` y `etiquetas`),
`v200` {`disponible`, `motivo`, `metodo`, `ultima` {`fecha`, `sesion`}, `n`, `media_propia`, `de_propia` (`null` con
n < 2), `sigma_dentro`, `sigma_origen` PROPIO | POR_DEFECTO_TE2_ESTANDAR | POR_DEFECTO_TE2_NO_ESTANDAR |
POR_DEFECTO_V200_TE, `prior` {`media`, `de`, `tau`, `metodo`, `mismo_metodo`, `etiqueta`, `fuente`} o `null`,
`linea_base_contraida`, `peso_propio`, `sesiones_peso_50`, `z`, `percentil`, `posicion` BAJA | DENTRO | ALTA, `etiqueta`}
(todo `null` sin prior), `fcmax` {`disponible`, `poblacion` {`media`, `de`, `no_propia`, `etiqueta`}, `sesiones`,
`trabajos_rapidos`, `pico_propio`, `pico_fecha`, `pico_sesion`, `z`, `percentil`, `limite_bajo`, `limite_alto`,
`posicion` POR_ENCIMA_DE_LO_PLAUSIBLE | DENTRO | POR_DEBAJO | BAJA_POCOS_RAPIDOS | SIN_DATOS, `etiqueta`}, `notas`,
`evidencia[]` y `nota`. Ficha 12, §5 decies.

**Training 1.10.0 (motor 2.0.0-dev46):** opción nueva `error_tipico` (true/false u objeto: `dias_ventana`,
`dias_entre_sesiones_bloque`, `min_sesiones_bloque`, `dias_max_bloque`, `exigir_temperatura`, `temperatura_bloque_c`,
`min_gl`, `te_minimo_pct`, `te2_no_estandar_pct`, `usar_en_a9`, `dias_serie`). La historia añade `estado.error_tipico`
(`algoritmo` AVO_TYPICAL_ERROR_V1, `reglas` RB1, TE2, MV1, `nivel` INFO, `validado: false`, `cambia_estado: false`):
`disponible`, `activo`, `motivo`, `parametros` (con `etiquetas`), `metricas[]` (`metrica` V200 | VHRMAX |
RECUPERACION_FC_1MIN | ZANCADA_V_REF_1 | V_ULTIMOS_600M | V_ULTIMOS_200M, `unidad` m/s | lpm | m, `grupo` FC | MECANICA,
`metodo`, `superficie`, `franja`, `tipo` (solo mecánicas), `ultima` {`fecha`, `sesion`, `valor`}, `comparables`,
`bloques`, `sesiones_en_bloques`, `gl`, `sin_temperatura`, `te_propio_pct`, `te_propio` (`null` sin TE propio),
`origen` PROPIO | POR_DEFECTO_TE2_ESTANDAR | POR_DEFECTO_TE2_NO_ESTANDAR | SIN_TE, `te_pct` y `te` usados,
`cambio_minimo_detectable_pct`, `cambio_minimo_detectable` (con el TE usado), `cambio_minimo_detectable_propio` (con el
TE propio sin el mínimo del 1 %; `null` sin TE propio), `umbral_fijo` {`regla` A7 | A8, `valor`, `clase`
POR_ENCIMA_DEL_RUIDO | DENTRO_DEL_RUIDO | `null` sin TE propio} o `null`, `etiqueta`, `detalle_bloques[]` {`desde`,
`hasta`, `n`, `media`, `cv_pct`}), `notas`, `evidencia[]` y `nota`. El texto de `A9_PERDIDA_FORMA` dice qué TE usó.
Ficha 15, §7 quater; ficha 12, §5 nonies.

**Training 1.17.0 (motor 2.0.0-dev53):** el resumen añade en `pista` `going_fuente` (OFICIAL | JINETE | MEDIDO) y
`penetracion` (número 0–30; `null` sin medir), que también se leen de la ficha de campo. Opción nueva `going` (true/false
u objeto: `activo`, `dias_ventana`, `min_propias`, `min_niveles`, `prior_cesped`, `prior_zancadas_200m` {FIRME …
PESADO}, `superficies_prior`, `oficial_en_comparables`, `dias_firme`, `min_comparables_firme`). La historia añade
`estado.going`: `reglas` [GO2, GO3, GO4], `activa`, `nivel` INFO, `validado: false`, `cambia_estado: false`,
`parametros` (con `etiquetas`), `sesion`, `fecha`, `superficie`, `going`, `estrato`, `penetracion`; `go2` {`estado`
EXPLICADA_POR_GOING | PERSISTE_TRAS_AJUSTE | SIN_CAIDA | SIN_MODELO | SIN_DATOS, `covariable` GOING | PENETRACION,
`modelo` PROPIO | PRIOR_CESPED | SIN_MODELO, `pendiente_m`, `r2`, `n`, `niveles`, `v_referencia`, `zancada_m`, `x`,
`x_referencia`, `linea_base_m`, `diferencia_m`, `efecto_going_m`, `zancada_ajustada_m`, `linea_base_ajustada_m`,
`diferencia_ajustada_m`, `por_estrato[]` {`estrato`, `mediana_m`, `n`}, `texto`, `evidencia`}; `go3` {`fuente`, `aviso`,
`nivel` INFO | `null`, `comparables_con_going`, `comparables_oficiales`, `oficiales_pct`, `texto`, `evidencia`}; `go4`
{`estado` MEJORA_EN_FIRME | SIN_MEJORA | NO_FIRME | SIN_COMPARABLES | SIN_DATOS, `nivel` INFO | `null`,
`v_ultimos_600m`, `linea_base_no_firme`, `n`, `mejora_m_s`, `carga_firme` {`dias`, `rapidos`, `en_firme`,
`metros_rapidos_firme`, `fraccion_firme`}, `texto`, `evidencia`}; `notas` y `nota`. Los campos sin dato salen `null`.
Ficha 12, § 5 quaterdecies.

**Motor 2.0.0-dev54 (análisis) y Training 1.18.0 (historia), ML1:** `trabajo_pista.mano` añade `ml1` {`regla` ML1,
`experimental: true`, `validado: false`, `curva_izquierda` y `curva_derecha` {`zancadas`, `mano_de_fuera`,
`mano_de_fuera_pct`}, `curva_mano_de_fuera_pct`, `asimetria_curvas_pp` (izquierda − derecha), `recta`
{`zancadas_izquierda`, `zancadas_derecha`, `izquierda_pct`, `mano_contraria_pct`}, `tiempo_izquierda_s`,
`tiempo_derecha_s`, `tiempo_izquierda_pct`, `sentido_pista` ANTIHORARIO | HORARIO | `null`, `sentido_fuente` OPCION |
DEDUCIDO | `null`, `giro_galope_izquierda_fraccion`, `apto_tendencia` (solo con el signo fijado), `parametros`,
`etiquetas`, `texto`}. Opción nueva del análisis `sentido_pista` ("ANTIHORARIO" | "HORARIO" | ""). El resumen de sesión
añade en `trabajo_pista.mano` `signo`, `acuerdo_curvas` y `ml1` (recuentos, `tiempo_izquierda_pct`, `sentido_pista`,
`sentido_fuente`; `null` en análisis anteriores) y en `pista` `sentido` (ficha `pista.sentido`, que manda). Opción nueva
de la historia `mano_galope` (true/false u objeto: `activo`, `dias_ventana`, `zancadas_curva_min`, `comparables_min`,
`cambio_pp`, `solo_signo_fijo`, `sesiones_signo_min`, `consistencia_signo_min`). La historia añade
`estado.mano_galope`: `regla` ML1, `activo`, `experimental`, `validado: false`, `nivel` INFO, `estado` SIN_DATOS |
NO_APTA | SIN_LINEA_BASE | SIN_CAMBIO | MAS_MANO_DE_FUERA | MENOS_MANO_DE_FUERA | DESACTIVADO, `ultima` {`sesion`,
`fecha`, `sentido_pista`, `sentido_fuente` FICHA | OPCION | DEDUCIDO, `calibracion`, `zancadas_curva`,
`zancadas_curva_izquierda`, `zancadas_curva_derecha`, `mano_de_fuera_curva_pct`, `mano_de_fuera_curva_izquierda_pct`,
`mano_de_fuera_curva_derecha_pct`, `asimetria_curvas_pp`, `recta_mano_contraria_pct`, `tiempo_izquierda_pct`,
`apta_tendencia`} o `null`, `comparables`, `linea_base_mano_de_fuera_curva_pct`, `cambio_pp`, `linea_base_asimetria_pp`,
`cambio_asimetria_pp`, `signo_sugerido` (+1 | −1 | `null`), `sesiones_autocalibradas`, `consistencia_signo`,
`criterio_comparables`, `referencia` (Parkes 2020, solo contexto), `parametros`, `etiquetas`, `texto`, `notas`,
`evidencia` y `nota`. Nunca cambia el estado. Ficha 13, § C bis.

**Training 1.16.0 (motor 2.0.0-dev52):** `estado.peso.reglas` incluye SO3. `estado.peso.parametros` añade
`crecimiento` (bool), `crecimiento_edad_max_anos`, `crecimiento_dias_ajuste`, `crecimiento_dias_hueco`,
`crecimiento_min_pesajes`, `crecimiento_min_dias` y `crecimiento_max_extrapolacion_dias` (con sus `etiquetas`, más
`recorte_pendiente_negativa`); las mismas claves son opciones de `peso_corporal`. Bloque nuevo `estado.peso.crecimiento`:
`regla` "SO3", `aplica`, `evaluado`, `validado: false`, `edad_anos` (o `null`), `edad_origen` (FECHA_NACIMIENTO |
EDAD_ANOS | `null`), `motivo` (por qué no se evalúa, o `null`), `ajuste` (`desde`, `hasta`, `pesajes`, `ultimo_pesaje`)
o `null`, `pendiente_kg_semana` (usada), `pendiente_ajuste_kg_semana` (de la recta), `pendiente_recortada`,
`dispersion_kg` (DE de los residuos), `dias_extrapolados`, `esperado_kg`, `desvio_pct`, `grado` (NORMAL | AVISO | ALTO |
SIN_DATOS), `persistencia` (`direccion` BAJA | SUBE | `null`, `mananas`, `desde`) y `evidencia`. Cada `serie[]` añade
`tendencia_kg` y `desvio_tendencia_pct` (`null` fuera del tramo evaluado). `marcas[].regla` puede ser SO3. Si SO3 da
BAJA, `estado.persistencia.so1.peso` es true. Ficha 12, § 5 terdecies.

**Training 1.8.0 (motor 2.0.0-dev43):** el resumen añade `pesos.caballo_momento` (MATINAL_AYUNAS | OTRO) y
`transporte.horas` (`null` sin anotar). Opciones nuevas en la raíz: `pesajes` (`[{"fecha","kg","hora_utc"?,"momento"?}]`),
`transportes` (`[{"fecha","horas"?}]`) y `peso_corporal` (true/false u objeto). La historia añade `estado.peso`
(`nivel` INFO, `validado: false`, `cambia_estado: false`): `reglas` (PE1, PE2, PE3, SO1), `disponible`, `activa`,
`motivo`, `parametros` (`dias_referencia`, `min_pesajes_referencia`, `aviso_pct`, `alto_pct`, `mananas_persistencia`,
`max_dias_entre_pesajes`, `horas_min_tras_rapido`, `hora_pesaje_supuesta_utc`, `hora_sesion_supuesta_utc`,
`dias_gracia_transporte`, `perdida_transporte_pct_h`, `dias_marcas`, `dias_serie`, `etiquetas`), `referencia_kg`,
`referencia_n`, `ultimo` (`fecha`, `kg`, `desvio_pct`) o `null`, `grado` (NORMAL | AVISO | ALTO | SIN_DATOS),
`persistencia` (`direccion` BAJA | SUBE | `null`, `mananas`, `desde`), `coincide_a9`, `pesajes_validos`,
`pesajes_excluidos`, `serie[]` (`fecha`, `hora_utc`, `kg`, `origen` PESAJE | FICHA, `sesion`, `estado` VALIDO |
NO_MATINAL | TRAS_RAPIDO | GRACIA_TRANSPORTE, `referencia_kg`, `referencia_n`, `desvio_pct`), `transportes[]`
(`fecha`, `horas`, `perdida_esperada_pct`, `perdida_esperada_kg`, `primer_pesaje`, `primer_pesaje_desvio_pct`),
`marcas[]` (`fecha`, `regla` PE1 | PE2 | PE3 | SO1, `nivel` INFO | AVISO, `texto`, `evidencia`), `notas` y `nota`.
Ficha 12, §5 septies.

**Training 1.7.0 (motor 2.0.0-dev41):** el resumen añade `condiciones.wbgt_c` (WBGT medido de la ficha de campo). Cada
`sesiones[]` añade `condiciones` (`wbgt_c`, `wbgt_origen` MEDIDO | ESTIMADO_T_HR, `calor` CALOR | NORMAL,
`estrato_going` FIRME | BUENO | BLANDO | PESADO, `peso_cargado_pct`; `null` sin dato). La historia añade
`estado.condiciones` (`nivel` INFO, `validado: false`): `reglas` (TC1–TC4, PC1–PC3, GO1), `disponible`, `activa`,
`motivo`, `parametros` (`temperatura_dif_c`, `wbgt_calor_c`, `calor_temperatura_c`, `calor_humedad_pct`,
`wbgt_estimado`, `dias_aclimatacion`, `dias_corte_calor`, `peso_dif_kg`, `mismo_jinete`, `peso_cargado_info_pct`,
`estrato_going`, `dias_marcas`, `etiquetas`), `ultima` (`id`, `fecha`, `temperatura_c`, `humedad_pct`, `going`,
`jinete`, `peso_jinete_kg`, `peso_caballo_kg`, `condiciones`, `dia_periodo_calor`, `comparables[]`: `regla` A9 | A7 |
A8 | CF2, `metrica`, `sesiones_base`, `sesiones_comparables` (incluyen la propia sesión), `excluidas` {`temperatura`,
`calor`, `going`, `peso`, `otro_jinete`}, `mismo_jinete`) o `null`, `marcas[]` (`fecha`, `id`, `regla` TC3 | TC4 | PC3,
`nivel`, `texto`, `evidencia`), `notas` y `nota`. Regla nueva en `base_cientifica`: `A9_NO_COMPARABLE_CALOR` (INFO,
AVISO). Opción `condiciones` (true/false u objeto). Ficha 12, §5 sexies.

**Training 1.5.0 (motor 2.0.0-dev39):** el resumen añade en `pista`: `franja_trabajo_pct` (solo franja AUTO),
`humedad_suelo_pct`, `lluvia_48h_mm` y `nota_suelo` (DURO | NORMAL | BLANDO | PROFUNDO; `null` sin anotar). La historia
añade `estado.playa` (PL2–PL6, `nivel` INFO, `validado: false`): `reglas`, `disponible`, `motivo`, `parametros` (con
`etiquetas`), `sesiones_playa`, `franja_referencia`, `pl3` (`pendiente_zancada_m_por_m_s`, `pendiente_frecuencia_hz_por_m_s`,
`origen_pendiente` PROPIA | PFAU_2024, `pares`, `velocidad_comun_m_s`), `franjas[]` (`franja`, `lectura`, `sesiones`,
`automaticas`, `anotadas`, `rapidas`, `ultima`, `linea_base_utilizable`, `zancada_ref_m`, `frecuencia_ref_hz`,
`v_ultimos_600m_m_s`, `v200_m_s`, `impactos_por_km`, `humedad_suelo_pct` como `{mediana, mad, n}`, `pares`,
`zancada_ajustada_m`, `frecuencia_ajustada_hz`, `efecto_zancada_m`, `efecto_frecuencia_hz`), `ultima_sesion` (`id`,
`fecha`, `franja`, `clase_humedad` SECA | MEDIA | HUMEDA, `impactos_por_km`, `impacto_relativo_franja`) o `null`,
`rapidos_orilla_firme_7d`, `marcas[]` (`fecha`, `id`, `regla`, `nivel`, `texto`, `evidencia`), `notas` y `nota`. Opción
`playa` (true/false u objeto; ficha 14, §3 septies). A9 compara solo la misma franja.

**Training 1.29.0 (motor 2.0.0-dev71, KB-1 1.58.0):** el resumen de sesión añade `zancadas_pares` (PL3B: `[n, v media,
l media, f media, Sxx, Sxl, Sxf]` de las zancadas de galope a ≥ v_trabajo, centradas en la sesión) y `zancadas_pico` (PL4B:
`[n, v media, pico medio g, Sxx, Sxp, excluidas]` sin picos recortados ni atípicos); ninguno sale sin zancadas.
`estado.playa` añade `PL3B` y `PL4B` a `reglas`; `pl3.origen_pendiente` puede ser `PROPIA_ZANCADAS` y `pl3.zancadas`
(`regla`, `activa`, `zancadas`, `sesiones`, `dispersion_v_intra_m_s`, `pendiente_zancada_m_por_m_s`,
`pendiente_frecuencia_hz_por_m_s`, `usada`); bloque `pl4b` (`regla`, `activa`, `nivel` INFO, `validado: false`,
`sesiones`, `zancadas`, `origen_pendiente` PROPIA_ZANCADAS | SIN_PENDIENTE | `null`, `pendiente_g_por_m_s`,
`dispersion_v_intra_m_s`, `velocidad_comun_m_s`, `franja_referencia`, `nota`); en cada franja `zancadas_pl3b`,
`pico_vertical_g` (`{mediana, mad, n}`) y `efecto_pico_vertical_g`; en `ultima_sesion.pico_vertical` (`estado`
COMPARADA | SIN_LINEA_BASE | VELOCIDAD_DISTINTA | SIN_PICOS, `g`, `v_media_m_s`, `cambio_pct`, `z`); marca nueva
`PL4B_PICO_VERTICAL_FRANJA` (INFO). Opciones nuevas en `playa`: `pl3_zancadas`, `pl4_pico_g`,
`min_zancadas_pendiente_propia`, `dispersion_v_zancadas_min_m_s`, `min_zancadas_pico_sesion`, `pico_atipico_k`,
`min_zancadas_pendiente_pico`, `pico_pendiente_max_g_por_m_s`, `pico_dv_max_sin_pendiente_m_s`, `pico_cambio_pct`, `pico_z`.

**KB 1.61.0 / Cardio 1.6.0 / Training 1.32.0 (motor 2.0.0-dev74, RB1-CF y CG1-FB) — ficha 15 §7 bis y §7 quater bis:**
`cardio.carga_interna` añade `fc_basal` {`regla` CG1_FB, `validado` false, `lpm` (`null` sin GNSS, sin 60 s parado o con
ECG NO_UTILIZABLE), `t0_s`, `fase` ANTES | DESPUES | SIN_ESFUERZO, `ventana_s`, `v_max_m_s`, `etiqueta` I}; el resumen de
sesión añade `cardio.fc_basal_lpm`. `estado.carga_cg.fc_referencia` añade `fc_basal_pista` {`regla` CG1_FB, `validado`
false, `mediana_lpm`, `sesiones`, `ultima_lpm`, `aplicada`, `usar_fc_basal_propia`, `min_sesiones`, `dias`, `etiqueta`
I}; `fc_reposo_origen` puede valer `PROPIA_BASAL_PISTA`. Opciones `carga_cg.usar_fc_basal_propia` (false),
`min_sesiones_fc_basal` (3) y `dias_fc_basal` (60). `estado.error_tipico.metricas[]` puede traer `TAU_RECUPERACION` y
`THR100` (s) y `FC_TRAMO_FIJO` (lpm). `estado.cinetica_fc` añade `RB1_CF` a `reglas`; `parametros` añade `error_tipico`,
`te_tau_referencia_pct`, `suprimir_marcas_en_ruido` y las etiquetas `formula_cmd95` (E), `te_tau_referencia`
(I-especie), `te_thr100_referencia` y `te_tramo_fijo_referencia` (NV); cada `ultima.metricas[]` añade `error_tipico`
{`regla` RB1_CF, `validado` false, `origen` PROPIO | REFERENCIA_HUMANA | SIN_TE (`null` si está apagado), `bloques`,
`sesiones_en_bloques`, `te_pct`, `te`, `cambio_minimo_detectable` (en la unidad de `cambio`), `ruido`
DENTRO_DEL_RUIDO | FUERA_DEL_RUIDO | `null`, `marca_suprimida`, `etiqueta`}; el bloque añade `marcas_suprimidas_ruido`
y `evidencia_error_tipico`. Opciones `cinetica_fc.error_tipico` (true), `te_tau_referencia_pct` (13,5; 0–50) y
`suprimir_marcas_en_ruido` (false).

**Training 1.35.0 (motor 2.0.0-dev77, KB 1.64.0):** `estado.planificador.semana_siguiente` añade el bloque
`cumplimiento` (EX10, ficha 12): `regla` EX10, `estado` (SIN_DATOS | POCAS_SEMANAS | SIGUE | DIFIERE | DESACTIVADO),
`texto`, `semanas_pedidas`, `semanas_evaluadas`, `semanas_sigue`, `semanas_para_calibrar`, `cumplimiento_medio_pct`,
totales de rápidos (`propuestos`, `hechos`, `coinciden`, `extra`, `omitidos`, `sobre_tope`), `separaciones_cortas`,
medianas de rápidos por semana hechos y objetivo, `practica` (MAS_RAPIDOS | MENOS_RAPIDOS | COMO_LA_PAUTA | `null`),
`semanas[]` (por semana cerrada: fechas, `estado` SIGUE | DIFIERE | INCOMPLETA | SIN_SESIONES | SIN_PLAN, `motivo`,
`fase`, contadores, `cobertura_carga`, `rapido_max_m`, `rapido_hecho_m`, separaciones, `cumplimiento_pct`, `propuesta[7]`
y `hecho[7]`), `parametros` con etiquetas, `validado` false y `nota`. Pauta nueva `PLANIFICADOR_EX10`. Opción
`planificador.cumplimiento` (false o `{semanas, tolerancia_dias, tolerancia_tope_pct, umbral_sigue_pct, cobertura_min,
semanas_min, fraccion_semanas_sigue, diferencia_objetivo}`). Sin bloque de carga, el bloque no sale (planificador no
disponible). Campos sin dato: `null`.

**Velocidad–duración 1.1.0 (motor 2.0.0-dev82, KB 1.69.0, VD4) — ficha 13:** el bloque `velocidad_duracion` del análisis
añade `balance_d_prima` {`regla` VD4, `modelo` SKIBA_DIFERENCIAL_VELOCIDAD, `presente`, `activo`, `nivel` INFO,
`validado` false, `cambia_estado` false, `motivo`, `cs_m_s`, `d_prima_m`, `parametros` (`tramo_min_s`,
`corte_moderado_pct`, `corte_fuerte_pct`, `corte_maximo_pct`, `etiquetas`), `minimo_m`, `minimo_pct`, `t_minimo_s`,
`d_prima_usada_max_pct`, `final_m`, `final_pct`, `tiempo_sobre_cs_s`, `distancia_sobre_cs_m`, `tramos_sobre_cs`,
`tramo_sobre_cs_max_s`, `tiempo_en_huecos_s`, `intervalos_descartados`, `superado`, `clase` (SUAVE | MODERADO | FUERTE |
CERCA_DEL_MAXIMO | SUPERADO) y `nota`}. Sin `cs_m_s` y `d_prima_m` en la opción `velocidad_duracion` (los de
`estado.velocidad_critica` de la historia), `presente` false y todos los campos calculados `null`. Opciones nuevas:
`cs_m_s`, `d_prima_m`, `balance_d_prima`, `tramo_min_s` y los tres cortes. Ningún otro número cambia.

**Training 1.39.0 (motor 2.0.0-dev81, KB 1.68.0, VD3) — ficha 13:** `estado.velocidad_critica` añade `uso_d_prima`
{`regla` VD3, `algoritmo` AVO_D_PRIME_USE_V1, `activa`, `disponible`, `nivel` INFO, `validado` false, `cambia_estado`
false, `ultima_clase` (SUAVE | MODERADO | FUERTE | CERCA_DEL_MAXIMO), `sesiones_fuertes_recientes`, `sesiones[]`
{`sesion`, `fecha`, `d_prima_usada_m`, `d_prima_usada_pct`, `duracion_mejor_tramo_s`, `v_mejor_tramo_m_s`,
`esfuerzo_relativo_pct`, `clase`}, `distancias_modeladas[]` {`distancia_m`, `tiempo_s`, `v_media_m_s`, `estado`
(DENTRO_DEL_AJUSTE | FUERA_DEL_AJUSTE | MENOR_QUE_D_PRIMA | VELOCIDAD_NO_FISICA | SIN_MODELO)}, `parametros`
(`corte_moderado_pct`, `corte_fuerte_pct`, `corte_maximo_pct`, `dias_fuertes`, `v_max_modelada_m_s`, `distancias_m`,
`etiquetas`), `texto`, `evidencia`, `nota`};
`marcas[]` puede traer la regla `VD3`. Opciones nuevas dentro de `velocidad_critica`: `uso_d_prima`, `corte_moderado_pct`,
`corte_fuerte_pct`, `corte_maximo_pct`, `dias_fuertes`, `distancias_m`, `v_max_modelada_m_s`. Sin CS válida: `disponible` false,
`ultima_clase` y `sesiones_fuertes_recientes` `null`, listas vacías. Ningún otro número cambia.

**Velocidad–duración 1.0.0 y training 1.38.0 (motor 2.0.0-dev80, KB 1.67.0, VD1–VD2) — ficha 13:** bloque nuevo
`velocidad_duracion` en el análisis, siempre presente: `regla` VD1, `version`, `algoritmo` AVO_SPEED_DURATION_V1,
`presente`, `activa`, `nivel` INFO, `validado` false, `cambia_estado` false, `motivo`, `parametros` (`duraciones_s`,
`hueco_max_s`, `v_fisica_max_m_s`, `etiquetas`), `tramo_continuo_max_s`, `ventanas_descartadas`, `curva[]` {`duracion_s`,
`v_media_max_m_s`, `distancia_m`, `t_inicio_s`} y `nota`; opción `velocidad_duracion` (false u objeto; fuera de rango =
error 5). El resumen de la sesión añade `velocidad_duracion` [[duración s, v m/s], …]. La historia añade
`estado.velocidad_critica` {`regla` VD2, `algoritmo` AVO_CRITICAL_SPEED_V1, `activa`, `disponible`, `nivel` INFO,
`validado` false, `cambia_estado` false, `estado` (SIN_DATOS | POCOS_PUNTOS | AJUSTE_NO_VALIDO | VALIDO), `tendencia`
(SIN_REFERENCIA | DENTRO_DEL_UMBRAL | MAYOR | MENOR), `ultima_sesion`, `ultima_fecha`, `cs_m_s`, `d_prima_m`, `d_prima_s`,
`r2`, `cambio_cs_pct`, `cambio_d_prima_pct`, `ventana` y `ventana_anterior` {`estado`, `desde`, `hasta`, `sesiones`,
`puntos_ajuste`, `cs_m_s`, `d_prima_m`, `d_prima_s`, `r2`, `de_residuos_m`, `envolvente[]` {`duracion_s`,
`v_media_max_m_s`, `fecha`, `sesion`, `en_ajuste`, `residuo_m`}}, `contexto` (Burnley 2023, solo contexto), `parametros`
(con `etiquetas`), `marcas[]`, `notas[]`, `texto`, `evidencia`, `nota`}; opción `velocidad_critica` (false u objeto).
Ningún otro número cambia. Campos sin dato: `null`.

**Training 1.37.0 (motor 2.0.0-dev79, KB 1.66.0):** `estado.respuesta_carga` añade (FF2, ficha 12): `tau_usadas`
{`forma_d`, `fatiga_d`, `origen` POR_DEFECTO | PROPIAS}; `validacion_cruzada` {`metodo` DEJAR_UNA_FUERA, `rmse_loo_m_s`,
`rmse_loo_media_m_s`, `mejora_frente_media_pct`, `pico_validado`, `mejora_minima_pct`, `etiqueta`}; y `tau_propias`
{`regla` FF2, `activo`, `estado` (DESACTIVADO | SIN_DATOS | POCOS_DATOS | SIN_AJUSTE | EN_BORDE | SIN_MEJORA | PROPIAS),
`aplicadas`, `en_borde`, `parejas_probadas`, `parejas_validas`, `parejas_zona`, `tau_forma_d`, `tau_fatiga_d`,
`intervalo_forma_d` [mín, máx], `intervalo_fatiga_d`, `p0_m_s`, `k1`, `k2`, `rmse_loo_m_s`, `rmse_loo_defecto_m_s`,
`mejora_pct`, `texto`, `parametros` (con `etiquetas`), `evidencia`, `nota`}. Opción nueva `respuesta_carga.tau_propias`
(false o `{activo, min_v200, tau_forma_min_d, tau_forma_max_d, paso_forma_d, tau_fatiga_min_d, tau_fatiga_max_d,
paso_fatiga_d, mejora_minima_pct, zona_pct, aplicar}`; rejilla ≤ 2000 parejas). Campos sin dato: `null`.

**Training 1.36.0 (motor 2.0.0-dev78, KB 1.65.0):** bloque nuevo `estado.respuesta_carga` (FF1, ficha 12): `regla` FF1,
`activo`, `disponible`, `estado` (DESACTIVADO | SIN_DATOS | POCOS_DATOS | NO_IDENTIFICABLE | AJUSTADO), `fuente_carga`
(TRIMP | CARGA_EXTERNA), `v200_puntos`, `dias_cubiertos`, `sesiones_trimp_rellenadas`, `p0_m_s`, `k1`, `k2`, `ee_k1`,
`ee_k2`, `r2`, `rmse_m_s`, `r_forma_fatiga`, `forma_hoy`, `fatiga_hoy`, `efecto_neto_m_s`, `v200_prevista_m_s`,
`v200_ultima_m_s`, `pico_sin_carga` {`dias`, `v200_m_s`, `ganancia_m_s`}, `proyeccion[]` {`dias`, `v200_m_s`},
`serie[]` {`fecha`, `id`, `v200_m_s`, `forma`, `fatiga`, `ajustada_m_s`}, `texto`, `notas`, `parametros` (con
`etiquetas`), `evidencia` y `nota`. Opción nueva `respuesta_carga` (false o `{tau_forma_d, tau_fatiga_d, dias_ajuste,
dias_carga, min_v200, min_dias, r_max, horizonte_dias, min_fraccion_trimp, fuente}`). Campos sin dato: `null`.

**Training 1.34.0 (motor 2.0.0-dev76, KB 1.63.0):** bloque nuevo `estado.simetria_tendencia` (SY1, ficha 12): `regla`
SY1, `activo`, `disponible`, `estado` (SIN_DATOS | POCOS_DATOS | ESTABLE | CAMBIO_PUNTUAL | CAMBIO_PERSISTENTE), `nivel`
INFO, `cambia_estado` false, `validado` false, `aire` TROTE, `ultima` {`id`, `dia`, `superficie`, `ventanas`,
`similitud_mitades`} (`null` sin sesión apta reciente), `amplitud` y `temporal` {`valor`, `linea_base`, `dispersion`,
`suelo_usado`, `z`, `cambio`, `sesiones_mismo_sentido`}, `comparables[]` (id), `evaluadas_persistencia`,
`primera_excluida`, `coincide_valoracion`, `serie[]` {`id`, `dia`, `superficie`, `ventanas`, `log_cociente_amplitud`,
`asimetria_temporal`, `z_amplitud`, `z_temporal`}, `parametros` (con `etiquetas` y `calibrado` false), `evidencia` y
`texto`. El resumen de sesión añade `simetria_trote` = [imu, ventanas, ln(A1/A2) mediano, IQR, asimetría temporal,
similitud de mitades] (solo si el análisis trae el grupo TROTE de `simetria`). Opción nueva `simetria_tendencia`. Campos
sin dato: `null`.

**Training 1.33.0 (motor 2.0.0-dev75, KB 1.62.0):** bloque nuevo `estado.saturacion_cincha` (SAT2, ficha 13): `regla`,
`activo`, `disponible`, `estado` (SIN_DATOS | POCOS_DATOS | DESPRECIABLE | OCASIONAL | FRECUENTE), `nivel` INFO,
`cambia_estado` false, `validado` false, `indicador_del_sensor` true, `sugerir_16g`, `desde_dia`, `hasta_dia`, `rapidas` y
`resto` {`sesiones`, `con_tramos_no_fiables`, `fraccion_no_fiable`, `fraccion_no_fiable_max95`, `muestras_galope`,
`saturadas_galope`, `saturadas_pct`, `tramos_galope`, `tramos_no_fiables`, `peor_tramo_pct`, `zancadas_pico_no_fiable`},
`por_superficie[]` {`superficie`, `rapidas`, `con_tramos_no_fiables`}, `serie[]` {`id`, `dia`, `superficie`, `v_max`,
`rapida`, `saturadas_pct`, `peor_tramo_pct`, `tramos_galope`, `tramos_no_fiables`, `zancadas_pico_no_fiable`},
`parametros` (con `etiquetas` y `calibrado` false), `evidencia` y `texto`. El resumen de sesión añade
`trabajo_pista.saturacion_galope` = [muestras de galope, saturadas, tramos, tramos no fiables, peor tramo %, zancadas con
pico no fiable] (solo con SAT1 evaluada). `semana_siguiente.explicacion` añade `desviacion_linea_base` (EX9, ficha 12):
`regla`, `estado` (DISPONIBLE | SIN_DATOS | DESACTIVADO), `motivo`, `sesion`, `fecha`, `metricas[]` {`regla` A7 | A8,
`metrica` zancada_v1_m | zancada_v2_m | v_ultimos_600m, `unidad`, `ultima`, `linea_base`, `n_linea_base`, `cambio`,
`umbral`, `bajo_umbral_3_ultimas`, `estado` SIN_LINEA_BASE | DENTRO | POR_ENCIMA | BAJO_UMBRAL | ALERTA_ACTIVA},
`texto`, `dias_max`, `etiqueta`, `validado` false; el `porque` de los rápidos propuestos lleva la frase y hay pauta nueva
`PLANIFICADOR_EX9`. Opciones nuevas `saturacion_cincha` y `planificador.explicacion.desviacion_dias`. Campos sin dato: `null`.

**Training 1.31.0 (motor 2.0.0-dev73):** `semana_siguiente.explicacion` añade `proyeccion_semanas` (EX8; `null` con
`planificador.explicacion.horizonte_semanas: 0`): `disponible`, `motivo`, `semanas_horizonte`, `supuesto`,
`semana_tipo` {`dias_rapido`, `galope_m`, `canter_m`}, `carreras_en_horizonte`, `carreras_sin_distancia`, `estado`
(DENTRO | CERCA | SUPERA | SIN_DATOS; `null` si no disponible), `texto`, `semanas[]` {`semana`, `desde`, `hasta`,
`galope_m`, `canter_m`, `reglas[]` {`regla` A1_CANTER_30D | A2_GALOPE_30D | A3_RAMPA | PLANIFICADOR_P5 |
A6B_POCO_GALOPE_60D | A6C_COCIENTE_GALOPE, `valor`, `umbral`, `cerca`, `unidad` (M | COCIENTE | M_DIA | DIAS),
`estado`, `motivo`}}, `primera_semana[]` {`regla`, `cerca`, `supera`, `supera_hasta`}, `etiqueta` y `validado` false.
En `parametros`: `horizonte_semanas` y `horizonte_a6b_cerca_dias` con etiqueta I. Pauta nueva `PLANIFICADOR_EX8`.
Campos sin dato: `null`.

**Training 1.30.0 (motor 2.0.0-dev72):** `semana_siguiente.explicacion` añade `proyeccion_60d` (lista; `null` con
`planificador.explicacion.proyeccion_60d: false`) con `regla` A3_RAMPA | PLANIFICADOR_P5 | A6C_COCIENTE_GALOPE |
A5A6_VUELTA, `desde`, `hasta`, `realizado_m`, `propuesto_m`, `proyectado_m`, `anterior_30d_m` (A3),
`media_fuera_ultimo_mes_m_dia` (P5), `valor`, `umbral`, `cerca`, `unidad` (COCIENTE | M_DIA | DIAS), `margen_m` (A3, P5),
`dias_galope_60d` y `dias_galope_90d` (A6C), `primer_rapido` (A5A6), `estado` (DENTRO | CERCA | SUPERA | SIN_DATOS),
`etiqueta`, `motivo` y `texto`; además `carreras_con_distancia` y `carreras_galope_m`, y en `parametros`
`proyeccion_60d`, `a6c_margen_cerca` y `carrera_fraccion_galope` con sus etiquetas. Pautas nuevas `PLANIFICADOR_EX4`,
`PLANIFICADOR_EX5` y `PLANIFICADOR_EX6`. La opción `carreras_previstas` admite objetos `{fecha, distancia_m}`. Campos sin
dato: `null`.

**Training 1.22.0 (motor 2.0.0-dev59):** `semana_siguiente` añade `explicacion` (capa 3): `disponible`, `confianza` y
`confianza_datos` (`ALTA` | `MEDIA` | `BAJA`), `limitada_por` (`SEMANAS_CON_DATOS`, `COBERTURA_CARGA`, `EDAD`,
`RAZA_EXTRAPOLADA`, `SIN_CALIBRAR`), `texto`, `semanas_ventana`, `semanas_con_datos`, `sesiones_28d`,
`sesiones_28d_con_carga`, `cobertura_carga_28d`, `dias_historia`, `edad_conocida`, `raza`, `proyeccion_30d` (lista con
`regla` A1_CANTER_30D | A2_GALOPE_30D, `metrica`, `desde`, `hasta`, `realizado_m`, `propuesto_m`, `proyectado_m`,
`umbral_m`, `cerca_m`, `estado` DENTRO | CERCA | SUPERA | SIN_DATOS, `etiqueta`, `motivo`), `carreras_sin_distancia`,
`v200` (`estado` SUBE | ESTABLE | BAJA | SIN_DATOS, `ultima`, `referencia`, `n_referencia`, `cambio_pct`, `te_pct`,
`autoriza_subir_carga` siempre false), `parametros` con `etiquetas`, `validado` (false) y `nota`. Cada día propuesto
añade `evidencia`, `por_que` y `dias_desde_esfuerzo` (null si no hay esfuerzo previo); los días realizados no los
llevan. Pautas nuevas `PLANIFICADOR_EX1` (proyección CERCA o SUPERA) y `PLANIFICADOR_EX3` (V200 sube). Con
`planificador.explicacion: false` no sale nada de esto. Campos sin dato: `null`.

**Training 1.4.0 (motor 2.0.0-dev37):** `semana_siguiente` añade `semana_calendario` (bool), `planifica_desde`
(AAAA-MM-DD) y `rapidos_hechos`; cada día de `dias` añade `realizado` (bool: día pasado, lo hecho según las sesiones) y, desde 2.0.0-dev38, `rapido_hecho_m` (metros de galope rápido hechos ese día; `null` sin datos de carga). Con la
semana natural (por defecto) `desde`/`hasta` son el lunes y el domingo. Opción `planificador.semana_calendario` (true/false).

**Training 1.3.0 (motor 2.0.0-dev35):** `estado.planificador` añade `semana_siguiente` (capa 2 del planificador,
`validado: false`, nunca cambia el estado): `disponible` (y `motivo` si no lo está), `desde`, `hasta`, `fase` (NORMAL |
POTRO_2_ANOS | REINCORPORACION_LENTA | REINCORPORACION_RAPIDO), `limitada`, `edad_anos`, `edad_origen`
(FECHA_NACIMIENTO | EDAD_ANOS | null), `raza`, `rapidos_objetivo`, `rapidos_propuestos`, `dias_lentos_bloque`,
`vuelta_rapido`, `semanas_preparacion`, `rapido_ref_m`, `rapido_max_m`, `p5_media_60d_m`, `p5_p75_m`,
`dias_desde_descanso`, `dias[]` (`fecha`, `tipo` RAPIDO | LENTO | SUAVE | LIBRE | CARRERA, `motivo`, `rapido_max_m`,
`reglas[]`), `pautas[]` (`regla`, `texto`, `evidencia`), `parametros` (con `etiquetas`) y `nota`. Campos sin dato:
`null`. Opciones nuevas: `planificador` (true/false u objeto), `fecha_nacimiento`, `edad_anos` (ficha 12, §5 ter).

`avo-equine-analysis` v2 añade `sesion.inicio_utc` (primera época GNSS con fecha y hora UTC, o `null`).

## Bloque `trabajo_pista` (AVO Track Work 1.0.0: entrenamiento de caballos de carreras) — ficha 13
Opciones de `avo_eq_analyse_ex`: `raza` (GENERICO | PSI | ARABE), `parcial_m` (200; 201.168 = furlong), `signo_mano` (0 | 1 | −1),
`recorrido` ({`nombre`, `salida` / `meta` / `salida_meta`: {`a`, `b`: [lat, lon], `sentido`}, `geocerca`: [[lat, lon], …]}) o `plan_geocercas` (objeto de `geocercas.json`).
`trabajo_pista`:
- `modulo` = `AVO_TRACK_WORK`, `perfil`;
- `cincha`: `escala`, `lsb_por_g`, `calidad_vertical`, `sentido_avance_confirmado`, `vedba_media_g`, `carga_vedba_g_min`,
  `vedba_por_aire_g`, `giros`, `giros_por_aire`, `muestras_saturadas`;
- `base_cientifica.carga_externa` (KB 1.30.0, CG2): `regla`, `escala` (ABSOLUTAS_PSI | RELATIVAS_V_CARRERA), `etiqueta`,
  `bandas[]` (`banda` LENTO…RAPIDO_4, `v_min`, `v_max`, `distancia_m`, `tiempo_s`), `v_rapido_m_s`, `rapido_m`, `nota`;
- `zancadas`: medianas y `lista` con t0, t1, f_hz, v, l_m, pico_v_g, desp_v_m, vedba_g, rasgo_lateral, giro_deg_s, mano y curva;
- `mano`: `signo`, `calibracion`, `acuerdo_curvas`, zancadas por mano, `cambios`, `mano_de_fuera_en_curva_pct`;
- `trabajos`: distancias, `v_max`, `mejor_200m_s` y `lista` con, para cada trabajo: tipo, velocidades, `parciales`, `mejores`,
  últimos 200/400 m, `indice_caida_pct`, zancada a la máxima, `ajuste_f`, `ajuste_l`, `referencia`, mano,
  `recuperacion_hasta_paso_s`, `pausa_hasta_siguiente_s` y `v_media_pausa`;
- `recorrido` (`null` sin líneas): `nombre`, `distancia_salida_meta_m`, `dentro_geocerca_pct`, `mejor_pasada_s`, `cruces` (línea, t, sentido, cuenta) y `pasadas` (mismo formato que los trabajos, con tipo `PASADA`);
- `fases`: `base` (`VELOCIDAD` o `LINEAS`), `calentamiento`, `trabajo` y `vuelta_a_la_calma`, cada una con duración, distancia y segundos parado, al paso, al trote y al galope (`null` si no hay trabajos);
- `series`: `repeticiones`, `rapidas`, `caida_v_max_pct`, `caida_zancada_pct`, `recuperacion_media_s`, `calentamiento_corto`;
- `eventos`;
- `avisos`.

El resumen `avo-training-session` añade `trabajo_pista` (con `sesion`) y la carga de la historia añade `vedba`, `aguda_vedba`, `cronica_semanal_vedba` y `acwr_vedba`.
