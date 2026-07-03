/*
 * ESP8266 Google Sheets Logger
 * ----------------------------
 * Appends a timestamped sensor row to a Google Sheet every 30 seconds by
 * POSTing JSON to a Google Apps Script web app. Zero backend, zero cost —
 * a Google account and a short Apps Script is the entire "server". A student
 * favourite for data collection you can open and chart in a spreadsheet.
 *
 * This sketch reads a generic analog sensor on A0 (photoresistor, LM35,
 * soil-moisture probe, potentiometer for testing) so it needs no extra
 * sensor library — everything here ships with the ESP8266 core.
 *
 * Required libraries: none beyond the ESP8266 Arduino core.
 *   Uses built-in ESP8266WiFi, ESP8266HTTPClient, and WiFiClientSecure
 *   (BearSSL). Install the core via Boards Manager (esp8266 by ESP8266
 *   Community), then select your board under Tools -> Board.
 *
 * How the Google side works (see README for the full script):
 *   A Google Apps Script deployed as a "Web app" (execute as: me, access:
 *   anyone) receives the POST, parses the JSON, and appends a row to the
 *   sheet. Its /exec URL 302-redirects to script.googleusercontent.com, so
 *   this sketch follows redirects and talks HTTPS.
 *
 * Board: any ESP8266 board (NodeMCU 1.0, Wemos/LOLIN D1 mini).
 *
 * Wiring (generic analog sensor -> ESP8266):
 *   sensor VCC -> 3V3
 *   sensor GND -> GND
 *   sensor OUT -> A0   (0-1.0 V range on bare ESP-12; NodeMCU/D1 mini
 *                       have a divider so A0 tolerates 0-3.3 V)
 *
 * Setup:
 *   1. Create a Google Sheet + Apps Script web app (steps in README).
 *   2. Copy config.h.example to config.h; fill WiFi + the /exec URL.
 *   3. Flash. Open Serial Monitor at 115200. Watch rows land in the sheet.
 *
 * (c) 2026 Fluidwire. Released under the MIT License.
 * https://github.com/fluidwire
 */

#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include "config.h"

#define SENSOR_PIN A0

const uint32_t UPLOAD_INTERVAL_MS = 30000;   // one row every 30 s

uint32_t lastUpload = 0;

void connectWiFi() {
  Serial.printf("WiFi: connecting to %s ", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.printf(" OK, ip=%s\n", WiFi.localIP().toString().c_str());
}

// POST one reading as JSON to the Apps Script web app. Returns the final
// HTTP status code (200 on success), or a negative HTTPClient error code.
int logReading(int value) {
  // BearSSL client. setInsecure() skips certificate validation to keep the
  // example simple; see the README security note for pinning the Google CA.
  std::unique_ptr<BearSSL::WiFiClientSecure> client(new BearSSL::WiFiClientSecure);
  client->setInsecure();

  HTTPClient https;
  https.setFollowRedirects(HTTPC_FORCE_FOLLOW_REDIRECTS);   // /exec -> googleusercontent
  https.setTimeout(10000);

  if (!https.begin(*client, GSCRIPT_URL)) {
    Serial.println("https.begin() failed (bad URL?)");
    return -1000;
  }

  https.addHeader("Content-Type", "application/json");

  char body[64];
  snprintf(body, sizeof(body), "{\"value\":%d,\"uptime_ms\":%lu}",
           value, (unsigned long)millis());

  int code = https.POST((uint8_t *)body, strlen(body));
  https.end();
  return code;
}

void setup() {
  Serial.begin(115200);
  delay(200);
  pinMode(SENSOR_PIN, INPUT);
  connectWiFi();
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) connectWiFi();

  uint32_t now = millis();
  if (now - lastUpload < UPLOAD_INTERVAL_MS) return;
  lastUpload = now;

  int value = analogRead(SENSOR_PIN);

  int code = logReading(value);
  if (code == 200) {
    Serial.printf("Sheets OK: value=%d\n", value);
  } else if (code > 0) {
    Serial.printf("Sheets write failed, HTTP %d\n", code);
  } else {
    Serial.printf("Sheets write failed, client error %d\n", code);
  }
}
