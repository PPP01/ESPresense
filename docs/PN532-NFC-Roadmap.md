# PN532-NFC Roadmap — DESFire-AES (jetzt, ESPresense) + Portierbarkeit (später, ESPHome)

## Ziel
- **Jetzt:** MIFARE-DESFire-EV3-**AES-Authentifizierung** in der bestehenden ESPresense-Integration.
- **Gleichzeitig vorbereiten:** den **Kern** des Moduls so strukturieren, dass er später **unverändert** in anderer Firmware läuft — Standalone oder bevorzugt **ESPHome** (wegen OTA-Updates + Home-Assistant-Integration).
- Rollenteilung bleibt: **ESP32 = Reader/Statusgeber** (per MQTT), **Gate-Frontend = Entscheidung + Schloss**.

## Leitprinzip: Kern von Plattform trennen
Heute hängt `src/PN532Nfc.cpp` direkt an ESPresense (HeadlessWiFiSettings, `pub()`/`roomsTopic`, `globals`/`Log`, `spurt`). Für Portierbarkeit aufteilen in:

1. **Core (plattform-agnostisch)** — neu, z. B. `src/Pn532Core.{h,cpp}`
   - Abhängigkeiten nur: **Adafruit_PN532** + **mbedTLS** (beides in Arduino *und* ESP-IDF/ESPHome vorhanden).
   - Enthält: Init, Polling, **Watchdog/RSTPDN-Recovery**, **RF-Feld-Power-Down**, **Classic-Auth**, **DESFire-AES**, **Tag-Provisionierung (Schlüssel schreiben)**.
   - Eingang: `Config`-Struct (SPI-Pins, Reset-Pin, Modus, Classic-Key/Sector/KeyType, DESFire-AID/KeyNo/Key, Poll-/Health-Intervalle).
   - Ausgang: Callbacks/Events statt MQTT — `onReaderState(bool ready)`, `onTag(uid, len, type, authorized)`, `onTagRemoved()`. Optional injizierter Logger.
   - **Kein** MQTT, **keine** Settings-Lib, **kein** globales `Log`.
2. **ESPresense-Adapter** — das heutige `PN532Nfc.cpp`, ausgedünnt
   - Liest HeadlessWiFiSettings → füllt `Config`; Core-Callbacks → `pub()` + HA-Discovery; ruft `core.setup()/loop()`.
   - Verhalten identisch zu heute (gleiche Topics: `nfc_uid`, `nfc_present`, `nfc_authorized`, `nfc_tag_type`, `nfc_reader`).
3. **ESPHome-Adapter** — später, eigene external component
   - Füllt `Config` aus YAML, mappt Callbacks auf ESPHome-Entities/Trigger. **Gleicher Core.**

→ Der teure Teil (PN532-Transport + DESFire-Krypto) wird **einmal** geschrieben und überall genutzt.

## Phasen

### Phase A — Refactor in Core + ESPresense-Adapter (jetzt, **kein** Funktionswechsel)
- `Pn532Core.{h,cpp}` anlegen; Lese-/Auth-/Watchdog-/Power-Logik aus `PN532Nfc.cpp` dorthin verschieben; ESPresense-Aufrufe durch `Config` + Callbacks ersetzen.
- `PN532Nfc.cpp` wird dünner Adapter (Settings rein, Callbacks → MQTT).
- **Akzeptanz:** Build grün, und die bereits verifizierten Tests unverändert: UID, present/Debounce, Classic-`authorized`, MISO-Pull-Recovery, `nfc_reader=ON`.
- Nutzen: Portierbarkeit ist „eingebaut", **bevor** die Krypto dazukommt.

### Phase B — DESFire-EV3-AES im Core (wenn EV3-Tags da sind)
- **Config/Settings** (maskiert via `pstring`): `desfire_aid` (3 B / 6 Hex), `desfire_keyno` (0–13), `desfire_key` (16 B AES / 32 Hex). Optional: `desfire_diversify` (checkbox) + Master-Key.
- **Am ESP gespeichert:** nur **AES-Key (16 B) + AID (3 B) + KeyNo** — *kein* pro-Tag-Material. Ephemer (nicht gespeichert): RndA/RndB, Session-Key, CMAC.
- **Transport:** DESFire-APDUs via `inDataExchange` (ISO-7816-Wrapping). Auth-Frames ≤16 B → vermutlich ohne Lib-Patch; für größere File-Reads ggf. Adafruit-Puffer (64→255) + Timeout patchen (Fork/lokale `lib/`-Kopie).
- **AES-Auth (`0xAA`), 3-Pass mit mbedTLS (AES-128-CBC):**
  `SelectApplication(AID)` → `AuthenticateAES(keyno)` → `enc(RndB)` empfangen → entschlüsseln + rotieren → `enc(RndA‖RndB')` senden → `enc(RndA')` verifizieren → Session-Key ableiten. Erfolg = **authorized**.
