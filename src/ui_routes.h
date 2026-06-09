/*
 * Web UI Routes
 *
 * Compressed Size Summary:
 * ui_app_immutable_assets_css: 25.148 bytes
 * ui_html: 4.531 bytes
 * ui_app_immutable_entry_js: 67.607 bytes
 * ui_app_immutable_nodes_js: 590 bytes
 * ui_svg: 456 bytes
 * Total: 98.332 bytes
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
    server->on("/app/immutable/entry/app.DbZvSMNK.js", HTTP_GET, serveAppImmutableEntryAppDbZvSmnkJs);
    server->on("/app/immutable/entry/start.CU7t8Ida.js", HTTP_GET, serveAppImmutableEntryStartCu7t8IdaJs);
    server->on("/app/immutable/nodes/0.Bc8cb5HG.js", HTTP_GET, serveAppImmutableNodes_0Bc8cb5HgJs);
    server->on("/app/immutable/nodes/1.D88F1pjw.js", HTTP_GET, serveAppImmutableNodes_1D88F1pjwJs);
    server->on("/app/immutable/nodes/2.Bb0LnKG5.js", HTTP_GET, serveAppImmutableNodes_2Bb0LnKg5Js);
    server->on("/app/immutable/nodes/3.DNgH740o.js", HTTP_GET, serveAppImmutableNodes_3DNgH740oJs);
    server->on("/app/immutable/nodes/4.D7Dl_LCE.js", HTTP_GET, serveAppImmutableNodes_4D7DlLceJs);
    server->on("/app/immutable/nodes/5.CZiCcFBC.js", HTTP_GET, serveAppImmutableNodes_5CZiCcFbcJs);
    server->on("/app/immutable/nodes/6.CJG5pYsG.js", HTTP_GET, serveAppImmutableNodes_6Cjg5pYsGJs);
    server->on("/app/immutable/nodes/7.wJkgTeZv.js", HTTP_GET, serveAppImmutableNodes_7WJkgTeZvJs);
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
