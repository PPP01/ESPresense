#pragma once
#include <Arduino.h>

namespace PN532Nfc {
void Setup();
void ConnectToWifi(bool updating);
void SerialReport();
void Loop();
bool SendDiscovery();
bool SendOnline();
bool Command(String& command, String& pay);
}  // namespace PN532Nfc
