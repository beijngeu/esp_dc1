#include <c_types.h>
#include <spi_flash.h>
#include "Dc1Sched.h"
#include "Config.h"
#include "Rtc.h"
#include "Debug.h"
#include "DC1.h"

extern uint32_t _EEPROM_start; //See EEPROM.cpp
#define EEPROM_PHYS_ADDR ((uint32_t)(&_EEPROM_start) - 0x40200000)

// 存放在 EEPROM 扇区偏移 2048 处，避开 Config 的 0~1150 字节
#define SCHED_OFFSET 2048
#define SCHED_MAGIC 0x53434831UL // "SCH1"

struct SchedBlob
{
    uint32_t magic;
    uint8_t count;
    uint8_t rsv;
    uint16_t crc;
    SchedItem list[SCHED_MAX];
};

SchedItem Dc1Sched::items[SCHED_MAX];
uint8_t Dc1Sched::count = 0;
uint32_t Dc1Sched::lastKey = 0xFFFFFFFF;

#pragma region 存储

void Dc1Sched::reset()
{
    memset(items, 0, sizeof(items));
    count = 0;
    lastKey = 0xFFFFFFFF;
}

void Dc1Sched::read()
{
    SchedBlob blob;
    if (spi_flash_read(EEPROM_PHYS_ADDR + SCHED_OFFSET, (uint32_t *)&blob, sizeof(SchedBlob)) != SPI_FLASH_RESULT_OK)
    {
        reset();
        Debug::AddError(PSTR("Dc1Sched::read flash error"));
        return;
    }
    if (blob.magic != SCHED_MAGIC || blob.count > SCHED_MAX ||
        blob.crc != Config::crc16((uint8_t *)blob.list, sizeof(blob.list)))
    {
        reset();
        Debug::AddInfo(PSTR("Dc1Sched::read empty"));
        return;
    }
    count = blob.count;
    memcpy(items, blob.list, sizeof(items));
    Debug::AddInfo(PSTR("Dc1Sched::read count %d"), count);
}

void Dc1Sched::save()
{
    uint8_t *sector = (uint8_t *)malloc(SPI_FLASH_SEC_SIZE);
    if (!sector)
    {
        Debug::AddError(PSTR("Dc1Sched::save malloc error"));
        return;
    }
    if (spi_flash_read(EEPROM_PHYS_ADDR, (uint32_t *)sector, SPI_FLASH_SEC_SIZE) != SPI_FLASH_RESULT_OK)
    {
        free(sector);
        Debug::AddError(PSTR("Dc1Sched::save read error"));
        return;
    }

    SchedBlob *blob = (SchedBlob *)(sector + SCHED_OFFSET);
    blob->magic = SCHED_MAGIC;
    blob->rsv = 0;
    blob->count = count;
    memcpy(blob->list, items, sizeof(blob->list));
    blob->crc = Config::crc16((uint8_t *)blob->list, sizeof(blob->list));

    if (spi_flash_erase_sector(EEPROM_PHYS_ADDR / SPI_FLASH_SEC_SIZE) != SPI_FLASH_RESULT_OK)
    {
        free(sector);
        Debug::AddError(PSTR("Dc1Sched::save erase error"));
        return;
    }
    if (spi_flash_write(EEPROM_PHYS_ADDR, (uint32_t *)sector, SPI_FLASH_SEC_SIZE) != SPI_FLASH_RESULT_OK)
    {
        free(sector);
        Debug::AddError(PSTR("Dc1Sched::save write error"));
        return;
    }
    free(sector);
    Debug::AddInfo(PSTR("Dc1Sched::save count %d"), count);
}
#pragma endregion

#pragma region 解析

// 星期：1-7（1=周一），支持 12345 / 1-5 / 1+3 / *，空表示每天
static bool parseWeekdays(const char *s, uint8_t &mask)
{
    mask = 0;
    bool any = false;
    while (*s)
    {
        char c = *s;
        if (c >= '1' && c <= '7')
        {
            uint8_t a = (uint8_t)(c - '0');
            s++;
            if (*s == '-')
            {
                s++;
                if (*s < '1' || *s > '7')
                    return false;
                uint8_t b = (uint8_t)(*s - '0');
                s++;
                if (b < a)
                {
                    uint8_t t = a;
                    a = b;
                    b = t;
                }
                for (uint8_t i = a; i <= b; i++)
                    mask |= (uint8_t)(1 << (i - 1));
            }
            else
            {
                mask |= (uint8_t)(1 << (a - 1));
            }
            any = true;
        }
        else if (c == ' ' || c == '\t' || c == '+' || c == '|' || c == '/')
        {
            s++;
        }
        else if (c == '*')
        {
            mask = 0x7F;
            any = true;
            s++;
        }
        else
        {
            return false;
        }
    }
    return any;
}

