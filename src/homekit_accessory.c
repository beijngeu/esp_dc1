#ifdef USE_HOMEKIT
/*
 * homekit_accessory.c
 * DC1 的 HomeKit 配件定义（HAP）
 * 说明：配件表用 C 写，因为 GCC 的 C++ 不支持非平凡指定初始化器
 * 开关状态读写通过 HomeKit.cpp 里的 C 桥接函数完成
 */

#include <homekit/homekit.h>
#include <homekit/characteristics.h>
#include <stdbool.h>
#include <stddef.h>

extern bool hk_bridge_get(unsigned char ch);
extern void hk_bridge_set(unsigned char ch, bool isOn);

static homekit_value_t hk_on_get(const homekit_characteristic_t *cha)
{
    unsigned char ch = (unsigned char)(size_t)cha->context;
    return HOMEKIT_BOOL(hk_bridge_get(ch));
}

static void hk_on_set(homekit_characteristic_t *cha, const homekit_value_t value)
{
    unsigned char ch = (unsigned char)(size_t)cha->context;
    hk_bridge_set(ch, value.bool_value);
    cha->value = value;
}

static void hk_identify(homekit_value_t _value)
{
}

static homekit_characteristic_t cha_on[4] = {
    HOMEKIT_CHARACTERISTIC_(ON, false, .getter_ex = hk_on_get, .setter_ex = hk_on_set, .context = (void *)0),
    HOMEKIT_CHARACTERISTIC_(ON, false, .getter_ex = hk_on_get, .setter_ex = hk_on_set, .context = (void *)1),
    HOMEKIT_CHARACTERISTIC_(ON, false, .getter_ex = hk_on_get, .setter_ex = hk_on_set, .context = (void *)2),
    HOMEKIT_CHARACTERISTIC_(ON, false, .getter_ex = hk_on_get, .setter_ex = hk_on_set, .context = (void *)3),
};

homekit_accessory_t *accessories[] = {
    HOMEKIT_ACCESSORY(.id = 1, .category = homekit_accessory_category_switch, .services = (homekit_service_t *[]){
                          HOMEKIT_SERVICE(ACCESSORY_INFORMATION, .characteristics = (homekit_characteristic_t *[]){
                              HOMEKIT_CHARACTERISTIC(NAME, "DC1zong"),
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
                              HOMEKIT_CHARACTERISTIC(NAME, "DC1ch1"),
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
                              HOMEKIT_CHARACTERISTIC(NAME, "DC1ch2"),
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
                              HOMEKIT_CHARACTERISTIC(NAME, "DC1usb"),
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

#endif // USE_HOMEKIT
