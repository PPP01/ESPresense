#include "PN532Nfc.h"

#include <Adafruit_PN532.h>
#include <SPI.h>
#include <HeadlessWiFiSettings.h>

#include "Pn532Desfire.h"
#include "defaults.h"
#include "globals.h"
#include "mqtt.h"
#include "string_utils.h"

namespace PN532Nfc {

static Adafruit_PN532* nfc = nullptr;

// Configuration (software SPI pins)
static int8_t sckPin = DEFAULT_PN532_SPI_SCK;
static int8_t misoPin = DEFAULT_PN532_SPI_MISO;
static int8_t mosiPin = DEFAULT_PN532_SPI_MOSI;
static int8_t ssPin = DEFAULT_PN532_SPI_SS;
static int8_t resetPin = DEFAULT_PN532_RESET_PIN;  // RSTPDN, -1 = software-only recovery
static long mode = DEFAULT_PN532_MODE;          // 0 = MIFARE Classic, 1 = MIFARE DESFire
static long keyType = DEFAULT_PN532_KEY_TYPE;   // 0 = Key A, 1 = Key B
static long sector = DEFAULT_PN532_SECTOR;
static String keyHex = DEFAULT_PN532_KEY;
static bool requireDataMatch = DEFAULT_PN532_REQUIRE_DATA;
static String expectedHex = "";
static long pollMs = DEFAULT_PN532_POLL_MS;
static String desfireAidHex = DEFAULT_PN532_DESFIRE_AID;
static long desfireKeyNo = DEFAULT_PN532_DESFIRE_KEYNO;
static String desfireKeyHex = DEFAULT_PN532_DESFIRE_KEY;
static String provisionOldKeyHex = DEFAULT_PN532_PROVISION_OLD_KEY;

// Derived secrets
static uint8_t keyBytes[6];
static bool keyValid = false;
static uint8_t expectedBytes[16];
static bool expectedValid = false;
static uint8_t desfireAid[3];
static uint8_t desfireKeyBytes[16];
static bool desfireKeyValid = false;

// Provisioning (write keys onto tags) — transient, armed via MQTT command
static bool provisionArmed = false;
static unsigned long provisionUntil = 0;

// State
static bool active = false;
static bool online = false;
static unsigned long lastPoll = 0;
static unsigned long lastSeen = 0;
static unsigned long lastHealthMillis = 0;
static uint8_t healthFails = 0;  // consecutive failed liveness probes (debounce)
static bool healthy = true;      // false after a detected freeze until a full reinit succeeds
static bool cachedAuth = false;

// Last published values (change detection)
static uint8_t lastUidBytes[7];
static uint8_t lastUidLen = 0;
static int8_t lastPresent = -1;
static int8_t lastAuth = -1;
static int8_t lastReader = -1;  // change-detection for the nfc_reader (ready) flag

static void publishBinary(const char* suffix, bool value, int8_t& last) {
    int8_t v = value ? 1 : 0;
    if (v == last) return;
    last = v;
    pub((roomsTopic + "/" + suffix).c_str(), 0, true, value ? "ON" : "OFF");
}

// Hard-reset the PN532 via its RSTPDN line (active low). No-op if not wired.
static void pulseReset() {
    if (resetPin < 0) return;
    digitalWrite(resetPin, LOW);
    delay(20);
    digitalWrite(resetPin, HIGH);
    delay(50);  // give the module time to boot after reset release
}

// Read the firmware version with a few retries (the PN532 needs a moment after
// power-up / reset before it answers). Returns 0 if it never responds.
static uint32_t probeFirmware() {
    uint32_t ver = 0;
    for (int i = 0; i < 3 && !ver; i++) {
        ver = nfc->getFirmwareVersion();
        if (!ver) delay(50);
    }
    return ver;
}

void ConnectToWifi(bool updating) {
    sckPin = HeadlessWiFiSettings.integer("pn532_spi_sck", -1, 48, DEFAULT_PN532_SPI_SCK, "PN532 SPI SCK pin (-1 to disable)");
    misoPin = HeadlessWiFiSettings.integer("pn532_spi_miso", -1, 48, DEFAULT_PN532_SPI_MISO, "PN532 SPI MISO pin (input-only pin ok)");
    mosiPin = HeadlessWiFiSettings.integer("pn532_spi_mosi", -1, 48, DEFAULT_PN532_SPI_MOSI, "PN532 SPI MOSI pin");
    ssPin = HeadlessWiFiSettings.integer("pn532_spi_ss", -1, 48, DEFAULT_PN532_SPI_SS, "PN532 SPI SS/CS pin");
    resetPin = HeadlessWiFiSettings.integer("pn532_reset_pin", -1, 48, DEFAULT_PN532_RESET_PIN, "PN532 RSTPDN reset pin (-1 if not wired)");
    mode = HeadlessWiFiSettings.dropdown("pn532_mode", {"MIFARE Classic", "MIFARE DESFire"}, DEFAULT_PN532_MODE, "PN532 tag mode");
    keyType = HeadlessWiFiSettings.dropdown("pn532_key_type", {"Key A", "Key B"}, DEFAULT_PN532_KEY_TYPE, "Classic key type");
    sector = HeadlessWiFiSettings.integer("pn532_sector", 0, 39, DEFAULT_PN532_SECTOR, "Classic sector to authenticate");
    keyHex = HeadlessWiFiSettings.pstring("pn532_key", DEFAULT_PN532_KEY, "Classic key (12 hex chars - Crypto1 is weak, set your own)");
    requireDataMatch = HeadlessWiFiSettings.checkbox("pn532_require_data", DEFAULT_PN532_REQUIRE_DATA, "Also require block data == expected value");
    expectedHex = HeadlessWiFiSettings.pstring("pn532_expected", "", "Expected block data (32 hex chars)");
    pollMs = HeadlessWiFiSettings.integer("pn532_poll_ms", 100, 5000, DEFAULT_PN532_POLL_MS, "PN532 poll interval (ms)");
    desfireAidHex = HeadlessWiFiSettings.string("pn532_desfire_aid", DEFAULT_PN532_DESFIRE_AID, "DESFire application id (6 hex)");
    desfireKeyNo = HeadlessWiFiSettings.integer("pn532_desfire_keyno", 0, 13, DEFAULT_PN532_DESFIRE_KEYNO, "DESFire key number");
    desfireKeyHex = HeadlessWiFiSettings.pstring("pn532_desfire_key", DEFAULT_PN532_DESFIRE_KEY, "DESFire AES-128 key (32 hex)");
    provisionOldKeyHex = HeadlessWiFiSettings.pstring("pn532_provision_old_key", DEFAULT_PN532_PROVISION_OLD_KEY, "Classic factory key for provisioning (12 hex)");
}

void SerialReport() {
    Log.print("PN532 NFC:    ");
    if (sckPin >= 0 && misoPin >= 0 && mosiPin >= 0 && ssPin >= 0)
        Log.println(String(mode == 0 ? "MIFARE Classic" : "DESFire") + " (SCK=" + String(sckPin) + " MISO=" + String(misoPin) + " MOSI=" + String(mosiPin) + " SS=" + String(ssPin) + " RST=" + String(resetPin) + ")");
    else
        Log.println("disabled");
}

void Setup() {
    if (sckPin < 0 || misoPin < 0 || mosiPin < 0 || ssPin < 0) return;

    keyValid = hextostr(keyHex, keyBytes, 6);
    expectedValid = hextostr(expectedHex, expectedBytes, 16);
    if (!hextostr(desfireAidHex, desfireAid, 3)) {
        desfireAid[0] = 0x00; desfireAid[1] = 0x00; desfireAid[2] = 0x01;
    }
    desfireKeyValid = hextostr(desfireKeyHex, desfireKeyBytes, 16);

    if (resetPin >= 0) {
        pinMode(resetPin, OUTPUT);
        // Hard-reset the module on boot. An ESP reset alone does NOT reset the PN532
        // (its 3V3 stays up), so without this it keeps its stale state and needs a
        // manual power-cycle after each flash/reboot. The reset + generous settle
        // (pulseReset) + retries (probeFirmware) make detection reliable.
        pulseReset();
    }

    nfc = new Adafruit_PN532((uint8_t)sckPin, (uint8_t)misoPin, (uint8_t)mosiPin, (uint8_t)ssPin);
    nfc->begin();
    active = true;  // configured; the watchdog keeps trying until the chip is ready

    uint32_t ver = probeFirmware();
    if (ver) {
        nfc->SAMConfig();
        // Bound the PN532's internal passive-activation retries so readPassiveTargetID
        // returns promptly and stays in sync with our polling. With the default (infinite)
        // retries the reader keeps working internally after the host has timed out, which
        // desyncs the two and makes a held tag flicker present ON/OFF.
        nfc->setPassiveActivationRetries(0x02);
        healthy = true;
        Log.printf("PN532: found (fw 0x%08lx)\r\n", (unsigned long)ver);
    } else {
        healthy = false;  // not ready yet -> watchdog will hard-reset + retry
        Log.println("PN532: not found on SPI - watchdog will keep retrying");
    }
    if (mode == 0 && !keyValid)
        Log.println("PN532: WARNING - Classic key invalid (need 12 hex chars), authorization will fail");
    if (mode == 1 && !desfireKeyValid)
        Log.println("PN532: WARNING - DESFire key invalid (need 32 hex chars), authorization will fail");
}

// Full MIFARE Classic authorization: authenticate the configured sector with the
// configured key, optionally verify the data block equals an expected secret.
static bool classicAuthorize(uint8_t* uid, uint8_t uidLen) {
    if (!keyValid) return false;
    uint8_t keyNum = (keyType == 1) ? 1 : 0;  // 0 = Key A, 1 = Key B
    // First data block of the sector (1K/4K block layout)
    uint32_t block = (sector < 32) ? (uint32_t)(sector * 4) : (uint32_t)(128 + (sector - 32) * 16);

    if (!nfc->mifareclassic_AuthenticateBlock(uid, uidLen, block, keyNum, keyBytes)) return false;
    if (!requireDataMatch) return true;

    uint8_t data[16];
    if (!nfc->mifareclassic_ReadDataBlock(block, data)) return false;
    if (!expectedValid) return true;  // require_data on but no expected configured -> auth alone authorizes
    return memcmp(data, expectedBytes, 16) == 0;
}

// DESFire EV3 AES authorization: prove the tag knows the configured AES key.
// (Implementation in Pn532Desfire — UNTESTED until EV3 tags are available.)
static bool desfireAuthorize(uint8_t* uid, uint8_t uidLen) {
    (void)uid;
    (void)uidLen;
    if (!desfireKeyValid) return false;
    return Pn532Desfire::authenticateAES(*nfc, desfireAid, (uint8_t)desfireKeyNo, desfireKeyBytes);
}

// Provision a MIFARE Classic tag: authenticate the sector trailer with the factory key
// and rewrite it so the tag carries the reader's configured key (Key A and B), keeping
// the safe transport access bits (FF 07 80) so it stays re-keyable. Returns true on
// success (verified by re-authenticating with the new key).
static bool provisionClassic(uint8_t* uid, uint8_t uidLen) {
    if (!keyValid) return false;  // need a target key configured
    uint8_t oldKey[6];
    if (!hextostr(provisionOldKeyHex, oldKey, 6)) return false;

    uint32_t trailer = (sector < 32) ? (uint32_t)(sector * 4 + 3)
                                     : (uint32_t)(128 + (sector - 32) * 16 + 15);

    // Authenticate the trailer with the current Key A (factory/old key).
    if (!nfc->mifareclassic_AuthenticateBlock(uid, uidLen, trailer, 0, oldKey)) return false;

    uint8_t block[16];
    memcpy(block, keyBytes, 6);   // Key A = configured key
    block[6] = 0xFF;
    block[7] = 0x07;
    block[8] = 0x80;              // transport access bits (reversible) — do NOT change
    block[9] = 0x69;             // GPB
    memcpy(block + 10, keyBytes, 6);  // Key B = configured key
    if (!nfc->mifareclassic_WriteDataBlock(trailer, block)) return false;

    // Verify: re-select the card and authenticate the trailer with the new key.
    uint8_t u2[7];
    uint8_t l2 = 0;
    if (!nfc->readPassiveTargetID(PN532_MIFARE_ISO14443A, u2, &l2, 100)) return false;
    return nfc->mifareclassic_AuthenticateBlock(u2, l2, trailer, 0, keyBytes);
}

// Provision the presented tag according to the configured mode. Returns true on success.
static bool provisionTag(uint8_t* uid, uint8_t uidLen) {
    if (mode == 1) {
        if (!desfireKeyValid) return false;
        return Pn532Desfire::provision(*nfc, desfireAid, (uint8_t)desfireKeyNo, desfireKeyBytes);
    }
    return provisionClassic(uid, uidLen);
}

// Switch the PN532 RF field off (RFConfiguration). The next readPassiveTargetID
// turns it back on automatically; keeping it off between idle polls saves power.
static void powerDownField() {
    uint8_t cmd[] = {0x32, 0x01, 0x00};
    nfc->sendCommandCheckAck(cmd, sizeof(cmd));
}

// Recover an unresponsive PN532: hard-reset via RSTPDN if wired, then re-init.
static bool reinitReader() {
    pulseReset();
    nfc->begin();
    if (!probeFirmware()) return false;
    nfc->SAMConfig();
    nfc->setPassiveActivationRetries(0x02);
    return true;
}

void Loop() {
    if (!active) return;

    unsigned long now = millis();

    // Anti-freeze watchdog. When healthy, probe liveness periodically and flag a
    // freeze after two consecutive failures. When unhealthy, attempt a FULL reinit
    // (hard reset + begin + SAMConfig) each interval; only a complete reinit clears
    // the flag, so a chip that was reset but not yet reconfigured never reads stale.
    // When healthy, probe at the normal interval; when down, retry recovery faster.
    unsigned long interval = healthy ? DEFAULT_PN532_HEALTHCHECK_MS : 5000;
    if (now - lastHealthMillis >= interval) {
        lastHealthMillis = now;
        if (healthy) {
            if (!nfc->getFirmwareVersion()) {
                if (++healthFails >= 2) {
                    healthy = false;
                    healthFails = 0;
                    Log.println("PN532: unresponsive");
                    publishBinary("nfc_reader", false, lastReader);
                }
            } else {
                healthFails = 0;
            }
        } else {
            Log.println("PN532: reinitializing...");
            if (reinitReader()) {
                healthy = true;
                Log.println("PN532: recovered");
                publishBinary("nfc_reader", true, lastReader);
            } else {
                Log.println("PN532: recovery failed, will retry");
            }
        }
    }

    if (!healthy) return;  // skip reads until a full reinit has succeeded

    // Auto-disarm provisioning after its timeout.
    if (provisionArmed && now > provisionUntil) {
        provisionArmed = false;
        pub((roomsTopic + "/nfc_provision").c_str(), 0, true, "OFF");
        Log.println("PN532: provision mode timed out");
    }

    if (now - lastPoll < (unsigned long)pollMs) return;
    lastPoll = now;

    uint8_t uid[7];
    uint8_t uidLen = 0;
    bool found = nfc->readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLen, 50);

