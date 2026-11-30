// Web interface: log in and control the nodes from a browser (http://homeautomation.local/).
// The page itself is static (data/web/ in LittleFS, served from /web/); everything live goes through a small JSON API
// that needs a session cookie from POST /api/login. Credentials are WEB_USERNAME / WEB_PASSWORD in secrets.h.
//
//   POST /api/login    username, password  -> sets the session cookie
//   POST /api/logout
//   GET  /api/status   base + nodes as JSON
//   POST /api/command  node=<index in nodes[]>, action=on|off|feed|refresh
//
// Plain HTTP: meant for the home network only. Don't forward a router port to it; use a VPN to reach it from outside.

#ifndef WEB_PASSWORD
#error "Add #define WEB_USERNAME \"...\" and #define WEB_PASSWORD \"...\" to secrets.h (see secrets.example.h)"
#endif
#ifndef WEB_USERNAME
#define WEB_USERNAME "admin"
#endif

const uint8_t MAX_SESSIONS = 4;                                   // browsers logged in at once; the oldest is dropped
const unsigned long SESSION_LIFETIME = 7UL * 24 * 60 * 60 * 1000; // 7 days (sessions also end on reboot)
const uint8_t LOGIN_MAX_FAILURES = 5;
const unsigned long LOGIN_LOCKOUT = 60000;                        // after 5 wrong passwords, refuse logins for 1 min

struct WebSession {
  char token[33];        // 128 random bits as hex; empty = free slot
  unsigned long created;
};
WebSession sessions[MAX_SESSIONS];
uint8_t loginFailures;
unsigned long loginLockedAt;

//************************************************************************************************************************
void setupWebServer() {
  server.collectHeaders("Cookie", "X-Requested-With");
  server.on("/api/login", HTTP_POST, handleLogin);
  server.on("/api/logout", HTTP_POST, handleLogout);
  server.on("/api/status", HTTP_GET, handleStatus);
  server.on("/api/command", HTTP_POST, handleCommand);
  server.onNotFound(handleWebFile);
  server.begin();
  Serial.println(F("HTTP server started"));
}

//==== Sessions ==========================================================================================================

// Compares without stopping at the first difference, so response time doesn't leak how much of a secret matched.
bool secureEquals(const String &given, const char *secret) {
  size_t length = strlen(secret);
  uint8_t diff = given.length() != length;
  for (size_t i = 0; i < length; i++) {
    diff |= (uint8_t)(i < given.length() ? given[i] : 0) ^ (uint8_t)secret[i];
  }
  return diff == 0;
}
//************************************************************************************************************************
bool sessionActive(uint8_t index) {
  return sessions[index].token[0] && millis() - sessions[index].created < SESSION_LIFETIME;
}
//************************************************************************************************************************
// Index in sessions[] of the session named by the request's cookie, or -1. (Functions in this file take and return
// plain types: the Arduino build puts their prototypes above the WebSession definition.)
int8_t findSession() {
  const String cookies = server.header("Cookie");
  int start = 0;
  while ((start = cookies.indexOf("session=", start)) >= 0) {
    if (start == 0 || cookies[start - 1] == ' ' || cookies[start - 1] == ';') break;
    start++;
  }
  if (start < 0) return -1;
  const String token = cookies.substring(start + 8, start + 8 + 32);
  if (token.length() != 32) return -1;
  for (uint8_t i = 0; i < MAX_SESSIONS; i++) {
    if (sessionActive(i) && secureEquals(token, sessions[i].token)) return i;
  }
  return -1;
}
//************************************************************************************************************************
void sendJson(int code, const String &json) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", json);
}
//************************************************************************************************************************
void sendJsonError(int code, const char *message) {
  sendJson(code, String(F("{\"error\":\"")) + message + "\"}");
}
//************************************************************************************************************************
// Changing requests must come from the page's own fetch(): a cross-site form can't set this header, and the cookie is
// SameSite=Strict anyway.
bool fromOwnPage() {
  if (server.header("X-Requested-With") == "fetch") return true;
  sendJsonError(403, "Forbidden");
  return false;
}
//************************************************************************************************************************
bool loggedIn() {
  if (findSession() >= 0) return true;
  sendJsonError(401, "Not logged in");
  return false;
}
//************************************************************************************************************************
void handleLogin() {
  if (!fromOwnPage()) return;
  if (loginFailures >= LOGIN_MAX_FAILURES) {
    if (millis() - loginLockedAt < LOGIN_LOCKOUT) {
      sendJsonError(429, "Too many attempts. Try again in a minute.");
      return;
    }
    loginFailures = 0;
  }
  bool userOk = secureEquals(server.arg("username"), WEB_USERNAME);
  bool passwordOk = secureEquals(server.arg("password"), WEB_PASSWORD);
  if (!userOk || !passwordOk) {
    if (++loginFailures >= LOGIN_MAX_FAILURES) loginLockedAt = millis();
    Serial.print(F("Web login failed from ")); Serial.println(server.client().remoteIP());
    sendJsonError(401, "Wrong username or password");
    return;
  }
  loginFailures = 0;

  // A free or expired slot, otherwise the oldest session.
  WebSession *slot = &sessions[0];
  for (uint8_t i = 0; i < MAX_SESSIONS; i++) {
    if (!sessionActive(i)) { slot = &sessions[i]; break; }
    if (millis() - sessions[i].created > millis() - slot->created) slot = &sessions[i];
  }
  for (uint8_t i = 0; i < 16; i++) {
    snprintf(slot->token + i * 2, 3, "%02x", (uint8_t)ESP.random());   // hardware RNG
  }
  slot->created = millis();

  server.sendHeader("Set-Cookie", String(F("session=")) + slot->token + F("; Path=/; Max-Age=") +
                    String(SESSION_LIFETIME / 1000) + F("; HttpOnly; SameSite=Strict"));
  sendJson(200, F("{\"ok\":true}"));
  Serial.print(F("Web login from ")); Serial.println(server.client().remoteIP());
}
//************************************************************************************************************************
void handleLogout() {
  if (!fromOwnPage()) return;
  int8_t session = findSession();
  if (session >= 0) sessions[session].token[0] = '\0';
  server.sendHeader("Set-Cookie", F("session=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict"));
  sendJson(200, F("{\"ok\":true}"));
}

