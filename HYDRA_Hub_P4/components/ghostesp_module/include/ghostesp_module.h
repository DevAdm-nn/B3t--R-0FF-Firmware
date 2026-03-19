#pragma once

#include <stdint.h>
#include <stdbool.h>

// GhostESP Operating Modes
typedef enum {
    GHOSTESP_MODE_IDLE = 0,
    GHOSTESP_MODE_DEAUTH,
    GHOSTESP_MODE_BEACON_SPAM,
    GHOSTESP_MODE_PROBE_FLOOD,
    GHOSTESP_MODE_EVIL_PORTAL,
    GHOSTESP_MODE_WIFI_SCAN,
    GHOSTESP_MODE_BLE_SPAM,
    GHOSTESP_MODE_PACKET_MONITOR,
} ghostesp_mode_t;

// Security policy during GhostESP operations
typedef enum {
    GHOSTESP_SECURITY_NORMAL = 0,  // Full security active (recommended)
    GHOSTESP_SECURITY_REDUCED,      // Radar only, no auto-wipe
    GHOSTESP_SECURITY_DISABLED,     // All security off (not recommended)
} ghostesp_security_policy_t;

// Callback for security events during GhostESP operation
typedef void (*ghostesp_security_callback_t)(int threat_level, bool auto_wipe_triggered);

// Initialization
void ghostesp_module_init(void);
bool ghostesp_is_initialized(void);

// Mode Control - Security stays active in background
bool ghostesp_start_mode(ghostesp_mode_t mode, ghostesp_security_policy_t security);
void ghostesp_stop_mode(void);
ghostesp_mode_t ghostesp_get_current_mode(void);
bool ghostesp_is_active(void);

// Security Integration
void ghostesp_register_security_callback(ghostesp_security_callback_t callback);
void ghostesp_pause_for_security(void);  // Temporarily pause WiFi ops for security check
void ghostesp_resume_after_security(void);
bool ghostesp_security_interrupt_pending(void);

// WiFi Tools (GhostESP core functionality)
bool ghostesp_deauth_target(const char *bssid, uint8_t channel, uint16_t packets);
bool ghostesp_beacon_spam(const char *ssid_list[], uint8_t count, uint8_t channel);
bool ghostesp_probe_flood(const char *ssids[], uint8_t count);
bool ghostesp_start_evilportal(const char *portal_name, const char *index_html);
bool ghostesp_wifi_scan(void (*callback)(const char *ssid, int rssi, const char *bssid));

// BLE Tools
bool ghostesp_ble_spam_airpods(void);
bool ghostesp_ble_spam_samsung(void);
bool ghostesp_ble_spam_windows(void);
void ghostesp_ble_stop(void);

// Packet Monitor
bool ghostesp_start_packet_monitor(void (*packet_handler)(uint8_t *data, uint16_t len));
void ghostesp_stop_packet_monitor(void);

// Status
const char *ghostesp_get_mode_name(ghostesp_mode_t mode);
int ghostesp_get_packets_sent(void);
void ghostesp_get_stats(char *buffer, size_t len);

// Emergency stop - Triggered by NFC/Security
void ghostesp_emergency_stop(void);
