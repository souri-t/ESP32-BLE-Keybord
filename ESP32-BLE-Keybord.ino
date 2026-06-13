#define US_KEYBOARD 1

#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <Preferences.h>
#include <BLE2902.h>
#include <BLEDevice.h>
#include <BLEHIDDevice.h>
#include <BLESecurity.h>
#include <BLEServer.h>
#include <HIDKeyboardTypes.h>
#include <HIDTypes.h>

// ==============================
// 設定
// ==============================

const int BUTTON_PIN = 21;
const int LED_PIN = 23;
const bool LED_ACTIVE_HIGH = true;
const unsigned long LED_ON_MS = 120;

const char *AP_SSID = "ESP32-KeyConfig";

const char *BLE_DEVICE_NAME = "ESP32 Keybord";
const char *BLE_MANUFACTURER = "ESP32";
const uint8_t BLE_BATTERY_LEVEL = 100;

const byte DNS_PORT = 53;

const char *NVS_NAMESPACE = "keyboard";
const char *NVS_KEY_TEXT = "send_text";

const int MAX_TEXT_LENGTH = 500;
const unsigned long DEBOUNCE_MS = 50;
const unsigned long SEND_COOLDOWN_MS = 500;
const unsigned long KEY_PRESS_MS = 8;

const uint8_t INPUT_REPORT_ID = 0x01;
const uint8_t OUTPUT_REPORT_ID = 0x01;

const IPAddress AP_IP(192, 168, 4, 1);
const IPAddress AP_GATEWAY(192, 168, 4, 1);
const IPAddress AP_SUBNET(255, 255, 255, 0);

struct InputReport {
  uint8_t modifiers;
  uint8_t reserved;
  uint8_t pressedKeys[6];
};

static const uint8_t REPORT_MAP[] = {
    USAGE_PAGE(1), 0x01,
    USAGE(1), 0x06,
    COLLECTION(1), 0x01,
    REPORT_ID(1), INPUT_REPORT_ID,
    USAGE_PAGE(1), 0x07,
    USAGE_MINIMUM(1), 0xE0,
    USAGE_MAXIMUM(1), 0xE7,
    LOGICAL_MINIMUM(1), 0x00,
    LOGICAL_MAXIMUM(1), 0x01,
    REPORT_COUNT(1), 0x08,
    REPORT_SIZE(1), 0x01,
    HIDINPUT(1), 0x02,
    REPORT_COUNT(1), 0x01,
    REPORT_SIZE(1), 0x08,
    HIDINPUT(1), 0x01,
    REPORT_COUNT(1), 0x06,
    REPORT_SIZE(1), 0x08,
    LOGICAL_MINIMUM(1), 0x00,
    LOGICAL_MAXIMUM(1), 0x65,
    USAGE_MINIMUM(1), 0x00,
    USAGE_MAXIMUM(1), 0x65,
    HIDINPUT(1), 0x00,
    REPORT_COUNT(1), 0x05,
    REPORT_SIZE(1), 0x01,
    USAGE_PAGE(1), 0x08,
    USAGE_MINIMUM(1), 0x01,
    USAGE_MAXIMUM(1), 0x05,
    LOGICAL_MINIMUM(1), 0x00,
    LOGICAL_MAXIMUM(1), 0x01,
    HIDOUTPUT(1), 0x02,
    REPORT_COUNT(1), 0x01,
    REPORT_SIZE(1), 0x03,
    HIDOUTPUT(1), 0x01,
    END_COLLECTION(0)};

// ==============================
// グローバル
// ==============================

WebServer server(80);
DNSServer dnsServer;
Preferences preferences;

BLEHIDDevice *hid = nullptr;
BLECharacteristic *inputReportCharacteristic = nullptr;
BLECharacteristic *outputReportCharacteristic = nullptr;

String currentText = "Hello from ESP32";

bool bleConnected = false;
bool lastButtonReading = HIGH;
bool stableButtonState = HIGH;
unsigned long lastDebounceTime = 0;
unsigned long lastSendTime = 0;

InputReport noKeyPressed = {};

struct OutputReport {
  uint8_t leds;
};

// ==============================
// ユーティリティ
// ==============================

void setLed(bool on) {
  digitalWrite(LED_PIN, (LED_ACTIVE_HIGH ? on : !on) ? HIGH : LOW);
}

void blinkLedOnce() {
  setLed(true);
  delay(LED_ON_MS);
  setLed(false);
}

String htmlEscape(const String &src) {
  String result = src;
  result.replace("&", "&amp;");
  result.replace("<", "&lt;");
  result.replace(">", "&gt;");
  result.replace("\"", "&quot;");
  result.replace("'", "&#39;");
  return result;
}

// ==============================
// NVS
// ==============================

String loadTextFromNvs() {
  preferences.begin(NVS_NAMESPACE, true);
  String text = preferences.getString(NVS_KEY_TEXT, "Hello from ESP32");
  preferences.end();
  return text;
}

