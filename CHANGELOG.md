# Changelog

Formato basado en [Keep a Changelog](https://keepachangelog.com/es-ES/1.1.0/) y [versionado semántico](https://semver.org/lang/es/).

## [0.1.0] - 2026-12-17
### Agregado
- Objeto global `DAC161` (y clase `DAC161S997Class` para más placas en el mismo bus).
- Salida: `write(mA)`, `writePercent(%)`, `writeCode(code)` con validación y recorte.
- Watchdog del SPI: `update()`, `setTimeout(DAC161Timeout)` con enum de 8 valores, `setWatchdog()`.
- Niveles de falla NAMUR NE43: `setErrorLevels()`, redondeo hacia la zona de falla.
- Diagnósticos: `readStatus()`, `loopError()`, `loopErrorLatched()`, `spiTimeout()`, `errorLevelHigh()`.
- `reset()` por software que restaura configuración y última corriente (copias sombra).
- Ejemplos: `BasicCurrent`, `SerialSetpoint`, `Diagnostics`, `ErrorLevels`.
- Guía de diseño y uso en PDF, adjunta al release.

### Pruebas
- ESP32-S3 (InkaLogic IA S3 Basic) + InkaBUS 4-20MA, lazo 12-24 VDC: todas las funciones públicas.
- Compilación de los ejemplos para ESP32, STM32 y AVR con `-std=gnu++11 -Wall -Wextra`: 0 errores, 0 advertencias.
