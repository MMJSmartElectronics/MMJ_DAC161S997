/**
 * @file    ErrorLevels.ino
 * @brief   Niveles de falla NAMUR NE43 con setErrorLevels() y reset() que restaura la configuración.
 *
 * Comandos por el monitor serie:
 *   f = congelar: deja de llamar a update(), vence el watchdog y la salida
 *       va a la corriente de falla (ERR_LOW con JP1 en GND, ERR_HIGH con VCC)
 *   n = normal: update() envía un NOP y la salida vuelve a 12 mA
 *   r = reset(): restaura niveles de falla y la última corriente
 *
 * Secuencia probada (JP1 en GND, multímetro en mA):
 *   inicio 12 -> f 3,56 -> n 12 -> r 12 -> f 3,56 (no 3,37: reset restauró ERR_LOW)
 * 3,6 mA se redondea a 3,5625 mA (resolución de 0,094 mA, hacia la zona de falla).
 *
 * Hardware probado: InkaLogic IA S3 Basic + InkaBUS 4-20MA (slot 3), lazo de
 * 12-24 VDC con R = 100 Ω en serie (1 mA = 0,1 V en el multímetro).
 * Ver extras/docs/esquematico_conexion.png
 *
 * @author  MMJ Smart Electronics
 */
#include <MMJ_DAC161S997.h>

// --- Pines ------------------------------------------------------------------
#if defined(ARDUINO_ARCH_ESP32)
  // InkaLogic IA S3 Basic (ESP32-S3), InkaBUS 4-20MA en el slot mikroBUS 3
  #define CS_PIN    9
  #define SCK_PIN   18
  #define MISO_PIN  8
  #define MOSI_PIN  3
  #define ERR_PIN   39       // ERRB (INT del mikroBUS)
#elif defined(ARDUINO_ARCH_STM32)
  // STM32 (p. ej. InkaLogic ARM Basic, STM32F446): SPI1 en PA5/PA6/PA7. Ajusta CS y ERR a tu slot
  #define CS_PIN    PA4
  #define ERR_PIN   PB0
#else
  // AVR (Arduino UNO): SPI fijo en D13/D12/D11
  #define CS_PIN    10
  #define ERR_PIN   2
#endif

bool freeze = false;

void setup()
{
  Serial.begin(115200);
  while(!Serial && millis() < 3000)          // USB CDC (ESP32-S3): esperar al monitor, máx. 3 s
  {
    delay(10);
  }

#if defined(ARDUINO_ARCH_ESP32)
  SPI.begin(SCK_PIN, MISO_PIN, MOSI_PIN);   // ESP32: pines configurables
#else
  SPI.begin();                               // AVR / STM32: pines del hardware
#endif

  bool res = DAC161.begin(CS_PIN);
  if(!res)
  {
    Serial.println("Error al inicializar el DAC161 (revisa CS, MISO y alimentación)");
    while(true) delay(100);
  }

  DAC161.setTimeout(DAC161_TIMEOUT_400MS);   // watchdog del SPI: 400 ms

  if(DAC161.setErrorLevels(3.6f, 21.0f)) Serial.println("Niveles de falla NAMUR: 3.6 / 21.0 mA");
  else                                    Serial.println("setErrorLevels: valores fuera de rango");

  DAC161.readStatus();
  Serial.print("JP1 en ");
  Serial.println(DAC161.errorLevelHigh() ? "VCC: la falla ira a ERR_HIGH (21 mA)"
                                         : "GND: la falla ira a ERR_LOW (3.6 mA)");

  DAC161.write(12.0f);
  Serial.print("El lazo de corriente inicia en ");
  Serial.print(12.0f);
  Serial.println(" mA");
  Serial.println("Comandos: f = congelar | n = normal | r = reset");
}

void loop()
{
  if(Serial.available() > 0)
  {
    char c = Serial.read();
    switch(c)
    {
      case 'f':
        freeze = true;
        Serial.println("Congelado: en ~400 ms la salida va a la corriente de falla");
        break;
      case 'n':
        freeze = false;
        Serial.println("Normal: update() envia un NOP y la salida vuelve a 12 mA");
        break;
      case 'r':
        if(DAC161.reset()) Serial.println("Reset OK: niveles de falla y corriente restaurados");
        else               Serial.println("Reset FALLO");
        break;
      default:                               // '\r', '\n' u otras teclas: se ignoran
        break;
    }
  }

  if(!freeze)
  {
    DAC161.update();
  }
}
