#pragma once
#include <Arduino.h>

// Platform-agnostic MIFARE DESFire (EV1/EV2/EV3) helper for the PN532.
// Depends only on Adafruit_PN532 + mbedTLS (available on Arduino-ESP32 and ESP-IDF/
// ESPHome), so it can be reused unchanged outside ESPresense later.
//
// NOTE: This crypto path is implemented from the NXP specs / public references but has
// NOT yet been validated against a real DESFire EV3 tag (none available at write time).
// Expect to verify/adjust IV-chaining and the legacy-DES factory auth once tags exist.

class Adafruit_PN532;

namespace Pn532Desfire {

// AES-128 mutual authentication (cmd 0xAA) against application `aid` (3 bytes),
// key number `keyNo`, using the 16-byte AES `key`. Returns true on success.
bool authenticateAES(Adafruit_PN532& nfc, const uint8_t aid[3], uint8_t keyNo, const uint8_t key[16]);

// One-shot provisioning of a factory tag: authenticate the PICC with the factory
// (all-zero 3DES) key, create application `aid` configured for AES with `numKeys`,
// then set application key `keyNo` to `newKey`. Returns true on success.
// Best-effort / UNTESTED — DESFire personalization is a one-time setup step.
bool provision(Adafruit_PN532& nfc, const uint8_t aid[3], uint8_t keyNo,
               const uint8_t newKey[16], uint8_t numKeys = 1);

}  // namespace Pn532Desfire
