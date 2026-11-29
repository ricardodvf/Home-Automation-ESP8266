// Base station for home automation: ESP8266 NodeMCU + nRF24L01 + 320x240 touch TFT.
// BMP_functions.ino (drawBmp) is part of this sketch.

#include <ESP8266WiFi.h>
#include <ESP8266WiFiMulti.h>
#include <ESP8266mDNS.h>
#include <ESP8266WebServer.h>
#include <WiFiUdp.h>
#include <NTPClient.h>
#include <TimeLib.h>
#include <FS.h>
#include <LittleFS.h>      // Filesystem holding the data/ images
#include <SPI.h>
#include <RF24.h>
#include <RF24Network.h>
#include <TFT_eSPI.h>      // Display/touch pins are set in the library's User_Setup.h
#include <Free_Fonts.h>

#if __has_include("secrets.h")
#include "secrets.h"         // Wi-Fi credentials, git-ignored
#else
#error "Copy secrets.example.h to secrets.h and enter your Wi-Fi network"
#endif

void drawBmp(const char *filename, int16_t x, int16_t y);   // BMP_functions.ino

//==== RF24 protocol (must match the remote node sketches byte for byte) =================================================

// Base -> node. instruction1: 0 off, 1 on, 2 pump off with 10 min auto-restart (fish feed), 4 request a status update.
typedef struct {
  unsigned long instruction1;
  unsigned long instruction2;
} instructions;

// Node -> base. isOnline and lastHeartBeat are also used locally by the base.
typedef struct {
  boolean isOnline;            // 4 bytes on the wire (padded), same as the nodes' long
  long isON;                   // fish node: 0 off, 1 running, 2 feeding
  float temperature;           // °F
  float humidity;
  long motion;
  long timerLeft;              // ms
  float current;
  unsigned long lastHeartBeat; // millis() of the last message received
  float F1, F2, F3, F4, F5;    // spare
  long L1, L2, L3, L4, L5;     // spare
} contactorStationInformation;

static_assert(sizeof(contactorStationInformation) == 72, "RF24 payload must stay 72 bytes to match the nodes");

const uint8_t RF24_CHANNEL = 90;
const uint16_t BASE_NODE = 00;
const unsigned long HEARTBEAT_TIMEOUT = 70000;  // nodes report every 60 s

enum NodeId { DULCE, WEATHER1, MASTER_BEDROOM, FISH, ASHLEY, CAT_FEEDER, NODE_COUNT };

struct Node {
  uint16_t address;   // octal RF24Network address
  const char *name;
  contactorStationInformation info;
};

Node nodes[NODE_COUNT] = {
  { 01, "Dulce", {} },
  { 02, "Weather Station 1", {} },
  { 03, "Master Bedroom", {} },
  { 04, "Fish tank", {} },
  { 05, "Ashley", {} },
  { 014, "Cat Feeder", {} },
};

contactorStationInformation &FishTank = nodes[FISH].info;

//==== Hardware / services ===============================================================================================

TFT_eSPI tft = TFT_eSPI();
RF24 radio(2, 15);                 // CE = D4, CSN = D8
RF24Network network(radio);

ESP8266WiFiMulti wifiMulti;
ESP8266WebServer server(80);
bool connectedToWifi = false;

WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "time.nist.gov", -21600, 60000);  // UTC-6
const unsigned long NTP_REFRESH = 12UL * 60 * 60 * 1000;       // 12 h
unsigned long lastNtpUpdate;
char dateText[] = "DATE:00/00/0000";

//==== UI state ==========================================================================================================

enum Screen { SCREEN_MAIN, SCREEN_LIGHTS, SCREEN_FISH_TANK, SCREEN_TEMPERATURES };
Screen screen = SCREEN_MAIN;