void saveTextToNvs(const String &text) {
  preferences.begin(NVS_NAMESPACE, false);
  preferences.putString(NVS_KEY_TEXT, text);
  preferences.end();
}

// ==============================
// 設定画面HTML
// ==============================

String buildHtmlPage(const String &message = "") {
  String escapedText = htmlEscape(currentText);

  String html = "";
  html += "<!DOCTYPE html>";
  html += "<html lang='ja'>";
  html += "<head>";
  html += "<meta charset='UTF-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
  html += "<title>ESP32 Keyboard Config</title>";
  html += "<style>";
  html += "body { font-family: sans-serif; margin: 24px; background: #f7f7f7; }";
  html += ".card { max-width: 720px; margin: auto; background: white; padding: 20px; border-radius: 12px; box-shadow: 0 2px 10px rgba(0,0,0,.1); }";
  html += "textarea { width: 100%; height: 180px; font-size: 16px; box-sizing: border-box; }";
  html += "button { margin-top: 12px; padding: 12px 20px; font-size: 16px; cursor: pointer; }";
  html += ".message { color: green; font-weight: bold; }";
  html += ".info { color: #555; font-size: 14px; }";
  html += "</style>";
  html += "</head>";
  html += "<body>";
  html += "<div class='card'>";
  html += "<h1>ESP32 Keyboard Config</h1>";

  if (message.length() > 0) {
    html += "<p class='message'>";
    html += htmlEscape(message);
    html += "</p>";
  }

  html += "<form method='POST' action='/save'>";
  html += "<label for='text'>ボタン押下時に送信する文字列</label><br><br>";
  html += "<textarea id='text' name='text'>";
  html += escapedText;
  html += "</textarea><br>";
  html += "<button type='submit'>保存</button>";
  html += "</form>";

  html += "<hr>";
  html += "<p class='info'>";
  html += "Wi-Fi SSID: ";
  html += AP_SSID;
  html += "<br>";
  html += "設定URL: http://192.168.4.1/";
  html += "<br>";
  html += "Bluetooth接続状態: ";
  html += bleConnected ? "接続中" : "未接続";
  html += "<br>";
  html += "文字列送信に成功するとLEDが1回点灯します。";
  html += "</p>";

  html += "</div>";
  html += "</body>";
  html += "</html>";

  return html;
}

void handleRoot() {
  server.send(200, "text/html; charset=utf-8", buildHtmlPage());
}

void handleSave() {
  if (!server.hasArg("text")) {
    server.send(400, "text/plain; charset=utf-8", "text がありません");
    return;
  }

  String newText = server.arg("text");
  if (newText.length() > MAX_TEXT_LENGTH) {
    server.send(400, "text/plain; charset=utf-8", "文字列が長すぎます");
    return;
  }

  currentText = newText;
  saveTextToNvs(currentText);
  server.send(200, "text/html; charset=utf-8", buildHtmlPage("保存しました。次のボタン押下から新しい文字列を送信します。"));
}

void handleNotFound() {
  server.sendHeader("Location", String("http://192.168.4.1/"), true);
  server.send(302, "text/plain", "");
}

// ==============================
// Wi-Fi AP開始
// ==============================

void startWifiAp() {
  WiFi.persistent(false);
  WiFi.disconnect(true, true);
  delay(100);
  WiFi.mode(WIFI_MODE_AP);
  WiFi.setSleep(false);
  delay(100);

  bool configOk = WiFi.softAPConfig(AP_IP, AP_GATEWAY, AP_SUBNET);
  bool result = WiFi.softAP(AP_SSID, nullptr, 1, 0, 4);

  if (configOk && result) {
    Serial.println("Wi-Fi AP started");
    Serial.print("SSID: ");
    Serial.println(AP_SSID);
    Serial.print("IP: ");
    Serial.println(WiFi.softAPIP());
  } else {
    Serial.println("Wi-Fi AP start failed");
    Serial.print("softAPConfig: ");
    Serial.println(configOk ? "ok" : "failed");
    Serial.print("softAP: ");
    Serial.println(result ? "ok" : "failed");
    return;
  }

  dnsServer.start(DNS_PORT, "*", WiFi.softAPIP());
}

void startWebServer() {
  server.on("/", HTTP_GET, handleRoot);
  server.on("/save", HTTP_POST, handleSave);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("Web server started");
}

class KeyboardServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *server) override {
    bleConnected = true;
    BLE2902 *cccDesc =
        static_cast<BLE2902 *>(inputReportCharacteristic->getDescriptorByUUID(BLEUUID((uint16_t)0x2902)));
    if (cccDesc != nullptr) {
      cccDesc->setNotifications(true);
    }
    Serial.println("BLE Keyboard connected");
  }

  void onDisconnect(BLEServer *server) override {
    bleConnected = false;
    BLE2902 *cccDesc =
        static_cast<BLE2902 *>(inputReportCharacteristic->getDescriptorByUUID(BLEUUID((uint16_t)0x2902)));
    if (cccDesc != nullptr) {
      cccDesc->setNotifications(false);
    }
    Serial.println("BLE Keyboard disconnected");
    delay(200);
    server->startAdvertising();
  }
};

class OutputCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *characteristic) override {
    OutputReport *report = reinterpret_cast<OutputReport *>(characteristic->getData());
    if (report != nullptr) {
      Serial.print("Keyboard LED state: ");
      Serial.println((int)report->leds);
    }
  }
};

void startBleKeyboard() {
  BLEDevice::init(BLE_DEVICE_NAME);

  BLEServer *server = BLEDevice::createServer();
  server->setCallbacks(new KeyboardServerCallbacks());

  hid = new BLEHIDDevice(server);
  inputReportCharacteristic = hid->inputReport(INPUT_REPORT_ID);
  outputReportCharacteristic = hid->outputReport(OUTPUT_REPORT_ID);
  outputReportCharacteristic->setCallbacks(new OutputCallbacks());

  hid->manufacturer()->setValue(
      reinterpret_cast<uint8_t *>(const_cast<char *>(BLE_MANUFACTURER)),
      strlen(BLE_MANUFACTURER));
  hid->pnp(0x02, 0xE502, 0xA111, 0x0210);
  hid->hidInfo(0x00, 0x02);

  BLESecurity *security = new BLESecurity();
  security->setAuthenticationMode(ESP_LE_AUTH_BOND);

  hid->reportMap(const_cast<uint8_t *>(REPORT_MAP), sizeof(REPORT_MAP));
  hid->startServices();
  hid->setBatteryLevel(BLE_BATTERY_LEVEL);

  BLEAdvertising *advertising = server->getAdvertising();
  advertising->setAppearance(HID_KEYBOARD);
  advertising->addServiceUUID(hid->hidService()->getUUID());
  advertising->addServiceUUID(hid->deviceInfo()->getUUID());
  advertising->addServiceUUID(hid->batteryService()->getUUID());
  advertising->start();

  Serial.println("BLE Keyboard started");
}

bool sendKeyStroke(uint8_t usage, uint8_t modifier) {
  if (!bleConnected || inputReportCharacteristic == nullptr) {
    return false;
  }

  InputReport report = {.modifiers = modifier, .reserved = 0, .pressedKeys = {usage, 0, 0, 0, 0, 0}};

  inputReportCharacteristic->setValue(reinterpret_cast<uint8_t *>(&report), sizeof(report));
  inputReportCharacteristic->notify();
  delay(KEY_PRESS_MS);

  inputReportCharacteristic->setValue(reinterpret_cast<uint8_t *>(&noKeyPressed), sizeof(noKeyPressed));
  inputReportCharacteristic->notify();
  delay(KEY_PRESS_MS);

  return true;
}

bool sendAsciiChar(char c) {
  const uint8_t value = static_cast<uint8_t>(c);
  if (value >= KEYMAP_SIZE) {
    return false;
  }

  const KEYMAP map = keymap[value];
  if (map.usage == 0 && map.modifier == 0 && value != ' ') {
    return false;
  }

  return sendKeyStroke(map.usage, map.modifier);
}

void sendCurrentText() {
  if (!bleConnected) {
    Serial.println("BLE Keyboard is not connected");
    return;
  }

  if (currentText.length() == 0) {
    Serial.println("Text is empty");
    return;
  }

  Serial.println("Sending text:");
  Serial.println(currentText);

  bool sent = false;
  for (size_t i = 0; i < currentText.length(); ++i) {
    if (sendAsciiChar(currentText.charAt(i))) {
      sent = true;
    }
  }

  if (sent) {
    blinkLedOnce();
  } else {
    Serial.println("No supported characters to send");
  }
}

void handleButton() {
  bool reading = digitalRead(BUTTON_PIN);

  if (reading != lastButtonReading) {
    lastDebounceTime = millis();
  }

  if ((millis() - lastDebounceTime) > DEBOUNCE_MS) {
    if (reading != stableButtonState) {
      stableButtonState = reading;

      if (stableButtonState == LOW) {
        unsigned long now = millis();
        if (now - lastSendTime >= SEND_COOLDOWN_MS) {
          lastSendTime = now;
          sendCurrentText();
        }
      }
    }
  }

  lastButtonReading = reading;
}

void setup() {
  Serial.begin(115200);
  delay(500);

  Serial.println();
  Serial.println("ESP32 Programmable BLE Keyboard");

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(LED_PIN, OUTPUT);
  setLed(false);

  currentText = loadTextFromNvs();

  Serial.println("Loaded text:");
  Serial.println(currentText);

  startWifiAp();
  startWebServer();
  startBleKeyboard();

  Serial.println("Setup complete");
}

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();
  handleButton();

  delay(1);
}
