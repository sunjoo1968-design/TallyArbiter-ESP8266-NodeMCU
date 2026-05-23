#include <ESP8266WiFi.h>
#include <Wire.h>
#include <WiFiManager.h>
#include <SocketIOclient.h>
#include <ArduinoJson.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_NeoPixel.h>
#include <EEPROM.h>

/*
  Tally Arbiter listener for NodeMCU Lua WiFi V3 ESP8266.

  Hardware
  - Board: NodeMCU Lua WiFi V3 ESP8266
  - Front LEDs: WS2812 8 pixel ring, 5V
  - Operator LEDs: WS2812 8 pixel bar, 5V
  - NeoPixels are connected in one serial chain:
    NodeMCU D5 -> performer 8 pixel ring DIN, ring DOUT -> operator 8 pixel bar DIN
  - Display: 0.96 inch SSD1306 I2C OLED, 128x64

  Arduino libraries
  - ESP8266 board package
  - WiFiManager by tzapu
  - WebSockets by Markus Sattler, includes SocketIOclient
  - ArduinoJson by Benoit Blanchon
  - Adafruit GFX Library
  - Adafruit SSD1306
  - Adafruit NeoPixel
*/

#define OLED_WIDTH 128
#define OLED_HEIGHT 64
#define OLED_ADDR 0x3C
#define OLED_RESET -1

#define I2C_SDA_PIN D2
#define I2C_SCL_PIN D1

#define LED_PIN D5
#define FRONT_LEDS 8
#define REAR_LEDS 8
#define TOTAL_LEDS (FRONT_LEDS + REAR_LEDS)

#define RESET_WIFI_BUTTON_PIN D3
#define CONFIG_PORTAL_HOLD_MS 3000
#define FACTORY_RESET_HOLD_MS 10000

#define EEPROM_SIZE 512
#define CONFIG_MAGIC 0x54414C5AUL

struct Config {
  uint32_t magic;
  char server[40];
  uint16_t port;
  char deviceId[48];
  char deviceName[32];
  uint8_t frontBrightness;
  uint8_t rearBrightness;
  uint8_t idleBrightness;
  char idleColor[8];
};

Config config;

Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET);
Adafruit_NeoPixel pixels(TOTAL_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);

WiFiManager wifiManager;
SocketIOclient socketIO;

WiFiManagerParameter paramServer("ta_server", "Tally Server IP", "", 39);
WiFiManagerParameter paramPort("ta_port", "Tally Server Port", "", 6);
WiFiManagerParameter paramDeviceId("ta_device", "Tally Device ID", "", 47);
WiFiManagerParameter paramFrontBrightness("ta_fbr", "Front Brightness 0-255", "", 4);
WiFiManagerParameter paramRearBrightness("ta_rbr", "Rear Brightness 0-255", "", 4);
WiFiManagerParameter paramIdleBrightness("ta_ibr", "Idle Brightness 0-255", "", 4);
WiFiManagerParameter paramIdleColor("ta_iclr", "Idle Color G/B/R/Y/W", "", 8);

bool socketConnected = false;
bool modePreview = false;
bool modeProgram = false;
bool shouldSaveConfig = false;

unsigned long oledTimer = 0;
unsigned long animationTimer = 0;
unsigned long resetWifiButtonStart = 0;
unsigned long buttonDisplayTimer = 0;
bool blinkState = false;

String listenerType = "esp8266-nodemcu-neopixel-oled";
String lastMessage = "";

StaticJsonDocument<2048> busOptionsDoc;

String shortDeviceLabel() {
  String name = String(config.deviceName);
  name.trim();

  if (name.length() == 0 || name == "Unassigned" || name == "Assigned") {
    return "CAM";
  }

  if (name.length() > 12) {
    name = name.substring(0, 12);
  }

  return name;
}

void saveConfigCallback() {
  shouldSaveConfig = true;
}

void copyString(char *dest, size_t destSize, const String &value) {
  value.toCharArray(dest, destSize);
  dest[destSize - 1] = '\0';
}

