/*
 ╔══════════════════════════════════════════════════════════════════════╗
 ║         MECHGUARD v3 — ESP8266 NodeMCU                               ║
 ║         3 Sensors: DHT22 + SW-420 + IR Sensor                       ║
 ║         Dashboard: machine_dashboard_mechguard_v5.html ke saath      ║
 ║         100% Integrated — Koi field mismatch nahi                    ║
 ╠══════════════════════════════════════════════════════════════════════╣
 ║  SENSOR 1: DHT22      Temperature + Humidity  → GPIO0  (D3)        ║
 ║  SENSOR 2: SW-420     Vibration (digital)     → GPIO14 (D5)        ║
 ║  SENSOR 3: IR Sensor  Punch Counter           → GPIO12 (D6)        ║
 ╠══════════════════════════════════════════════════════════════════════╣
 ║  DASHBOARD JSON FIELD MAPPING (exact match):                        ║
 ║                                                                      ║
 ║   ESP bhejta hai:      Dashboard padhta hai:   Matlab:              ║
 ║   "temperature"    →   d.temperature           °C                   ║
 ║   "humidity"       →   d.humidity              %                    ║
 ║   "punchCount"     →   d.punchCount            SW-420 total count   ║
 ║   "vibRate"        →   d.vibRate               SW-420 triggers/sec  ║
 ║   "vibActive"      →   d.vibActive             SW-420 pin HIGH/LOW  ║
 ║   "irPunchCount"   →   d.irPunchCount          IR total punch count ║
 ║   "irPunchRate"    →   d.irPunchRate           IR punches/sec       ║
 ║   "irDetected"     →   d.irDetected            beam blocked = true  ║
 ║   "health"         →   d.health                machine health %     ║
 ║   "efficiency"     →   d.efficiency            efficiency %         ║
 ║   "status"         →   d.status                OPERATIONAL etc.     ║
 ║   "uptime"         →   d.uptime                seconds since boot   ║
 ╠══════════════════════════════════════════════════════════════════════╣
 ║  HOW IR PUNCH COUNTING WORKS:                                       ║
 ║    Object/fist IR beam mein ghusta hai → OUT pin LOW hota hai       ║
 ║    ISR FALLING edge pe trigger hota hai → irPunchCount++            ║
 ║    Debounce: 150ms (noise/bounce ignore karta hai)                  ║
 ╠══════════════════════════════════════════════════════════════════════╣
 ║  LIBRARIES — Arduino IDE > Tools > Manage Libraries:                ║
 ║    1. DHT sensor library      by Adafruit                           ║
 ║    2. Adafruit Unified Sensor by Adafruit                           ║
 ║    3. ArduinoJson             by Benoit Blanchon  (version 6.x)    ║
 ║    (ESP8266WiFi + ESP8266WebServer + WiFiClientSecure = built-in)   ║
 ╠══════════════════════════════════════════════════════════════════════╣
 ║  WHATABOT WhatsApp ALERTS:                                          ║
 ║    Temperature  > 50°C  → WhatsApp alert                           ║
 ║    Vibration Count > 90 → WhatsApp alert                           ║
 ║    IR Punch Count > 90  → WhatsApp alert                           ║
 ║    Cooldown: 5 minutes (baar baar spam nahi)                        ║
 ╠══════════════════════════════════════════════════════════════════════╣
 ║  ARDUINO IDE BOARD SETTINGS (Tools menu):                           ║
 ║    Board        : NodeMCU 1.0 (ESP-12E Module)                     ║
 ║    Upload Speed : 115200                                             ║
 ║    CPU Frequency: 80 MHz                                             ║
 ║    Flash Size   : 4MB (FS:2MB OTA:~1019KB)                         ║
 ╠══════════════════════════════════════════════════════════════════════╣
 ║  API ENDPOINTS (dashboard inhe use karta hai):                      ║
 ║    GET /data       → Full JSON sensor data (har 2.5s fetch hota)   ║
 ║    GET /reset-ir   → IR punch count zero karo                      ║
 ║    GET /reset-vib  → SW-420 vib count zero karo                    ║
 ║    GET /health     → Online check ("MECHGUARD ESP8266 v3 ONLINE")  ║
 ║    GET /           → Info page (browser mein IP daalo to dekhega)  ║
 ╚══════════════════════════════════════════════════════════════════════╝

 WIRING DIAGRAM:
 ┌───────────┬────────────┬────────────────────────────────────────┐
 │ DHT22     │ VCC        │ 3.3V                                   │
 │           │ GND        │ GND                                    │
 │           │ DATA       │ D3 = GPIO0  + 10kΩ pullup to 3.3V     │
 ├───────────┼────────────┼────────────────────────────────────────┤
 │ SW-420    │ VCC        │ 3.3V                                   │
 │ Vibration │ GND        │ GND                                    │
 │           │ DO         │ D5 = GPIO14                            │
 ├───────────┼────────────┼────────────────────────────────────────┤
 │ IR Sensor │ VCC        │ 3.3V                                   │
 │ (Punch)   │ GND        │ GND                                    │
 │           │ OUT        │ D6 = GPIO12                            │
 └───────────┴────────────┴────────────────────────────────────────┘

 IR Sensor behavior:
   IDLE  (koi cheez nahi) → OUT = HIGH
   PUNCH (cheez beam mein) → OUT = LOW  ← FALLING edge = 1 punch counted
*/

