/*
 * Web UI Routes
 *
 * Compressed Size Summary:
 * ui_app_immutable_assets_css: 25.148 bytes
 * ui_html: 4.515 bytes
 * ui_app_immutable_entry_js: 68.545 bytes
 * ui_app_immutable_nodes_js: 590 bytes
 * ui_svg: 456 bytes
 * Total: 99.254 bytes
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
    server->on("/app/immutable/entry/app.bpQVc7t0.js", HTTP_GET, serveAppImmutableEntryAppBpQVc7t0Js);
    server->on("/app/immutable/entry/start.DvVOSSbl.js", HTTP_GET, serveAppImmutableEntryStartDvVosSblJs);
    server->on("/app/immutable/nodes/0.C0UgIGJn.js", HTTP_GET, serveAppImmutableNodes_0C0UgIgJnJs);
    server->on("/app/immutable/nodes/1.CrB4J0pQ.js", HTTP_GET, serveAppImmutableNodes_1CrB4J0pQJs);
    server->on("/app/immutable/nodes/2.BFRF-esz.js", HTTP_GET, serveAppImmutableNodes_2BfrfEszJs);
    server->on("/app/immutable/nodes/3.FFOvA3Kl.js", HTTP_GET, serveAppImmutableNodes_3FfOvA3KlJs);
    server->on("/app/immutable/nodes/4.Cd4M9tXV.js", HTTP_GET, serveAppImmutableNodes_4Cd4M9tXvJs);
    server->on("/app/immutable/nodes/5.BrgQwicw.js", HTTP_GET, serveAppImmutableNodes_5BrgQwicwJs);
    server->on("/app/immutable/nodes/6.giwk4NUp.js", HTTP_GET, serveAppImmutableNodes_6Giwk4NUpJs);
    server->on("/app/immutable/nodes/7.CVixdkXQ.js", HTTP_GET, serveAppImmutableNodes_7CVixdkXqJs);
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
