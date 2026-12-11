#include "CAT9554.h"

bool CAT9554::updateGpio = false;

uint32_t i2c_buffer = 0;

// ===================================================================
// 软件模拟 I2C（bit-bang），不依赖硬件 TWI 控制器
// SDA 开漏：拉低 = OUTPUT+LOW，释放 = INPUT_PULLUP
// SCL 推挽：CAT9554 不做时钟拉伸，主机可直接推挽驱动
// ===================================================================
static uint8_t _i2cSda = 3;
static uint8_t _i2cScl = 12;

static inline void i2cSdaLow() { pinMode(_i2cSda, OUTPUT); digitalWrite(_i2cSda, LOW); }
static inline void i2cSdaRelease() { pinMode(_i2cSda, INPUT_PULLUP); }
static inline void i2cSclLow() { pinMode(_i2cScl, OUTPUT); digitalWrite(_i2cScl, LOW); }
static inline void i2cSclHigh() { pinMode(_i2cScl, OUTPUT); digitalWrite(_i2cScl, HIGH); }
static inline void i2cWait() { delayMicroseconds(4); } // 半周期 ~5us，约 100kHz

static void i2cStart()
{
    i2cSdaRelease();
    i2cSclHigh();
    i2cWait();
    i2cSdaLow();
    i2cWait();
    i2cSclLow();
    i2cWait();
}

static void i2cStop()
{
    i2cSdaLow();
    i2cWait();
    i2cSclHigh();
    i2cWait();
    i2cSdaRelease();
    i2cWait();
}

static bool i2cWriteByte(uint8_t b)
{
    for (uint8_t i = 0; i < 8; i++)
    {
        if (b & 0x80)
            i2cSdaRelease();
        else
            i2cSdaLow();
        b <<= 1;
        i2cWait();
        i2cSclHigh();
        i2cWait();
        i2cSclLow();
        i2cWait();
    }
    i2cSdaRelease(); // 第 9 个时钟读 ACK
    i2cWait();
    i2cSclHigh();
    i2cWait();
    bool ack = (digitalRead(_i2cSda) == LOW);
    i2cSclLow();
    i2cWait();
    return ack;
}

static uint8_t i2cReadByte(bool ack)
{
    uint8_t v = 0;
    i2cSdaRelease();
    for (uint8_t i = 0; i < 8; i++)
    {
        i2cWait();
        i2cSclHigh();
        i2cWait();
        v <<= 1;
        if (digitalRead(_i2cSda))
            v |= 1;
        i2cSclLow();
        i2cWait();
    }
    if (ack)
        i2cSdaLow();
    else
        i2cSdaRelease();
    i2cWait();
    i2cSclHigh();
    i2cWait();
    i2cSclLow();
    i2cWait();
    i2cSdaRelease();
    return v;
}

bool I2cValidRead(uint8_t addr, uint8_t reg, uint8_t size)
{
    uint8_t retry = I2C_RETRY_COUNTER;
    i2c_buffer = 0;
    while (retry--)
    {
        i2cStart();
        if (!i2cWriteByte(addr << 1) || !i2cWriteByte(reg))
        {
            i2cStop();
            delayMicroseconds(200);
            continue;
        }
        i2cStart();
        if (!i2cWriteByte((uint8_t)((addr << 1) | 1)))
        {
            i2cStop();
            delayMicroseconds(200);
            continue;
        }
        i2c_buffer = 0;
        for (uint8_t i = 0; i < size; i++)
        {
            i2c_buffer = (i2c_buffer << 8) | i2cReadByte(i + 1 < size);
        }
        i2cStop();
        return true;
    }
    return false;
}

bool I2cWrite(uint8_t addr, uint8_t reg, uint32_t val, uint8_t size)
{
    uint8_t retry = I2C_RETRY_COUNTER;
    while (retry--)
    {
        i2cStart();
        if (!i2cWriteByte(addr << 1) || !i2cWriteByte(reg))
        {
            i2cStop();
            delayMicroseconds(200);
            continue;
        }
        bool ok = true;
        for (uint8_t i = size; i > 0; i--)
        {
            if (!i2cWriteByte((uint8_t)((val >> (8 * (i - 1))) & 0xFF)))
            {
                ok = false;
                break;
            }
        }
        i2cStop();
        if (ok)
            return true;
        delayMicroseconds(200);
    }
    return false;
}

// 诊断用：扫描总线，返回应答地址个数
uint8_t I2cScanBus(uint8_t *found, uint8_t max)
{
    uint8_t n = 0;
    for (uint8_t a = 0x08; a < 0x78 && n < max; a++)
    {
        i2cStart();
        bool ok = i2cWriteByte((uint8_t)(a << 1));
        i2cStop();
        if (ok)
            found[n++] = a;
        delayMicroseconds(200);
    }
    return n;
}

CAT9554::CAT9554(uint8_t sda, uint8_t scl, uint16_t frequency)
{
    _i2cSda = sda;
    _i2cScl = scl;
    (void)frequency;
    i2cSdaRelease();
    i2cSclHigh();
    delay(2);
}

bool CAT9554::readByte(uint8_t reg, uint8_t *data)
{
    bool status = I2cValidRead(CAT9554_ADDRESS, reg, 1);
    *data = (uint8_t)i2c_buffer;
    return status;
}

bool CAT9554::writeByte(uint8_t reg, uint16_t value)
{
    return I2cWrite(CAT9554_ADDRESS, reg, value, 1);
}

bool CAT9554::readGpio()
{
    uint8_t data;
    if (!this->readByte(INPUT_REG, &data))
    {
        return false;
    }
    this->inputMask = data;
    return true;
}

bool CAT9554::writeGpio()
{
    if (!this->writeByte(OUTPUT_REG, this->outputMask))
    {
        return false;
    }
    return true;
}

bool CAT9554::configGpio()
{
    if (!this->writeByte(INPUT_REG, this->configMask))
    {
        return false;
    }
    if (!this->writeByte(CONFIG_REG, this->configMask))
    {
        return false;
    }
    if (!this->writeByte(INPUT_REG, 0x00))
    {
        return false;
    }
    return true;
}

bool CAT9554::readConfig()
{
    uint8_t data;
    if (!this->readByte(CONFIG_REG, &data))
    {
        return false;
    }
    this->configMask = data;
    return true;
}

void ICACHE_RAM_ATTR CAT9554::gpioIntr()
{
    CAT9554::updateGpio = true;
}

void CAT9554::setup()
{
    if (!this->readGpio())
    {
        return;
    }

    if (this->enableIrq)
    {
        attachInterrupt(this->irqPin, gpioIntr, FALLING);
        CAT9554::updateGpio = false;
    }
    this->readGpio();
    this->readConfig();
}

bool CAT9554::digitalRead(uint8_t pin)
{
    if (!this->enableIrq || CAT9554::updateGpio)
    {
        this->readGpio();
        this->updateGpio = false;
    }
    return this->inputMask & (1 << pin);
}

bool CAT9554::digitalWrite(uint8_t pin, bool value)
{
    if (value)
    {
        this->outputMask |= (1 << pin);
    }
    else
    {
        this->outputMask &= ~(1 << pin);
    }
    return this->writeGpio();
}

void CAT9554::pinMode(uint8_t pin, uint8_t mode)
{
    if (mode == CAT9554_INPUT)
    {
        // Clear mode mask bit
        this->configMask |= (1 << pin);
    }
    else if (mode == CAT9554_OUTPUT)
    {
        // Set mode mask bit
        this->configMask &= ~(1 << pin);
    }
    this->configGpio();
}