// Colours used by the data/ images; each is exact in RGB565 so drawn areas blend with the bitmaps.
#define RGB565(r, g, b) ((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3))
const uint16_t COLOR_CARD   = RGB565(0x28, 0x28, 0x28);
const uint16_t COLOR_HEADER = RGB565(0x18, 0x18, 0x18);
const uint16_t COLOR_TEXT   = RGB565(0xF8, 0xFC, 0xF8);
const uint16_t COLOR_MUTED  = RGB565(0xA0, 0xA0, 0xA0);
const uint16_t COLOR_DIM    = RGB565(0x60, 0x60, 0x60);
const uint16_t COLOR_AMBER  = RGB565(0xF8, 0xB0, 0x20);
const uint16_t COLOR_GREEN  = RGB565(0x30, 0xD0, 0x70);
const uint16_t COLOR_RED    = RGB565(0xF8, 0x50, 0x50);
const uint16_t COLOR_PURPLE = RGB565(0xB0, 0x70, 0xF8);

struct Rect { int16_t x, y, w, h; };

// Main menu: 3x2 grid of tiles (homemenu2.bmp).
enum MenuItem { NO_MENU_ITEM = -1, MENU_CLIMATE, MENU_FISH_TANK, MENU_LIGHTS, MENU_GARDEN, MENU_GARAGE, MENU_ADD_MODULE };

// Lights and temperature screens: 2x2 grid of room tiles (lightsmenu.bmp, temperatures.bmp); lower right is "back".
enum Quadrant { NO_QUADRANT = -1, UPPER_LEFT, UPPER_RIGHT, LOWER_LEFT, LOWER_RIGHT };
const Rect roomTiles[] = { { 6, 34, 151, 97 }, { 163, 34, 151, 97 }, { 6, 137, 151, 97 }, { 163, 137, 151, 97 } };

// Light buttons, indexed by quadrant.
struct LightButton {
  NodeId node;
  const char *label;
};
const LightButton lightButtons[] = {
  { DULCE,          "CHICKEN ROOM" },
  { MASTER_BEDROOM, "MASTER BEDROOM" },
  { ASHLEY,         "ASHLEY'S ROOM" },
};

// Fish tank screen: three status cards along the bottom (FishMenu.bmp).
const int16_t FISH_CARD_X[] = { 6, 112, 218 };
const int16_t FISH_CARD_Y = 137, FISH_CARD_W = 96;

const unsigned long TEMPERATURE_REFRESH = 60000;
const unsigned long CLOCK_REFRESH = 1500;
unsigned long lastTemperaturePrint;
unsigned long lastClockUpdate;

//************************************************************************************************************************
void setup(void) {
  Serial.begin(115200);
  tft.init();
  SPI.begin();
  radio.begin();
  network.begin(RF24_CHANNEL, BASE_NODE);
  radio.setPALevel(RF24_PA_MAX);
  LittleFS.begin();

  uint16_t calData[5] = { 484, 3256, 413, 3253, 7 };
  tft.setTouch(calData);
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextSize(1);
  tft.setTextColor(COLOR_TEXT);

  drawBmp("/startup.bmp", 0, 0);
  tft.setFreeFont(FF21);
  bootMessage("Base for Home Automation");
  tft.setFreeFont(FF17);

  connectWifi();
  checkAvailabilities();
  delay(100);
  showScreen(SCREEN_MAIN, "/homemenu2.bmp", nullptr);
  if (connectedToWifi) {
    updateDateTime();
  }
}
//************************************************************************************************************************
void loop(void) {
  if (screen == SCREEN_TEMPERATURES && millis() - lastTemperaturePrint > TEMPERATURE_REFRESH) {
    printTemperatures();
  }
  if (millis() - lastNtpUpdate > NTP_REFRESH) {
    updateDateTime();
  }
  server.handleClient();
  MDNS.update();

  network.update();
  while (network.available()) {
    contactorStationInformation message;
    RF24NetworkHeader header;
    network.read(header, &message, sizeof(message));
    handleNodeMessage(header.from_node, message);
  }

  uint16_t x = 0, y = 0;
  bool pressed = tft.getTouch(&x, &y);
  // The touch controller and the radio share the SPI bus; restarting SPI keeps the radio working.
  SPI.end();
  delay(100);
  SPI.begin();
  if (pressed) {
    handleTouch(x, y);
  }

  checkHeartBeats();
  updateHeaderClock();
}

