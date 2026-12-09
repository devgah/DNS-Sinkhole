#pragma once
#include <Arduino.h>

bool blocklist_init_storage();
bool blocklist_download_and_save();
bool blocklist_load_from_littlefs_to_psram();
bool blocklist_is_blocked(const String& domain);
size_t blocklist_count();
void blocklist_clear_psram();
