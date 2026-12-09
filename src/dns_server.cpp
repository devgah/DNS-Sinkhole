#include "dns_server.h"
#include "config.h"
#include "blocklist.h"
#include "dns_cache.h"
#include "led.h"
#include <AsyncUDP.h>
#include <WiFiUdp.h>

static AsyncUDP udp;
static bool blockingEnabled = true;
static uint32_t totalQueries = 0;
static uint32_t totalBlocked = 0;

bool dns_server_get_blocking() { return blockingEnabled; }
void dns_server_set_blocking(bool en) { blockingEnabled = en; }
uint32_t dns_get_total_queries() { return totalQueries; }
uint32_t dns_get_total_blocked() { return totalBlocked; }

static String parseQName(const uint8_t* data, size_t len, size_t& offset) {
  String name = "";
  size_t o = offset;
  while (o < len) {
    uint8_t l = data[o++];
    if (l == 0) break;
    if ((l & 0xC0) == 0xC0) { // compression, skip (not handling pointer well in simple form) - break
      o++; break;
    }
    if (o + l > len) break;
    for (int i = 0; i < l; i++) name += (char)tolower(data[o++]);
    name += ".";
  }
  if (name.endsWith(".")) name.remove(name.length()-1);
  offset = o;
  return name;
}

static void buildBlockedResponse(const uint8_t* req, size_t reqLen, uint8_t* resp, size_t& respLen, uint16_t qtype) {
  memcpy(resp, req, reqLen);
  respLen = reqLen;
  // set flags: QR=1, RA=1
  resp[2] = 0x81; resp[3] = 0x80;
  resp[6] = 0; resp[7] = 1; // QDCOUNT
  if (qtype == 1) { // A
    // append answer: name pointer to offset 12? simplified: use pointer 0xC00C
    size_t p = reqLen;
    resp[p++] = 0xC0; resp[p++] = 0x0C; // name
    resp[p++] = 0x00; resp[p++] = 0x01; // type A
    resp[p++] = 0x00; resp[p++] = 0x01; // class IN
    resp[p++] = 0x00; resp[p++] = 0x00; resp[p++] = 0x00; resp[p++] = 0x3C; // TTL 60
    resp[p++] = 0x00; resp[p++] = 0x04; // rdata len
    resp[p++] = 0; resp[p++] = 0; resp[p++] = 0; resp[p++] = 0; // 0.0.0.0
    respLen = p;
    resp[7] = 1; // ANCOUNT = 1
  } else if (qtype == 28) { // AAAA
    size_t p = reqLen;
    resp[p++] = 0xC0; resp[p++] = 0x0C;
    resp[p++] = 0x00; resp[p++] = 0x1C; // AAAA
    resp[p++] = 0x00; resp[p++] = 0x01;
    resp[p++] = 0x00; resp[p++] = 0x00; resp[p++] = 0x00; resp[p++] = 0x3C;
    resp[p++] = 0x00; resp[p++] = 0x10;
    for (int i = 0; i < 16; i++) resp[p++] = 0;
    respLen = p;
    resp[7] = 1;
  } else {
    // NXDOMAIN-ish minimal
    resp[2] = 0x81; resp[3] = 0x83; // NXDOMAIN
    resp[7] = 0;
  }
  resp[8] = 0; resp[9] = 0; // NSCOUNT
  resp[10] = 0; resp[11] = 0; // ARCOUNT
}

static void handlePacket(AsyncUDPPacket& packet) {
  const uint8_t* data = packet.data();
  size_t len = packet.length();
  if (len < 12) return;
  totalQueries++;
  size_t offset = 12;
  String qname = parseQName(data, len, offset);
  if (offset + 4 > len) return;
  uint16_t qtype = (data[offset] << 8) | data[offset+1];
  // uint16_t qclass = (data[offset+2] << 8) | data[offset+3];

  if (qname.length() == 0) return;

  // check cache
  uint8_t cached[512];
  size_t cachedLen = sizeof(cached);
  uint32_t remainTtl = 0;
  if (dns_cache_get(qname, qtype, cached, cachedLen, remainTtl)) {
    // fix ID
    cached[0] = data[0]; cached[1] = data[1];
    packet.write(cached, cachedLen);
    return;
  }

  bool blocked = false;
  if (blockingEnabled && (qtype == 1 || qtype == 28)) {
    if (blocklist_is_blocked(qname)) blocked = true;
  }

  if (blocked) {
    totalBlocked++;
    led_blink_blocked();
    uint8_t resp[512];
    size_t respLen = 0;
    buildBlockedResponse(data, len, resp, respLen, qtype);
    packet.write(resp, respLen);
    dns_cache_put(qname, qtype, resp, respLen, 60);
    return;
  }

  // forward to upstream
  WiFiUDP u;
  IPAddress upstream = UPSTREAM_DNS_1;
  u.begin(0);
  u.beginPacket(upstream, UPSTREAM_DNS_PORT);
  u.write(data, len);
  u.endPacket();
  // wait
  uint32_t start = millis();
  bool got = false;
  uint8_t rbuf[1024];
  int rlen = 0;
  while (millis() - start < 1500) {
    int sz = u.parsePacket();
    if (sz > 0) {
      rlen = u.read(rbuf, sizeof(rbuf));
      got = true;
      break;
    }
    delay(2);
  }
  u.stop();
  if (got && rlen > 0) {
    rbuf[0] = data[0]; rbuf[1] = data[1]; // fix ID
    packet.write(rbuf, rlen);
    dns_cache_put(qname, qtype, rbuf, rlen, 120);
  } else {
    // try fallback
    WiFiUDP u2;
    u2.begin(0);
    u2.beginPacket(UPSTREAM_DNS_2, UPSTREAM_DNS_PORT);
    u2.write(data, len);
    u2.endPacket();
    start = millis();
    got = false;
    while (millis() - start < 1500) {
      int sz = u2.parsePacket();
      if (sz > 0) {
        rlen = u2.read(rbuf, sizeof(rbuf));
        got = true;
        break;
      }
      delay(2);
    }
    u2.stop();
    if (got && rlen > 0) {
      rbuf[0] = data[0]; rbuf[1] = data[1];
      packet.write(rbuf, rlen);
      dns_cache_put(qname, qtype, rbuf, rlen, 120);
    }
  }
}

void dns_server_begin() {
  dns_cache_init();
  if (udp.listen(DNS_PORT)) {
    udp.onPacket(handlePacket);
  }
}
