// HomeKit.cpp
#ifdef USE_HOMEKIT
// DC1 的 HomeKit 适配层（C++ 侧）
// 配件表在 homekit_accessory.c 中定义，本文件负责与 DC1 模块对接

#include "HomeKit.h"
#include "Framework.h"
#include "Module.h"
#include "DC1.h"

#include <arduino_homekit_server.h>
#include <homekit/homekit.h>

extern Module *module;

extern "C"
{
    extern homekit_server_config_t hk_config;

    // 供 homekit_accessory.c 调用的桥接函数
    bool hk_bridge_get(unsigned char ch)
    {
        DC1 *dc1 = (DC1 *)module;
        if (!dc1 || ch >= 4)
        {
            return false;
        }
        return bitRead(dc1->lastState, ch) ? true : false;
    }

    void hk_bridge_set(unsigned char ch, bool isOn)
    {
        DC1 *dc1 = (DC1 *)module;
        if (!dc1 || ch >= 4)
        {
            return;
        }
        dc1->switchRelay(ch, isOn);
    }
}

void homekit_init()
{
    arduino_homekit_setup(&hk_config);
}

void homekit_loop()
{
    // HomeKit 服务与原有框架（Web / MQTT / 按键 / 电量）必须同时运行
    arduino_homekit_loop();
    Framework::loop();
}

void homekit_http(ESP8266WebServer *server)
{
    if (server->hasArg("reset"))
    {
        homekit_server_reset();
        server->send(200, F("text/plain; charset=utf-8"), F("已清除配对，重启中"));
        delay(300);
        ESP.restart();
        return;
    }

    String html;
    html += F("<html><head><meta charset='utf-8'><title>HomeKit</title></head><body>");
    html += F("<h3>HomeKit 配对</h3><p>配对码：<b>123-45-678</b></p>");
    html += F("<p>设备：DC1 排插（4 路开关）</p><p>状态：");
    html += homekit_is_paired() ? F("已配对") : F("未配对");
    html += F("</p><p><a href='/'>返回</a></p>");
    html += F("<form action='/homekit' method='get' onsubmit=\"return confirm('确定清除全部配对？')\">");
    html += F("<input type='hidden' name='reset' value='1'><button type='submit'>清除配对并重启</button></form>");
    html += F("</body></html>");
    server->send(200, F("text/html; charset=utf-8"), html);
}

void homekit_html(ESP8266WebServer *server)
{
    server->sendContent_P(PSTR(
        "<tr><td>HomeKit</td><td><a href='/homekit'>配对码 123-45-678</a></td></tr>"));
}

#endif // USE_HOMEKIT
