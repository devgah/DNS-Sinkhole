#pragma once
#include <Arduino.h>

#define LED_PIN 48
#define LED_COUNT 1
#define LED_TYPE WS2812
#define LED_COLOR_ORDER GRB

#define DNS_PORT 53
#define HTTP_PORT 80

#define UPSTREAM_DNS_1 IPAddress(1,1,1,1)
#define UPSTREAM_DNS_2 IPAddress(9,9,9,9)
#define UPSTREAM_DNS_PORT 53

#define BLOCKLIST_URL "https://raw.githubusercontent.com/StevenBlack/hosts/master/hosts"

#define MAX_BLOCKLIST_ENTRIES 300000
#define MAX_CACHE_ENTRIES 2048
#define MAX_MANUAL_LIST 512

#define WDT_TIMEOUT_SEC 30