//==== Wi-Fi, web server, NTP ============================================================================================

// Prints one line of boot progress on the startup screen.
int16_t bootTextY = 26;
void bootMessage(const String &message) {
  tft.setCursor(12, bootTextY);
  tft.print(message);
  bootTextY += 18;
}
//************************************************************************************************************************
void connectWifi() {
  for (const WifiNetwork &network : WIFI_NETWORKS) {
    wifiMulti.addAP(network.ssid, network.password);
  }

  bootMessage("Connecting ");
  Serial.print(F("Connecting ..."));
  unsigned long start = millis();
  while (wifiMulti.run() != WL_CONNECTED) {
    if (millis() - start > 10000) {
      bootMessage("Wi-Fi not available");
      Serial.println(F("\nWi-Fi not available"));
      return;
    }
    delay(250);
    Serial.print('.');
    tft.print('.');
  }
  connectedToWifi = true;

  bootMessage("Connected to " + WiFi.SSID());
  bootMessage("IP address: " + WiFi.localIP().toString());
  Serial.printf("\nConnected to %s, IP %s\n", WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());

  if (!MDNS.begin("homeautomation")) {
    bootMessage("Error setting up mDNS");
  }
  server.on("/", handleRoot);
  server.on("/LED", HTTP_POST, handleLED);
  server.onNotFound([]() {
    if (!handleFileRead(server.uri())) {
      server.send(404, "text/plain", "404: Not Found");
    }
  });
  server.begin();
  Serial.println(F("HTTP server started"));
}
//************************************************************************************************************************
void updateDateTime() {
  timeClient.update();
  time_t now = timeClient.getEpochTime();
  snprintf(dateText, sizeof(dateText), "DATE:%02d/%02d/%04d", day(now), month(now), year(now));
  Serial.print(dateText); Serial.print(' '); Serial.println(timeClient.getFormattedTime());
  lastNtpUpdate = millis();
}
//************************************************************************************************************************
void handleRoot() {
  server.send(200, "text/html", "<form action=\"/LED\" method=\"POST\"><input type=\"submit\" value=\"Toggle LED\"></form>");
}
//************************************************************************************************************************
// POST /LED toggles the fish tank pump.
void handleLED() {
  bool turnOn = (FishTank.isON == 0);
  sendInstruction(nodes[FISH], turnOn ? 1 : 0, 0);
  server.sendHeader("Location", "/");
  server.send(303);
  Serial.print(F("Fish pump requested: ")); Serial.println(turnOn ? F("on") : F("off"));
}
//************************************************************************************************************************
bool handleFileRead(String path) {
  Serial.print(F("handleFileRead: ")); Serial.println(path);
  if (path.endsWith("/")) path += "index.html";
  if (!LittleFS.exists(path)) {
    Serial.println(F("\tFile Not Found"));
    return false;
  }
  fs::File file = LittleFS.open(path, "r");
  server.streamFile(file, getContentType(path));
  file.close();
  return true;
}
//************************************************************************************************************************
String getContentType(const String &filename) {
  static const char *const types[][2] = {
    { ".htm",  "text/html" },
    { ".html", "text/html" },
    { ".css",  "text/css" },
    { ".js",   "application/javascript" },
    { ".png",  "image/png" },
    { ".gif",  "image/gif" },
    { ".jpg",  "image/jpeg" },
    { ".ico",  "image/x-icon" },
    { ".xml",  "text/xml" },
    { ".pdf",  "application/x-pdf" },
    { ".zip",  "application/x-zip" },
    { ".gz",   "application/x-gzip" },
  };
  for (const auto &type : types) {
    if (filename.endsWith(type[0])) return type[1];
  }
  return "text/plain";
}

//==== RF24 nodes ========================================================================================================

