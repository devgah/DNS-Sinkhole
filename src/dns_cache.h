#pragma once
#include <Arduino.h>

void dns_cache_init();
bool dns_cache_get(const String& name, uint16_t qtype, uint8_t* out, size_t& outLen, uint32_t& remainTtlSec);
void dns_cache_put(const String& name, uint16_t qtype, const uint8_t* data, size_t len, uint32_t ttlSec);
