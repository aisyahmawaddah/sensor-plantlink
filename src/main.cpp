#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// WiFi credentials
const char* ssid     = "iPhone";
const char* password = "aisyahmawaddah3";

// PlantLink server URL
const char* serverURL = "http://172.20.10.2:8000/sensor/new_data/";

// API Key
const char* API_KEY = "myNPKsensor";

// RS-485 pins
#define RXD2    16
#define TXD2    17
#define RE_PIN  4
#define DE_PIN  2

// NPK query command
byte npkQuery[] = {0x01, 0x03, 0x00, 0x00, 0x00, 0x03, 0x05, 0xCB};

void setup() {
  Serial.begin(115200);
  Serial2.begin(4800, SERIAL_8N1, RXD2, TXD2);

  pinMode(RE_PIN, OUTPUT);
  pinMode(DE_PIN, OUTPUT);
  digitalWrite(RE_PIN, LOW);
  digitalWrite(DE_PIN, LOW);

  Serial.print("Connecting to WiFi");
  WiFi.begin(ssid, password);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
      delay(500);
      Serial.print(".");
      attempts++;
  }
  if (WiFi.status() != WL_CONNECTED) {
      Serial.println("\nFailed to connect to WiFi!");
  } else {
      Serial.println("\nWiFi connected!");
  }

  Serial.println("\nWiFi connected!");
}

void loop() {
  // Flush any leftover bytes
  while (Serial2.available()) Serial2.read();

  digitalWrite(RE_PIN, HIGH); digitalWrite(DE_PIN, HIGH);
  delay(10);
  Serial2.write(npkQuery, sizeof(npkQuery));
  Serial2.flush();
  delay(10);
  digitalWrite(RE_PIN, LOW); digitalWrite(DE_PIN, LOW);

  delay(500); // wait longer for full response

  byte response[11];
  int idx = 0;
  unsigned long startTime = millis();
  while (millis() - startTime < 2000 && idx < 11) {
    if (Serial2.available()) response[idx++] = Serial2.read();
  }

  if (idx < 11) { Serial.println("ERROR: Incomplete response"); delay(5000); return; }

  // Validate header: should be 01 03 06
  if (response[0] != 0x01 || response[1] != 0x03 || response[2] != 0x06) {
    Serial.println("ERROR: Bad response header");
    Serial.printf("Got: %02X %02X %02X\n", response[0], response[1], response[2]);
    delay(5000);
    return;
  }

  int nitrogen    = (response[3] << 8) | response[4];
  int phosphorous = (response[5] << 8) | response[6];
  int potassium   = (response[7] << 8) | response[8];

  Serial.printf("Nitrogen:    %d mg/kg\n", nitrogen);
  Serial.printf("Phosphorous: %d mg/kg\n", phosphorous);
  Serial.printf("Potassium:   %d mg/kg\n", potassium);

  if (WiFi.status() == WL_CONNECTED) {
    HTTPClient http;
    http.begin(serverURL);
    http.addHeader("Content-Type", "application/json");

    StaticJsonDocument<200> doc;
    doc["API_KEY"]     = API_KEY;
    doc["nitrogen"]    = nitrogen;
    doc["phosphorous"] = phosphorous;
    doc["potassium"]   = potassium;
    doc["sensor_type"] = "NPK";

    String body;
    serializeJson(doc, body);

    int code = http.POST(body);
    Serial.printf("PlantLink response: %d\n", code);

    if (code == 200) {
      Serial.println("Data sent successfully!");
    } else {
      Serial.println("Failed to send, check API key and server URL");
    }
    http.end();
  }

  delay(15000);
}
