/**
 * @file    BasicCurrent.ino
 * @brief   Rampa 4 -> 20 mA cada 3 s: la forma recomendada de usar la librería.
 *
 * - Sin delay(): el tiempo se mide con millis().
 * - update() en cada vuelta de loop() alimenta el watchdog del chip.
 * - La rampa vive en un arreglo: nunca se escribe 0 mA (que parece cable roto).
 *
 * En el multímetro: 0,40 / 0,80 / 1,20 / 1,60 / 2,00 V, cada uno estable 3 s.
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

float   rampSteps[]       = {4.0f, 8.0f, 12.0f, 16.0f, 20.0f};
const uint8_t STEP_COUNT  = sizeof(rampSteps) / sizeof(rampSteps[0]);   // = 5
uint8_t arrayIndex        = 0;
unsigned long lastChange  = 0;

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
  DAC161.write(rampSteps[0]);
  Serial.print("Inicia la rampa en ");
  Serial.print(rampSteps[0]);
  Serial.println(" mA");
  lastChange = millis();
}

void loop()
{
  if(millis() - lastChange >= 3000)          // resta: funciona aunque millis() se desborde
  {
    lastChange = millis();
    arrayIndex += 1;
    if(arrayIndex >= STEP_COUNT) arrayIndex = 0;
    DAC161.write(rampSteps[arrayIndex]);
    Serial.print(lastChange);
    Serial.print(" ms | ");
    Serial.print(rampSteps[arrayIndex]);
    Serial.println(" mA");
  }
  DAC161.update();                           // SIEMPRE: mantiene vivo el watchdog
}
