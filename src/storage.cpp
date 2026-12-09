#include "storage.h"

bool storage_begin() {
  if (!LittleFS.begin(true)) {
    return false;
  }
  return true;
}

bool storage_read_file(const char* path, String& out) {
  if (!LittleFS.exists(path)) return false;
  File f = LittleFS.open(path, "r");
  if (!f) return false;
  out = f.readString();
  f.close();
  return true;
}

bool storage_write_file(const char* path, const String& in) {
  File f = LittleFS.open(path, "w");
  if (!f) return false;
  f.print(in);
  f.close();
  return true;
}

bool storage_exists(const char* path) {
  return LittleFS.exists(path);
}
