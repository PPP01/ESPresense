#include "RadarUart.h"

#include <ld2410.h>
#include <AsyncMqttClient.h>
#include <HeadlessWiFiSettings.h>

#include "defaults.h"
#include "globals.h"
#include "mqtt.h"
#include "string_utils.h"

namespace RadarUart {

static ld2410 radar;
static int8_t rxPin = -1;
static int8_t txPin = -1;
static float stillConfirmTime = DEFAULT_STILL_CONFIRM_TIME;
static float stillConfirmRange = DEFAULT_STILL_CONFIRM_RANGE;

// State
static bool active = false;
static bool online = false;
static unsigned long lastPublishMillis = 0;

// Last published values (for deadband / change detection)
static int16_t lastStillDist = -1;
static int16_t lastMoveDist = -1;
static uint8_t lastStillEnergy = 255;
static uint8_t lastMoveEnergy = 255;
static int8_t lastHasTarget = -1;
static int8_t lastRadarCompat = -1;
static int8_t lastHasStill = -1;
static int8_t lastHasMove = -1;
static int8_t lastStillConfirmed = -1;

// Still-confirmation algorithm state
static bool stillConfirmed = false;
static float anchorDist = 0;
static unsigned long anchorMillis = 0;
static bool anchorSet = false;

// Deferred command flags (thread-safety: set from MQTT callback, applied in Loop)
static volatile bool pendingMaxMoveGate = false;
static volatile bool pendingMaxStillGate = false;
static volatile bool pendingTimeout = false;
static volatile uint8_t newMaxMoveGate = 0;
static volatile uint8_t newMaxStillGate = 0;
static volatile uint8_t newTimeout = 0;

bool IsActive() {
    return active;
}

void ConnectToWifi(bool updating) {
    rxPin = HeadlessWiFiSettings.integer("radar_uart_rx_pin", DEFAULT_RADAR_UART_RX_PIN, "Radar UART RX pin (-1 for disable)");
    txPin = HeadlessWiFiSettings.integer("radar_uart_tx_pin", DEFAULT_RADAR_UART_TX_PIN, "Radar UART TX pin (-1 for disable)");
    stillConfirmTime = HeadlessWiFiSettings.floating("still_confirm_time", 0, 60, DEFAULT_STILL_CONFIRM_TIME, "Still confirm time (seconds)");
    stillConfirmRange = HeadlessWiFiSettings.floating("still_confirm_range", 1, 200, DEFAULT_STILL_CONFIRM_RANGE, "Still confirm range (cm)");
}

void SerialReport() {
    Log.print("Radar UART:   ");
    if (rxPin >= 0 && txPin >= 0)
        Log.println("enabled (RX=" + String(rxPin) + " TX=" + String(txPin) + ")");
    else
        Log.println("disabled");
}

void Setup() {
    if (rxPin < 0 || txPin < 0) return;

    Serial2.begin(256000, SERIAL_8N1, rxPin, txPin);
    delay(500);

    radar.begin(Serial2, false);

    // Verify data is arriving by reading a few frames
    unsigned long start = millis();
    while (millis() - start < 500) {
        if (radar.read()) {
            active = true;
            break;
        }
    }

    if (active) {
        Log.println("Radar UART: connected to LD2410");
    } else {
        Log.println("Radar UART: LD2410 not responding");
    }
}

static void publishBinary(const char* suffix, bool value, int8_t& last) {
    int8_t v = value ? 1 : 0;
    if (v == last) return;
    last = v;
    pub((roomsTopic + "/" + suffix).c_str(), 0, true, value ? "ON" : "OFF");
}

static void publishInt(const char* suffix, int16_t value, int16_t& last, int16_t deadband = 0) {
    if (last >= 0 && abs(value - last) <= deadband) return;
    last = value;
    pub((roomsTopic + "/" + suffix).c_str(), 0, true, String(value).c_str());
}

static void publishUint8(const char* suffix, uint8_t value, uint8_t& last) {
    if (value == last) return;
    last = value;
    pub((roomsTopic + "/" + suffix).c_str(), 0, true, String(value).c_str());
}

static void stillConfirmLoop(bool hasStill, uint16_t stillDist) {
    if (!hasStill) {
        stillConfirmed = false;
        anchorSet = false;
        return;
    }

    float dist = (float)stillDist;
    if (!anchorSet) {
        anchorDist = dist;
        anchorMillis = millis();
        anchorSet = true;
        return;
    }

    if (fabs(dist - anchorDist) > stillConfirmRange) {
        anchorDist = dist;
        anchorMillis = millis();
        return;
    }

    if (millis() - anchorMillis >= (unsigned long)(stillConfirmTime * 1000.0f)) {
        stillConfirmed = true;
    }
}

void Loop() {
    if (!active) return;

    radar.read();

    // Apply deferred commands from MQTT
    if (pendingMaxMoveGate || pendingMaxStillGate || pendingTimeout) {
        // setMaxValues applies all three at once
        uint8_t mg = pendingMaxMoveGate ? newMaxMoveGate : radar.max_moving_gate;
        uint8_t sg = pendingMaxStillGate ? newMaxStillGate : radar.max_stationary_gate;
        uint8_t to = pendingTimeout ? newTimeout : radar.sensor_idle_time;
        radar.setMaxValues(mg, sg, to);
        pendingMaxMoveGate = false;
        pendingMaxStillGate = false;
        pendingTimeout = false;
    }

    if (!radar.isConnected()) return;

    unsigned long now = millis();
    if (now - lastPublishMillis < DEFAULT_RADAR_UART_PUBLISH_INTERVAL) return;
    lastPublishMillis = now;

    bool hasTarget = radar.presenceDetected();
    bool hasStill = radar.stationaryTargetDetected();
    bool hasMove = radar.movingTargetDetected();
    uint16_t stillDist = radar.stationaryTargetDistance();
    uint16_t moveDist = radar.movingTargetDistance();
    uint8_t stillEnergy = radar.stationaryTargetEnergy();
    uint8_t moveEnergy = radar.movingTargetEnergy();

    stillConfirmLoop(hasStill, stillDist);

    // Publish binary sensors
    publishBinary("radar", hasTarget, lastRadarCompat);
    publishBinary("radar_has_target", hasTarget, lastHasTarget);
    publishBinary("radar_has_still_target", hasStill, lastHasStill);
    publishBinary("radar_has_moving_target", hasMove, lastHasMove);
    publishBinary("radar_still_confirmed", stillConfirmed, lastStillConfirmed);

    // Publish value sensors (with 1cm deadband for distances)
    publishInt("radar_still_distance", stillDist, lastStillDist, 1);
    publishInt("radar_moving_distance", moveDist, lastMoveDist, 1);
    publishUint8("radar_still_energy", stillEnergy, lastStillEnergy);
    publishUint8("radar_moving_energy", moveEnergy, lastMoveEnergy);
}

bool SendDiscovery() {
    if (!active) return true;

    if (!sendBinarySensorDiscovery("Radar Has Target", EC_NONE, "occupancy")) return false;
    if (!sendBinarySensorDiscovery("Radar Has Still Target", EC_NONE, "occupancy")) return false;
    if (!sendBinarySensorDiscovery("Radar Has Moving Target", EC_NONE, "motion")) return false;
    if (!sendBinarySensorDiscovery("Radar Still Confirmed", EC_NONE, "occupancy")) return false;

    if (!sendSensorDiscovery("Radar Still Distance", EC_NONE, "distance", "cm")) return false;
    if (!sendSensorDiscovery("Radar Moving Distance", EC_NONE, "distance", "cm")) return false;
    if (!sendSensorDiscovery("Radar Still Energy", EC_NONE, DEVICE_CLASS_NONE, "%")) return false;
    if (!sendSensorDiscovery("Radar Moving Energy", EC_NONE, DEVICE_CLASS_NONE, "%")) return false;

    if (!sendNumberDiscovery("Still Confirm Time", EC_CONFIG)) return false;
    if (!sendNumberDiscovery("Still Confirm Range", EC_CONFIG)) return false;

    return true;
}

bool SendOnline() {
    if (!active) return true;
    if (online) return true;

    if (!pub((roomsTopic + "/still_confirm_time").c_str(), 0, true, String(stillConfirmTime).c_str())) return false;
    if (!pub((roomsTopic + "/still_confirm_range").c_str(), 0, true, String(stillConfirmRange).c_str())) return false;

    online = true;
    return true;
}

bool Command(String& command, String& pay) {
    if (command == "still_confirm_time") {
        stillConfirmTime = pay.toFloat();
        spurt("/still_confirm_time", pay);
    } else if (command == "still_confirm_range") {
        stillConfirmRange = pay.toFloat();
        spurt("/still_confirm_range", pay);
    } else if (command == "radar_max_move_gate") {
        newMaxMoveGate = pay.toInt();
        pendingMaxMoveGate = true;
    } else if (command == "radar_max_still_gate") {
        newMaxStillGate = pay.toInt();
        pendingMaxStillGate = true;
    } else if (command == "radar_timeout") {
        newTimeout = pay.toInt();
        pendingTimeout = true;
    } else {
        return false;
    }
    return true;
}

}  // namespace RadarUart
