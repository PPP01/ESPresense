/*
 * Web UI Routes
 *
 * Compressed Size Summary:
 * ui_app_immutable_assets_css: 25.144 bytes
 * ui_html: 4.314 bytes
 * ui_app_immutable_entry_js: 65.200 bytes
 * ui_app_immutable_nodes_js: 590 bytes
 * ui_svg: 456 bytes
 * Total: 95.704 bytes
 */

#pragma once

#include <ESPAsyncWebServer.h>
#include "ui_app_immutable_assets_css.h"
#include "ui_html.h"
#include "ui_app_immutable_entry_js.h"
#include "ui_app_immutable_nodes_js.h"
#include "ui_svg.h"

inline void setupRoutes(AsyncWebServer* server) {
    server->on("/app/immutable/assets/internal.BieM-44V.css", HTTP_GET, serveAppImmutableAssetsInternalBieM_44VCss);
    server->on("/app/immutable/assets/start.BieM-44V.css", HTTP_GET, serveAppImmutableAssetsStartBieM_44VCss);
    server->on("/app/immutable/entry/app.ClLsfT3w.js", HTTP_GET, serveAppImmutableEntryAppClLsfT3wJs);
    server->on("/app/immutable/entry/start.1IwqCaPu.js", HTTP_GET, serveAppImmutableEntryStart_1IwqCaPuJs);
    server->on("/app/immutable/nodes/0.D-IvtlGr.js", HTTP_GET, serveAppImmutableNodes_0DIvtlGrJs);
    server->on("/app/immutable/nodes/1.CKpCOCEG.js", HTTP_GET, serveAppImmutableNodes_1CKpCocegJs);
    server->on("/app/immutable/nodes/2.h_HFOa7p.js", HTTP_GET, serveAppImmutableNodes_2HHfOa7pJs);
    server->on("/app/immutable/nodes/3._fQAxD5J.js", HTTP_GET, serveAppImmutableNodes_3FQAxD5JJs);
    server->on("/app/immutable/nodes/4.DQxNrrQ6.js", HTTP_GET, serveAppImmutableNodes_4DQxNrrQ6Js);
    server->on("/app/immutable/nodes/5.DW4rKMjM.js", HTTP_GET, serveAppImmutableNodes_5Dw4rKMjMJs);
    server->on("/app/immutable/nodes/6.DrOcUpAn.js", HTTP_GET, serveAppImmutableNodes_6DrOcUpAnJs);
    server->on("/app/immutable/nodes/7.C4-HlYAo.js", HTTP_GET, serveAppImmutableNodes_7C4HlYAoJs);
    server->on("/favicon.svg", HTTP_GET, serveFaviconSvg);
    // HTML routes
    server->on("/devices", HTTP_GET, serveDevicesHtml);
    server->on("/devices.html", HTTP_GET, serveDevicesHtml);
    server->on("/fingerprints", HTTP_GET, serveFingerprintsHtml);
    server->on("/fingerprints.html", HTTP_GET, serveFingerprintsHtml);
    server->on("/hardware", HTTP_GET, serveHardwareHtml);
    server->on("/hardware.html", HTTP_GET, serveHardwareHtml);
    server->on("/", HTTP_GET, serveIndexHtml);
    server->on("/network", HTTP_GET, serveNetworkHtml);
    server->on("/network.html", HTTP_GET, serveNetworkHtml);
    server->on("/settings", HTTP_GET, serveSettingsHtml);
    server->on("/settings.html", HTTP_GET, serveSettingsHtml);
}
