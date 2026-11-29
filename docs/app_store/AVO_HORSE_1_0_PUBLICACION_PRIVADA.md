# AVO Horse 1.0: publicación privada en la App Store

Fecha: 29/11/2026. Estado: **compilado en CI; pendiente de verificar en un iPad real y de enviar a revisión**.

## Qué trae la 1.0 (todo añadido; no se ha quitado ninguna función)
- **Manifiesto de privacidad** `PrivacyInfo.xcprivacy` (obligatorio en App Store desde el 1/5/2024): UserDefaults CA92.1,
  fechas de archivos C617.1 y 3B52.1, reloj del sistema 35F9.1; datos recogidos declarados (correo de la tarjeta,
  entrenamientos subidos y posiciones GNSS) sin rastreo.
- **Informes de diagnóstico (MetricKit)**: cierres, bloqueos y arranques lentos que entrega iOS, guardados en
  `diagnosticos/` y compartibles desde Configuración.
- **Cuadra hoy** en el Dashboard: semáforo por caballo (Normal / Vigilar / Limitar) con hoy, rápidos de la semana y
  próximo rápido; abre la ficha del día.
- **Calendario con cumplimiento**: contorno rojo = recomendado pendiente; verde = según lo recomendado; ámbar = distinto;
  rojo relleno = recomendado y no hecho; leyenda bajo el calendario.
- **Pautas en lenguaje del entrenador** («72 h entre trabajos rápidos (RT1)») en fichas e informes PDF; en la app, con el
  modo entrenador.
- **Modo entrenador** (Configuración): oculta GPS y Motor de la barra del entrenamiento. Apagado por defecto.
- **«Cómo funciona AVO»**: pantalla de sensores → unidad → red → motor → entrenador con tarjetas iluminadas y flujo animado
  (respeta «Reducir movimiento»).
- **Pulso plegado** en Datos clave cuando la sesión no tiene ECG.

## Antes de enviar (lo hace el usuario)
1. TestFlight: instalar la build de la 1.0 en el iPad y probar arranque, Dashboard, Calendario, una ficha con PDF,
   Configuración › Cómo funciona AVO. Esto es «verificado en hardware real»; el CI no lo cubre.
2. App Store Connect › App › **Privacidad de la app**: declarar lo mismo que el manifiesto: Correo electrónico,
   Otro contenido del usuario y Ubicación precisa → vinculados al usuario, **sin rastreo**, finalidad «Funcionalidad de
   la app».
3. **URL de la política de privacidad**: la de `docs/legal/PRIVACIDAD_AVO_HORSE.md` en GitHub (repositorio público).
4. Capturas de iPad 13" (2064 × 2752 o 2752 × 2064): Dashboard con Cuadra hoy, Calendario, Datos clave, Mapa, ficha PDF.
5. **Cuenta de demostración** para la revisión: la app trae caballos de demostración; si el revisor necesita la nube,
   dar una tarjeta AVO de prueba en las notas (nunca en el repositorio).

## Distribución privada: dos caminos
- **App no listada (recomendado)**: la app pasa la revisión normal pero no aparece en búsquedas; solo se instala con el
  enlace directo. Hay que enviarla a revisión con una nota en «Notas para la revisión» que diga que es para distribución
  no listada y, después, enviar el formulario de solicitud de app no listada. Apple rechaza las apps en estado beta o de
  prueba. Las versiones futuras siguen siendo no listadas.
- **App personalizada (Apple Business Manager)**: en «Precios y disponibilidad › Métodos de distribución» elegir
  **Privada** y añadir las organizaciones (requiere que la cuadra tenga Apple Business Manager).

### Texto propuesto para las notas de revisión
> AVO Horse is a professional telemetry tool for racehorse trainers (GNSS RTK, girth IMU and ECG sensors made by AVO).
> It is intended for **unlisted distribution** to the trainers who use AVO hardware. Demo horses and sessions are bundled,
> so every screen can be reviewed without the hardware: open «Dashboard», «Calendario», any demo training › «Resumen» and
> «Mapa». Bluetooth/Wi-Fi are only used to download from the AVO watch.

### Formulario de app no listada (resumen para rellenar)
- Problema que resuelve: análisis de entrenamientos y planificación semanal de caballos de carreras con el hardware AVO.
- Por qué no listada: solo útil para entrenadores con sensores AVO; no es para el público general.

## Lo que NO se ha tocado (avisar antes de cambiarlo)
Workflows de CI, firmas, `Info.plist`, número de build de TestFlight y `MARKETING_VERSION` (ya es `1.0.0` en
`project.yml`). El manifiesto es un archivo nuevo de recursos.

## Pendiente para una 1.0.1
- Informe PDF de una página para el propietario (resumen del mes del caballo).
- Revisar en el iPad el tamaño de «Cuadra hoy» con más de 8 caballos.