uint8_t clampBrightness(int value, uint8_t fallbackValue) {
  if (value < 0) return fallbackValue;
  if (value > 255) return 255;
  return (uint8_t)value;
}

void setDefaultConfig() {
  memset(&config, 0, sizeof(config));
  config.magic = CONFIG_MAGIC;
  copyString(config.server, sizeof(config.server), "");
  config.port = 4455;
  copyString(config.deviceId, sizeof(config.deviceId), "");
  copyString(config.deviceName, sizeof(config.deviceName), "Unassigned");
  config.frontBrightness = 128;
  config.rearBrightness = 32;
  config.idleBrightness = 1;
  copyString(config.idleColor, sizeof(config.idleColor), "B");
}

void loadConfig() {
  EEPROM.begin(EEPROM_SIZE);
  EEPROM.get(0, config);

  if (config.magic != CONFIG_MAGIC) {
    setDefaultConfig();
  }
}

void saveConfig() {
  config.magic = CONFIG_MAGIC;
  EEPROM.put(0, config);
  EEPROM.commit();
}

uint32_t scaledColor(uint8_t r, uint8_t g, uint8_t b, uint8_t brightness) {
  return pixels.Color(
    ((uint16_t)r * brightness) / 255,
    ((uint16_t)g * brightness) / 255,
    ((uint16_t)b * brightness) / 255);
}

void setTallyColor(uint8_t r, uint8_t g, uint8_t b) {
  uint32_t frontColor = scaledColor(r, g, b, config.frontBrightness);
  uint32_t rearColor = scaledColor(r, g, b, config.rearBrightness);

  for (uint8_t i = 0; i < FRONT_LEDS; i++) {
    pixels.setPixelColor(i, frontColor);
  }

  for (uint8_t i = FRONT_LEDS; i < TOTAL_LEDS; i++) {
    pixels.setPixelColor(i, rearColor);
  }

  pixels.show();
}

void setIdleOperatorColor() {
  uint8_t idleBrightness = config.idleBrightness;
  uint8_t r = 255;
  uint8_t g = 120;
  uint8_t b = 0;
  String color = String(config.idleColor);

  color.trim();
  color.toUpperCase();

  if (color == "R" || color == "RED") {
    r = 255;
    g = 0;
    b = 0;
  } else if (color == "G" || color == "GREEN") {
    r = 0;
    g = 255;
    b = 0;
  } else if (color == "B" || color == "BLUE") {
    r = 0;
    g = 0;
    b = 255;
  } else if (color == "W" || color == "WHITE") {
    r = 255;
    g = 255;
    b = 255;
  } else {
    r = 255;
    g = 120;
    b = 0;
  }

  uint32_t offColor = pixels.Color(0, 0, 0);
  uint32_t idleColor = scaledColor(r, g, b, idleBrightness);

  for (uint8_t i = 0; i < FRONT_LEDS; i++) {
    pixels.setPixelColor(i, offColor);
  }

  for (uint8_t i = FRONT_LEDS; i < TOTAL_LEDS; i++) {
    pixels.setPixelColor(i, idleColor);
  }

  pixels.show();
}

void drawWifiIcon(int16_t x, int16_t y) {
  int bars = 0;

  if (WiFi.status() == WL_CONNECTED) {
    int rssi = WiFi.RSSI();

    if (rssi > -55) bars = 4;
    else if (rssi > -67) bars = 3;
    else if (rssi > -78) bars = 2;
    else bars = 1;
  }

  for (uint8_t i = 0; i < 4; i++) {
    int16_t barX = x + (i * 4);
    int16_t barH = 2 + (i * 2);
    int16_t barY = y + 8 - barH;

    display.drawRect(barX, barY, 3, barH, SSD1306_WHITE);

    if (i < bars) {
      display.fillRect(barX + 1, barY + 1, 1, max(1, barH - 2), SSD1306_WHITE);
    }
  }
}

