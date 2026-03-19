# HYDRA Hub P4 + GhostESP Module v3.0

Complete ESP-IDF project with integrated GhostESP penetration testing tools running INSIDE the HYDRA security perimeter.

## Key Difference: Modular Integration

Unlike loading GhostESP as external firmware (which replaces HYDRA completely), this version **integrates GhostESP as a module** that runs alongside HYDRA:

```
┌─────────────────────────────────────────┐
│  HYDRA Hub Firmware (Always Running)    │
│  ├── Security Perimeter (Radar/NFC)     │
│  ├── Web Server                         │
│  ├── LVGL UI                            │
│  └── Node Manager                       │
│                                         │
│  ┌─────────────────────────────────┐    │
│  │  GhostESP Module (When Active)  │    │
│  │  ├── Deauth                     │    │
│  │  ├── Beacon Spam                │    │
│  │  ├── Evil Portal                │    │
│  │  ├── BLE Spam                   │    │
│  │  └── Packet Monitor             │    │
│  └─────────────────────────────────┘    │
│                                         │
│  Security Monitor (10Hz)                │
│  └── Can pause/stop GhostESP            │
└─────────────────────────────────────────┘
```

## Security During GhostESP Operations

**The security perimeter REMAINS ACTIVE** while GhostESP runs:

| Feature | Status During GhostESP | Action on Threat |
|---------|----------------------|------------------|
| 24GHz Radar | ✅ Active | Pause GhostESP, trigger wipe if armed |
| NFC/RFID | ✅ Active | Can disarm abort wipe |
| Auto-wipe | ✅ Armed if enabled | Stops GhostESP first, then wipes |
| 433MHz RF | ✅ Active | Independent monitoring |
| Web Dashboard | ✅ Active | Shows GhostESP + Security status |
| GPS | ✅ Active | Continues tracking |

## GhostESP Security Policies

When starting a GhostESP operation, choose security level:

### `NORMAL` (Recommended)
- Full tamper detection active
- Auto-wipe will trigger if armed
- GhostESP pauses on Level 2+ threat
- **Best for**: All operations

### `REDUCED`
- Radar monitors but no auto-wipe
- Logs threats only
- **Best for**: Known safe locations

### `DISABLED` (Not Recommended)
- All security off
- **Best for**: Never - only if hardware fails

## API Endpoints

### Start GhostESP Operation
```bash
POST /api/ghostesp/start
Content-Type: application/json

{
  "mode": "deauth",
  "security": "normal"
}
```

Modes: `deauth`, `beacon`, `scan`, `evilportal`, `blespam`, `probe`

### Stop Operation
```bash
POST /api/ghostesp/stop
```

### Get Status
```bash
GET /api/ghostesp/status

Response:
{
  "active": true,
  "mode": "DEAUTH",
  "packets_sent": 15420,
  "security_paused": false,
  "radar_monitoring": true
}
```

### WiFi Deauth
```bash
POST /api/ghostesp/deauth
{
  "bssid": "AA:BB:CC:DD:EE:FF",
  "channel": 6,
  "packets": 1000
}
```

### WiFi Scan
```bash
GET /api/ghostesp/scan
```

## Web UI Dashboard

The touchscreen UI now includes a **GhostESP tab** showing:
- Current mode (Idle/Deauth/Beacon/etc.)
- Packets sent
- Security status
- Pause/Resume controls

## LVGL UI Tabs

1. **Main** - System overview
2. **Radar** - Live target tracking (always works)
3. **GhostESP** - Penetration testing tools status
4. **Security** - Arm/disarm, RFID management
5. **GPS** - Location tracking
6. **Nodes** - Connected HYDRA nodes
7. **Settings** - System configuration

## Example Usage Flow

### Scenario: WiFi Audit in Public Space

1. **Power on** - System boots to HYDRA Hub
2. **Present RFID tag** - Arm security (auto-wipe enabled)
3. **Via Web UI**:
   ```bash
   POST /api/ghostesp/start
   {"mode": "scan", "security": "normal"}
   ```
4. **GhostESP scans** while radar monitors for approach
5. **If someone approaches <1.5m**:
   - GhostESP **pauses immediately**
   - 10-second countdown starts
   - Present RFID tag to abort wipe
   - Or let it wipe and return to HYDRA
6. **Resume** after threat cleared

### Emergency Stop

Present **Master RFID tag** (`DE:AD:BE:EF:CA:FE:00`) anytime:
- Immediately stops GhostESP
- Aborts any wipe countdown
- Returns full control to HYDRA

## Security Integration Code

```c
// GhostESP calls this every 100ms via security monitor
void ghostesp_security_check() {
    int threat = radar_get_threat_level();

    if (threat >= RADAR_THREAT_TAMPER) {
        // Immediate pause
        ghostesp_pause_for_security();

        // Trigger wipe if armed
        if (security_is_armed()) {
            security_trigger_wipe_countdown();
        }
    }
}
```

## File Structure

```
components/
├── ghostesp_module/          # NEW: Integrated GhostESP
│   ├── core/
│   │   ├── ghostesp_core.c   # Main controller with security hooks
│   │   └── ghostesp_monitor.c # Packet monitor
│   ├── wifi/
│   │   └── ghostesp_wifi.c   # Deauth, beacon spam, scan
│   ├── evilportal/
│   │   └── ghostesp_evilportal.c
│   ├── blespam/
│   │   └── ghostesp_ble.c
│   └── include/
│       └── ghostesp_module.h
├── hub_radar/                # Provides threat data to GhostESP
├── hub_nfc/                  # Provides disarm capability
└── [other HYDRA components]  # All remain active
```

## Building

```bash
cd HYDRA_Hub_P4
idf.py set-target esp32p4
idf.py build
idf.py flash monitor
```

## Comparison: External vs Integrated

| Feature | External GhostESP.bin | Integrated Module |
|---------|----------------------|-------------------|
| Security while running | ❌ None | ✅ Full perimeter |
| Auto-wipe on tamper | ❌ No | ✅ Yes |
| Return to HYDRA | ❌ Manual reflash | ✅ API call / Automatic |
| Web dashboard | ❌ GhostESP only | ✅ HYDRA + GhostESP stats |
| Radar visibility | ❌ None | ✅ Live on screen |
| NFC abort | ❌ None | ✅ Master tag works |
| GPS tracking | ❌ None | ✅ Active |

## License

HYDRA Hub P4 + GhostESP Module - Integrated Security Edition
