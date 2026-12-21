/**
 * @file    MMJ_DAC161S997.h
 * @brief   Driver Arduino para el transmisor de lazo 4-20 mA TI DAC161S997
 *          (placa InkaBUS 4-20MA).
 *
 * API estilo Arduino con un objeto global listo para usar, igual que ETH o SPI:
 * @code
 *   SPI.begin();
 *   DAC161.begin(CS_PIN);
 *   DAC161.write(12.0);      // 12 mA
 *   // en loop(): DAC161.update();
 * @endcode
 *
 * Portable: solo usa Arduino.h y SPI.h (AVR, STM32, ESP32).
 *
 * @author      MMJ Smart Electronics
 * @maintainer  MMJ Smart Electronics
 * @version     0.1.0
 * @date        2026-12-17
 * @copyright   MIT License
 *
 * @see Datasheet: https://www.ti.com/product/DAC161S997
 */
#pragma once

#include <Arduino.h>
#include <SPI.h>

/** @name Direcciones de registros (Tabla de registros del datasheet)
 *  @{ */
constexpr uint8_t DAC161_REG_XFER       = 0x01;   ///< Confirma escrituras en modo protegido (solo escritura)
constexpr uint8_t DAC161_REG_NOP        = 0x02;   ///< Sin operación; reinicia el watchdog del SPI
constexpr uint8_t DAC161_REG_WR_MODE    = 0x03;   ///< Modo de escritura (bit 0: PROTECT_REG_WR)
constexpr uint8_t DAC161_REG_DACCODE    = 0x04;   ///< Código del DAC: I = 24 mA × código / 65536
constexpr uint8_t DAC161_REG_ERR_CONFIG = 0x05;   ///< Configuración de errores y timeout del SPI
constexpr uint8_t DAC161_REG_ERR_LOW    = 0x06;   ///< Corriente de falla baja (byte alto)
constexpr uint8_t DAC161_REG_ERR_HIGH   = 0x07;   ///< Corriente de falla alta (byte alto)
constexpr uint8_t DAC161_REG_RESET      = 0x08;   ///< Reset por software (escribir DAC161_RESET_KEY)
constexpr uint8_t DAC161_REG_STATUS     = 0x09;   ///< Estado (solo lectura)
/** @} */

/** @name Claves y comandos especiales
 *  @{ */
constexpr uint16_t DAC161_RESET_KEY      = 0xC33C; ///< Valor que se escribe en REG_RESET
constexpr uint16_t DAC161_XFER_KEY       = 0x00FF; ///< Valor que se escribe en REG_XFER
constexpr uint8_t  DAC161_READ_BIT       = 0x80;   ///< (dirección | READ_BIT) = comando de lectura
constexpr uint16_t DAC161_DEF_ERR_CONFIG = 0x0102; ///< ERR_CONFIG tras reset
constexpr uint16_t DAC161_DEF_ERR_LOW    = 0x2400; ///< ≈3,37 mA
constexpr uint16_t DAC161_DEF_ERR_HIGH   = 0xE800; ///< ≈21,8 mA
/** @} */

/** @name Campos de ERR_CONFIG (0x05)
 *  @{ */
constexpr uint16_t DAC161_CFG_MASK_SPI_TOUT = (1 << 0);     ///< 1 = watchdog del SPI desactivado
constexpr uint8_t  DAC161_CFG_TIMEOUT_POS   = 1;            ///< Posición de SPI_TIMEOUT[2:0]
constexpr uint16_t DAC161_CFG_TIMEOUT_MASK  = (0b111 << 1); ///< Bits 3:1; timeout = (n + 1) × 50 ms
/** @} */

/** @name Bits de STATUS (0x09)
 *  @{ */
constexpr uint8_t  DAC161_ST_CURR_LOOP_STS      = (1 << 0);     ///< Error de lazo en este momento
constexpr uint8_t  DAC161_ST_LOOP_STS           = (1 << 1);     ///< Hubo error de lazo (se borra al leer)
constexpr uint8_t  DAC161_ST_SPI_TIMEOUT_ERR    = (1 << 2);     ///< Venció el watchdog del SPI
constexpr uint8_t  DAC161_ST_FERR_STS           = (1 << 3);     ///< Error de trama SPI (se borra al leer)
constexpr uint8_t  DAC161_ST_ERRLVL_PIN         = (1 << 4);     ///< Estado del pin ERRLVL (jumper JP1)
constexpr uint8_t  DAC161_ST_DAC_RES            = (0b111 << 5); ///< Resolución del DAC, siempre 111
/** @} */

