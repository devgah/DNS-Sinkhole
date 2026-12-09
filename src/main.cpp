#include <Arduino.h>
#include <WiFi.h>
#include <esp_task_wdt.h>
#include <esp_heap_caps.h>
#include "config.h"
#include "led.h"
#include "storage.h"
#include "blocklist.h"
#include "dns_server.h"
#include "web_server.h"
#include "secrets.h"

static bool wifiConnected = false;
static bool apMode = false;

static void connectWiFiFromSecrets() {
  if (strlen(WIFI_SSID) == 0) return;
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000) {
    delay(250);
  }
  if (WiFi.status() == WL_CONNECTED) wifiConnected = true;
}

static void startAPMode() {
  apMode = true;
  WiFi.mode(WIFI_AP);
  WiFi.softAP("DNS-Sinkhole-Setup");
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Serial.println("=== inicio ok ===");
  Serial.println("[inicio] esp32-s3 dns sinkhole");

  led_begin();
  led_set_state(LED_YELLOW);

  // verificacao psram
  if (psramFound()) {
    Serial.printf("[psram] encontrado, tamanho: %u bytes\n", (unsigned)ESP.getPsramSize());
    Serial.printf("[psram] livre: %u bytes\n", (unsigned)ESP.getFreePsram());
  } else {
    Serial.println("[psram] nao encontrado!");
  }

  if (!storage_begin()) {
    Serial.println("[armazenamento] falha ao iniciar littlefs");
  } else {
    Serial.println("[armazenamento] littlefs montado");
  }

  // tenta conectar wifi
  connectWiFiFromSecrets();
  if (!wifiConnected) {
    Serial.println("[wifi] sem conexao, iniciando ap: DNS-Sinkhole-Setup");
    startAPMode();
    // servidor web simples no modo ap
  } else {
    Serial.printf("[wifi] conectado, ip: %s\n", WiFi.localIP().toString().c_str());
    web_server_set_wifi_ip(WiFi.localIP());
  }

  if (wifiConnected) {
    // carrega ou baixa blocklist
    bool needDownload = false;
    if (!storage_exists("/blocklist.txt")) {
      needDownload = true;
    } else {
      File fchk = LittleFS.open("/blocklist.txt", "r");
      if (fchk) {
        size_t sz = fchk.size();
        fchk.close();
        if (sz <= 1024) {
          Serial.printf("[blocklist] arquivo muito pequeno (%u), baixando novamente\n", (unsigned)sz);
          LittleFS.remove("/blocklist.txt");
          needDownload = true;
        }
      } else {
        needDownload = true;
      }
    }
    if (needDownload) {
      Serial.println("[blocklist] baixando...");
      if (blocklist_download_and_save()) Serial.println("[blocklist] baixado");
      else Serial.println("[blocklist] falha no download");
    }
    Serial.println("[blocklist] carregando...");
    if (blocklist_load_from_littlefs_to_psram()) {
      Serial.printf("[blocklist] entradas carregadas: %u\n", (unsigned)blocklist_count());
    } else {
      Serial.println("[blocklist] falha ao carregar ou vazio");
    }
  }

  dns_server_begin();
  web_server_begin();

  if (wifiConnected) led_set_state(LED_GREEN);
  else led_set_state(LED_YELLOW);

  // WDT disabled temporarily for debug
  (void)WDT_TIMEOUT_SEC;
}

void loop() {
  led_tick();
  delay(10);
}