bool sendInstruction(const Node &node, unsigned long instruction1, unsigned long instruction2) {
  instructions message = { instruction1, instruction2 };
  RF24NetworkHeader header(node.address);
  bool ok = network.write(header, &message, sizeof(message));
  Serial.print(ok ? F("Sent data to ") : F("Failed to send to ")); Serial.println(node.name);
  return ok;
}
//************************************************************************************************************************
Node *findNode(uint16_t address) {
  for (Node &node : nodes) {
    if (node.address == address) return &node;
  }
  return nullptr;
}
//************************************************************************************************************************
void handleNodeMessage(uint16_t from, const contactorStationInformation &message) {
  Node *node = findNode(from);
  if (!node) {
    Serial.print(F("Message from unknown node ")); Serial.println(from, OCT);
    return;
  }
  node->info = message;
  node->info.isOnline = true;
  node->info.lastHeartBeat = millis();

  Serial.print(F("Received from ")); Serial.println(node->name);
  Serial.print(F("  isON: ")); Serial.println(message.isON);
  Serial.print(F("  Temperature: ")); Serial.println(message.temperature);
  Serial.print(F("  Humidity: ")); Serial.println(message.humidity);
  Serial.print(F("  Motion: ")); Serial.println(message.motion);
  Serial.print(F("  Timer Left: ")); Serial.println(message.timerLeft);

  refreshNodeOnScreen(*node);
}
//************************************************************************************************************************
// Redraws whatever the active screen shows about this node.
void refreshNodeOnScreen(const Node &node) {
  if (screen == SCREEN_TEMPERATURES) {
    printTemperatures();
  }
  else if (screen == SCREEN_FISH_TANK && &node == &nodes[FISH]) {
    printFishTankInfo();
  }
  else if (screen == SCREEN_LIGHTS) {
    for (uint8_t i = 0; i < 3; i++) {
      if (&nodes[lightButtons[i].node] == &node) drawLightButton((Quadrant)i);
    }
  }
}
//************************************************************************************************************************
// Asks every node for a status update and marks the ones that don't answer (and have gone quiet) offline.
void checkAvailabilities() {
  for (Node &node : nodes) {
    if (sendInstruction(node, 4, 0)) {
      node.info.isOnline = true;
      node.info.lastHeartBeat = millis();
    }
    else if (millis() - node.info.lastHeartBeat > HEARTBEAT_TIMEOUT) {
      node.info.isOnline = false;
    }
    Serial.print(node.name); Serial.print(F(" is: ")); Serial.println(node.info.isOnline ? F("online") : F("offline"));
  }
}
//************************************************************************************************************************
void checkHeartBeats() {
  for (Node &node : nodes) {
    if (node.info.isOnline && millis() - node.info.lastHeartBeat > HEARTBEAT_TIMEOUT) {
      node.info.isOnline = false;
      Serial.print(node.name); Serial.println(F(" went offline"));
      refreshNodeOnScreen(node);
    }
  }
}

//==== Screens ===========================================================================================================

