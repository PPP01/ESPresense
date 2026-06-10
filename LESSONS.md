# Lessons Learned

Erfahrungswerte zu diesem ESPresense-Fork, die nicht direkt aus dem Code ersichtlich sind.
Konkrete Infrastruktur (IPs, Hosts, Zugangsdaten) steht **nicht hier**, sondern lokal in
`.scripts/README.md` (gitignored).

## OTA / Firmware-Update

- **ArduinoOTA (espota) braucht einen Rückkanal Gerät→PC** (TCP, dynamischer Port) zusätzlich
  zur Einladung PC→Gerät (UDP 3232). Über isolierte VLAN-Grenzen hinweg schlägt das fehl
  (`No response from device` bzw. Timeout beim Transfer), weil der Rückweg geblockt ist.
  `--host_ip`/`--host_port` in der `[env:esp32-ota]` machen die Ports wenigstens deterministisch,
  lösen das Routing-Problem aber nicht. espota ist also nur im **selben** L2-Netz zuverlässig.

- **HTTP-Pull ist der VLAN-taugliche Weg** (nur eine Richtung Gerät→Webserver):
  1. `firmware.bin` auf einen HTTP-Server im Geräte-VLAN legen.
  2. MQTT: die URL auf `espresense/rooms/<room>/update/set` publishen.
  3. `Updater::Command` schreibt die URL nach SPIFFS `/update` und ruft `ESP.restart()`.
  4. Beim Boot sieht `Updater::Setup()` die `/update`-Datei und `firmwareUpdate()` zieht die
     Firmware per `HttpReleaseUpdate` (HTTP/HTTPS, folgt Redirects), flasht und rebootet.
  Siehe `src/Updater.cpp`.

- **Der Webserver hat KEINEN Firmware-Upload-Endpunkt** (`src/HttpWebServer.cpp`). Push-OTA
  geht nur über ArduinoOTA; alles andere läuft über den Pull-Mechanismus oben.

- **`partitions_singleapp.csv` ist trotz des Namens OTA-fähig**: enthält `app0` (ota_0) und
  `app1` (ota_1) à 0x1E0000 (~1,96 MB) plus `otadata`. Firmware passt locker; OTA funktioniert.

- **Flash verifizieren**: ohne `-D VERSION` setzt `main.cpp` `ver = ESP.getSketchMD5() + "-" +
  getBuildTimestamp()`. Der Build-Timestamp wird via `update_ts.py` einkompiliert. Nach dem
  Update das Feld `ver` in `espresense/rooms/<room>/telemetry` gegen den frischen Build prüfen.
  (Der MD5-Teil wird zur Laufzeit aus dem Sketch berechnet, steht also nicht als Literal im .bin.)

- **Kein Rollback-Risiko**: `MarkOtaSuccess()` (in `setup()`) ruft beim Boot
  `esp_ota_mark_app_valid_cancel_rollback()` und committet die neue Partition.

## Monitoring

- **Netzwerk-Monitoring statt USB-Serial**: ESPresense ruft in `setup()` bedingungslos
  `Log.enableTcp(6053)` auf (`src/Logger.cpp`) → roher TCP-Log-Stream auf Port **6053**,
  der sich via `esp_log_set_vprintf` auch in die ESP-IDF-Logs hängt. Verbindung ist PC→Gerät,
  also VLAN-tauglich. Nutzbar als `pio device monitor --port socket://<ip>:6053`.
- **Nur ein Client gleichzeitig** — ein neuer Connect kickt den vorherigen.
- Bei `CORE_DEBUG_LEVEL=1` ist der Stream im Leerlauf still; Output kommt bei Events. Für mehr
  Details die `*-verbose`-Envs bauen (`CORE_DEBUG_LEVEL=2`).

## MQTT-Befehle (Topic-Schema)

- Befehle gehen an `espresense/rooms/<room>/<command>/set`, der `<room>`-Slug ist
  `slugify(room)`. Geparst in `main.cpp::onMqttMessage`, dispatcht u.a. an `Updater::Command`
  (`update`, `arduino_ota`, `auto_update`, `prerelease`), `restart`/`reboot`, `name` usw.
- Ein unbekannter Befehl wird trotzdem als `Set | <cmd> to <pay>` geloggt (gut, um den
  6053-Stream zu testen, ohne State zu ändern).
