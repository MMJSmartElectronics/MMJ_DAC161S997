/**
 * @file    Diagnostics.ino
 * @brief   Muestra el STATUS del chip una vez por segundo: lazo abierto, watchdog, JP1 y pin ERRB.
 *
 * Prueba: abre el lazo (apaga la fuente) y vuelve a cerrarlo.
 *   lazo abierto  -> CURR_LOOP_STS = 1, LOOP_STS = 1, ERRB = FALLA
 *   al cerrarlo   -> CURR_LOOP_STS = 0, LOOP_STS = 1  (lo recuerda)
 *   siguiente     -> todo en 0 (leer STATUS borra LOOP_STS)
 *
 * readStatus() se llama UNA vez por ciclo: las demás funciones usan esa copia.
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

unsigned long lastStatusRead = 0;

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

  pinMode(ERR_PIN, INPUT_PULLUP);            // ERRB es open-drain: necesita pull-up

  DAC161.write(12.00f);
  Serial.print("Inicia el lazo de corriente en ");
  Serial.print(12.00f);
  Serial.println(" mA");
}

void loop()
{
  if(millis() - lastStatusRead >= 1000)
  {
    lastStatusRead = millis();
    Serial.print("STATUS = ");
    Serial.print(DAC161.readStatus(), HEX);
    Serial.print(" | CURR_LOOP_STS = ");
    Serial.print(DAC161.loopError());
    Serial.print(" | LOOP_STS = ");
    Serial.print(DAC161.loopErrorLatched());
    Serial.print(" | SPI_TIMEOUT_ERR = ");
    Serial.print(DAC161.spiTimeout());
    Serial.print(" | JP1 = ");
    Serial.print(DAC161.errorLevelHigh() ? "VCC (falla alta)" : "GND (falla baja)");
    Serial.print(" | ERRB_PIN = ");
    Serial.println(digitalRead(ERR_PIN) ? "ok" : "FALLA");
  }
  DAC161.update();
}
