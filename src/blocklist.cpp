#include "blocklist.h"
#include "config.h"
#include "storage.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <LittleFS.h>
#include <esp_heap_caps.h>

static uint64_t* g_hashes = nullptr;
static size_t g_hash_count = 0;

static uint64_t fnv1a64(const char* str) {
  uint64_t hash = 14695981039346656037ULL;
  while (*str) {
    char c = *str++;
    if (c >= 'A' && c <= 'Z') c = c - 'A' + 'a';
    if (c == '\r' || c == '\n' || c == ' ' || c == '\t') continue;
    hash ^= (uint8_t)c;
    hash *= 1099511628211ULL;
  }
  return hash;
}

static int cmp_u64(const void* a, const void* b) {
  uint64_t va = *(const uint64_t*)a;
  uint64_t vb = *(const uint64_t*)b;
  if (va < vb) return -1;
  if (va > vb) return 1;
  return 0;
}

bool blocklist_init_storage() {
  return true;
}

void blocklist_clear_psram() {
  if (g_hashes) {
    free(g_hashes);
    g_hashes = nullptr;
  }
  g_hash_count = 0;
}

bool blocklist_download_and_save() {
  Serial.printf("[blocklist] url: %s\n", BLOCKLIST_URL);
  WiFiClientSecure* client = new WiFiClientSecure();
  if (!client) {
    Serial.println("[blocklist] falha ao alocar wifi client secure");
    return false;
  }
  client->setInsecure();
  HTTPClient http;
  http.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);
  http.setTimeout(15000);
  http.useHTTP10(true);
  if (!http.begin(*client, BLOCKLIST_URL)) {
    Serial.println("[blocklist] falha no http.begin");
    delete client;
    return false;
  }
  int code = http.GET();
  Serial.printf("[blocklist] codigo http: %d (%s)\n", code, http.errorToString(code).c_str());
  Serial.printf("[blocklist] content-length: %d\n", http.getSize());
  Serial.printf("[blocklist] espaco livre littlefs: %u bytes\n", (unsigned)(LittleFS.totalBytes() - LittleFS.usedBytes()));
  if (code != HTTP_CODE_OK) {
    http.end();
    delete client;
    return false;
  }
  LittleFS.remove("/blocklist.tmp");
  File f = LittleFS.open("/blocklist.tmp", "w");
  if (!f) {
    Serial.println("[blocklist] falha ao abrir /blocklist.tmp para gravar");
    http.end();
    delete client;
    return false;
  }
  WiFiClient* stream = http.getStreamPtr();
  uint8_t* buf = (uint8_t*)heap_caps_malloc(1024, MALLOC_CAP_8BIT);
  if (!buf) buf = (uint8_t*)malloc(1024);
  if (!buf) {
    Serial.println("[blocklist] falha ao alocar buffer");
    f.close();
    http.end();
    delete client;
    return false;
  }
  int total = 0;
  int remaining = http.getSize(); // -1 if unknown
  uint32_t lastData = millis();
  while (http.connected() && (remaining > 0 || remaining == -1)) {
    size_t avail = stream ? stream->available() : 0;
    if (!avail) {
      if (millis() - lastData > 5000) {
        Serial.println("[blocklist] tempo limite do stream");
        break;
      }
      delay(10);
      yield();
      continue;
    }
    int toRead = 1024;
    if (remaining > 0 && toRead > remaining) toRead = remaining;
    int len = stream->readBytes(buf, toRead);
    if (len > 0) {
      f.write(buf, len);
      total += len;
      if (remaining > 0) remaining -= len;
      lastData = millis();
    } else {
      delay(10);
    }
    yield();
  }
  free(buf);
  f.close();
  http.end();
  delete client;
  Serial.printf("[blocklist] bytes baixados: %d\n", total);
  if (total > 1024) {
    LittleFS.remove("/blocklist.txt");
    if (LittleFS.rename("/blocklist.tmp", "/blocklist.txt")) {
      return true;
    } else {
      Serial.println("[blocklist] falha ao renomear");
      return false;
    }
  } else {
    Serial.println("[blocklist] download muito pequeno, descartado");
    LittleFS.remove("/blocklist.tmp");
    return false;
  }
}

bool blocklist_load_from_littlefs_to_psram() {
  blocklist_clear_psram();
  File f = LittleFS.open("/blocklist.txt", "r");
  if (!f) {
    Serial.println("[blocklist] arquivo /blocklist.txt nao encontrado");
    return false;
  }
  size_t fsize = f.size();
  Serial.printf("[BLOCKLIST] File size: %u bytes\n", (unsigned)fsize);
  size_t cap = 50000;
  g_hashes = (uint64_t*)heap_caps_malloc(cap * sizeof(uint64_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!g_hashes) g_hashes = (uint64_t*)malloc(cap * sizeof(uint64_t));
  if (!g_hashes) { f.close(); return false; }
  g_hash_count = 0;
  size_t linesRead = 0;
  String line;
  while (f.available()) {
    line = f.readStringUntil('\n');
    linesRead++;
    line.trim();
    if (line.length() == 0) continue;
    if (line.startsWith("#")) continue;
    String domain = line;
    int sp = line.lastIndexOf(' ');
    if (sp >= 0) domain = line.substring(sp + 1);
    sp = line.lastIndexOf('\t');
    if (sp >= 0) {
      String d2 = line.substring(sp + 1);
      d2.trim();
      if (d2.length() > 0 && !d2.startsWith("#")) domain = d2;
    }
    domain.trim();
    if (domain.length() == 0 || domain == "localhost" || domain == "0.0.0.0" || domain == "127.0.0.1") continue;
    if (domain.endsWith(".")) domain.remove(domain.length()-1);
    uint64_t h = fnv1a64(domain.c_str());
    if (g_hash_count >= cap) {
      cap *= 2;
      if (cap > MAX_BLOCKLIST_ENTRIES) cap = MAX_BLOCKLIST_ENTRIES;
      uint64_t* nh = (uint64_t*)heap_caps_realloc(g_hashes, cap * sizeof(uint64_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
      if (!nh) nh = (uint64_t*)realloc(g_hashes, cap * sizeof(uint64_t));
      if (!nh) break;
      g_hashes = nh;
    }
    if (g_hash_count < cap) g_hashes[g_hash_count++] = h;
    if (g_hash_count >= MAX_BLOCKLIST_ENTRIES) break;
  }
  f.close();
  Serial.printf("[blocklist] linhas lidas: %u, dominios validos inseridos: %u\n", (unsigned)linesRead, (unsigned)g_hash_count);
  if (g_hash_count > 1) qsort(g_hashes, g_hash_count, sizeof(uint64_t), cmp_u64);
  size_t w = 0;
  for (size_t i = 0; i < g_hash_count; i++) {
    if (i == 0 || g_hashes[i] != g_hashes[i-1]) g_hashes[w++] = g_hashes[i];
  }
  g_hash_count = w;
  Serial.printf("[blocklist] dominios unicos carregados: %u\n", (unsigned)g_hash_count);
  return g_hash_count > 0;
}

bool blocklist_is_blocked(const String& domain) {
  if (!g_hashes || g_hash_count == 0) return false;
  String d = domain;
  d.toLowerCase();
  if (d.endsWith(".")) d.remove(d.length()-1);
  uint64_t h = fnv1a64(d.c_str());
  // binary search
  size_t lo = 0, hi = g_hash_count;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2;
    if (g_hashes[mid] < h) lo = mid + 1;
    else hi = mid;
  }
  if (lo < g_hash_count && g_hashes[lo] == h) return true;
  return false;
}

size_t blocklist_count() {
  return g_hash_count;
}
