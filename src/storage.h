#pragma once
#include <Arduino.h>
#include <LittleFS.h>

bool storage_begin();
bool storage_read_file(const char* path, String& out);
bool storage_write_file(const char* path, const String& in);
bool storage_exists(const char* path);
