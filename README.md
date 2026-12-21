# MMJ_DAC161S997

Driver Arduino para el transmisor de lazo **4-20 mA** TI **DAC161S997**, usado en la placa **InkaBUS 4-20MA** de MMJ Smart Electronics.

```cpp
DAC161.begin(CS_PIN);
DAC161.write(12.0);      // 12 mA
DAC161.update();         // en loop(): mantiene vivo el watchdog del chip
```

- **Estilo Arduino:** objeto global `DAC161` listo para usar, como `Serial` o `ETH`.
- **Portable:** solo usa `Arduino.h` y `SPI.h`. Funciona en AVR, STM32 y ESP32.
- **Seguro:** watchdog del SPI activo, niveles de falla NAMUR NE43, validación de rangos y diagnóstico de lazo abierto.

## Hardware probado

![Banco de pruebas](extras/docs/esquematico_conexion.jpg)

InkaLogic IA S3 Basic (ESP32-S3) con la InkaBUS 4-20MA en el slot mikroBUS 3. El lazo es de 12-24 VDC, con una resistencia de 100 Ω en serie: el multímetro mide la caída de tensión, y **1 mA equivale a 0,1 V**.

| Señal | GPIO (InkaLogic IA S3 Basic) |
|---|---|
| CS | 9 |
| SCK | 18 |
| MISO | 8 |
| MOSI | 3 |
| ERRB (INT) | 39 (open-drain: usar `INPUT_PULLUP`) |

> **Placa no aislada:** con dos o más placas, usa **una fuente flotante por lazo**. Si las placas comparten la fuente o el 0 V, las corrientes de los lazos se mezclan por el GND del micro. La versión aislada no tiene esta limitación.

## Instalación

- **Library Manager:** busca `MMJ_DAC161S997`.
- **ZIP:** *Programa → Incluir biblioteca → Añadir biblioteca .ZIP*.

## Uso rápido

```cpp
#include <MMJ_DAC161S997.h>

void setup() {
  SPI.begin();                              // ESP32: SPI.begin(SCK, MISO, MOSI)
  if (!DAC161.begin(9)) { /* sin respuesta del chip */ }
  DAC161.setTimeout(DAC161_TIMEOUT_400MS);  // watchdog: 50…400 ms
  DAC161.write(4.0);
}

void loop() {
  DAC161.writePercent(50);                  // 50 % = 12 mA
  DAC161.update();                          // ¡siempre! y sin delay() largos
}
```

## API

| Función | Descripción |
|---|---|
| `begin(cs, spi = SPI, hz = 1000000)` | Reset y verificación del chip. El bus tiene que estar iniciado antes. |
| `write(mA)` / `writePercent(%)` / `writeCode(code)` | Fija la corriente: 0–24 mA / 0–100 % de 4–20 mA / código crudo. |
| `update()` | Envía un NOP si hace falta. Llamarla en cada vuelta de `loop()`. |
| `setTimeout(DAC161_TIMEOUT_xxxMS)` | Timeout del watchdog del SPI: de 50 a 400 ms. |
| `setWatchdog(false)` | Desactiva el watchdog. **Solo para pruebas de banco.** |
| `setErrorLevels(lowmA, highmA)` | Corrientes de falla. Se redondean hacia la zona de falla. |
| `readStatus()` | Lee STATUS una vez; las funciones de abajo usan esa copia. |
| `loopError()` / `loopErrorLatched()` | Lazo abierto ahora / desde la lectura anterior. |
| `spiTimeout()` / `errorLevelHigh()` | Venció el watchdog / JP1 está en VCC. |
| `reset()` | Reset por software. Restaura la configuración y la última corriente. |
| `end()` | Libera el driver. |

Con dos placas en el mismo bus: `DAC161S997Class salidaB;` y `salidaB.begin(CS2);`. Todos los CS deben estar en alto antes de la primera trama.

## Ejemplos

| Ejemplo | Qué muestra |
|---|---|
| `BasicCurrent` | Rampa 4→20 mA con `millis()` + `update()`: la forma recomendada. |
| `SerialSetpoint` | `12.5` (mA) o `50%` desde el monitor serie, para calibrar. |
| `Diagnostics` | STATUS, lazo abierto (en vivo y memorizado), JP1 y pin ERRB. |
| `ErrorLevels` | Niveles NAMUR con `setErrorLevels()`, y `reset()` que los restaura. |

## Jumper JP1 (ERRLVL)

| Posición | Al encender / ante una falla |
|---|---|
| GND (izquierda) | ≈3,37 mA de fábrica, o ERR_LOW (falla baja) |
| VCC (derecha) | ≈21,75 mA de fábrica, o ERR_HIGH (falla alta) |

## Documentación

- **Guía en PDF** (adjunta en [Releases](https://github.com/MMJSmartElectronics/MMJ_DAC161S997/releases)): teoría del lazo 4-20 mA, diseño de la API, C++ embebido portable y errores reales con su corrección.
- Datasheet del chip: <https://www.ti.com/product/DAC161S997>

## Licencia

MIT. Ver [LICENSE](LICENSE).

---
**MMJ Smart Electronics**