// ════════════════════════════════════════════════════
//  LIBRARIES
// ════════════════════════════════════════════════════
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <DHT.h>

// ════════════════════════════════════════════════════
//  ⚙️  APNI SETTINGS YAHAN DAALO
// ════════════════════════════════════════════════════
const char* ssid     = "Galaxy A13 3C43";   // ← apna WiFi SSID
const char* password = "123456789";          // ← apna WiFi password

// WhatsApp Alert (Whatabot)
#define WHATABOT_API_KEY  "abc832dks-cpa2-4di5-9c68"
#define WHATABOT_PHONE    "917028801110"     // 91 = India code + number
#define WHATABOT_HOST     "whatabot.io"

// ════════════════════════════════════════════════════
//  PIN DEFINITIONS
// ════════════════════════════════════════════════════
#define DHT_PIN       0    // D3 = GPIO0  → DHT22 data line
#define DHT_TYPE      DHT22

#define VIBRATION_PIN 14   // D5 = GPIO14 → SW-420 DO pin
#define IR_PIN        12   // D6 = GPIO12 → IR Sensor OUT pin
#define LED_PIN       2    // D4 = GPIO2  → Built-in LED (active LOW)

// ════════════════════════════════════════════════════
//  TIMING CONSTANTS
// ════════════════════════════════════════════════════
#define SENSOR_INTERVAL_MS  2000    // DHT read interval (2 sec)
#define VIB_WINDOW_MS       5000    // Rate calculation window (5 sec)
#define VIB_DEBOUNCE_MS     80      // SW-420 debounce
#define IR_DEBOUNCE_MS      150     // IR sensor debounce
#define ALERT_COOLDOWN_MS   300000UL // WhatsApp cooldown (5 min)

// ════════════════════════════════════════════════════
//  OBJECTS
// ════════════════════════════════════════════════════
DHT              dht(DHT_PIN, DHT_TYPE);
ESP8266WebServer server(80);

// ════════════════════════════════════════════════════
//  GLOBAL SENSOR VARIABLES
// ════════════════════════════════════════════════════
float  temperature   = 0.0;
float  humidity      = 0.0;
float  machineHealth = 100.0;
float  efficiency    = 100.0;
String machineStatus = "OPERATIONAL";

// ── SW-420 Vibration ──────────────────────────────
volatile long          vibCountISR   = 0;    // ISR mein increment hota hai
volatile unsigned long lastVibTime   = 0;    // debounce ke liye
long                   vibCount      = 0;    // main loop safe copy
                                             // JSON mein "punchCount" ke naam se jaata hai
float         vibRate          = 0.0;        // triggers/sec (rolling window)
long          vibAtWindowStart = 0;
unsigned long vibWindowStart   = 0;

// ── IR Sensor Punch Counter ───────────────────────
volatile long          irPunchCountISR = 0;  // ISR mein increment hota hai
volatile unsigned long lastIRTime      = 0;  // debounce ke liye
long                   irPunchCount    = 0;  // main loop safe copy
bool                   irDetected      = false; // beam blocked right now?

float         irPunchRate     = 0.0;         // punches/sec (rolling window)
long          irAtWindowStart = 0;
unsigned long irWindowStart   = 0;

// ── Timers ────────────────────────────────────────
unsigned long lastSensorRead = 0;