void setHeaderFont() {
  tft.setTextSize(1);
  tft.setFreeFont(FF17);
  tft.setTextColor(COLOR_TEXT);
}
//************************************************************************************************************************
// Clears the header bar right of the wifi icon and leaves the cursor ready to print in it.
void clearHeader() {
  tft.fillRect(42, 0, 278, 28, COLOR_HEADER);
  setHeaderFont();
  tft.setCursor(48, 19);
}
//************************************************************************************************************************
void printHeader(const String &title) {
  clearHeader();
  tft.print(title);
}
//************************************************************************************************************************
void printHeaderClock() {
  printHeader(String(dateText) + "  " + timeClient.getFormattedTime());
}
//************************************************************************************************************************
void showScreen(Screen newScreen, const char *background, const char *title) {
  screen = newScreen;
  drawBmp(background, 0, 0);
  drawBmp(connectedToWifi ? "/wifi.bmp" : "/wifi_off.bmp", 0, 0);
  clearHeader();
  if (title) tft.print(title);
}
//************************************************************************************************************************
void showMainScreen() {
  showScreen(SCREEN_MAIN, "/homemenu2.bmp", "MAIN MENU");
}
//************************************************************************************************************************
void updateHeaderClock() {
  if (millis() - lastClockUpdate > CLOCK_REFRESH) {
    lastClockUpdate = millis();
    if (screen == SCREEN_FISH_TANK) {
      printHeaderClock();
    }
  }
}
//************************************************************************************************************************
void drawCenteredText(const String &text, int16_t cx, int16_t cy, const GFXfont *font, uint16_t color) {
  tft.setFreeFont(font);
  tft.setTextColor(color);
  tft.setTextDatum(MC_DATUM);
  tft.drawString(text, cx, cy);
  tft.setTextDatum(TL_DATUM);
}
//************************************************************************************************************************
// Big whole-degree temperature with a small °F, centred on cx,cy; "--" when the node is offline.
void drawTemperature(const contactorStationInformation &info, int16_t cx, int16_t cy) {
  if (!info.isOnline) {
    drawCenteredText("--", cx, cy, FF23, COLOR_DIM);
    return;
  }
  String value(lround(info.temperature));
  tft.setFreeFont(FF23);
  int16_t width = tft.textWidth(value);
  int16_t left = cx - (width + 16) / 2;
  tft.setTextColor(COLOR_TEXT);
  tft.setTextDatum(ML_DATUM);
  tft.drawString(value, left, cy);
  tft.drawCircle(left + width + 6, cy - 11, 2, COLOR_MUTED);   // the fonts have no ° glyph
  tft.setFreeFont(FF17);
  tft.setTextColor(COLOR_MUTED);
  tft.drawString("F", left + width + 10, cy - 7);
  tft.setTextDatum(TL_DATUM);
}
//************************************************************************************************************************
void printTemperatures() {
  static const NodeId shown[] = { DULCE, FISH, ASHLEY };   // upper left, upper right, lower left
  for (uint8_t i = 0; i < 3; i++) {
    const Rect &tile = roomTiles[i];
    tft.fillRect(tile.x + 8, tile.y + 42, tile.w - 16, 48, COLOR_CARD);
    drawTemperature(nodes[shown[i]].info, tile.x + tile.w / 2, tile.y + 68);
  }
  setHeaderFont();
  lastTemperaturePrint = millis();
}
//************************************************************************************************************************
// Power button (state: lit = on) at the right of the tile, state text at the bottom left.
void drawLightButton(Quadrant quadrant) {
  const Rect &tile = roomTiles[quadrant];
  const contactorStationInformation &info = nodes[lightButtons[quadrant].node].info;
  const char *image = !info.isOnline ? "/offline.bmp" : info.isON ? "/onbutton.bmp" : "/offbutton.bmp";
  drawBmp(image, tile.x + tile.w - 64, tile.y + 33);

  tft.fillRect(tile.x + 8, tile.y + 62, 76, 26, COLOR_CARD);
  tft.setFreeFont(FF21);
  tft.setTextColor(!info.isOnline ? COLOR_DIM : info.isON ? COLOR_AMBER : COLOR_MUTED);
  tft.setCursor(tile.x + 12, tile.y + 80);
  tft.print(!info.isOnline ? "Offline" : info.isON ? "On" : "Off");
  setHeaderFont();
}
//************************************************************************************************************************
int16_t fishCardCenter(uint8_t card) {
  return FISH_CARD_X[card] + FISH_CARD_W / 2;
}
//************************************************************************************************************************
void printFishTankInfo() {
  for (int16_t x : FISH_CARD_X) {
    tft.fillRect(x + 4, FISH_CARD_Y + 28, FISH_CARD_W - 8, 62, COLOR_CARD);
  }
  const int16_t cy = FISH_CARD_Y + 64;

  drawTemperature(FishTank, fishCardCenter(0), cy);
  if (!FishTank.isOnline) {
    drawCenteredText("Offline", fishCardCenter(1), cy, FF21, COLOR_DIM);
    drawCenteredText("--", fishCardCenter(2), cy, FF22, COLOR_DIM);
  }
  else {
    switch (FishTank.isON) {
      case 0: drawCenteredText("Off",     fishCardCenter(1), cy, FF21, COLOR_RED);    break;
      case 1: drawCenteredText("Running", fishCardCenter(1), cy, FF21, COLOR_GREEN);  break;
      case 2: drawCenteredText("Feeding", fishCardCenter(1), cy, FF21, COLOR_PURPLE); break;
    }
    drawCenteredText(String(FishTank.timerLeft / 1000) + " s", fishCardCenter(2), cy, FF22, COLOR_TEXT);
  }
  setHeaderFont();
}

