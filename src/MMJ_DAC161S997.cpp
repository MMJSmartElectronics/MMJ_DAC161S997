/**
 * @file    MMJ_DAC161S997.cpp
 * @brief   Implementación del driver DAC161S997 (InkaBUS 4-20MA).
 *
 * La documentación de la API pública está en MMJ_DAC161S997.h.
 * Aquí solo se comentan los detalles de implementación.
 *
 * Capas:
 *  - Comunicación: frame(), writeReg(), readReg()  -> único punto que toca el SPI.
 *  - API pública:  begin(), write*(), update(), set*(), diagnósticos, reset(), end().
 *
 * @author      MMJ Smart Electronics
 * @maintainer  MMJ Smart Electronics
 * @copyright   MIT License
 */
#include "MMJ_DAC161S997.h"

/// Instancia global (declarada con extern en el .h).
DAC161S997Class DAC161;

// ===========================================================================
// Capa de comunicación (privada)
// ===========================================================================

// Trama de 24 bits: 8 de comando + 16 de dato, MSB primero. SPI es full-duplex:
// devuelve los 24 bits recibidos por MISO. Los casts a uint32_t evitan el
// desborde en AVR, donde int es de 16 bits.
uint32_t DAC161S997Class::frame(uint8_t cmd, uint16_t data)
{
    if(spi_ == nullptr) return 0;
    spi_->beginTransaction(settings_);
    digitalWrite(cs_, LOW);
    uint32_t r = (uint32_t)spi_->transfer(cmd) << 16;
    r |= (uint32_t)spi_->transfer(data >> 8) << 8;
    r |= spi_->transfer(data & 0xFF);
    digitalWrite(cs_, HIGH);
    spi_->endTransaction();
    return r;
}

// Toda escritura válida reinicia el watchdog del chip: se registra el instante.
void DAC161S997Class::writeReg(uint8_t reg, uint16_t value)
{
    frame(reg, value);
    lastWriteMs_ = millis();
}

// Lectura en dos tramas: (reg | READ_BIT) prepara el dato y el NOP lo trae.
// El NOP también es una escritura válida, por eso actualiza lastWriteMs_.
uint16_t DAC161S997Class::readReg(uint8_t reg)
{
    frame(reg | DAC161_READ_BIT, 0x0000);
    uint16_t r = frame(DAC161_REG_NOP, 0x0000) & 0xFFFF;
    lastWriteMs_ = millis();
    return r;
}

// ===========================================================================
// Inicio
// ===========================================================================

// started_ = false al inicio: si un segundo begin() falla a medias, el objeto
// no queda marcado como listo con una configuración incompleta.
// Doble verificación: DAC_RES = 111 y ERR_CONFIG = valor de fábrica (detecta
// MISO suelto o pegado en 0xFF).
bool DAC161S997Class::begin(uint8_t csPin, SPIClass& spi, uint32_t clockHz)
{
    started_    = false;
    hasCode_ = false;
    cs_         = csPin;
    spi_        = &spi;
    settings_   = SPISettings(clockHz, MSBFIRST, SPI_MODE0);
    pinMode(cs_, OUTPUT);
    digitalWrite(cs_, HIGH);
    writeReg(DAC161_REG_RESET, DAC161_RESET_KEY);
    writeReg(DAC161_REG_NOP, 0x0000);
    uint8_t st = readStatus();
    if((st & DAC161_ST_DAC_RES) != DAC161_ST_DAC_RES) return false;
    if(st & DAC161_ST_FERR_STS) return false;
    if(readReg(DAC161_REG_ERR_CONFIG) != DAC161_DEF_ERR_CONFIG ) return false;

    errConfig_  = DAC161_DEF_ERR_CONFIG;
    errLow_     = DAC161_DEF_ERR_LOW;
    errHigh_    = DAC161_DEF_ERR_HIGH;
    timeoutMs_  = 100;
    started_    = true;
    return true;
}

// Leer STATUS borra LOOP_STS y FERR_STS en el chip: se guarda una copia que
// usan los diagnósticos.
uint8_t DAC161S997Class::readStatus()
{
    status_ = (uint8_t) readReg(DAC161_REG_STATUS);
    return status_;
}

// ===========================================================================
// Salida de corriente
// ===========================================================================

// Único punto que escribe DACCODE: valida started_ y guarda la copia sombra
// (code_) para que reset() pueda restaurar la última corriente.
bool DAC161S997Class::writeCode(uint16_t code)
{
    if(!started_) return false;
    writeReg(DAC161_REG_DACCODE, code);
    code_ = code;
    hasCode_ = true;
    return true;
}

// I = 24 mA × code / 65536. Se recorta en float ANTES de convertir: 24 mA daría
// 65536, que no cabe en uint16_t (convertirlo sería comportamiento indefinido).
bool DAC161S997Class::write(float mA)
{
    if(mA < 0.0f || mA > 24.0f)  return false;
    float c = mA * (65536.0f / 24.0f) + 0.5f;
    if(c > 65535.0f) c = 65535.0f;
    return writeCode((uint16_t)c);
}

// 0..100 % -> 4..20 mA. Reutiliza write() (validación en un solo lugar).
bool DAC161S997Class::writePercent(float percent)
{
    if(percent < 0.0f || percent > 100.0f)  return false;
    float mA = 4.0f + percent * (16.0f/100.0f);
    return write(mA);
}

