#include "Pn532Desfire.h"

#include <Adafruit_PN532.h>
#include <mbedtls/aes.h>
#include <esp_random.h>
#include <string.h>

// =====================================================================================
// MIFARE DESFire EVx helper for the PN532.
//
//   !!!  UNTESTED against real hardware (no DESFire EV3 tag available at write time).  !!!
//   The AES authentication, legacy-DES factory auth, CreateApplication and ChangeKey
//   sequences follow the NXP specs / public references (AN12343, AN10922, libfreefare,
//   androidcrypto). Expect to verify IV-chaining, the legacy decrypt-operation quirk,
//   CRC and session-key handling with a real tag and fix as needed.
// =====================================================================================

namespace Pn532Desfire {

// ---- low level -----------------------------------------------------------------------

// Send a single ISO-7816 wrapped DESFire command (CLA 0x90) and return the response
// payload (without the 2 status bytes). On return sw holds the 2 status bytes
// (0x91 0x00 = OK, 0x91 0xAF = additional frame expected).
static bool transceive(Adafruit_PN532& nfc, uint8_t cmd, const uint8_t* data, uint8_t dataLen,
                       uint8_t* resp, uint8_t* respLen, uint8_t sw[2]) {
    uint8_t apdu[64];
    uint8_t n = 0;
    apdu[n++] = 0x90;     // CLA (wrapped native)
    apdu[n++] = cmd;      // INS = DESFire command
    apdu[n++] = 0x00;     // P1
    apdu[n++] = 0x00;     // P2
    apdu[n++] = dataLen;  // Lc
    for (uint8_t i = 0; i < dataLen; i++) apdu[n++] = data[i];
    apdu[n++] = 0x00;     // Le

    uint8_t rbuf[64];
    uint8_t rlen = sizeof(rbuf);
    if (!nfc.inDataExchange(apdu, n, rbuf, &rlen)) return false;
    if (rlen < 2) return false;
    sw[0] = rbuf[rlen - 2];
    sw[1] = rbuf[rlen - 1];
    uint8_t dl = rlen - 2;
    if (resp && respLen) {
        if (dl > *respLen) dl = *respLen;
        memcpy(resp, rbuf, dl);
        *respLen = dl;
    }
    return true;
}

static void rotl(const uint8_t* in, uint8_t* out, uint8_t len) {
    for (uint8_t i = 0; i < len - 1; i++) out[i] = in[i + 1];
    out[len - 1] = in[0];
}

// DESFire CRC32 (reflected, poly 0xEDB88320, init 0xFFFFFFFF, no final xor) — used by ChangeKey.
static uint32_t desfireCrc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int b = 0; b < 8; b++)
            crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320 : (crc >> 1);
    }
    return crc;
}

// ---- AES (EV1+) authentication -------------------------------------------------------

// Internal AES auth that also returns the derived session key + RndA/RndB (needed by
// ChangeKey). Returns true on successful mutual authentication.
static bool aesAuth(Adafruit_PN532& nfc, uint8_t keyNo, const uint8_t key[16],
                    uint8_t sessionKey[16], uint8_t rndA[16], uint8_t rndB[16]) {
    uint8_t resp[32];
    uint8_t rlen;
    uint8_t sw[2];

    // AuthenticateAES (0xAA)
    rlen = sizeof(resp);
    if (!transceive(nfc, 0xAA, &keyNo, 1, resp, &rlen, sw)) return false;
    if (sw[0] != 0x91 || sw[1] != 0xAF || rlen != 16) return false;
    uint8_t ekRndB[16];
    memcpy(ekRndB, resp, 16);

    mbedtls_aes_context dec;
    mbedtls_aes_init(&dec);
    mbedtls_aes_setkey_dec(&dec, key, 128);
    mbedtls_aes_context enc;
    mbedtls_aes_init(&enc);
    mbedtls_aes_setkey_enc(&enc, key, 128);

    // RndB = D(ekRndB), IV = 0
    uint8_t iv[16];
    memset(iv, 0, 16);
    mbedtls_aes_crypt_cbc(&dec, MBEDTLS_AES_DECRYPT, 16, iv, ekRndB, rndB);

    uint8_t rndBr[16];
    rotl(rndB, rndBr, 16);

    esp_fill_random(rndA, 16);

    // token = E_cbc(RndA || RndB'), IV = ekRndB
    uint8_t plain[32];
    memcpy(plain, rndA, 16);
    memcpy(plain + 16, rndBr, 16);
    uint8_t token[32];
    memcpy(iv, ekRndB, 16);
    mbedtls_aes_crypt_cbc(&enc, MBEDTLS_AES_ENCRYPT, 32, iv, plain, token);
    uint8_t lastCipher[16];
    memcpy(lastCipher, token + 16, 16);  // IV for verifying the PICC reply

    // send second frame (0xAF)
    rlen = sizeof(resp);
    bool ok = transceive(nfc, 0xAF, token, 32, resp, &rlen, sw);
    if (!ok || sw[0] != 0x91 || sw[1] != 0x00 || rlen != 16) {
        mbedtls_aes_free(&dec);
        mbedtls_aes_free(&enc);
        return false;
    }

    // RndA'' = D(ekRndA'), IV = lastCipher ; expect rotl(RndA)
    uint8_t rndArr[16];
    memcpy(iv, lastCipher, 16);
    mbedtls_aes_crypt_cbc(&dec, MBEDTLS_AES_DECRYPT, 16, iv, resp, rndArr);
    mbedtls_aes_free(&dec);
    mbedtls_aes_free(&enc);

    uint8_t expect[16];
    rotl(rndA, expect, 16);
    if (memcmp(rndArr, expect, 16) != 0) return false;

    // AES session key = RndA[0..3] | RndB[0..3] | RndA[12..15] | RndB[12..15]
    memcpy(sessionKey + 0, rndA + 0, 4);
    memcpy(sessionKey + 4, rndB + 0, 4);
    memcpy(sessionKey + 8, rndA + 12, 4);
    memcpy(sessionKey + 12, rndB + 12, 4);
    return true;
}