/**
 * @brief Timeout del watchdog del SPI, para setTimeout().
 *
 * El valor de cada opción es directamente el campo SPI_TIMEOUT[2:0] de
 * ERR_CONFIG: timeout = (valor + 1) × 50 ms. El chip solo acepta estos 8
 * valores, por eso la API usa un enum y no milisegundos libres.
 */
enum DAC161Timeout : uint8_t
{
    DAC161_TIMEOUT_50MS     = 0,    ///< 50 ms
    DAC161_TIMEOUT_100MS    = 1,    ///< 100 ms (valor de fábrica)
    DAC161_TIMEOUT_150MS    = 2,    ///< 150 ms
    DAC161_TIMEOUT_200MS    = 3,    ///< 200 ms
    DAC161_TIMEOUT_250MS    = 4,    ///< 250 ms
    DAC161_TIMEOUT_300MS    = 5,    ///< 300 ms
    DAC161_TIMEOUT_350MS    = 6,    ///< 350 ms
    DAC161_TIMEOUT_400MS    = 7,    ///< 400 ms (máximo; el más tolerante con loop() lentos)
};


/**
 * @class DAC161S997Class
 * @brief Controla un DAC161S997 por SPI.
 *
 * La librería crea el objeto global @ref DAC161. Para una segunda placa,
 * declara otra instancia: `DAC161S997Class salida2;`
 *
 * @warning El chip tiene un watchdog del SPI (por defecto 100 ms). Si no recibe
 *          una escritura dentro de ese tiempo, la salida pasa a la corriente de
 *          falla (≈3,37 mA o ≈21,8 mA según JP1). Llama a update() en cada
 *          vuelta de loop() y evita delay() largos.
 */
class DAC161S997Class
{
    public:
        /**
         * @brief  Inicializa el chip: reset por software y verificación de comunicación.
         * @param  csPin   Pin de chip select.
         * @param  spi     Bus SPI (por defecto SPI). Debe estar iniciado con SPI.begin().
         * @param  clockHz Frecuencia del SPI, máx. 10 MHz (por defecto 1 MHz).
         * @return true si el chip responde correctamente.
         */
        bool begin(uint8_t csPin, SPIClass&   spi = SPI, uint32_t clockHz = 1000000);

        /** @brief Libera el pin CS y marca el driver como no iniciado. */
        void end();

        /**
         * @brief  Fija la corriente del lazo.
         * @param  mA Corriente en mA (rango del chip: 0 a 24 mA).
         * @return false si el valor está fuera de rango o falta begin().
         */
        bool write(float mA);

        /**
         * @brief  Fija la corriente en porcentaje de la escala 4-20 mA.
         * @param  percent 0 % = 4 mA, 100 % = 20 mA.
         * @return false si el valor está fuera de 0..100 o falta begin().
         */
        bool writePercent(float percent);

        /**
         * @brief  Escribe el código crudo del DAC (I = 24 mA × code / 65536).
         * @param  code 0x0000..0xFFFF (4 mA = 0x2AAB, 20 mA = 0xD555).
         * @return false si falta begin().
         */
        bool writeCode(uint16_t code);

        /**
         * @brief  Alimenta el watchdog del SPI. Envía un NOP solo si ya pasó
         *         la mitad del timeout desde la última escritura.
         * @note   Llamar en cada vuelta de loop().
         */
        void update();

        /**
         * @brief  Configura el timeout del watchdog del SPI.
         * @param  t DAC161_TIMEOUT_50MS … DAC161_TIMEOUT_400MS (pasos de 50 ms).
         * @return false si falta begin().
         * @code
         *   DAC161.setTimeout(DAC161_TIMEOUT_400MS);
         * @endcode
         */
        bool setTimeout(DAC161Timeout t);