// ── WhatsApp Alert State ──────────────────────────
unsigned long lastTempAlertTime = 0;
unsigned long lastVibAlertTime  = 0;
unsigned long lastIRAlertTime   = 0;
bool tempAlertActive = false;
bool vibAlertActive  = false;
bool irAlertActive   = false;

// ════════════════════════════════════════════════════
//  INTERRUPT SERVICE ROUTINES
// ════════════════════════════════════════════════════

// SW-420: RISING edge pe vibration count karo
void IRAM_ATTR vibISR() {
  unsigned long now = millis();
  if (now - lastVibTime > VIB_DEBOUNCE_MS) {
    vibCountISR++;
    lastVibTime = now;
  }
}

// IR Sensor: FALLING edge pe punch count karo (beam tod = LOW = punch)
void IRAM_ATTR irISR() {
  unsigned long now = millis();
  if (now - lastIRTime > IR_DEBOUNCE_MS) {
    irPunchCountISR++;
    lastIRTime = now;
  }
}

// ════════════════════════════════════════════════════
//  CORS HEADERS — Dashboard cross-origin fetch ke liye
// ════════════════════════════════════════════════════
void addCORSHeaders() {
  server.sendHeader("Access-Control-Allow-Origin",  "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
  server.sendHeader("Cache-Control",                "no-cache");
}

// ════════════════════════════════════════════════════
//  ROUTE: GET /data
//  Dashboard har 2.5 second mein yahan se JSON fetch karta hai
//  IMPORTANT: Field names dashboard se 100% match karte hain
// ════════════════════════════════════════════════════
void handleData() {
  addCORSHeaders();

  // ISR counts safely sync karo (interrupt disable karke padho)
  noInterrupts();
  vibCount     = vibCountISR;
  irPunchCount = irPunchCountISR;
  interrupts();

  // Current pin states
  bool vibActive = (digitalRead(VIBRATION_PIN) == HIGH);  // SW-420 active?
  irDetected     = (digitalRead(IR_PIN)        == LOW);   // IR beam blocked?

  // ── Machine Health Calculation ──────────────────
  machineHealth = 100.0;

  if      (temperature > 60)  machineHealth -= 30.0;  // Bahut hot = critical
  else if (temperature > 50)  machineHealth -= 15.0;  // Thoda hot = warning

  if      (vibRate > 5)       machineHealth -= 30.0;  // Bahut vibration
  else if (vibRate > 2)       machineHealth -= 15.0;  // Thoda vibration

  if (humidity > 80)          machineHealth -= 10.0;  // Zyada namee

  if      (irPunchRate > 3)   machineHealth -= 20.0;  // Bahut tez punching
  else if (irDetected)        machineHealth -= 10.0;  // Beam abhi blocked hai

  machineHealth = max(0.0f, min(100.0f, machineHealth));

  // ── Machine Status ───────────────────────────────
  if      (machineHealth >= 70) machineStatus = "OPERATIONAL";
  else if (machineHealth >= 40) machineStatus = "NEEDS ATTENTION";
  else                          machineStatus = "CRITICAL";

  // ── Efficiency Calculation ───────────────────────
  efficiency = 100.0;
  if (vibRate > 1)      efficiency -= min(20.0f, vibRate * 3.0f);
  if (temperature > 45) efficiency -= min(15.0f, (temperature - 45.0f) * 1.5f);
  efficiency = max(0.0f, min(100.0f, efficiency));

  // ── Build JSON — Dashboard ke exact field names ──
  // ⚠️  IN FIELD NAMES KO CHANGE MAT KARNA — DASHBOARD SE MATCH HAIN
  StaticJsonDocument<512> doc;

  doc["temperature"]  = round(temperature    * 10)  / 10.0;  // °C
  doc["humidity"]     = round(humidity       * 10)  / 10.0;  // %
  doc["punchCount"]   = vibCount;                             // SW-420 total triggers  → d.punchCount
  doc["vibRate"]      = round(vibRate        * 100) / 100.0; // SW-420 triggers/sec    → d.vibRate
  doc["vibActive"]    = vibActive;                            // SW-420 pin state       → d.vibActive
  doc["irPunchCount"] = irPunchCount;                         // IR total punches       → d.irPunchCount ← MAIN
  doc["irPunchRate"]  = round(irPunchRate    * 100) / 100.0; // IR punches/sec         → d.irPunchRate
  doc["irDetected"]   = irDetected;                           // IR beam blocked?       → d.irDetected
  doc["health"]       = round(machineHealth  * 10)  / 10.0;  // 0-100 %
  doc["efficiency"]   = round(efficiency     * 10)  / 10.0;  // 0-100 %
  doc["status"]       = machineStatus;                        // OPERATIONAL / NEEDS ATTENTION / CRITICAL
  doc["uptime"]       = millis() / 1000;                      // seconds since boot

  String json;
  serializeJson(doc, json);
  server.send(200, "application/json", json);

  // LED blink = data serve ho gaya
  digitalWrite(LED_PIN, LOW);
  delay(10);
  digitalWrite(LED_PIN, HIGH);
}

// ════════════════════════════════════════════════════
//  ROUTE: GET /reset-vib
//  SW-420 vibration count reset karo
//  Dashboard mein "↺ VIB RESET" button se call hota hai
// ════════════════════════════════════════════════════
void handleResetVib() {
  addCORSHeaders();

  noInterrupts();
  vibCountISR = 0;
  interrupts();

  vibCount         = 0;    // Safe copy bhi zero
  vibAtWindowStart = 0;    // Rate window baseline reset
  vibRate          = 0.0;  // Display rate turant zero

  server.send(200, "application/json", "{\"reset\":true,\"punchCount\":0}");
  Serial.println("🔄 SW-420 Vibration count RESET → 0");
}

// ════════════════════════════════════════════════════
//  ROUTE: GET /reset-ir
//  IR punch count reset karo
//  Dashboard mein "↺ IR RESET" button se call hota hai
// ════════════════════════════════════════════════════
void handleResetIR() {
  addCORSHeaders();

  noInterrupts();
  irPunchCountISR = 0;
  interrupts();

  irPunchCount    = 0;     // Safe copy bhi zero
  irAtWindowStart = 0;     // Rate window baseline reset
  irPunchRate     = 0.0;   // Display rate turant zero

  server.send(200, "application/json", "{\"irReset\":true,\"irPunchCount\":0}");
  Serial.println("🔄 IR Punch count RESET → 0");
}

// ════════════════════════════════════════════════════
//  ROUTE: GET /health
//  Dashboard connection check ke liye
// ════════════════════════════════════════════════════
void handleHealth() {
  addCORSHeaders();
  server.send(200, "text/plain", "MECHGUARD ESP8266 v3 ONLINE");
}

// ════════════════════════════════════════════════════
//  ROUTE: GET /
//  Browser mein IP daal ke yeh page dekhoge
// ════════════════════════════════════════════════════
void handleRoot() {
  addCORSHeaders();
  String ip = WiFi.localIP().toString();

  String html = "<!DOCTYPE html><html><body style='font-family:monospace;"
                "background:#060c14;color:#00d4ff;padding:30px;line-height:1.7'>";
  html += "<h2 style='color:#f5820a'>⚙️ MECHGUARD ESP8266 v3</h2>";
  html += "<p>📌 IP Address: <b style='color:#ffb84d'>" + ip + "</b></p>";
  html += "<hr style='border-color:#1a2e45;margin:16px 0'>";
  html += "<p><b style='color:#e0eaf8'>Sensors Active:</b></p><ul>";
  html += "<li>🌡️ DHT22 — Temperature &amp; Humidity (GPIO0/D3)</li>";
  html += "<li>📳 SW-420 — Vibration Sensor (GPIO14/D5)</li>";
  html += "<li>👁 IR Sensor — Punch Counter (GPIO12/D6)</li></ul>";
  html += "<hr style='border-color:#1a2e45;margin:16px 0'>";
  html += "<p><b style='color:#e0eaf8'>API Endpoints:</b></p><ul>";
  html += "<li><a href='/data'      style='color:#ffb84d'>/data</a>      — Full JSON sensor data</li>";
  html += "<li><a href='/reset-ir'  style='color:#f03e3e'>/reset-ir</a>  — IR punch count reset</li>";
  html += "<li><a href='/reset-vib' style='color:#f03e3e'>/reset-vib</a> — Vib count reset</li>";
  html += "<li><a href='/health'    style='color:#22d87a'>/health</a>    — Online check</li></ul>";
  html += "<hr style='border-color:#1a2e45;margin:16px 0'>";
  html += "<p style='color:#22d87a'>✅ Dashboard mein yeh IP daalo:</p>";
  html += "<p style='font-size:1.4rem;color:#ffffff;letter-spacing:2px'><b>" + ip + "</b></p>";
  html += "</body></html>";

  server.send(200, "text/html", html);
}

// ════════════════════════════════════════════════════
//  WHATABOT — WhatsApp pe alert bhejo
// ════════════════════════════════════════════════════
void sendWhatsAppAlert(String message) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("⚠️  WhatsApp skip — WiFi not connected");
    return;
  }

  WiFiClientSecure client;
  client.setInsecure();  // ESP8266 pe SSL cert verify skip karna padta hai

  Serial.println("📲 WhatsApp alert bhej raha hoon...");

  if (!client.connect(WHATABOT_HOST, 443)) {
    Serial.println("❌ Whatabot server se connect nahi hua");
    return;
  }

  // Message URL encode karo
  message.replace(" ",  "%20");
  message.replace("\n", "%0A");
  message.replace("!", "%21");
  message.replace("°", "%C2%B0");

  String path = "/api/sendMessage?apikey=";
  path += WHATABOT_API_KEY;
  path += "&phone=";
  path += WHATABOT_PHONE;
  path += "&message=";
  path += message;

  client.print("GET " + path + " HTTP/1.1\r\n");
  client.print("Host: " + String(WHATABOT_HOST) + "\r\n");
  client.print("Connection: close\r\n\r\n");

  unsigned long timeout = millis();
  while (client.available() == 0) {
    if (millis() - timeout > 5000) {
      Serial.println("❌ Whatabot timeout");
      client.stop();
      return;
    }
    yield();
  }

  String response = "";
  while (client.available()) {
    response += (char)client.read();
  }
  client.stop();

  if (response.indexOf("200 OK") > 0 || response.indexOf("sent") > 0) {
    Serial.println("✅ WhatsApp message bhej diya!");
  } else {
    Serial.println("⚠️  Whatabot response: " + response.substring(0, 120));
  }
}