static bool selectApplication(Adafruit_PN532& nfc, const uint8_t aid[3]) {
    uint8_t sw[2];
    uint8_t rlen = 0;
    if (!transceive(nfc, 0x5A, aid, 3, nullptr, &rlen, sw)) return false;
    return sw[0] == 0x91 && sw[1] == 0x00;
}

bool authenticateAES(Adafruit_PN532& nfc, const uint8_t aid[3], uint8_t keyNo, const uint8_t key[16]) {
    if (!selectApplication(nfc, aid)) return false;
    uint8_t sk[16], ra[16], rb[16];
    return aesAuth(nfc, keyNo, key, sk, ra, rb);
}

// ---- legacy DES/3DES factory authentication (cmd 0x0A) -------------------------------
// DESFire from factory uses a single-DES/2K3DES master key (all-zero). This ESP-IDF
// mbedTLS build ships with DES *disabled* (no mbedtls_des3_*), so from-factory DESFire
// provisioning is NOT available in this firmware. Personalize EV3 tags once with an
// external tool (set the AES application key); the firmware then authenticates via AES.
// To enable here later: bundle a small DES implementation, or build with MBEDTLS_DES_C.
static bool legacyAuthZeroKey(Adafruit_PN532& nfc, uint8_t keyNo) {
    (void)nfc;
    (void)keyNo;
    return false;
}

// ---- provisioning --------------------------------------------------------------------

bool provision(Adafruit_PN532& nfc, const uint8_t aid[3], uint8_t keyNo,
               const uint8_t newKey[16], uint8_t numKeys) {
    const uint8_t piccAid[3] = {0x00, 0x00, 0x00};
    uint8_t sw[2];
    uint8_t rlen;

    // 1. Select PICC + authenticate with factory key (legacy 3DES, all-zero).
    if (!selectApplication(nfc, piccAid)) return false;
    if (!legacyAuthZeroKey(nfc, 0x00)) return false;

    // 2. CreateApplication: AID(3) + keySettings(0x0F) + (0x80|numKeys) for AES.
    uint8_t ca[5];
    memcpy(ca, aid, 3);
    ca[3] = 0x0F;
    ca[4] = 0x80 | (numKeys & 0x0F);
    rlen = 0;
    if (!transceive(nfc, 0xCA, ca, sizeof(ca), nullptr, &rlen, sw)) return false;
    // 0x91 0x00 = created; 0x91 0xDE = duplicate (already exists) -> continue.
    if (!(sw[0] == 0x91 && (sw[1] == 0x00 || sw[1] == 0xDE))) return false;

    // 3. Select the new app and authenticate with its default (all-zero) AES key.
    if (!selectApplication(nfc, aid)) return false;
    uint8_t zero[16];
    memset(zero, 0, 16);
    uint8_t sk[16], ra[16], rb[16];
    if (!aesAuth(nfc, keyNo, zero, sk, ra, rb)) return false;

    // 4. ChangeKey to newKey (changing the authenticated key):
    //    cryptogram = E_session( newKey(16) || CRC32(0xC4,keyNo,newKey)(4) || pad0 to 32 ), IV=0
    uint8_t crcInput[1 + 1 + 16];
    crcInput[0] = 0xC4;
    crcInput[1] = keyNo;
    memcpy(crcInput + 2, newKey, 16);
    uint32_t crc = desfireCrc32(crcInput, sizeof(crcInput));

    uint8_t plain[32];
    memset(plain, 0, sizeof(plain));
    memcpy(plain, newKey, 16);
    plain[16] = (uint8_t)(crc & 0xFF);
    plain[17] = (uint8_t)((crc >> 8) & 0xFF);
    plain[18] = (uint8_t)((crc >> 16) & 0xFF);
    plain[19] = (uint8_t)((crc >> 24) & 0xFF);

    mbedtls_aes_context enc;
    mbedtls_aes_init(&enc);
    mbedtls_aes_setkey_enc(&enc, sk, 128);
    uint8_t iv[16];
    memset(iv, 0, 16);
    uint8_t crypto[32];
    mbedtls_aes_crypt_cbc(&enc, MBEDTLS_AES_ENCRYPT, 32, iv, plain, crypto);
    mbedtls_aes_free(&enc);

    uint8_t ck[1 + 32];
    ck[0] = keyNo;
    memcpy(ck + 1, crypto, 32);
    rlen = 0;
    if (!transceive(nfc, 0xC4, ck, sizeof(ck), nullptr, &rlen, sw)) return false;
    return sw[0] == 0x91 && sw[1] == 0x00;
}

}  // namespace Pn532Desfire
