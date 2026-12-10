// Dc1Sched.h
// DC1 定时开关（每天固定时间，按星期勾选），配置单独存在 EEPROM 扇区偏移 2048 处
#ifndef _DC1SCHED_h
#define _DC1SCHED_h

#include <Arduino.h>

#define SCHED_MAX 24     // 最多 24 条规则
#define SCHED_CHMAX 4    // 4 路
#define SCHED_PER_CH 6   // 每路最多 6 条

struct SchedItem
{
    uint8_t enable;   // 1 生效
    uint8_t ch;       // 0..3
    uint8_t on;       // 1 开 0 关
    uint8_t hour;     // 0..23
    uint8_t minute;   // 0..59
    uint8_t weekdays; // bit0=周一 … bit6=周日，0 或 0x7F 视为每天
};

class Dc1Sched
{
private:
    static uint32_t lastKey;

public:
    static SchedItem items[SCHED_MAX];
    static uint8_t count;

    static void read();
    static void save();
    static void reset();

    static void loop(); // 由 DC1::loop 每轮调用，内部按分钟去重

    static String text(uint8_t ch);                    // 生成网页输入框内容
    static bool setText(uint8_t ch, const String &text); // 解析该通道规则，true=全部合法
    static void clearChannel(uint8_t ch);
    static uint8_t countOf(uint8_t ch);

    static String nowString(); // 当前时间，未对时返回空
};

#endif
