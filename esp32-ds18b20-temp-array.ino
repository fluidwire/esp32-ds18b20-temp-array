/*
 * ESP32 DS18B20 Temperature Array
 * --------------------------------
 * Enumerates every DS18B20 probe on a single OneWire bus, reads each one,
 * and publishes its temperature to MQTT keyed by the sensor's unique 64-bit
 * ROM address. This is the standard pattern for fridge / aquarium / server-
 * rack monitoring where several probes share one GPIO.
 *
 * Because each DS18B20 carries a factory-unique address, you can add or move
 * probes without recompiling — the sketch discovers whatever is on the bus
 * at boot and reports each by its address.
 *
 * Required libraries (install via Library Manager):
 *   - "OneWire" by Paul Stoffregen
 *   - "DallasTemperature" by Miles Burton
 *   - "PubSubClient" by Nick O'Leary
 *
 * Wiring (all probes share the same three wires):
 *   DS18B20 VDD  -> ESP32 3V3
 *   DS18B20 GND  -> ESP32 GND
 *   DS18B20 DATA -> ESP32 GPIO4
 *   4.7k resistor between DATA and 3V3 (single pull-up for the whole bus)
 *
 * Setup:
 *   1. Copy config.h.example to config.h
 *   2. Fill in WiFi + MQTT broker details.
 *   3. Flash. Open Serial Monitor at 115200.
 *
 * Sample MQTT messages (retained per-probe under the base topic):
 *   fluidwire/demo/ds18b20/28ff641e0417035c  ->  24.50
 *   fluidwire/demo/ds18b20/28aa112233445566  ->  4.06
 *   fluidwire/demo/ds18b20/count             ->  2
 *
 * (c) 2026 Fluidwire. Released under the MIT License.
 * https://github.com/fluidwire
 */

#include <WiFi.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <PubSubClient.h>
#include "config.h"

const uint8_t  ONE_WIRE_PIN        = 4;
const uint32_t PUBLISH_INTERVAL_MS = 15 * 1000UL;

OneWire oneWire(ONE_WIRE_PIN);
DallasTemperature sensors(&oneWire);

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

// Format an 8-byte DS18B20 ROM address as 16 lowercase hex chars.
void addressToHex(const DeviceAddress addr, char *out) {
  for (uint8_t i = 0; i < 8; i++) {
    sprintf(out + i * 2, "%02x", addr[i]);
  }
  out[16] = '\0';
}

void connectWiFi() {
  Serial.print(F("[wifi] connecting to "));
  Serial.println(WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print('.');
  }
  Serial.println();
  Serial.print(F("[wifi] IP: "));
  Serial.println(WiFi.localIP());
}

void connectMQTT() {
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  while (!mqtt.connected()) {
    Serial.print(F("[mqtt] connecting... "));
    bool ok = strlen(MQTT_USER) > 0
      ? mqtt.connect(MQTT_CLIENT_ID, MQTT_USER, MQTT_PASSWORD)
      : mqtt.connect(MQTT_CLIENT_ID);
    if (ok) {
      Serial.println(F("ok"));
    } else {
      Serial.print(F("failed state="));
      Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);

  sensors.begin();
  uint8_t count = sensors.getDeviceCount();
  Serial.print(F("[ds18b20] probes found: "));
  Serial.println(count);

  DeviceAddress addr;
  for (uint8_t i = 0; i < count; i++) {
    if (sensors.getAddress(addr, i)) {
      char hex[17];
      addressToHex(addr, hex);
      Serial.print(F("  probe "));
      Serial.print(i);
      Serial.print(F(" -> "));
      Serial.println(hex);
    }
  }

  connectWiFi();
}

void loop() {
  static uint32_t lastPublish = 0;

  if (!mqtt.connected()) connectMQTT();
  mqtt.loop();

  uint32_t now = millis();
  if (now - lastPublish >= PUBLISH_INTERVAL_MS || lastPublish == 0) {
    sensors.requestTemperatures();  // one broadcast conversion for the whole bus

    uint8_t count = sensors.getDeviceCount();
    DeviceAddress addr;
    char topic[80];
    char payload[16];

    for (uint8_t i = 0; i < count; i++) {
      if (!sensors.getAddress(addr, i)) continue;

      float tempC = sensors.getTempC(addr);
      if (tempC == DEVICE_DISCONNECTED_C) {
        Serial.print(F("[ds18b20] probe "));
        Serial.print(i);
        Serial.println(F(" read failed, skipping"));
        continue;
      }

      char hex[17];
      addressToHex(addr, hex);
      snprintf(topic, sizeof(topic), "%s/%s", MQTT_TOPIC_BASE, hex);
      snprintf(payload, sizeof(payload), "%.2f", tempC);

      Serial.print(F("[mqtt] "));
      Serial.print(topic);
      Serial.print(F(" -> "));
      Serial.println(payload);
      mqtt.publish(topic, payload, true);  // retained
    }

    snprintf(topic, sizeof(topic), "%s/count", MQTT_TOPIC_BASE);
    snprintf(payload, sizeof(payload), "%u", count);
    mqtt.publish(topic, payload, true);

    lastPublish = now;
  }

  delay(50);
}
