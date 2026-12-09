#include "dns_cache.h"
#include "config.h"

struct CacheEntry {
  String name;
  uint16_t qtype;
  uint8_t* data;
  size_t len;
  uint32_t expireAt; // millis
};

static CacheEntry g_cache[MAX_CACHE_ENTRIES];
static int g_cache_idx = 0;

void dns_cache_init() {
  for (int i = 0; i < MAX_CACHE_ENTRIES; i++) {
    g_cache[i].data = nullptr;
    g_cache[i].len = 0;
    g_cache[i].expireAt = 0;
  }
}

bool dns_cache_get(const String& name, uint16_t qtype, uint8_t* out, size_t& outLen, uint32_t& remainTtlSec) {
  String key = name;
  key.toLowerCase();
  uint32_t now = millis();
  for (int i = 0; i < MAX_CACHE_ENTRIES; i++) {
    if (g_cache[i].data && g_cache[i].qtype == qtype && g_cache[i].name == key) {
      if ((int32_t)(g_cache[i].expireAt - now) > 0) {
        if (outLen < g_cache[i].len) return false;
        memcpy(out, g_cache[i].data, g_cache[i].len);
        outLen = g_cache[i].len;
        remainTtlSec = (g_cache[i].expireAt - now) / 1000;
        return true;
      } else {
        free(g_cache[i].data);
        g_cache[i].data = nullptr;
        g_cache[i].len = 0;
      }
    }
  }
  return false;
}

void dns_cache_put(const String& name, uint16_t qtype, const uint8_t* data, size_t len, uint32_t ttlSec) {
  if (ttlSec == 0) ttlSec = 60;
  if (ttlSec > 3600) ttlSec = 3600;
  String key = name;
  key.toLowerCase();
  // free old slot
  if (g_cache[g_cache_idx].data) free(g_cache[g_cache_idx].data);
  g_cache[g_cache_idx].name = key;
  g_cache[g_cache_idx].qtype = qtype;
  g_cache[g_cache_idx].len = len;
  g_cache[g_cache_idx].data = (uint8_t*)malloc(len);
  if (g_cache[g_cache_idx].data) {
    memcpy(g_cache[g_cache_idx].data, data, len);
    g_cache[g_cache_idx].expireAt = millis() + ttlSec * 1000UL;
  } else {
    g_cache[g_cache_idx].len = 0;
  }
  g_cache_idx = (g_cache_idx + 1) % MAX_CACHE_ENTRIES;
}