// ════════════════════════════════════════════════════
//  SETUP
// ════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println();
  Serial.println("╔══════════════════════════════════════════╗");
  Serial.println("║   MECHGUARD ESP8266 v3 STARTING          ║");
  Serial.println("║   DHT22 + SW-420 + IR Punch Counter      ║");
  Serial.println("║   Dashboard: mechguard_v5_FIXED.html     ║");
  Serial.println("╚══════════════════════════════════════════╝");
  Serial.println();

  // ── LED setup ───────────────────────────────────
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, HIGH);  // OFF (active LOW hai)

  // ── DHT22 ───────────────────────────────────────
  dht.begin();
  Serial.println("✅ DHT22      — GPIO0  (D3) — Temperature + Humidity");

  // ── SW-420 Vibration — RISING edge interrupt ─────
  pinMode(VIBRATION_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(VIBRATION_PIN), vibISR, RISING);
  vibWindowStart   = millis();
  vibAtWindowStart = 0;
  Serial.println("✅ SW-420     — GPIO14 (D5) — Vibration RISING edge");

  // ── IR Sensor — FALLING edge interrupt ──────────
  // IDLE=HIGH, beam tota hai to LOW → FALLING = 1 punch
  pinMode(IR_PIN, INPUT);
  attachInterrupt(digitalPinToInterrupt(IR_PIN), irISR, FALLING);
  irWindowStart   = millis();
  irAtWindowStart = 0;
  Serial.println("✅ IR Sensor  — GPIO12 (D6) — Punch FALLING edge");

  // ── WiFi Connect ─────────────────────────────────
  Serial.println();
  Serial.print("📡 WiFi connecting to: ");
  Serial.println(ssid);
  Serial.println("   (Sirf 2.4GHz network kaam karta hai, 5GHz nahi!)");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  WiFi.hostname("MECHGUARD");

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    Serial.print(".");
    attempts++;
    yield();
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.println("✅ WiFi Connected!");
    Serial.print("📌 IP Address : ");
    Serial.println(WiFi.localIP());
    Serial.print("📶 Signal (RSSI): ");
    Serial.print(WiFi.RSSI());
    Serial.println(" dBm");
    Serial.println();
    Serial.println("══════════════════════════════════════════════");
    Serial.print("   Dashboard mein yeh IP daalo: ");
    Serial.println(WiFi.localIP());
    Serial.println("══════════════════════════════════════════════");
    Serial.println();

    // 3 baar blink = WiFi connected
    for (int i = 0; i < 3; i++) {
      digitalWrite(LED_PIN, LOW);  delay(200);
      digitalWrite(LED_PIN, HIGH); delay(200);
    }

  } else {
    Serial.println("❌ WiFi FAILED!");
    Serial.println("   Check karo:");
    Serial.println("   1. SSID sahi hai?");
    Serial.println("   2. Password sahi hai?");
    Serial.println("   3. 2.4GHz network hai? (5GHz nahi chalega)");
    Serial.println("   4. Router ke paas hai ESP?");

    // 10 baar fast blink = error
    for (int i = 0; i < 10; i++) {
      digitalWrite(LED_PIN, LOW);  delay(80);
      digitalWrite(LED_PIN, HIGH); delay(80);
    }
  }

  // ── HTTP Routes Register ──────────────────────────
  server.on("/",          handleRoot);
  server.on("/data",      handleData);      // ← dashboard yahan se fetch karta hai
  server.on("/reset-vib", handleResetVib);  // ← dashboard VIB RESET button
  server.on("/reset-ir",  handleResetIR);   // ← dashboard IR RESET button
  server.on("/health",    handleHealth);    // ← dashboard connection check

  // OPTIONS preflight handle karo (browser CORS ke liye)
  server.on("/data", HTTP_OPTIONS, []() {
    addCORSHeaders();
    server.send(204);
  });

  server.onNotFound([]() {
    addCORSHeaders();
    server.send(404, "text/plain", "Not found — Valid endpoints: /data /reset-ir /reset-vib /health");
  });

  server.begin();
  Serial.println("🌐 HTTP Server port 80 pe ready!");
  Serial.println();
  Serial.println("📊 Serial Monitor mein live readings:");
  Serial.println("   [SENSORS] Temp | Hum | VibRate | VibCount | IRCount | IRRate | Beam | Health | Status");
  Serial.println();
}