//==== API ===============================================================================================================

// Room label for light nodes (from the lights screen), nullptr for other nodes.
const char *lightLabel(NodeId id) {
  for (const LightButton &button : lightButtons) {
    if (button.node == id) return button.label;
  }
  return nullptr;
}
//************************************************************************************************************************
const char *nodeKind(NodeId id) {
  if (id == FISH) return "fish";
  if (lightLabel(id)) return "light";
  return "sensor";
}
//************************************************************************************************************************
void appendNumber(String &json, float value, uint8_t decimals) {
  if (isfinite(value)) json += String(value, decimals);
  else json += F("null");
}
//************************************************************************************************************************
void handleStatus() {
  if (!loggedIn()) return;
  String json;
  json.reserve(1600);
  json += F("{\"ssid\":\"");  json += WiFi.SSID();
  json += F("\",\"rssi\":");  json += WiFi.RSSI();
  json += F(",\"uptime\":");  json += millis() / 1000;
  json += F(",\"heap\":");    json += ESP.getFreeHeap();
  json += F(",\"time\":\"");  json += timeClient.getFormattedTime();
  json += F("\",\"nodes\":[");
  for (uint8_t i = 0; i < NODE_COUNT; i++) {
    const Node &node = nodes[i];
    const contactorStationInformation &info = node.info;
    const char *label = lightLabel((NodeId)i);
    if (i) json += ',';
    json += F("{\"id\":");          json += i;
    json += F(",\"name\":\"");      json += node.name;
    json += F("\",\"label\":\"");   json += label ? label : node.name;
    json += F("\",\"kind\":\"");    json += nodeKind((NodeId)i);
    json += F("\",\"online\":");    json += info.isOnline ? F("true") : F("false");
    json += F(",\"state\":");       json += info.isON;
    json += F(",\"temperature\":"); appendNumber(json, info.temperature, 1);
    json += F(",\"humidity\":");    appendNumber(json, info.humidity, 0);
    json += F(",\"pressure\":");
    if (i == WEATHER1) appendNumber(json, info.F1, 1);
    else json += F("null");
    json += F(",\"timerLeft\":");   json += info.timerLeft;
    json += F(",\"lastSeen\":");
    if (info.lastHeartBeat) json += (millis() - info.lastHeartBeat) / 1000;
    else json += F("null");
    json += '}';
  }
  json += F("]}");
  sendJson(200, json);
}
//************************************************************************************************************************
void handleCommand() {
  if (!fromOwnPage() || !loggedIn()) return;
  long id = server.arg("node").toInt();
  if (!server.hasArg("node") || id < 0 || id >= NODE_COUNT) {
    sendJsonError(400, "Unknown node");
    return;
  }
  const String action = server.arg("action");
  bool switchable = (id == FISH) || lightLabel((NodeId)id);
  unsigned long instruction;
  if (action == "on" && switchable)        instruction = 1;
  else if (action == "off" && switchable)  instruction = 0;
  else if (action == "feed" && id == FISH) instruction = 2;
  else if (action == "refresh")            instruction = 4;
  else {
    sendJsonError(400, "Unsupported action");
    return;
  }

  Serial.print(F("Web command: ")); Serial.print(nodes[id].name); Serial.print(' '); Serial.println(action);
  if (!commandNode(nodes[id], instruction)) {
    sendJsonError(504, "The node didn't answer");
    return;
  }
  sendJson(200, F("{\"ok\":true}"));
}

//==== Static files ======================================================================================================

String getContentType(const String &filename) {
  static const char *const types[][2] = {
    { ".html", "text/html" },
    { ".css",  "text/css" },
    { ".js",   "application/javascript" },
    { ".json", "application/json" },
    { ".webmanifest", "application/manifest+json" },
    { ".svg",  "image/svg+xml" },
    { ".png",  "image/png" },
    { ".ico",  "image/x-icon" },
  };
  for (const auto &type : types) {
    if (filename.endsWith(type[0])) return type[1];
  }
  return "text/plain";
}
//************************************************************************************************************************
// Serves files from /web/ in LittleFS (not the TFT bitmaps in the root). The page needs no login to load; it shows the
// login form until the API accepts its cookie.
void handleWebFile() {
  String path = server.uri();
  if (path.endsWith("/")) path += "index.html";
  path = "/web" + path;
  if (path.indexOf("..") >= 0 || !LittleFS.exists(path)) {
    server.send(404, "text/plain", "404: Not Found");
    return;
  }
  fs::File file = LittleFS.open(path, "r");
  server.sendHeader("Cache-Control", "no-cache");
  server.streamFile(file, getContentType(path));
  file.close();
}
