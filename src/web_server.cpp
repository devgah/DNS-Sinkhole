#include "web_server.h"
#include "config.h"
#include "dns_server.h"
#include "blocklist.h"
#include "storage.h"
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include <WiFi.h>

static AsyncWebServer server(HTTP_PORT);
static IPAddress g_ip;

void web_server_set_wifi_ip(IPAddress ip) { g_ip = ip; }

static String htmlPage() {
  String h = "<!doctype html><html><head><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'>";
  h += "<title>DNS Sinkhole</title>";
  h += "<style>body{font-family:monospace;background:#0b0f14;color:#c9d1d9;margin:0;padding:16px}";
  h += ".card{background:#111826;border:1px solid #1f2a3a;border-radius:8px;padding:14px;margin-bottom:12px}";
  h += "h1{font-size:18px;margin:0 0 10px 0;color:#7ee787}.row{display:flex;gap:10px;flex-wrap:wrap}";
  h += ".k{color:#8b949e}.v{color:#c9d1d9;font-weight:700}";
  h += "button{background:#1f2a3a;color:#c9d1d9;border:1px solid #2d3b52;border-radius:6px;padding:8px 10px;cursor:pointer}";
  h += "button:hover{border-color:#7ee787}input{background:#0b0f14;color:#c9d1d9;border:1px solid #2d3b52;border-radius:6px;padding:7px}";
  h += "textarea{width:100%;min-height:90px;background:#0b0f14;color:#c9d1d9;border:1px solid #2d3b52;border-radius:6px;padding:8px}";
  h += ".small{font-size:12px;color:#8b949e}</style></head><body>";
  h += "<h1>ESP32-S3 DNS Sinkhole</h1>";
  h += "<div class='card'><div class='row'><div><div class='k'>IP</div><div class='v' id='ip'>-</div></div>";
  h += "<div><div class='k'>Uptime(s)</div><div class='v' id='uptime'>-</div></div>";
  h += "<div><div class='k'>Queries</div><div class='v' id='q'>-</div></div>";
  h += "<div><div class='k'>Blocked</div><div class='v' id='b'>-</div></div>";
  h += "<div><div class='k'>Block %</div><div class='v' id='pct'>-</div></div></div></div>";
  h += "<div class='card'><div class='row'><div><div class='k'>Blocking</div><div class='v' id='blocking'>-</div></div>";
  h += "<div><div class='k'>Blocklist entries</div><div class='v' id='blcount'>-</div></div>";
  h += "<div><div class='k'>Free heap</div><div class='v' id='heap'>-</div></div>";
  h += "<div><div class='k'>Free PSRAM</div><div class='v' id='psram'>-</div></div></div>";
  h += "<div style='margin-top:10px' class='row'><button onclick=\"apiPost('/api/blocking/toggle')\">Toggle blocking</button>";
  h += "<button onclick=\"apiPost('/api/blocklist/update')\">Update blocklist</button></div></div>";
  h += "<div class='card'><div class='k'>Whitelist (one domain per line)</div><textarea id='wl'></textarea>";
  h += "<div style='margin-top:8px' class='row'><button onclick=\"saveList('whitelist')\">Save whitelist</button></div></div>";
  h += "<div class='card'><div class='k'>Blacklist (one domain per line)</div><textarea id='bl'></textarea>";
  h += "<div style='margin-top:8px' class='row'><button onclick=\"saveList('blacklist')\">Save blacklist</button></div></div>";
  h += "<div class='small'>Set your device/router DNS to this ESP32 IP.</div>";
  h += "<script>";
  h += "async function apiGet(u){const r=await fetch(u);return await r.json();}";
  h += "async function apiPost(u){const r=await fetch(u,{method:'POST'});return await r.json();}";
  h += "async function refresh(){try{const s=await apiGet('/api/stats');document.getElementById('ip').textContent=s.ip||'-';";
  h += "document.getElementById('uptime').textContent=s.uptime_s;document.getElementById('q').textContent=s.queries;";
  h += "document.getElementById('b').textContent=s.blocked;document.getElementById('pct').textContent=s.block_pct+'%';";
  h += "document.getElementById('blocking').textContent=s.blocking?'ON':'OFF';document.getElementById('blcount').textContent=s.blocklist_count;";
  h += "document.getElementById('heap').textContent=s.free_heap;document.getElementById('psram').textContent=s.free_psram;}catch(e){} }";
  h += "async function loadLists(){try{const w=await apiGet('/api/whitelist');document.getElementById('wl').value=(w.items||[]).join('\\n');";
  h += "const b=await apiGet('/api/blacklist');document.getElementById('bl').value=(b.items||[]).join('\\n');}catch(e){} }";
  h += "async function saveList(t){const v=document.getElementById(t==='whitelist'?'wl':'bl').value;";
  h += "await fetch('/api/'+t,{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify({items:v.split('\\n')})});alert('Saved');}";
  h += "setInterval(refresh,2000);refresh();loadLists();";
  h += "</script></body></html>";
  return h;
}