// 单条：HH:MM on|off [星期]
static bool parseItem(const char *s, uint8_t ch, SchedItem &it)
{
    while (*s == ' ' || *s == '\t')
        s++;

    int hh = -1, mm = -1;
    if (*s >= '0' && *s <= '9')
        hh = *s++ - '0';
    else
        return false;
    if (*s >= '0' && *s <= '9')
        hh = hh * 10 + (*s++ - '0');
    if (*s != ':' && *s != '.')
        return false;
    s++;
    if (*s >= '0' && *s <= '9')
        mm = *s++ - '0';
    else
        return false;
    if (*s >= '0' && *s <= '9')
        mm = mm * 10 + (*s++ - '0');
    if (hh < 0 || hh > 23 || mm < 0 || mm > 59)
        return false;

    while (*s == ' ' || *s == '\t')
        s++;

    uint8_t on;
    if ((s[0] == 'o' || s[0] == 'O') && (s[1] == 'n' || s[1] == 'N'))
    {
        on = 1;
        s += 2;
    }
    else if ((s[0] == 'o' || s[0] == 'O') && (s[1] == 'f' || s[1] == 'F'))
    {
        on = 0;
        s += 2;
        if (*s == 'f' || *s == 'F')
            s++;
    }
    else if ((uint8_t)s[0] == 0xE5 && (uint8_t)s[1] == 0xBC && (uint8_t)s[2] == 0x80) // 开
    {
        on = 1;
        s += 3;
    }
    else if ((uint8_t)s[0] == 0xE5 && (uint8_t)s[1] == 0x85 && (uint8_t)s[2] == 0xB3) // 关
    {
        on = 0;
        s += 3;
    }
    else if (s[0] == '1')
    {
        on = 1;
        s += 1;
    }
    else if (s[0] == '0')
    {
        on = 0;
        s += 1;
    }
    else
    {
        return false;
    }

    while (*s == ' ' || *s == '\t')
        s++;

    uint8_t wd = 0x7F;
    if (*s)
    {
        if (!parseWeekdays(s, wd))
            return false;
    }

    it.enable = 1;
    it.ch = ch;
    it.on = on;
    it.hour = (uint8_t)hh;
    it.minute = (uint8_t)mm;
    it.weekdays = wd;
    return true;
}

bool Dc1Sched::setText(uint8_t ch, const String &text)
{
    SchedItem tmp[SCHED_PER_CH];
    uint8_t n = 0;
    bool ok = true;

    const char *p = text.c_str();
    const char *start = p;
    while (true)
    {
        char c = *p;
        if (c == ',' || c == ';' || c == '\n' || c == '\r' || c == 0)
        {
            const char *b = start;
            const char *e = p;
            while (b < e && (*b == ' ' || *b == '\t'))
                b++;
            while (e > b && (e[-1] == ' ' || e[-1] == '\t'))
                e--;
            if (e > b)
            {
                char tok[48];
                size_t len = (size_t)(e - b);
                if (len >= sizeof(tok))
                {
                    ok = false;
                }
                else
                {
                    memcpy(tok, b, len);
                    tok[len] = 0;
                    SchedItem it;
                    memset(&it, 0, sizeof(it));
                    if (!parseItem(tok, ch, it))
                        ok = false;
                    else if (n < SCHED_PER_CH)
                        tmp[n++] = it;
                    else
                        ok = false;
                }
            }
            if (c == 0)
                break;
            start = p + 1;
        }
        p++;
    }

    clearChannel(ch);
    for (uint8_t i = 0; i < n && count < SCHED_MAX; i++)
    {
        items[count++] = tmp[i];
    }
    return ok;
}

void Dc1Sched::clearChannel(uint8_t ch)
{
    uint8_t w = 0;
    for (uint8_t i = 0; i < count; i++)
    {
        if (items[i].ch != ch)
        {
            if (w != i)
                items[w] = items[i];
            w++;
        }
    }
    count = w;
}

uint8_t Dc1Sched::countOf(uint8_t ch)
{
    uint8_t n = 0;
    for (uint8_t i = 0; i < count; i++)
        if (items[i].ch == ch)
            n++;
    return n;
}

String Dc1Sched::text(uint8_t ch)
{
    String out;
    for (uint8_t i = 0; i < count; i++)
    {
        SchedItem *it = &items[i];
        if (it->ch != ch || !it->enable)
            continue;
        if (out.length())
            out += F(", ");
        char buf[16];
        snprintf_P(buf, sizeof(buf), PSTR("%02d:%02d "), it->hour, it->minute);
        out += buf;
        out += it->on ? F("on") : F("off");
        if (it->weekdays != 0x7F)
        {
            out += ' ';
            for (uint8_t d = 1; d <= 7; d++)
            {
                if (it->weekdays & (1 << (d - 1)))
                {
                    out += (char)('0' + d);
                }
            }
        }
    }
    return out;
}
#pragma endregion

#pragma region 执行

String Dc1Sched::nowString()
{
    if (Rtc::utcTime == 0)
        return String();
    char buf[24];
    snprintf_P(buf, sizeof(buf), PSTR("%04d-%02d-%02d %02d:%02d:%02d"),
               Rtc::rtcTime.year, Rtc::rtcTime.month, Rtc::rtcTime.day_of_month,
               Rtc::rtcTime.hour, Rtc::rtcTime.minute, Rtc::rtcTime.second);
    return String(buf);
}

void Dc1Sched::loop()
{
    if (count == 0 || Rtc::utcTime == 0)
        return;

    uint32_t key = (uint32_t)Rtc::rtcTime.day_of_month * 1440UL +
                   (uint32_t)Rtc::rtcTime.hour * 60UL +
                   (uint32_t)Rtc::rtcTime.minute;
    if (key == lastKey)
        return;
    lastKey = key;

    // day_of_week: 1=周日 … 7=周六 → 转成 bit0=周一
    uint8_t wd = (uint8_t)((Rtc::rtcTime.day_of_week + 5) % 7);
    uint8_t mask = (uint8_t)(1 << wd);

    for (uint8_t i = 0; i < count; i++)
    {
        SchedItem *it = &items[i];
        if (!it->enable || it->ch >= SCHED_CHMAX)
            continue;
        if (it->hour != Rtc::rtcTime.hour || it->minute != Rtc::rtcTime.minute)
            continue;
        if (it->weekdays != 0x7F && !(it->weekdays & mask))
            continue;
        if (!module)
            continue;
        Debug::AddInfo(PSTR("Dc1Sched: ch%d %02d:%02d %s"), it->ch + 1, it->hour, it->minute, it->on ? "on" : "off");
        ((DC1 *)module)->switchRelay(it->ch, it->on != 0);
    }
}
#pragma endregion