// ════════════════════════════════════════════════════
//  LOOP
// ════════════════════════════════════════════════════
void loop() {
  server.handleClient();  // HTTP requests handle karo

  unsigned long now = millis();

  // ── SW-420 Vibration rate window update (har 5 sec) ──
  if (now - vibWindowStart >= VIB_WINDOW_MS) {
    noInterrupts();
    long currentVib = vibCountISR;
    interrupts();

    long triggered   = currentVib - vibAtWindowStart;
    vibRate          = (float)triggered / (VIB_WINDOW_MS / 1000.0f);  // triggers/sec
    vibAtWindowStart = currentVib;
    vibWindowStart   = now;
  }

  // ── IR Punch rate window update (har 5 sec) ──────
  if (now - irWindowStart >= VIB_WINDOW_MS) {
    noInterrupts();
    long currentIR = irPunchCountISR;
    interrupts();

    long punched     = currentIR - irAtWindowStart;
    irPunchRate      = (float)punched / (VIB_WINDOW_MS / 1000.0f);   // punches/sec
    irAtWindowStart  = currentIR;
    irWindowStart    = now;
  }

  // ── Sensor reads (har 2 sec) ──────────────────────
  if (now - lastSensorRead >= SENSOR_INTERVAL_MS) {
    lastSensorRead = now;

    // DHT22 read
    float t = dht.readTemperature();
    float h = dht.readHumidity();

    if (!isnan(t)) {
      temperature = t;
    } else {
      Serial.println("⚠️  DHT22 read fail — GPIO0 wiring check karo, 10kΩ pullup lagao");
    }
    if (!isnan(h)) {
      humidity = h;
    }

    // Counts safely sync karo
    noInterrupts();
    vibCount     = vibCountISR;
    irPunchCount = irPunchCountISR;
    interrupts();

    // IR beam state
    irDetected = (digitalRead(IR_PIN) == LOW);

    // Serial Monitor log
    Serial.printf(
      "[SENSORS] Temp:%.1f°C | Hum:%.0f%% | "
      "VibRate:%.2f/s | VibCnt:%ld | "
      "IRCnt:%ld | IRRate:%.2f/s | Beam:%s | "
      "Health:%.0f%% | %s\n",
      temperature, humidity,
      vibRate, vibCount,
      irPunchCount, irPunchRate,
      irDetected ? "BLOCKED" : "CLEAR",
      machineHealth,
      machineStatus.c_str()
    );

    // ── WhatsApp Alert: Temperature > 50°C ──────────
    if (temperature > 50.0) {
      if (!tempAlertActive || (millis() - lastTempAlertTime > ALERT_COOLDOWN_MS)) {
        String msg = "MECHGUARD DANGER\n";
        msg += "TEMPERATURE BAHUT ZYADA HAI\n";
        msg += "Temp: " + String(temperature, 1) + " C (Limit: 50 C)\n";
        msg += "Abhi machine BAND karo\n";
        msg += "Thandi hone ke baad chalao";
        sendWhatsAppAlert(msg);
        lastTempAlertTime = millis();
        tempAlertActive   = true;
        Serial.println("🔥 TEMP ALERT WhatsApp bheja!");
      }
    } else if (temperature < 47.0) {
      tempAlertActive = false;  // Hysteresis — thanda hua to flag clear
    }

    // ── WhatsApp Alert: SW-420 Vib Count > 90 ───────
    if (vibCount > 90) {
      if (!vibAlertActive || (millis() - lastVibAlertTime > ALERT_COOLDOWN_MS)) {
        String msg = "MECHGUARD DANGER\n";
        msg += "VIBRATION BAHUT ZYADA HAI\n";
        msg += "Vibration Count: " + String(vibCount) + " (Limit: 90)\n";
        msg += "Machine ka kaam hone do\n";
        msg += "Khatam hone ke baad reset karo: /reset-vib";
        sendWhatsAppAlert(msg);
        lastVibAlertTime = millis();
        vibAlertActive   = true;
        Serial.println("⚠️  VIB ALERT WhatsApp bheja!");
      }
    } else if (vibCount < 85) {
      vibAlertActive = false;
    }

    // ── WhatsApp Alert: IR Punch Count > 90 ─────────
    if (irPunchCount > 90) {
      if (!irAlertActive || (millis() - lastIRAlertTime > ALERT_COOLDOWN_MS)) {
        String msg = "MECHGUARD ALERT\n";
        msg += "IR PUNCH COUNT ZYADA HAI\n";
        msg += "Punch Count: " + String(irPunchCount) + " (Limit: 90)\n";
        msg += "Machine ko thoda rest do\n";
        msg += "Reset karne ke liye dashboard mein IR RESET dabao";
        sendWhatsAppAlert(msg);
        lastIRAlertTime = millis();
        irAlertActive   = true;
        Serial.println("👊 IR ALERT WhatsApp bheja!");
      }
    } else if (irPunchCount < 85) {
      irAlertActive = false;
    }
  }

  yield();  // ESP8266 watchdog feed karo — HATAANA MAT!
}