        /**
         * @brief  Activa o desactiva el reporte del watchdog del SPI (bit MASK_SPI_TOUT).
         * @param  enable true = activado (por defecto), false = desactivado.
         * @warning Desactivado, si el micro se cuelga la salida queda congelada
         *          en el último valor y el receptor no detecta la falla.
         * @return false si falta begin().
         */
        bool setWatchdog(bool enable);

        /**
         * @brief  Define las corrientes de falla (resolución 24/256 ≈ 0,094 mA).
         *
         * Solo una se usa a la vez, según el jumper JP1 (pin ERRLVL). Como la
         * resolución es gruesa, el valor se redondea HACIA LA ZONA DE FALLA:
         * ERR_LOW hacia abajo y ERR_HIGH hacia arriba. Así el valor real nunca
         * queda del lado "válido" del límite pedido (NAMUR NE43: ≤3,6 / ≥21 mA).
         * Ejemplo: 3,6 mA → 3,5625 mA; 21,0 mA → 21,0 mA.
         *
         * @param  lowmA  Falla baja, 0 a 12 mA (fábrica ≈3,37 mA).
         * @param  highmA Falla alta, 12 a 24 mA (fábrica ≈21,75 mA).
         * @return false si algún valor está fuera de rango o falta begin().
         * @note   reset() restaura estos niveles desde la copia sombra.
         * @code
         *   DAC161.setErrorLevels(3.6, 21.0);   // NAMUR NE43
         * @endcode
         */
        bool setErrorLevels(float lowmA, float highmA);

        /**
         * @brief  Lee el registro STATUS y guarda una copia.
         * @note   Leer borra los bits LOOP_STS y FERR_STS en el chip; las
         *         funciones de diagnóstico usan la copia guardada.
         * @return Valor de STATUS (8 bits).
         */
        uint8_t readStatus();

        /** @brief true si hay error de lazo ahora (CURR_LOOP_STS, último readStatus()). */
        bool    loopError();

        /** @brief true si hubo error de lazo desde la lectura anterior (LOOP_STS). */
        bool    loopErrorLatched();

        /** @brief true si venció el watchdog del SPI (SPI_TIMEOUT_ERR). */
        bool    spiTimeout();

        /** @brief true si JP1 está en VCC (falla alta); false si está en GND. */
        bool    errorLevelHigh();

        /**
         * @brief  Reset por software y reaplica la configuración guardada
         *         (timeout, watchdog y niveles de falla).
         * @return true si el chip responde después del reset.
         */
        bool    reset();

    private:
        /** @brief Envía una trama de 24 bits y devuelve los 24 bits recibidos. */
        uint32_t    frame(uint8_t cmd, uint16_t data);

        /** @brief Escribe un registro y actualiza el tiempo del watchdog. */
        void        writeReg(uint8_t reg, uint16_t value);

        /** @brief Lee un registro (dos tramas: comando de lectura + NOP). */
        uint16_t    readReg(uint8_t reg);

        SPIClass*   spi_            = nullptr;  ///< Bus SPI (nullptr hasta begin())
        uint8_t     cs_             = 0xFF;     ///< Pin CS (0xFF = sin asignar)
        SPISettings settings_;                  ///< Velocidad, orden y modo SPI
        uint16_t    errConfig_      = DAC161_DEF_ERR_CONFIG;   ///< Copia sombra de ERR_CONFIG
        uint16_t    errLow_         = DAC161_DEF_ERR_LOW;   ///< Copia sombra de ERR_LOW
        uint16_t    errHigh_        = DAC161_DEF_ERR_HIGH;   ///< Copia sombra de ERR_HIGH
        uint8_t     status_         = 0;        ///< Último STATUS leído
        uint16_t    timeoutMs_      = 100;      ///< Timeout actual del watchdog (ms)
        uint32_t    lastWriteMs_    = 0;        ///< millis() de la última escritura válida
        bool        started_        = false;    ///< true después de un begin() exitoso
        uint16_t    code_           = 0;        ///< Copia sombra de DACCODE (ultima corriente escrita)
        bool        hasCode_        = false;    ///< true si el usuario ya escribió una corriente
};

/** @brief Instancia global lista para usar (definida en MMJ_DAC161S997.cpp). */
extern DAC161S997Class DAC161;