void updateOLED() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);

  display.print(F("SUN-Tally V1.0"));
  drawWifiIcon(110, 0);
  display.println();
  display.print(F("Device: "));
  display.println(shortDeviceLabel());

  display.print(F("State : "));
  if (modeProgram && modePreview) {
    display.println(F("PROGRAM"));
  } else if (modeProgram) {
    display.println(F("PROGRAM"));
  } else if (modePreview) {
    display.println(F("PREVIEW"));
  } else {
    display.println(F("IDLE"));
  }

  display.print(F("WiFi  : "));
  display.print(WiFi.status() == WL_CONNECTED ? F("OK") : F("FAIL"));
  display.println();
  display.print(F("IP    : "));
  display.println(WiFi.localIP());

  display.print(F("Server: "));
  display.println(socketConnected ? F("OK") : F("FAIL"));
  display.print(config.server);
  display.print(F(":"));
  display.println(config.port);

  display.display();
}

void showSetupScreen() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("SETUP MODE"));
  display.println();
  display.println(F("SSID: TALLY-SETUP"));
  display.println(F("OPEN: 192.168.4.1"));
  display.println();
  display.println(F("Set server IP, port,"));
  display.println(F("and Device ID."));
  display.display();
}

void showBootScreen() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("SUN-Tally V1.0"));
  display.println(F("ESP8266 Listener"));
  display.println();
  display.println(F("Booting..."));
  display.display();
}

void showWifiResetScreen() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("WIFI RESET"));
  display.println();
  display.println(F("Clearing WiFi"));
  display.println(F("settings..."));
  display.println();
  display.println(F("Restarting setup"));
  display.display();
}

void showConfigPortalScreen() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("CONFIG MODE"));
  display.println();
  display.println(F("SSID: TALLY-SETUP"));
  display.println(F("OPEN: 192.168.4.1"));
  display.println();
  display.println(F("Settings kept"));
  display.display();
}

void openConfigPortal() {
  socketIO.disconnect();
  socketConnected = false;

  setTallyColor(0, 0, 80);
  showConfigPortalScreen();

  wifiManager.setConfigPortalTimeout(180);
  wifiManager.startConfigPortal("TALLY-SETUP");
  updateConfigFromPortal();

  delay(500);
  ESP.restart();
}

void resetWifiSettings() {
  socketIO.disconnect();
  socketConnected = false;

  setTallyColor(0, 0, 255);
  showWifiResetScreen();

  wifiManager.resetSettings();
  setDefaultConfig();
  saveConfig();

  delay(1200);
  ESP.restart();
}

void showButtonHoldScreen(unsigned long heldMs) {
  uint8_t heldSec = heldMs / 1000;
  uint8_t progress = min<uint8_t>(heldSec, 10);

  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("BUTTON HOLD"));
  display.println();
  display.print(F("Hold: "));
  display.print(heldSec);
  display.println(F(" sec"));
  display.println();

  if (heldMs < CONFIG_PORTAL_HOLD_MS) {
    display.println(F("3s: Config"));
    display.println(F("10s: Factory"));
  } else if (heldMs < FACTORY_RESET_HOLD_MS) {
    display.println(F("Release now:"));
    display.println(F("Open config"));
  } else {
    display.println(F("Release now:"));
    display.println(F("Factory reset"));
  }

  display.drawRect(0, 56, 100, 6, SSD1306_WHITE);
  display.fillRect(1, 57, progress * 10 - (progress > 0 ? 1 : 0), 4, SSD1306_WHITE);
  display.display();
}

void checkWifiResetButton() {
  bool pressed = digitalRead(RESET_WIFI_BUTTON_PIN) == LOW;

  if (pressed) {
    if (resetWifiButtonStart == 0) {
      resetWifiButtonStart = millis();
    }

    if (millis() - buttonDisplayTimer > 250) {
      buttonDisplayTimer = millis();
      showButtonHoldScreen(millis() - resetWifiButtonStart);
    }
  } else {
    if (resetWifiButtonStart > 0) {
      unsigned long held = millis() - resetWifiButtonStart;

      if (held >= FACTORY_RESET_HOLD_MS) {
        resetWifiSettings();
      } else if (held >= CONFIG_PORTAL_HOLD_MS) {
        openConfigPortal();
      }
    }

    resetWifiButtonStart = 0;
  }
}