    if (found && uidLen > 0) {
        lastSeen = now;
        publishBinary("nfc_present", true, lastPresent);

        bool newTag = (uidLen != lastUidLen) || memcmp(uid, lastUidBytes, uidLen) != 0;
        if (newTag) {
            memcpy(lastUidBytes, uid, uidLen);
            lastUidLen = uidLen;

            String uidStr = hexStr(uid, uidLen).c_str();
            uidStr.toUpperCase();
            pub((roomsTopic + "/nfc_uid").c_str(), 0, true, uidStr.c_str());

            const char* tagType = (uidLen == 4) ? "MIFARE Classic (4B UID)"
                                : (uidLen == 7) ? "ISO14443A 7B (DESFire/Ultralight)"
                                                : "ISO14443A";
            pub((roomsTopic + "/nfc_tag_type").c_str(), 0, true, tagType);

            if (provisionArmed) {
                // Write the configured key onto the tag instead of authenticating.
                bool ok = provisionTag(uid, uidLen);
                String res = (ok ? String("ok:") : String("fail:")) + uidStr;
                pub((roomsTopic + "/nfc_provision_result").c_str(), 0, true, res.c_str());
                Log.println("PN532: provision " + res);
                cachedAuth = false;  // re-evaluated next time the tag is presented
            } else {
                // Authenticate once per new tag; cached while the same tag stays in field.
                cachedAuth = (mode == 1) ? desfireAuthorize(uid, uidLen)
                                         : classicAuthorize(uid, uidLen);
            }
        }
        publishBinary("nfc_authorized", cachedAuth, lastAuth);
    } else {
        // Idle: power down the RF field until the next poll re-enables it (saves power).
        powerDownField();
        if (lastPresent == 1 && (now - lastSeen) > DEFAULT_PN532_ABSENCE_MS) {
            // Debounced removal: drop presence/authorization and force re-auth on next tag.
            publishBinary("nfc_present", false, lastPresent);
            publishBinary("nfc_authorized", false, lastAuth);
            cachedAuth = false;
            lastUidLen = 0;
        }
    }
}