// ===========================================================================
// Watchdog del SPI
// ===========================================================================

// Envía un NOP solo si pasó la mitad del timeout. La resta (millis() - t)
// sigue funcionando cuando millis() se desborda (~49 días).
void DAC161S997Class::update()
{
    if(!started_) return;
    if(millis() - lastWriteMs_ >= timeoutMs_ / 2)
    {
        writeReg(DAC161_REG_NOP, 0x0000);
    }
}

// El valor del enum ES el campo SPI_TIMEOUT[2:0]: no hay cálculo ni validación
// de rango (un valor inválido no compila). Se modifica la copia sombra con el
// patrón (reg & ~MASK) | ((valor << POS) & MASK) y se escribe completa.
// timeoutMs_ = (n + 1) × 50 ms lo usa update() para saber cuándo enviar el NOP.
bool DAC161S997Class::setTimeout(DAC161Timeout t)
{
    if(!started_) return false;
    uint8_t n = (uint8_t)t;
    errConfig_ = (errConfig_ & ~DAC161_CFG_TIMEOUT_MASK) | ((n << DAC161_CFG_TIMEOUT_POS) & DAC161_CFG_TIMEOUT_MASK);
    writeReg(DAC161_REG_ERR_CONFIG, errConfig_);
    timeoutMs_ = (n + 1) * 50;
    return true;
}

// Lógica invertida del chip: MASK_SPI_TOUT = 1 desactiva el reporte.
bool DAC161S997Class::setWatchdog(bool enable)
{
    if(!started_) return false;
    if(enable)
    {
        errConfig_ &= ~DAC161_CFG_MASK_SPI_TOUT;
    }
    else
    {
        errConfig_ |= DAC161_CFG_MASK_SPI_TOUT;
    }
    writeReg(DAC161_REG_ERR_CONFIG, errConfig_);
    return true;
}


// ===========================================================================
// Niveles de falla
// ===========================================================================

// ERR_LOW / ERR_HIGH solo usan el byte alto: byte = mA × 256 / 24 (≈0,094 mA/paso).
// Redondeo hacia la zona de falla: ERR_LOW se trunca (hacia abajo) y ERR_HIGH
// sube con + 0.999f. Se usa 0.999f y no ceilf(): ceilf subiría también el
// "ruido" del float (21.0 -> 224.00002 -> 225), y 0.999f solo sube decimales reales.
// Límites: ERR_LOW <= 0x80 (12 mA), ERR_HIGH <= 0xFF. Se recorta en float
// antes de convertir a uint8_t (convertir un float que no cabe es indefinido).
bool DAC161S997Class::setErrorLevels(float lowmA, float highmA)
{
    if(!started_) return false;
    if(lowmA  < 0.0f  || lowmA > 12.0f) return false;
    if(highmA < 12.0f || highmA > 24.0f) return false;
    float bLow  = lowmA  * (256.0f/24.0f);
    if(bLow > 128.0f) bLow = 128.0f;
    float bHigh = highmA * (256.0f/24.0f) + 0.999f;
    if(bHigh > 255.0f) bHigh = 255.0f;

    errLow_  = (uint16_t)((uint8_t)bLow)  << 8;
    errHigh_ = (uint16_t)((uint8_t)bHigh) << 8;
    writeReg(DAC161_REG_ERR_LOW, errLow_);
    writeReg(DAC161_REG_ERR_HIGH, errHigh_);

    return true;
}

// ===========================================================================
// Diagnósticos (usan la copia status_ del último readStatus())
// ===========================================================================

bool DAC161S997Class::loopError()
{
    return (status_ & DAC161_ST_CURR_LOOP_STS) != 0;
}

bool DAC161S997Class::loopErrorLatched()
{
    return (status_ & DAC161_ST_LOOP_STS) != 0;
}

bool DAC161S997Class::spiTimeout()
{
    return (status_ & DAC161_ST_SPI_TIMEOUT_ERR) != 0;
}

bool DAC161S997Class::errorLevelHigh()
{
    return (status_ & DAC161_ST_ERRLVL_PIN) != 0;
}

// ===========================================================================
// Reset y fin
// ===========================================================================

// Reset por software y reaplicación de la configuración desde las copias
// sombra. Orden: primero configuración, al final la corriente (si existe).
bool DAC161S997Class::reset()
{
    if(!started_) return false;
    writeReg(DAC161_REG_RESET, DAC161_RESET_KEY);
    writeReg(DAC161_REG_NOP, 0x0000);
    uint8_t st = readStatus();
    if((st & DAC161_ST_DAC_RES) != DAC161_ST_DAC_RES) return false;
    writeReg(DAC161_REG_ERR_CONFIG, errConfig_);
    writeReg(DAC161_REG_ERR_LOW, errLow_);
    writeReg(DAC161_REG_ERR_HIGH, errHigh_);
    if(hasCode_) writeCode(code_);
    return true;
}

// El CS se deja en alto (no INPUT): flotando, el chip podría leer tráfico
// de otros dispositivos del bus.
void DAC161S997Class::end()
{
    started_ = false;
    spi_ = nullptr;
}
