#pragma once
#include <Arduino.h>

void dns_server_begin();
void dns_server_set_blocking(bool en);
bool dns_server_get_blocking();
uint32_t dns_get_total_queries();
uint32_t dns_get_total_blocked();
