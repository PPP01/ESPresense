/*
 * Web UI Routes
 *
 * Compressed Size Summary:
 * ui_app_immutable_assets_css: 25.148 bytes
 * ui_html: 4.537 bytes
 * ui_app_immutable_entry_js: 68.974 bytes
 * ui_app_immutable_nodes_js: 590 bytes
 * ui_svg: 456 bytes
 * Total: 99.705 bytes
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
    server->on("/app/immutable/entry/app.BVRCPMkN.js", HTTP_GET, serveAppImmutableEntryAppBvrcpMkNJs);
    server->on("/app/immutable/entry/start.EAfxPULf.js", HTTP_GET, serveAppImmutableEntryStartEAfxPuLfJs);
    server->on("/app/immutable/nodes/0.BjnHUKgV.js", HTTP_GET, serveAppImmutableNodes_0BjnHuKgVJs);
    server->on("/app/immutable/nodes/1.CJCX9t3X.js", HTTP_GET, serveAppImmutableNodes_1Cjcx9t3XJs);
    server->on("/app/immutable/nodes/2.DfHgXUxh.js", HTTP_GET, serveAppImmutableNodes_2DfHgXUxhJs);
    server->on("/app/immutable/nodes/3.CTOM1Rdz.js", HTTP_GET, serveAppImmutableNodes_3Ctom1RdzJs);
    server->on("/app/immutable/nodes/4.Bb9Sfu3x.js", HTTP_GET, serveAppImmutableNodes_4Bb9Sfu3xJs);
    server->on("/app/immutable/nodes/5.BfwqD9g0.js", HTTP_GET, serveAppImmutableNodes_5BfwqD9g0Js);
    server->on("/app/immutable/nodes/6.D_FJzvud.js", HTTP_GET, serveAppImmutableNodes_6DFJzvudJs);
    server->on("/app/immutable/nodes/7.gHx65XZd.js", HTTP_GET, serveAppImmutableNodes_7GHx65XZdJs);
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
