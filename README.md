# AVO Performance Horse — desarrollo unificado

Repositorio único de AVO Performance Horse: apps (Android, Windows, iPad), motor C++17, firmware (pecho, espalda,
cincha) y hardware (CAD y PCB). **Asistentes: empezad por [`AGENTS.md`](AGENTS.md).**

## Rama activa

**`develop/avo-performance-horse`** es la única rama de integración. `main` y las ramas históricas no representan el
estado actual.

## Versiones vigentes y descargas

- **Tabla única de versiones:** [`docs/ESTADO_DESARROLLO_Y_VERSIONES.md`](docs/ESTADO_DESARROLLO_Y_VERSIONES.md).
- **Descarga directa de lo último:** release [`descargas`](https://github.com/avotattoocastro-creator/apk_android_avo/releases/tag/descargas)
  ([`VERSIONES.txt`](https://github.com/avotattoocastro-creator/apk_android_avo/releases/download/descargas/VERSIONES.txt)).
- **PROTOTIPO** = placas de desarrollo sin PCB propia (pecho Waveshare, espalda Heltec, cincha XIAO).
  **BETA** = PCB propia (cincha PCB REV D, casco V5, DOCK V1, espalda V4).

Resumen (17/11/2026): pecho PROTOTIPO 3.7.10 · espalda PROTOTIPO 3.14.7 · cincha PROTOTIPO 0.4.3 / 0.5.0 (ECG) ·
cincha BETA 0.6.0 · Android 2.15-gnss-dev2 (vc 49) · Tarjetas 1.4 · AVO Update 2.3.1 · Windows V2 PRO · iPad 1.0 + LIVE (TestFlight) ·
motor 2.0.0-dev79 (FF2: la respuesta a la carga busca las constantes de forma y fatiga propias de cada caballo y comprueba, dejando cada V200 fuera, si el modelo predice mejor que la media; si no, avisa de que el pico previsto no está validado; en sombra y sin calibrar; dev78 FF1: la historia relaciona la carga de cada sesión con la V200 del propio caballo (modelo forma–fatiga) y dice qué V200 se espera mañana y en cuántos días sería la más alta si se afloja, informativo y sin calibrar; dev77 EX10: compara, semana a semana, lo que propuso el planificador con lo que se hizo y dice si la cuadra hace más o menos rápidos que la pauta, informativo y sin calibrar; dev76 SY1: la historia compara la simetría de la cincha al trote con lo habitual del caballo en la misma superficie y avisa si se sale, informativo y sin calibrar; dev75 SAT2: la historia cuenta cuántos trabajos rápidos saturan la cincha de ±8 g y avisa si conviene ±16 g en la BETA; EX9: cada rápido propuesto dice cómo salió la última sesión frente a lo habitual del caballo (zancada y últimos 600 m) y pide revisarlo si quedó por debajo; informativo y sin calibrar; dev74 RB1-CF: las marcas de recuperación de la FC (τ, tiempo hasta 100 lpm y FC del trote fijo) dicen si el cambio cabe en la variación habitual del caballo; CG1-FB: FC parado en la pista como FC de reposo propia del TRIMP, en sombra; informativo y sin calibrar; dev73 EX8: si el entrenador repite la semana tipo, el plan dice en qué semana saltaría cada regla de carga (canter y galope de 30 d, subida brusca, acumulado de 60 d, poco galope y frecuencia del galope); informativo y sin calibrar; dev72 EX4–EX7: antes de dar la semana, el plan dice si los rápidos propuestos harían saltar la subida brusca de 30 d, el acumulado de 60 d, la frecuencia del galope o una vuelta tras descanso, y cuántos metros caben; las carreras previstas con distancia cuentan como galope; informativo y sin calibrar; dev71 PL3B/PL4B: en la playa, la zancada frente a la velocidad se calcula con cada zancada de la cincha y el golpe vertical de la cincha a la misma velocidad se compara entre franjas y con la última sesión; informativo y sin calibrar; dev70: VC1–VC3, ZF2 y OB2 activadas por decisión del usuario; OB1–OB3: modelo de hueso publicado que además de sumar carga tiene en cuenta que el hueso se adapta y se repara; dice si en 28 días se acumula o se repara y compara seguir igual, solo canter o descansar; informativo, sin calibrar y sin cambiar el índice oficial; ZF1/ZF2: el índice de fatiga ósea se recalcula aparte con las zancadas que mide la cincha en lugar de las del modelo, y se da el factor propio de cada caballo; el índice oficial no cambia, informativo y sin calibrar; VC1: la regla combinada de Verheyen —mucho canter y mucho galope en los mismos 30 días— se calcula y se enseña junto a lo que dicen hoy A1 y A2, sin cambiarlos hasta que el usuario lo apruebe; WU3B: se avisa cuando el calentamiento fue mucho más fuerte o más suave que el habitual con la misma distancia, porque cambia la FC del trabajo; los dos informativos y sin calibrar; PA1/PA2: perfil de aceleración de cada sesión a partir del GNSS —aceleración teórica inicial, velocidad teórica máxima y potencia de aceleración— y su comparación con las sesiones parecidas del propio caballo; informativo y sin calibrar; RI1: los cortes cortos de la señal GNSS en movimiento, de hasta 3 s, se rellenan con la cadencia de la cincha para saber cuánta distancia se perdió; informativo y sin calibrar, la distancia de la sesión no cambia; ZT2: la zancada por tramos de cada sesión se compara con la habitual del caballo a la misma velocidad, al trote y al galope, y avisa si se acorta de forma sostenida; informativa y sin calibrar; SAT1: los picos de la cincha en los tramos de galope con más del 0,1 % de muestras en el límite de ±8 g se marcan como no fiables; PE4: variación habitual del peso de cada caballo y aviso si el corte del 2 % queda dentro de ella; las dos informativas y sin calibrar; ZT1: longitud de zancada media por tramos de 200 m al trote y al galope, con su incertidumbre, solo en recta y con un filtro de valores imposibles, informativa y sin calibrar; PPK aplicado al análisis, con la corrección suavizada para que el PPK FLOAT no alargue la distancia: si la sesión tiene PPK, sus posiciones FIX/FLOAT sustituyen a las del receptor en la distancia, los parciales, el mapa y la página GPS, sin calibrar con caballos; capa 3 del planificador: cada día de la semana propuesta dice por qué y con qué evidencia, la confianza de la propuesta según las semanas con datos, cuánto quedaría el canter y el galope de 30 días frente a los límites de Verheyen con ese plan, y que una mejora de la V200 no autoriza por sí sola a subir la carga, informativo y sin calibrar; EC1: latidos prematuros candidatos del ECG por fase con la recuperación primero y fiabilidad de lectura por fase, y tendencia propia por 1000 latidos tras el trabajo frente a lo habitual del caballo, informativo, sin calibrar y nunca un diagnóstico; TC5/PC4: coeficientes propios del caballo, cuánto le cambian el calor la V200 y el pulso a canter y el peso o el jinete los últimos 600 m y la zancada, informados y nunca aplicados, sin calibrar; CC1: coste cardíaco, latidos por km al trote, canter y galope medio frente a lo habitual del caballo a la misma velocidad, y V150, sin calibrar; STRIDE_V2: zancada por distancia RTK entre marcas de la IMU; ML1: mano de galope por sentido de la curva, recta y tiempo, sentido de la pista y tendencia propia solo con el signo fijado, experimental y sin calibrar; GO2–GO4: zancada ajustada por el going, fuente del going y mejora en firme, sin calibrar; SO3: peso del potro frente a su tendencia propia de crecimiento, sin calibrar; persistencia NV1: A7/A8 solo suben a VIGILAR con la caída en 3 sesiones comparables seguidas, y SO1 con la señal de comportamiento, sin calibrar; índice tendinoso heurístico: 7 componentes cualitativos del tendón flexor y banda por recuento, con el orden tendón/hueso por raza TA1/TA2, sin calibrar y nunca predicción de lesiones; prior poblacional ES1/ES3: V200 del caballo frente a su raza y edad, nunca por sexo, con línea base contraída y percentil, y FC pico frente a 220 ± 8 lpm, sin calibrar; pendiente PD1: perfil LLANO/SUBIDA/BAJADA/ONDULADO del trabajo desde la altitud RTK FIXED, «cuesta» en la ficha de campo y A7/A8/A9/VF/RB1 comparados solo con el mismo perfil, FC orientativa +4–6 lpm por 1 %, sin calibrar; calidad de la velocidad GNSS GN1: curvas de radio < 200 m y aceleraciones ≥ 0,5 m/s² marcadas como velocidad de confianza reducida, mesetas de la V200 marcadas y último 200 m comparado solo con la misma geometría, sin calibrar; error típico propio RB1/TE2/MV1: TE de cada medida del caballo en bloques de ≥ 3 sesiones iguales en ≤ 7 d y cambio mínimo detectable, usado por A9, sin calibrar; velocidad final relativa VF1–VF3: FS % del último 200 m y de los últimos 600 m frente al par propio del caballo y último 200 m junto a su DE propia, sin calibrar; peso corporal PE1–PE3: pesajes matinales en ayunas, mediana propia de 7 d, aviso con 2 % durante 3 mañanas y gracia de 3 d tras un transporte, coincidencia con A9 (SO1), sin calibrar; comparables por condiciones: temperatura ±5 °C, calor por WBGT, aclimatación, peso del jinete ±3 kg, mismo jinete y going en A7, A8, A9 y la cinética de la FC, sin calibrar; cinética de la FC: calentamiento, FC del trote fijo, τ de recuperación y THR100 como tendencia propia, sin calibrar; playa por franjas PL2–PL6: línea base propia por franja, efecto de la franja en la zancada, impactos relativos y marcas de suelo, A9 por franja, sin calibrar; calendario con recomendado frente a realizado; planificador en semana natural de lunes a domingo con lo realizado; planificador semanal capa 2: propuesta de la semana siguiente con P1–P7, RT1–RT3 y DM1–DM4, sin calibrar; carga de entrenamiento CG1–CG3: TRIMP con la FC del ECG, bandas de velocidad y EWMA 7/28 d, solo descriptiva; PPK con RTKLIB, `docs/PPK.md`; espalda 3.16.0 con RXM-RAWX; IMU de la cabeza del casco 5.0.0 contada aparte; ECG de la cincha 0.5.0: V200, VHRmax, recuperación, A9 y A11; ficha de campo, regla A4 y planificador; KB-1 1.31.0). Todo **compilado en CI**; nada de lo integrado desde el 12/11 está **verificado en hardware**.

<details><summary>Tabla antigua (22/10–09/11/2026, superada)</summary>


| Componente | Versión en código | Estado comprobado |
| --- | --- | --- |
| App Android **2.5-roles-dev2** + AVO Tarjetas **1.4-nfc-movil-dev1** (rama `feature/avo-license-nfc`, 09/11/2026) | Licencia de la app en la tarjeta NFC de usuario (firma ECDSA P-256 ligada al UID), por archivo cifrado o **activando el móvil con AVO Tarjetas por NFC (licencia ligada a ese móvil)**, con roles (jinete, entrenador, desarrollador, propietario, veterinario) que deciden las funciones; modo consulta al caducar | Ver [`docs/LICENCIAS_AVO.md`](docs/LICENCIAS_AVO.md); **no verificado en móvil** |
| App Android **2.7-borrado-reloj-dev1** (rama `feature/avo-ntrip-auto`, 03/11/2026) | Borrar entrenamientos del reloj con contraseña «AVO» (uno a uno o todos los ya guardados en el móvil) | **no verificado con el reloj** |
| App Android **2.6-ntrip-auto-dev3** (rama `feature/avo-ntrip-auto`, 02/11/2026) | «Calidad GNSS»: estado de los mensajes de calidad en la espalda y contadores de la espalda 3.13.12 (resumen pedido de nuevo, reinicios del receptor). dev2: mountpoint automático por posición; espera creciente entre reconexiones si el caster corta enseguida; edad de la corrección medida con el contador RTCM de la espalda; aviso de señal débil o reflejada en «Calidad GNSS» | dev2 vista en el móvil 02/11/2026 (edad de la corrección «hace 0,4 s», 1 reconexión); **dev3 no verificada** |
| App Android **2.5-roles-dev1** + AVO Tarjetas **1.3-registro-dev1** (rama `feature/avo-license-nfc`, 27/10/2026) | Licencia de la app en la tarjeta NFC de usuario (firma ECDSA P-256 ligada al UID) o por archivo cifrado, con roles (jinete, entrenador, desarrollador, propietario, veterinario) que deciden las funciones; modo consulta al caducar | Ver [`docs/LICENCIAS_AVO.md`](docs/LICENCIAS_AVO.md); **no verificado en móvil** |
| App Android AVO Performance Horse | **2.0** (`versionCode=12`) | Rediseño, mareas IHM y análisis; CI correcto [39998714393](https://github.com/avotattoocastro-creator/apk_android_avo/actions/runs/39998714393) (commit `049abc7`); **no verificado en móvil** |
| Motor de análisis AVO (Equine Intelligence Engine) | **1.1.0-dev1** en rama `feature/avo-equine-intelligence-engine` | Integrado en Android 2.1-motor y Windows; CI en verde (motor 40041495035, Android 40041494960, Windows 40041494972); **no verificado físicamente** |
| Módulo de mareas | Android 2.0 | Predicción oficial del IHM, coeficiente, sol y luna, Open-Meteo; lectura real no verificada en móvil |
| Metadatos marítimos de entrenamientos | Android 2.0 (IHM + Open-Meteo, cualquier fecha) | Persistencia y enriquecimiento de sesiones recientes incorporados; falta ensayo con sesión real |
| Firmware CHEST Waveshare ESP32-S3 | **V3.5.6** (última fuente/parche integrada) | Fuentes V3.5.4 y parches V3.5.5/V3.5.6 disponibles; no se afirma prueba de firma en hardware |
| Firmware CHEST V3.5.7 | **No integrado ni validado** | Pendiente de firmware receptor con validación ES256, control de versión y recuperación |
| AVO Signer Android | **V0.1 prototipo** | Código y vectores de prueba ES256 integrados; no es firma de producción |
| OTA desde la app Android | **Retirada en 2.0** | El firmware se instala con el programador USB |
| Firmware espalda y cincha | No integrados en esta rama | Pendientes de importar desde fuentes verificadas |
| Firmware CHEST pantalla **V3.7.2-rc1** (23/10/2026) | Siete franjas legibles sin LVGL, pantallas de carga y apagado | CI correcto [39965639870](https://github.com/avotattoocastro-creator/apk_android_avo/actions/runs/39965639870); **no verificado en el reloj** |
| Firmware espalda **3.10.2** (`firmware/back/V3_8_0`) | Heltec + ZED-F9P, RTK 8 Hz 4 constelaciones, perfil de precisión, batería, modo carga, cincha, ahorro de batería (3.10.2) | 3.10.1 en uso en la espalda; 3.10.2 **no verificada en la espalda** |
| Firmware CHEST **3.7.5-usb1** (`firmware/chest/V3_7_5_USB`, rama `feature/chest-usb-pc-sync`) | 3.7.5-rc5 + descarga de entrenamientos al PC por cable USB (protocolo AVO1, solo lectura) | CI de la rama; **no verificado en el reloj** |
| AVO Windows **V1.1** (`windows/`) | Detecta el reloj por USB, compara y descarga al PC los entrenamientos que faltan | Autopruebas en CI con el firmware real (transcripción) y reloj simulado; **no probado en PC real** |
| Firmware espalda **3.13.12** (vigilancia de NAV-SAT/SIG y de reinicios del receptor, rama `fix/back-3-13-12-nav-sig-watchdog`) / **3.13.11** (apagado del GPS con USB, rama `fix/back-3-13-11-usb-pololu-off`) / **3.13.10** (diagnóstico USB) / **3.13.9** (`firmware/back/V3_8_0`) | Heltec + ZED-F9P (UART1 RX=35/TX=33, Pololu: GPIO34 alta impedancia / LOW), GPS apagado con USB | Rama `fix/back-3-13-9-usb-gps-off`; **detección USB sin señal física** |
| Programador USB **2.1.0** (`usb-updater/`) | Instalación en pecho y espalda + lectura, identificación y copia completa de cualquier ESP32-S3 | CI correcto [40009097029](https://github.com/avotattoocastro-creator/apk_android_avo/actions/runs/40009097029); **no verificado con el pecho ni la espalda** |

</details>

## Documentación compartida (Claude y ChatGPT)

- [`AGENTS.md`](AGENTS.md): reglas para cualquier asistente (rama, documentación, restricciones del reloj como **no usar LVGL**).
- [`docs/REGISTRO_DE_CAMBIOS.md`](docs/REGISTRO_DE_CAMBIOS.md): **registro de todos los cambios**, con commits, CI y nivel de validación. Obligatorio en cada cambio.
- [`docs/ESTADO_DESARROLLO_Y_VERSIONES.md`](docs/ESTADO_DESARROLLO_Y_VERSIONES.md): matriz de versiones y niveles de validación.

## Estructura

- `app/`: aplicación Android Kotlin/Jetpack Compose, BLE, GNSS, entrenamientos y mareas.
- `core/`: protocolo compartido y pruebas JVM.
- `firmware/chest/V3_5_4/`: ZIP de fuentes del firmware base.
- `firmware/chest/V3_5_5/` y `V3_5_6/`: scripts de parche sucesivos.
- `firmware/chest/V3_7_2_UI/`: nueva pantalla del reloj (renderizador propio, sin LVGL) y parche mínimo de fases de apagado.
- `usb-updater/`: app Android independiente para programar el reloj por USB (ROM del ESP32-S3).
- `avo-signer/`: aplicación independiente para firmar paquetes OTA y documentación de seguridad.
- `docs/`: requisitos y estado de validación.
- `.github/workflows/`: compilaciones Android, CHEST y Signer.

## Compilación

La app Android usa `./gradlew --no-daemon :core:test :app:assembleDebug`. El flujo de CI Android incluye pruebas adicionales; los artefactos de GitHub Actions son APK de **depuración**, no publicaciones de producción. El último CI Android confirmado antes de fusionar las ramas es el del commit `3b05022b`; **la rama unificada necesita una ejecución de integración propia**.

[Acciones de GitHub](https://github.com/avotattoocastro-creator/apk_android_avo/actions)

## Seguridad OTA: límite actual

La verificación de firma en Android no sustituye la verificación en el dispositivo. **No desbloquear la instalación OTA firmada** hasta demostrar en el reloj la autenticación del manifiesto, integridad del BIN, coincidencia del hardware, anti-rollback, selección de partición y persistencia tras apagado/reinicio. El gestor Android mantiene `safeInstallationAvailable=false`. La herramienta Signer no debe incorporar claves privadas al repositorio.

## Funciones Android existentes

BLE/NTRIP, RTK/GNSS, sesiones SD, geocercas, visualización de entrenamientos, mapas, importación/exportación .avo, selección caballo/jinete, favoritos, DND y módulo de mareas. La presencia de código no implica que todas las funciones hayan pasado pruebas reales. La subida automática al servidor sigue requiriendo verificar el contrato HTTP configurado; no afirmar sincronización real si el servidor está `NotConfiguredServer`.

## Próximos criterios de aceptación

1. CI de integración de la rama unificada sin fallos.
2. Validación de tabla oficial de mareas con datos actuales y origen visible; no confundir referencia Santander con medición en El Regatón.
3. Prueba Android ↔ reloj físico: BLE, NTRIP, SD, entrenamiento, geocerca y reinicio.
4. Firmware V3.5.7 con verificación de firmas en el receptor, pruebas de rechazo y recuperación.
5. APK de distribución firmada con clave de publicación controlada, distinta de la APK debug.

No almacenar credenciales NTRIP, secretos de servidor, tokens ni claves privadas en GitHub.