void web_server_begin() {
  server.on("/", HTTP_GET, [](AsyncWebServerRequest *req){
    req->send(200, "text/html", htmlPage());
  });

  server.on("/api/stats", HTTP_GET, [](AsyncWebServerRequest *req){
    uint32_t q = dns_get_total_queries();
    uint32_t b = dns_get_total_blocked();
    float pct = (q > 0) ? (100.0f * (float)b / (float)q) : 0.0f;
    JsonDocument doc;
    doc["ip"] = g_ip.toString();
    doc["uptime_s"] = (uint32_t)(millis() / 1000);
    doc["queries"] = q;
    doc["blocked"] = b;
    doc["block_pct"] = String(pct, 1);
    doc["blocking"] = dns_server_get_blocking();
    doc["blocklist_count"] = (uint32_t)blocklist_count();
    doc["free_heap"] = (uint32_t)ESP.getFreeHeap();
    doc["free_psram"] = (uint32_t)ESP.getFreePsram();
    String out; serializeJson(doc, out);
    req->send(200, "application/json", out);
  });

  server.on("/api/blocking/toggle", HTTP_POST, [](AsyncWebServerRequest *req){
    dns_server_set_blocking(!dns_server_get_blocking());
    req->send(200, "application/json", "{\"ok\":true}");
  });

  server.on("/api/blocklist/update", HTTP_POST, [](AsyncWebServerRequest *req){
    // run in a simple way (blocking) - note: may take time
    bool ok = blocklist_download_and_save();
    if (ok) ok = blocklist_load_from_littlefs_to_psram();
    req->send(200, "application/json", ok ? "{\"ok\":true}" : "{\"ok\":false}");
  });

  // whitelist/blacklist endpoints (simple file-based)
  server.on("/api/whitelist", HTTP_GET, [](AsyncWebServerRequest *req){
    String txt;
    storage_read_file("/whitelist.txt", txt);
    JsonDocument doc;
    JsonArray arr = doc["items"].to<JsonArray>();
    int start = 0;
    for (int i = 0; i <= (int)txt.length(); i++) {
      if (i == (int)txt.length() || txt[i] == '\n') {
        String line = txt.substring(start, i);
        line.trim();
        if (line.length() > 0) arr.add(line);
        start = i + 1;
      }
    }
    String out; serializeJson(doc, out);
    req->send(200, "application/json", out);
  });
  server.on("/api/blacklist", HTTP_GET, [](AsyncWebServerRequest *req){
    String txt;
    storage_read_file("/blacklist.txt", txt);
    JsonDocument doc;
    JsonArray arr = doc["items"].to<JsonArray>();
    int start = 0;
    for (int i = 0; i <= (int)txt.length(); i++) {
      if (i == (int)txt.length() || txt[i] == '\n') {
        String line = txt.substring(start, i);
        line.trim();
        if (line.length() > 0) arr.add(line);
        start = i + 1;
      }
    }
    String out; serializeJson(doc, out);
    req->send(200, "application/json", out);
  });

  server.onRequestBody([](AsyncWebServerRequest *req, uint8_t *data, size_t len, size_t index, size_t total){
    if (req->url() == "/api/whitelist" && req->method() == HTTP_POST) {
      String body; for(size_t i=0;i<len;i++) body += (char)data[i];
      JsonDocument doc; deserializeJson(doc, body);
      String out = "";
      if (doc["items"].is<JsonArray>()) {
        for (JsonVariant v : doc["items"].as<JsonArray>()) { out += String(v.as<const char*>()); out += "\n"; }
      }
      storage_write_file("/whitelist.txt", out);
      req->send(200, "application/json", "{\"ok\":true}");
    }
    if (req->url() == "/api/blacklist" && req->method() == HTTP_POST) {
      String body; for(size_t i=0;i<len;i++) body += (char)data[i];
      JsonDocument doc; deserializeJson(doc, body);
      String out = "";
      if (doc["items"].is<JsonArray>()) {
        for (JsonVariant v : doc["items"].as<JsonArray>()) { out += String(v.as<const char*>()); out += "\n"; }
      }
      storage_write_file("/blacklist.txt", out);
      req->send(200, "application/json", "{\"ok\":true}");
    }
  });

  server.begin();
}