/*
 ╔══════════════════════════════════════════════════════════════════════╗
 ║  /data ENDPOINT — EXAMPLE JSON OUTPUT                                ║
 ╠══════════════════════════════════════════════════════════════════════╣
 ║  {                                                                   ║
 ║    "temperature":  34.2,         °C (DHT22)                        ║
 ║    "humidity":     61.0,         % (DHT22)                         ║
 ║    "punchCount":   1482,         SW-420 total triggers              ║
 ║    "vibRate":       3.40,        SW-420 triggers/sec                ║
 ║    "vibActive":    false,        SW-420 pin HIGH right now?         ║
 ║    "irPunchCount":   47,         IR total punch count  ← MAIN      ║
 ║    "irPunchRate":   1.20,        IR punches/sec                     ║
 ║    "irDetected":   false,        IR beam blocked right now?         ║
 ║    "health":       82.0,         machine health %                   ║
 ║    "efficiency":   89.5,         efficiency %                       ║
 ║    "status":  "OPERATIONAL",     machine status string              ║
 ║    "uptime":       4821          seconds since boot                 ║
 ║  }                                                                   ║
 ╠══════════════════════════════════════════════════════════════════════╣
 ║  DASHBOARD KE SAATH FIELD MAPPING (v5 FIXED):                       ║
 ║    "punchCount"   → vibCnt  → KPI: "Vib Count"                     ║
 ║    "vibRate"      → vibR    → KPI: "Vib Rate" + Gauge              ║
 ║    "irPunchCount" → irCnt   → KPI: "IR Count" + Target Panel       ║
 ║    "irPunchRate"  → irR     → KPI: "IR Rate" + Gauge               ║
 ║    "irDetected"   → irBeam  → KPI: "IR Beam" indicator             ║
 ║    "health"       →         → Health ring gauge (sidebar)           ║
 ║    "efficiency"   →         → Efficiency gauge                      ║
 ║    "status"       →         → Header status pill                    ║
 ╚══════════════════════════════════════════════════════════════════════╝
*/
