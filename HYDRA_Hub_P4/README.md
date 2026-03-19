# HYDRA Hub P4 - Security Edition v2.1

Complete ESP-IDF project for the HYDRA Hub P4 with comprehensive security perimeter and firmware management capabilities.

## Features

### Core Systems
- **SD Card Hotswap** - Load .bin firmware files, auto-detect, OTA updates
- **AI Personality** - Self-learning assistant with troubleshooting capabilities
- **Mirrored LVGL UI** - 7-tab touchscreen interface (60fps, glass morphism)
- **React Web GUI** - Real-time WebSocket dashboard, mobile responsive
- **HYDRA Protocol** - AES-256-GCM encrypted node communication
- **Security Engine** - Multi-level wipe protection, integrity checks
- **Node Manager** - 3x UART node management with heartbeat
- **Web Server** - REST API, WebSocket, SPIFFS hosting
- **GPS Tracking** - Neo-6M NMEA parsing

### Security Perimeter
- **Qiachip 433MHz RF** - Fixed code, EV1527, KeeLoq protocols with jamming detection
- **HLK-LD2450 24GHz Radar** - Human tracking, tamper detection, auto-wipe capability
- **PN532 NFC/RFID** - Failsafe authentication, emergency master tag

## Hardware Pinout

| Peripheral | Pins | Interface |
|------------|------|-----------|
| SD Card | CS=10, MOSI=11, MISO=13, CLK=12, CD=14 | SPI3 |
| GPS (Neo-6M) | TX=17, RX=18 | UART1 @ 9600 |
| Radar (HLK-LD2450) | TX=41, RX=42 | UART2 @ 115200 |
| NFC (PN532) | SDA=5, SCL=6 | I2C @ 100kHz |
| RF433 (Qiachip) | TX=41, RX=42, EN=40 | RMT |
| Display | TBD | SPI/LVGL |
| WiFi/BT | Internal | ESP32-P4 |

## Quick Start

### Prerequisites
- ESP-IDF v5.1 or later
- Espressif IDE (VS Code extension or Eclipse)
- ESP32-P4 development board

### Import into Espressif IDE

1. **Clone/Extract** this project to your workspace
2. **Open Espressif IDE** → File → Import → Existing Project
3. **Select** the `HYDRA_Hub_P4` folder
4. **Set Target** to `esp32p4`
5. **Build** the project (Ctrl+B)
6. **Flash** to your device (Ctrl+F)

### Build Commands
```bash
idf.py set-target esp32p4
idf.py build
idf.py flash monitor
```

## Usage

### Loading Firmware
1. Format SD card as FAT32
2. Create `/firmware/` directory
3. Copy `.bin` files to `/firmware/`
4. Insert SD card - firmware list appears in Web UI
5. Click Load to flash and reboot

### Security System
- **DISARMED** (default): Radar monitors but no auto-wipe
- **ARM**: Present authorized RFID tag to enable auto-wipe
- **DISARM**: Present tag again to disable
- **Emergency**: Master UID `DE:AD:BE:EF:CA:FE:00` always aborts

## API Endpoints

| Endpoint | Method | Description |
|----------|--------|-------------|
| `/` | GET | Web dashboard |
| `/ws` | WS | WebSocket for real-time data |
| `/api/firmware/list` | GET | List available firmware files |
| `/api/firmware/load` | POST | Load and flash firmware |
| `/api/radar/data` | GET | Get current radar targets |
| `/api/security/toggle` | POST | Toggle armed/disarmed state |

## License

HYDRA Hub P4 Security Edition