- Optional: **Key-Diversifizierung (NXP AN10922)** für pro-Tag-eindeutige Keys (Master-Key am ESP, Tag-Key aus UID abgeleitet).
- Den vorhandenen Erweiterungspunkt `desfireAuthorizeStub()` durch die echte Implementierung ersetzen.
- **Tag-Personalisierung** (separater Einmal-Schritt/Tool): Application anlegen + AES-Key setzen, damit Tags den Key tragen (EV3 ab Werk = DES-All-Zero-PICC-Key).
- Referenzen: NXP **AN12343** (DESFire light/EVx auth), **AN10922** (Key-Diversifizierung), androidcrypto-Tutorials (Transport).

### Phase P — Tag-Provisionierung über die Oberfläche (Schlüssel schreiben)
Motivation: Tags pro Handy zu beschlüsseln ist bei 10+ Stück zu mühsam — daher direkt am Reader, getriggert aus dem Gate-Frontend (MQTT) bzw. der Web-UI.

- **Workflow (Batch-tauglich):** „Provision-Modus" scharf schalten (MQTT-Command / UI-Toggle, inkl. Ziel-Key) → Tags **nacheinander** auflegen → jeder wird automatisch beschrieben → Ergebnis pro Tag wird gemeldet (`nfc_provision_result` = `ok:<UID>` / `fail:<UID>:<grund>`). Nach n Tags wieder entschärfen.
- **Core-API:** `provisionClassic(oldKey, newKeyA, newKeyB)` und (Phase B) `provisionDesfire(...)`; ein „armed"-Zustand im Loop, der den nächsten erkannten Tag schreibt statt nur zu authentifizieren.
- **Classic (kann vor DESFire kommen — `mifareclassic_WriteDataBlock` ist vorhanden):** Sector-Trailer (Block `sector*4+3`) schreiben: neuer Key A + **fest `FF0780`** (Access Bits) + GPB `69` + Key B. Mit altem Key (Werkskey) authentifizieren, dann schreiben.
- **DESFire (Teil von Phase B):** Application anlegen (`CreateApplication`, AES-Settings) + AES-Key setzen/ändern (`ChangeKey`). **Einschränkung (entdeckt):** Die Werks-Auth nutzt Legacy-DES, das im ESP-IDF-mbedTLS-Build **deaktiviert** ist → from-factory-Provisionierung am Gerät derzeit nicht möglich. EV3-Tags einmalig mit Tool personalisieren (AES-App-Key setzen); danach macht die Firmware AES-Auth. Zum Nachrüsten: kleine DES-Impl bündeln oder `MBEDTLS_DES_C` aktivieren.
- **Sicherheit/Brick-Schutz:** Access Bits **immer** `FF0780` hart in der Firmware (nie aus UI), sonst kann ein Sektor dauerhaft sterben. Vor dem Schreiben optional Bestätigung; Ziel-Keys maskiert. Provision-Modus nach Timeout automatisch wieder aus.
- **Verifikation:** nach dem Schreiben mit dem **neuen** Key gegenlesen/authentifizieren → `ok` nur bei Erfolg.

### Phase C — ESPHome external component (später, für OTA + HA)
- `components/pn532_secure/` mit YAML-Schema (Pins, Modus, Classic-/DESFire-Keys) → `Config`; Core eingebunden.
- Outputs: `binary_sensor` „reader ready" / „present" / „authorized", `text_sensor` UID/Typ, `on_tag`-Trigger. HA-Entities + OTA + WiFi + (optional Relais) kommen von ESPHome.
- Hinweis: ESPHome hat **kein** DESFire out-of-the-box ([feature-request #2527](https://github.com/esphome/feature-requests/issues/2527)) — genau dafür liefert unser Core die Logik.

## Was bereits steht (wandert in den Core, bleibt erhalten)
Watchdog/RSTPDN-Recovery, Selbstheilung, RF-Feld-Power-Down, `nfc_reader`-Ready-Flag, Classic-Auth (Sector/KeyType/optional Data-Match), maskierte Key-Speicherung.

## Risiken / offene Punkte
- DESFire-AES ist komplex und erst **mit EV3-Tags testbar**.
- Adafruit-Lib evtl. für größere DESFire-Frames patchen (Fork/lokale Kopie).
- ESPHome-Komponente = eigener C++-Wrapper (DESFire nicht OOTB).
- mbedTLS-API minimal unterschiedlich Arduino vs. ESP-IDF — im Core kapseln.
- Key-Sicherheit am ESP: für „richtig sicher" Flash-Encryption + Secure Boot oder Build-Flag-Key statt NVS.

## Verifikation je Phase
- **A:** bestehende MQTT-Tests unverändert grün (UID/present/authorized/recovery/`nfc_reader`).
- **B:** mit EV3-Tag `authorized=ON` nur bei korrektem Key; falscher Key → OFF; geklonte UID ohne Key → OFF.
- **C:** ESPHome-Gerät zeigt Entities in HA, OTA-Update läuft, gleiche Statuslogik.
