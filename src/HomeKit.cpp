// HomeKit.cpp
// DC1 的 HomeKit 适配层：4 路开关（总开关 + 插口1 + 插口2 + USB）
// 依赖 qlwz/Arduino-HomeKit-ESP8266

#include "HomeKit.h"
#include "Framework.h"
#include "Module.h"
#include "DC1.h"

#include <arduino_homekit_server.h>
#include <homekit/homekit.h>
#include <homekit/characteristics.h>

extern Module *module;

// ---------------- 状态回调 ----------------

static homekit_value_t hk_on_get(const homekit_characteristic_t *cha)
{
    uint8_t ch = (uint8_t)(uintptr_t)cha->context;
    DC1 *dc1 = (DC1 *)module;
    bool on = false;
    if (dc1 && ch < 4)
    {
        on = bitRead(dc1->lastState, ch);
    }
    return HOMEKIT_BOOL(on);
}

static void hk_on_set(homekit_characteristic_t *cha, const homekit_value_t value)
{
    uint8_t ch = (uint8_t)(uintptr_t)cha->context;
    DC1 *dc1 = (DC1 *)module;
    if (dc1 && ch < 4)
    {
        dc1->switchRelay(ch, value.bool_value ? true : false);
    }
    cha->value = value;
}

static void hk_identify(homekit_value_t _value)
{
}

// ---------------- 配件定义 ----------------

static homekit_characteristic_t cha_on[4] = {
    HOMEKIT_CHARACTERISTIC_(ON, false),
    HOMEKIT_CHARACTERISTIC_(ON, false),
    HOMEKIT_CHARACTERISTIC_(ON, false),
    HOMEKIT_CHARACTERISTIC_(ON, false),
};

homekit_accessory_t *accessories[] = {
    HOMEKIT_ACCESSORY(.id = 1, .category = homekit_accessory_category_switch, .services = (homekit_service_t *[]){
                          HOMEKIT_SERVICE(ACCESSORY_INFORMATION, .characteristics = (homekit_characteristic_t *[]){
                              HOMEKIT_CHARACTERISTIC(NAME, "DC1总开关"),
                              HOMEKIT_CHARACTERISTIC(MANUFACTURER, "PHICOMM"),
                              HOMEKIT_CHARACTERISTIC(SERIAL_NUMBER, "DC1-0"),
                              HOMEKIT_CHARACTERISTIC(MODEL, "DC1"),
                              HOMEKIT_CHARACTERISTIC(FIRMWARE_REVISION, "1.0"),
                              HOMEKIT_CHARACTERISTIC(IDENTIFY, hk_identify),
                              NULL}),
                          HOMEKIT_SERVICE(SWITCH, .primary = true, .characteristics = (homekit_characteristic_t *[]){
                              &cha_on[0],
                              NULL}),
                          NULL}),
    HOMEKIT_ACCESSORY(.id = 2, .category = homekit_accessory_category_switch, .services = (homekit_service_t *[]){
                          HOMEKIT_SERVICE(ACCESSORY_INFORMATION, .characteristics = (homekit_characteristic_t *[]){
                              HOMEKIT_CHARACTERISTIC(NAME, "DC1插口1"),
                              HOMEKIT_CHARACTERISTIC(MANUFACTURER, "PHICOMM"),
                              HOMEKIT_CHARACTERISTIC(SERIAL_NUMBER, "DC1-1"),
                              HOMEKIT_CHARACTERISTIC(MODEL, "DC1"),
                              HOMEKIT_CHARACTERISTIC(FIRMWARE_REVISION, "1.0"),
                              HOMEKIT_CHARACTERISTIC(IDENTIFY, hk_identify),
                              NULL}),
                          HOMEKIT_SERVICE(SWITCH, .primary = true, .characteristics = (homekit_characteristic_t *[]){
                              &cha_on[1],
                              NULL}),
                          NULL}),
    HOMEKIT_ACCESSORY(.id = 3, .category = homekit_accessory_category_switch, .services = (homekit_service_t *[]){
                          HOMEKIT_SERVICE(ACCESSORY_INFORMATION, .characteristics = (homekit_characteristic_t *[]){
                              HOMEKIT_CHARACTERISTIC(NAME, "DC1插口2"),
                              HOMEKIT_CHARACTERISTIC(MANUFACTURER, "PHICOMM"),
                              HOMEKIT_CHARACTERISTIC(SERIAL_NUMBER, "DC1-2"),
                              HOMEKIT_CHARACTERISTIC(MODEL, "DC1"),
                              HOMEKIT_CHARACTERISTIC(FIRMWARE_REVISION, "1.0"),
                              HOMEKIT_CHARACTERISTIC(IDENTIFY, hk_identify),
                              NULL}),
                          HOMEKIT_SERVICE(SWITCH, .primary = true, .characteristics = (homekit_characteristic_t *[]){
                              &cha_on[2],
                              NULL}),
                          NULL}),
    HOMEKIT_ACCESSORY(.id = 4, .category = homekit_accessory_category_switch, .services = (homekit_service_t *[]){
                          HOMEKIT_SERVICE(ACCESSORY_INFORMATION, .characteristics = (homekit_characteristic_t *[]){
                              HOMEKIT_CHARACTERISTIC(NAME, "DC1USB"),
                              HOMEKIT_CHARACTERISTIC(MANUFACTURER, "PHICOMM"),
                              HOMEKIT_CHARACTERISTIC(SERIAL_NUMBER, "DC1-3"),
                              HOMEKIT_CHARACTERISTIC(MODEL, "DC1"),
                              HOMEKIT_CHARACTERISTIC(FIRMWARE_REVISION, "1.0"),
                              HOMEKIT_CHARACTERISTIC(IDENTIFY, hk_identify),
                              NULL}),
                          HOMEKIT_SERVICE(SWITCH, .primary = true, .characteristics = (homekit_characteristic_t *[]){
                              &cha_on[3],
                              NULL}),
                          NULL}),
    NULL};

homekit_server_config_t hk_config = {
    .accessories = accessories,
    .password = "123-45-678",
    .setupId = "DC1H",
};

// ---------------- 对外接口 ----------------

void homekit_init()
{
    for (int i = 0; i < 4; i++)
    {
        cha_on[i].getter_ex = hk_on_get;
        cha_on[i].setter_ex = hk_on_set;
        cha_on[i].context = (void *)(uintptr_t)i;
    }
    arduino_homekit_setup(&hk_config);
}

void homekit_loop()
{
    // HomeKit 服务与原有框架必须同时跑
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
    html += F("<p>设备名：DC1 排插（4 路开关）</p>");
    html += F("<p>状态：");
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