bool SendDiscovery() {
    if (!active) return true;

    if (!sendBinarySensorDiscovery("Nfc Reader", EC_DIAGNOSTIC, "connectivity")) return false;
    if (!sendSensorDiscovery("Nfc Uid", EC_DIAGNOSTIC)) return false;
    if (!sendBinarySensorDiscovery("Nfc Present", EC_NONE, "occupancy")) return false;
    if (!sendBinarySensorDiscovery("Nfc Authorized", EC_NONE, "lock")) return false;
    if (!sendSensorDiscovery("Nfc Tag Type", EC_DIAGNOSTIC)) return false;
    if (!sendSensorDiscovery("Nfc Provision Result", EC_DIAGNOSTIC)) return false;

    return true;
}

bool SendOnline() {
    if (!active) return true;
    if (online) return true;

    if (!pub((roomsTopic + "/nfc_reader").c_str(), 0, true, healthy ? "ON" : "OFF")) return false;
    lastReader = healthy ? 1 : 0;
    if (!pub((roomsTopic + "/pn532_mode").c_str(), 0, true, String(mode).c_str())) return false;
    if (!pub((roomsTopic + "/pn532_sector").c_str(), 0, true, String(sector).c_str())) return false;
    if (!pub((roomsTopic + "/pn532_poll_ms").c_str(), 0, true, String(pollMs).c_str())) return false;

    online = true;
    return true;
}

bool Command(String& command, String& pay) {
    // Note: the secret key is intentionally NOT settable over MQTT.
    if (command == "pn532_mode") {
        mode = pay.toInt();
        spurt("/pn532_mode", pay);
    } else if (command == "pn532_sector") {
        sector = pay.toInt();
        spurt("/pn532_sector", pay);
    } else if (command == "pn532_poll_ms") {
        pollMs = pay.toInt();
        spurt("/pn532_poll_ms", pay);
    } else if (command == "pn532_provision") {
        // Arm/disarm tag provisioning (transient, not persisted). Each tag presented
        // while armed is rewritten with the configured key; results on nfc_provision_result.
        bool on = (pay == "ON" || pay == "on" || pay == "1" || pay == "true");
        provisionArmed = on;
        provisionUntil = millis() + DEFAULT_PN532_PROVISION_TIMEOUT_MS;
        pub((roomsTopic + "/nfc_provision").c_str(), 0, true, on ? "ON" : "OFF");
        Log.println(on ? "PN532: provision mode ARMED" : "PN532: provision mode off");
    } else {
        return false;
    }
    return true;
}

}  // namespace PN532Nfc
