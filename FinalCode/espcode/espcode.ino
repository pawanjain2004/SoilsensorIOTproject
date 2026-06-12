#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

#define WIFI_SSID     "test12345"
#define WIFI_PASSWORD "test12345"

// ESP32 GPIO13 (RX) <- Nano D6 (TX)  (LEVEL SHIFT REQUIRED: Nano is 5V, ESP32 is 3.3V)
// ESP32 GPIO14 (TX) -> Nano D5 (RX)
#define RXD2 13
#define TXD2 14

const char* FIREBASE_HOST = "vihan-garg-default-rtdb.firebaseio.com";
String FIREBASE_AUTH = "VHULNt0JJinjSjzZFAIezqV25p6g78TD1y1uTFAp";
const char* FIREBASE_PATH = "/sensorData.json";

const uint32_t NANO_BAUD = 9600;
static String lineBuf;

String buildUrl() {
  String url = String("https://") + FIREBASE_HOST + FIREBASE_PATH;
  if (FIREBASE_AUTH.length() > 0) url += "?auth=" + FIREBASE_AUTH;
  return url;
}

String jsonEscape(String s) {
  s.replace("\\", "\\\\");
  s.replace("\"", "\\\"");
  s.replace("\r", "");
  return s;
}

// Extract value from "KEY=VALUE" inside CSV line
String getKV(const String& line, const String& key) {
  int start = line.indexOf(key + "=");
  if (start < 0) return "";
  start += key.length() + 1;
  int end = line.indexOf(',', start);
  if (end < 0) end = line.length();
  return line.substring(start, end);
}

bool pushToFirebase(const String& nanoLine) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[ERR] WiFi not connected. Not pushing.");
    return false;
  }

  String url = buildUrl();

  // Parse values from your exact format
  String ph      = getKV(nanoLine, "PH");
  String ph_v    = getKV(nanoLine, "PH_V");
  String orpRaw  = getKV(nanoLine, "ORP_RAW");
  String orp     = getKV(nanoLine, "ORP");
  String tds     = getKV(nanoLine, "TDS");
  String turbAdc = getKV(nanoLine, "TURB_ADC");
  String turb    = getKV(nanoLine, "TURB");
  String turbS   = getKV(nanoLine, "TURB_S");
  String tempC   = getKV(nanoLine, "TEMP_C");

  // Build JSON (numbers are unquoted, strings are quoted)
  String payload =
    String("{") +
    "\"deviceId\":\"esp32-bridge-001\"," +
    "\"ts\":" + String(millis()) + "," +
    "\"raw\":\"" + jsonEscape(nanoLine) + "\"," +
    "\"ph\":" + (ph.length() ? ph : "null") + "," +
    "\"ph_v\":" + (ph_v.length() ? ph_v : "null") + "," +
    "\"orp_raw\":" + (orpRaw.length() ? orpRaw : "null") + "," +
    "\"orp\":" + (orp.length() ? orp : "null") + "," +
    "\"tds\":" + (tds.length() ? tds : "null") + "," +
    "\"turb_adc\":" + (turbAdc.length() ? turbAdc : "null") + "," +
    "\"turb\":" + (turb.length() ? turb : "null") + "," +
    "\"turb_status\":\"" + jsonEscape(turbS) + "\"," +
    "\"temp_c\":" + (tempC.length() ? tempC : "null") +
    "}";

  Serial.println("--------------------------------------------------");
  Serial.println("[NANO] To send:");
  Serial.println(nanoLine);
  Serial.println("[FB] URL: " + url);
  Serial.println("[FB] Payload:");
  Serial.println(payload);

  WiFiClientSecure* client = new WiFiClientSecure;
  client->setInsecure();

  HTTPClient https;
  https.setTimeout(15000);

  if (!https.begin(*client, url)) {
    Serial.println("[ERR] https.begin failed");
    return false;
  }

  https.addHeader("Content-Type", "application/json");

  int httpCode = https.POST(payload);
  String resp = https.getString();

  Serial.print("[FB] HTTP Code: ");
  Serial.println(httpCode);
  Serial.println("[FB] Response:");
  Serial.println(resp);

  https.end();
  delete client;

  bool ok = (httpCode >= 200 && httpCode < 300);
  Serial.println(ok ? "[FB] ✅ Success" : "[FB] ❌ Failed");
  return ok;
}

void setup() {
  Serial.begin(115200);
  delay(200);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.print("[WIFI] Connecting");
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }
  Serial.println("\n[WIFI] ✅ Connected");
  Serial.print("[WIFI] IP: ");
  Serial.println(WiFi.localIP());

  Serial2.begin(NANO_BAUD, SERIAL_8N1, RXD2, TXD2);
  Serial.println("[NANO] Listening on Serial2 (GPIO13 RX, GPIO14 TX) at 9600");
  Serial.println("[INFO] Waiting for Nano lines...");
}

void loop() {
  while (Serial2.available()) {
    char c = (char)Serial2.read();

    if (c == '\n') {
      String line = lineBuf;
      lineBuf = "";

      line.trim();
      if (line.length() > 0) {
        pushToFirebase(line);
      }
    } else {
      if (lineBuf.length() < 400) lineBuf += c;
      else {
        Serial.println("[ERR] Line too long. Reset buffer.");
        lineBuf = "";
      }
    }
  }
}