//==== Touch handling ====================================================================================================

MenuItem touchedMenuItem(uint16_t x, uint16_t y) {
  if (y < 29) return NO_MENU_ITEM;
  uint8_t column = x < 108 ? 0 : x < 213 ? 1 : 2;
  uint8_t row = y < 134 ? 0 : 1;
  return (MenuItem)(row * 3 + column);
}
//************************************************************************************************************************
Quadrant touchedQuadrant(uint16_t x, uint16_t y) {
  if (y < 29) return NO_QUADRANT;
  return (Quadrant)((y < 134 ? 0 : 2) + (x < 160 ? 0 : 1));
}
//************************************************************************************************************************
void handleTouch(uint16_t x, uint16_t y) {
  Serial.printf("Pressed %u,%u\n", x, y);
  switch (screen) {
    case SCREEN_MAIN:         handleMainScreenTouch(touchedMenuItem(x, y)); break;
    case SCREEN_LIGHTS:       handleLightsScreenTouch(touchedQuadrant(x, y)); break;
    case SCREEN_TEMPERATURES: handleTemperaturesScreenTouch(touchedQuadrant(x, y)); break;
    case SCREEN_FISH_TANK:    handleFishTankScreenTouch(x, y); break;
  }
}
//************************************************************************************************************************
void handleMainScreenTouch(MenuItem item) {
  switch (item) {
    case MENU_CLIMATE:
      showScreen(SCREEN_TEMPERATURES, "/temperatures.bmp", "TEMPERATURES");
      printTemperatures();
      break;
    case MENU_FISH_TANK:
      showScreen(SCREEN_FISH_TANK, "/FishMenu.bmp", nullptr);
      printHeaderClock();
      printFishTankInfo();
      sendInstruction(nodes[FISH], 4, 1);
      break;
    case MENU_LIGHTS:
      checkAvailabilities();
      showScreen(SCREEN_LIGHTS, "/lightsmenu.bmp", "LIGHTS");
      for (uint8_t i = 0; i < 3; i++) {
        drawLightButton((Quadrant)i);
      }
      break;
    case MENU_GARDEN:     printHeader("GARDEN - COMING SOON"); break;
    case MENU_GARAGE:     printHeader("GARAGE - COMING SOON"); break;
    case MENU_ADD_MODULE: printHeader("NEW MODULE - COMING SOON"); break;
    default: break;
  }
}
//************************************************************************************************************************
void handleLightsScreenTouch(Quadrant quadrant) {
  if (quadrant == LOWER_RIGHT) {
    showMainScreen();
    return;
  }
  if (quadrant == NO_QUADRANT) return;

  const LightButton &button = lightButtons[quadrant];
  contactorStationInformation &info = nodes[button.node].info;
  if (sendInstruction(nodes[button.node], info.isON ? 0 : 1, 0)) {
    info.isON = !info.isON;
    printHeader(String(button.label) + (info.isON ? ": ON" : ": OFF"));
  }
  else {
    info.isOnline = false;
    printHeader(String(button.label) + ": OFFLINE");
  }
  drawLightButton(quadrant);
}
//************************************************************************************************************************
void handleTemperaturesScreenTouch(Quadrant quadrant) {
  if (quadrant == LOWER_RIGHT) {
    showMainScreen();
  }
}
//************************************************************************************************************************
// Top row: Home tile (x < 103) and Feed fish tile.
void handleFishTankScreenTouch(uint16_t x, uint16_t y) {
  if (y < 29 || y >= 134) return;
  if (x < 103) {
    showMainScreen();
  }
  else {
    sendInstruction(nodes[FISH], 2, 0);   // feed: pump off, auto-restart after 10 min
  }
}
