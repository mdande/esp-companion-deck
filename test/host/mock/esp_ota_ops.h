#pragma once
extern int g_confirmed;
inline void esp_ota_mark_app_valid_cancel_rollback() { g_confirmed++; }
