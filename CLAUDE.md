# CLAUDE.md

Leitfaden für Claude Code in diesem Repository. Siehe auch `AGENTS.md` (Build-Regeln) und
`LESSONS.md` (Erfahrungswerte zu OTA & Monitoring).

## Was ist das

Fork von [ESPresense](https://github.com/ESPresense/ESPresense), erweitert um:

- **LD2410C 24GHz-Radar via UART** (statt nur GPIO-OUT-Pin) — `src/RadarUart.cpp`
- **Stillstand-Bestätigungslogik** auf dem ESP32 (`still_confirmed`) + erweiterte Radar-MQTT-Topics
- **PN532 NFC-Reader** (MIFARE Classic / DESFire) — `src/PN532Nfc.cpp`

Das BLE-Tracking von ESPresense (Fingerprinting, Kalman-Filter, optimiertes Scan-Timing) bleibt
**unverändert** — nur Radar/NFC kommen dazu. Die Firmware speist ein Node.js-Backend
("GateFrontend") für eine Tor-Automatik. Details zum Vorhaben: `espresense-fork-prompt.md`.

## Hardware-Scope

**Nur ESP32-WROOM-32.** Keine Änderungen an den S3/C6/C3-Varianten vornehmen — es wird
ausschließlich der `esp32`-Build (Board `esp32dev`) verwendet.

## Build & Flash

PlatformIO. Relevante Environments in `platformio.ini`:

- `esp32` — Standard-Build (seriell): `pio run -e esp32 -t upload`
- `esp32-ota` — drahtlos (ArduinoOTA/espota), **nur im selben L2-Netz** zuverlässig
- `esp32-verbose` — `CORE_DEBUG_LEVEL=2` für ausführliche Logs

```bash
pio run -e esp32                 # bauen
pio run -e esp32 -t upload       # seriell flashen
```

> `pio-on` ist eine Profil-Funktion zum Aktivieren der PlatformIO-Umgebung; in nicht-interaktiven
> Shells nicht verfügbar — dort `pio` direkt aufrufen (liegt im PATH).

## Web-UI

Nach Änderungen unter `ui/` zwingend `npm run build` **in diesem Ordner** ausführen — das
regeneriert die C++-Header unter `src/` (eingebettete UI). Ohne diesen Schritt wirkt die
Änderung nicht in der Firmware.

## OTA-Deploy & Monitoring (VLAN-Setup)

Das Zielgerät liegt in einem isolierten VLAN; espota funktioniert dorthin **nicht** (Rückkanal
geblockt). Stattdessen:

- **Flashen** per HTTP-Pull: Firmware auf einen Webserver im Geräte-VLAN, dann MQTT-Befehl
  `update` mit der URL → Gerät zieht & flasht selbst.
- **Monitoring** über den eingebauten TCP-Log-Server auf Port **6053**:
  `pio device monitor --port socket://<geraet-ip>:6053`.

Fertige Helfer + konkrete Infrastruktur (IPs, Hosts, Topics, verschlüsselte Credentials):
**`.scripts/`** (gitignored) — siehe `.scripts/README.md`. Hintergründe: `LESSONS.md`.

## Schlüssel-Dateien

| Datei | Zweck |
| --- | --- |
| `src/main.cpp` | `setup()`/`loop()`, MQTT-Subscribe & `onMqttMessage`-Dispatch, Topic-Aufbau |
| `src/Updater.cpp` | ArduinoOTA-Setup (Port 3232), HTTP-Pull-Update, `Command()` (`update` etc.) |
| `src/HttpReleaseUpdate.cpp` | Firmware-Stream → Flash (`Update.*`) |
| `src/Logger.cpp` | Log-Abstraktion + TCP-Log-Server (`enableTcp(6053)`) |
| `src/HttpWebServer.cpp` | Web-/WebSocket-Server (kein Firmware-Upload-Endpunkt) |
| `src/RadarUart.cpp` | LD2410C UART + Stillstand-Bestätigung |
| `src/PN532Nfc.cpp` | NFC-Reader (MIFARE/DESFire) |
| `src/mqtt.cpp` | MQTT-Discovery/Telemetrie |
| `platformio.ini` | Environments, Build-Flags, Partitionen |

## Stolpersteine

- `partitions_singleapp.csv` ist **trotz Namens OTA-fähig** (app0/app1 + otadata).
- MQTT-Befehle: `espresense/rooms/<room>/<command>/set`. Nach dem Flash `ver` in
  `.../telemetry` gegen den Build-Timestamp prüfen.
- Mehr dazu in `LESSONS.md`.
