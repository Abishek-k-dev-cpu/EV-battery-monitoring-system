#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <OneWire.h>
#include <DallasTemperature.h>

const char* TOPIC = "evbms/AK/data";
OneWire wire(4);
DallasTemperature temps(&wire);
WiFiClient net;
PubSubClient mqtt(net);
float soc = 100;

float readPot(int pin, float lo, float hi) {
  return lo + analogRead(pin) / 4095.0 * (hi - lo);
}

void setup() {
  Serial.begin(115200);
  pinMode(26, OUTPUT);
  temps.begin();
  WiFi.begin("Wokwi-GUEST", "", 6);
  while (WiFi.status() != WL_CONNECTED) delay(200);
  mqtt.setServer("broker.hivemq.com", 1883);
  mqtt.setBufferSize(512);
}

void loop() {
  if (!mqtt.connected()) mqtt.connect(("ev" + String(esp_random())).c_str());
  mqtt.loop();

  float v1 = readPot(34, 2.8, 4.3), v2 = readPot(35, 2.8, 4.3), v3 = readPot(32, 2.8, 4.3);
  float current = readPot(33, 0, 5);
  temps.requestTemperatures();
  float t1 = temps.getTempCByIndex(0), t2 = temps.getTempCByIndex(1), t3 = temps.getTempCByIndex(2);

  float vMin = min(v1, min(v2, v3)), vMax = max(v1, max(v2, v3));
  float tMax = max(t1, max(t2, t3));
  const char* fault = "NONE";
  if (vMax > 4.25) fault = "OVER_VOLTAGE";
  else if (vMin < 3.0) fault = "UNDER_VOLTAGE";
  else if (current > 3.0) fault = "OVER_CURRENT";
  else if (tMax > 55) fault = "OVER_TEMP";
  bool ok = strcmp(fault, "NONE") == 0;
  digitalWrite(26, ok);
  if (ok) soc = max(0.0, soc - current / 3600.0 / 2.6 * 100);   // about 1 s steps

  JsonDocument doc;
  doc["v1"] = v1; doc["v2"] = v2; doc["v3"] = v3;
  doc["pack_v"] = v1 + v2 + v3; doc["current"] = current;
  doc["t1"] = t1; doc["t2"] = t2; doc["t3"] = t3;
  doc["soc_cc"] = soc;
  doc["imbalance"] = (vMax - vMin) > 0.1;
  doc["fault"] = fault;
  char msg[384];
  serializeJson(doc, msg);
  Serial.println(msg);
  mqtt.publish(TOPIC, msg);
  delay(250);
}