void animateStatus() {
  if (millis() - animationTimer < 500) return;

  animationTimer = millis();
  blinkState = !blinkState;

  if (WiFi.status() != WL_CONNECTED) {
    setTallyColor(blinkState ? 0 : 0, blinkState ? 0 : 0, blinkState ? 80 : 0);
  } else if (!socketConnected) {
    setTallyColor(blinkState ? 80 : 0, blinkState ? 40 : 0, 0);
  }
}

void applyTallyState() {
  if (modeProgram && modePreview) {
    setTallyColor(255, 0, 0);
  } else if (modeProgram) {
    setTallyColor(255, 0, 0);
  } else if (modePreview) {
    setTallyColor(0, 255, 0);
  } else {
    setIdleOperatorColor();
  }

  updateOLED();
}

void socketEmit(const String &eventName) {
  String message = "[\"" + eventName + "\"]";
  socketIO.sendEVENT(message);
}

void socketEmit(const String &eventName, const String &payload) {
  String message = "[\"" + eventName + "\"," + payload + "]";
  socketIO.sendEVENT(message);
}

String eventNameFromPayload(const String &payload) {
  int firstQuote = payload.indexOf('"');
  int secondQuote = payload.indexOf('"', firstQuote + 1);
  if (firstQuote < 0 || secondQuote < 0) return "";
  return payload.substring(firstQuote + 1, secondQuote);
}

String eventDataFromPayload(const String &payload) {
  int comma = payload.indexOf(',');
  if (comma < 0) return "";
  String data = payload.substring(comma + 1);
  if (data.endsWith("]")) {
    data.remove(data.length() - 1);
  }
  return data;
}

String jsonStringValue(JsonVariant value, const String &fallbackValue = "") {
  if (value.is<const char *>()) return String(value.as<const char *>());
  return fallbackValue;
}

void processBusAndState(JsonArray busOptions, JsonArray deviceStates) {
  bool preview = false;
  bool program = false;

  for (JsonObject state : deviceStates) {
    String busId = jsonStringValue(state["busId"]);
    String busType = "";

    for (JsonObject bus : busOptions) {
      if (jsonStringValue(bus["id"]) == busId) {
        busType = jsonStringValue(bus["type"]);
        break;
      }
    }

    bool active = false;
    if (state["sources"].is<JsonArray>()) {
      active = state["sources"].as<JsonArray>().size() > 0;
    }

    if (busType == "preview") preview = active;
    if (busType == "program") program = active;
  }

  modePreview = preview;
  modeProgram = program;
  applyTallyState();
}

void handleDeviceStates(const String &data) {
  StaticJsonDocument<4096> doc;
  DeserializationError err = deserializeJson(doc, data);
  if (err) {
    Serial.print(F("device_states parse failed: "));
    Serial.println(err.c_str());
    return;
  }

  if (!busOptionsDoc.is<JsonArray>()) {
    return;
  }

  processBusAndState(busOptionsDoc.as<JsonArray>(), doc.as<JsonArray>());
}

void handleBusOptions(const String &data) {
  busOptionsDoc.clear();

  DeserializationError err = deserializeJson(busOptionsDoc, data);
  if (err) {
    Serial.print(F("bus_options parse failed: "));
    Serial.println(err.c_str());
  }
}

void handleDevices(const String &data) {
  StaticJsonDocument<4096> doc;
  DeserializationError err = deserializeJson(doc, data);
  if (err) {
    Serial.print(F("devices parse failed: "));
    Serial.println(err.c_str());
    return;
  }

  for (JsonObject device : doc.as<JsonArray>()) {
    String id = jsonStringValue(device["id"]);
    if (id == String(config.deviceId)) {
      copyString(config.deviceName, sizeof(config.deviceName), jsonStringValue(device["name"], "Assigned"));
      saveConfig();
      updateOLED();
      return;
    }
  }
}

