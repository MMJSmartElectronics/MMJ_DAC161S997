/**
 * @file    SerialSetpoint.ino
 * @brief   Fija la corriente desde el monitor serie: "12.5" (mA) o "50%" (de 4-20 mA).
 *
 * Útil para calibrar un PLC o un indicador.
 * - Lectura con readBytesUntil() sobre un buffer char (sin String).
 * - Serial.setTimeout(100): menor que la mitad del watchdog (400 ms).
 * - strtof() con puntero de fin: rechaza "abc", "12abc" o "%".
 * - Valores fuera de rango no cambian la salida.
 *
 * Monitor serie: 115200 baudios, "Nueva línea" o "Ambos NL & CR".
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

char bufferRx[16];

void setup()
{
  Serial.setTimeout(100);                    // readBytesUntil() nunca bloquea más de 100 ms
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
  DAC161.write(4.0f);
  Serial.print("Valor inicial en ");
  Serial.print(4.0f);
  Serial.println(" mA");
  Serial.println("Escribe un valor en mA (ej. 12.5) o en % (ej. 50%) y presiona Enter");
}

void loop()
{
  if(Serial.available() > 0)
  {
    size_t len = Serial.readBytesUntil('\n', bufferRx, sizeof(bufferRx) - 1);
    bufferRx[len] = '\0';                     // readBytesUntil() no termina el texto

    if(len > 0 && bufferRx[len - 1] == '\r') bufferRx[--len] = '\0';   // monitor en "NL & CR"

    if(len > 0)                              // una línea vacía se ignora
    {
      bool isPercent = (bufferRx[len - 1] == '%');
      if(isPercent) bufferRx[len - 1] = '\0';  // "50%" -> "50"

      char *fin;
      float valor = strtof(bufferRx, &fin);

      if(fin == bufferRx || *fin != '\0')     // no leyó nada, o sobró texto
      {
        Serial.println("Valor invalido");
      }
      else if(isPercent)
      {
        if(DAC161.writePercent(valor)) { Serial.print("OK -> "); Serial.print(valor); Serial.println(" %"); }
        else { Serial.println("Fuera de rango (0..100 %)"); }
      }
      else
      {
        if(DAC161.write(valor)) { Serial.print("OK -> "); Serial.print(valor); Serial.println(" mA"); }
        else { Serial.println("Fuera de rango (0..24 mA)"); }
      }
    }
  }

  DAC161.update();                           // siempre, aunque no lleguen comandos
}
