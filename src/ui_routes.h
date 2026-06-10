/*
 * Web UI Routes
 *
 * Compressed Size Summary:
 * ui_app_immutable_assets_css: 25.148 bytes
 * ui_html: 4.507 bytes
 * ui_app_immutable_entry_js: 68.486 bytes
 * ui_app_immutable_nodes_js: 590 bytes
 * ui_svg: 456 bytes
 * Total: 99.187 bytes
 */

#pragma once

#include <ESPAsyncWebServer.h>
#include "ui_app_immutable_assets_css.h"
#include "ui_html.h"
#include "ui_app_immutable_entry_js.h"
#include "ui_app_immutable_nodes_js.h"
#include "ui_svg.h"

inline void setupRoutes(AsyncWebServer* server) {
    server->on("/app/immutable/assets/internal.DJlzcx4I.css", HTTP_GET, serveAppImmutableAssetsInternalDJlzcx4ICss);
    server->on("/app/immutable/assets/start.DJlzcx4I.css", HTTP_GET, serveAppImmutableAssetsStartDJlzcx4ICss);
    server->on("/app/immutable/entry/app.6hweaoMA.js", HTTP_GET, serveAppImmutableEntryApp_6hweaoMaJs);
    server->on("/app/immutable/entry/start.DWrOUhPr.js", HTTP_GET, serveAppImmutableEntryStartDWrOUhPrJs);
    server->on("/app/immutable/nodes/0.BY12Iqta.js", HTTP_GET, serveAppImmutableNodes_0By12IqtaJs);
    server->on("/app/immutable/nodes/1.DYDOWIXX.js", HTTP_GET, serveAppImmutableNodes_1DydowixxJs);
    server->on("/app/immutable/nodes/2.BVC1gT8h.js", HTTP_GET, serveAppImmutableNodes_2Bvc1gT8hJs);
    server->on("/app/immutable/nodes/3.DNAGtpLO.js", HTTP_GET, serveAppImmutableNodes_3DnaGtpLoJs);
    server->on("/app/immutable/nodes/4.HmtdmAW-.js", HTTP_GET, serveAppImmutableNodes_4HmtdmAwJs);
    server->on("/app/immutable/nodes/5.CxjtZItO.js", HTTP_GET, serveAppImmutableNodes_5CxjtZItOJs);
    server->on("/app/immutable/nodes/6.C5wuJ8Yr.js", HTTP_GET, serveAppImmutableNodes_6C5wuJ8YrJs);
    server->on("/app/immutable/nodes/7.BgWcMOEu.js", HTTP_GET, serveAppImmutableNodes_7BgWcMoEuJs);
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