String stripQuotes(String value) {
  value.trim();
  if (value.startsWith("\"")) value.remove(0, 1);
  if (value.endsWith("\"")) value.remove(value.length() - 1);
  return value;
}

void handleDeviceId(const String &data) {
  String id = stripQuotes(data);
  if (id.length() == 0) return;

  copyString(config.deviceId, sizeof(config.deviceId), id);
  saveConfig();
  socketEmit("devices");
}

void handleReassign(const String &data) {
  StaticJsonDocument<256> doc;
  DeserializationError err = deserializeJson(doc, "[" + data + "]");
  if (err || doc.size() < 2) return;

  String oldDeviceId = jsonStringValue(doc[0]);
  String newDeviceId = jsonStringValue(doc[1]);
  if (newDeviceId.length() == 0) return;

  String payload = "{\"oldDeviceId\":\"" + oldDeviceId + "\",\"newDeviceId\":\"" + newDeviceId + "\"}";
  socketEmit("listener_reassign_object", payload);

  copyString(config.deviceId, sizeof(config.deviceId), newDeviceId);
  copyString(config.deviceName, sizeof(config.deviceName), "Assigned");
  saveConfig();
  socketEmit("devices");
  applyTallyState();
}

void handleFlash() {
  for (uint8_t i = 0; i < 3; i++) {
    setTallyColor(255, 255, 255);
    delay(180);
    setTallyColor(0, 0, 0);
    delay(180);
  }
  applyTallyState();
}

void handleMessaging(const String &data) {
  lastMessage = data;
  Serial.print(F("message: "));
  Serial.println(lastMessage);
}

