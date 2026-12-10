// HomeKit.h
#ifndef _HOMEKIT_h
#define _HOMEKIT_h

#include <Arduino.h>
#include <ESP8266WebServer.h>

void homekit_init();
void homekit_loop();
void homekit_http(ESP8266WebServer *server);
void homekit_html(ESP8266WebServer *server);

#endif