void onSocketEvent(socketIOmessageType_t type, uint8_t *payload, size_t length) {
  String message;
  message.reserve(length);
  for (size_t i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  switch (type) {
    case sIOtype_CONNECT:
      {
        socketConnected = true;
        Serial.println(F("Socket.IO connected"));

        String listenPayload = "{\"deviceId\":\"" + String(config.deviceId) + "\",\"listenerType\":\"" + listenerType + "\",\"canBeReassigned\":true,\"canBeFlashed\":true,\"supportsChat\":false}";
        socketEmit("listenerclient_connect", listenPayload);
        updateOLED();
        break;
      }

    case sIOtype_DISCONNECT:
      socketConnected = false;
      Serial.println(F("Socket.IO disconnected"));
      updateOLED();
      break;

    case sIOtype_ERROR:
      socketConnected = false;
      Serial.print(F("Socket.IO error: "));
      Serial.println(message);
      updateOLED();
      break;

    case sIOtype_EVENT:
      {
        String eventName = eventNameFromPayload(message);
        String data = eventDataFromPayload(message);

        if (eventName == "bus_options") handleBusOptions(data);
        else if (eventName == "devices") handleDevices(data);
        else if (eventName == "device_states") handleDeviceStates(data);
        else if (eventName == "deviceId") handleDeviceId(data);
        else if (eventName == "reassign") handleReassign(data);
        else if (eventName == "flash") handleFlash();
        else if (eventName == "messaging") handleMessaging(data);

        break;
      }

    default:
      break;
  }
}

void updateConfigFromPortal() {
  String serverValue = paramServer.getValue();
  String portValue = paramPort.getValue();
  String deviceValue = paramDeviceId.getValue();
  String frontValue = paramFrontBrightness.getValue();
  String rearValue = paramRearBrightness.getValue();
  String idleBrightnessValue = paramIdleBrightness.getValue();
  String idleColorValue = paramIdleColor.getValue();

  serverValue.trim();
  portValue.trim();
  deviceValue.trim();
  frontValue.trim();
  rearValue.trim();
  idleBrightnessValue.trim();
  idleColorValue.trim();
  idleColorValue.toUpperCase();

  if (serverValue.length() > 0) copyString(config.server, sizeof(config.server), serverValue);
  if (portValue.toInt() > 0) config.port = (uint16_t)portValue.toInt();
  if (deviceValue.length() > 0) copyString(config.deviceId, sizeof(config.deviceId), deviceValue);

  config.frontBrightness = clampBrightness(frontValue.toInt(), config.frontBrightness);
  config.rearBrightness = clampBrightness(rearValue.toInt(), config.rearBrightness);
  config.idleBrightness = clampBrightness(idleBrightnessValue.toInt(), config.idleBrightness);

  if (
    idleColorValue == "R" || idleColorValue == "RED" ||
    idleColorValue == "G" || idleColorValue == "GREEN" ||
    idleColorValue == "B" || idleColorValue == "BLUE" ||
    idleColorValue == "Y" || idleColorValue == "YELLOW" ||
    idleColorValue == "W" || idleColorValue == "WHITE"
  ) {
    copyString(config.idleColor, sizeof(config.idleColor), idleColorValue);
  }

  saveConfig();

  Serial.print(F("Saved Tally Server: "));
  Serial.print(config.server);
  Serial.print(F(":"));
  Serial.println(config.port);
}

void setupWifi() {
  char portBuffer[8];
  char frontBuffer[5];
  char rearBuffer[5];
  char idleBrightnessBuffer[5];

  snprintf(portBuffer, sizeof(portBuffer), "%u", config.port);
  snprintf(frontBuffer, sizeof(frontBuffer), "%u", config.frontBrightness);
  snprintf(rearBuffer, sizeof(rearBuffer), "%u", config.rearBrightness);
  snprintf(idleBrightnessBuffer, sizeof(idleBrightnessBuffer), "%u", config.idleBrightness);

  paramServer.setValue(config.server, 39);
  paramPort.setValue(portBuffer, 6);
  paramDeviceId.setValue(config.deviceId, 47);
  paramFrontBrightness.setValue(frontBuffer, 4);
  paramRearBrightness.setValue(rearBuffer, 4);
  paramIdleBrightness.setValue(idleBrightnessBuffer, 4);
  paramIdleColor.setValue(config.idleColor, 8);

  wifiManager.setSaveConfigCallback(saveConfigCallback);
  wifiManager.setSaveParamsCallback(updateConfigFromPortal);
  wifiManager.addParameter(&paramServer);
  wifiManager.addParameter(&paramPort);
  wifiManager.addParameter(&paramDeviceId);
  wifiManager.addParameter(&paramFrontBrightness);
  wifiManager.addParameter(&paramRearBrightness);
  wifiManager.addParameter(&paramIdleBrightness);
  wifiManager.addParameter(&paramIdleColor);

  WiFi.mode(WIFI_STA);
  WiFi.setSleepMode(WIFI_NONE_SLEEP);

  wifiManager.setAPCallback([](WiFiManager *) {
    showSetupScreen();
  });

  bool connected = wifiManager.autoConnect("TALLY-SETUP");
  if (!connected) {
    ESP.restart();
  }

  updateConfigFromPortal();
}

void connectSocket() {
  if (strlen(config.server) == 0) {
    socketConnected = false;
    updateOLED();
    return;
  }

  socketIO.onEvent(onSocketEvent);
  socketIO.begin(config.server, config.port);
  socketIO.setReconnectInterval(5000);
}

void setup() {
  Serial.begin(115200);
  delay(100);

  pinMode(RESET_WIFI_BUTTON_PIN, INPUT_PULLUP);

  loadConfig();

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  display.clearDisplay();
  display.display();

  pixels.begin();
  setTallyColor(0, 0, 0);

  showBootScreen();
  setupWifi();
  updateOLED();
  connectSocket();
}

void loop() {
  checkWifiResetButton();

  if (resetWifiButtonStart > 0) {
    delay(10);
    return;
  }

  socketIO.loop();

  if (WiFi.status() != WL_CONNECTED || !socketConnected) {
    animateStatus();
  }

  if (millis() - oledTimer > 1000) {
    oledTimer = millis();
    updateOLED();
  }
}
