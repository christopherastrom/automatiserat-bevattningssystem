/*
  Smart bevattningssystem
  Examensarbete inom IoT och inbyggda system

  Systemet läser av jordfuktighet, temperatur, luftfuktighet
  och vattennivå. Pumpen styrs via relä och kan startas både
  automatiskt och manuellt via ett webbgränssnitt.

  Nuvarande version är byggd som en fungerande prototyp för 1 zon,
  med möjlighet att byggas ut till fler zoner senare.
*/

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DHT.h>

// WIFI för dashboard
const char* ssid = "iPhone";
const char* password = "Godzilla1027!";

// Pins på ESP
#define SOIL_PIN_1 35
#define SOIL_PIN_2 32
#define SOIL_PIN_3 33

#define DHT_PIN 4
#define FLOAT_PIN 27
#define RELAY_PUMP_PIN 26

// Sensor
#define DHTTYPE DHT11
DHT dht(DHT_PIN, DHTTYPE);

// Relä 
const bool RELAY_ACTIVE_LOW = true;

// Inställningar
int dryThresholdPercent = 35;
unsigned long wateringDurationMs = 5000;
unsigned long minTimeBetweenWateringMs = 60000;
unsigned long failsafeIntervalMs = 86400000;

// Kalibrering jordfuktighet
int soilDryValue = 3200;
int soilWetValue = 1400;

// Variabler
WebServer server(80);

float temperature = 0;
float humidity = 0;

int soilRaw1 = 0;
int soilRaw2 = 0;
int soilRaw3 = 0;

int soilPercent1 = 0;
int soilPercent2 = 0;
int soilPercent3 = 0;

bool waterLow = false;
bool pumpRunning = false;

unsigned long pumpStartTime = 0;
unsigned long lastWateringTime = 0;
unsigned long lastSensorRead = 0;

String lastAction = "System startat";

// Funktioner
void setPump(bool state) {
  pumpRunning = state;

  if (RELAY_ACTIVE_LOW) {
    digitalWrite(RELAY_PUMP_PIN, state ? LOW : HIGH);
  } else {
    digitalWrite(RELAY_PUMP_PIN, state ? HIGH : LOW);
  }

  if (state) {
    pumpStartTime = millis();
    lastAction = "Pump startad";
  } else {
    lastWateringTime = millis();
    lastAction = "Pump stoppad";
  }
}

int soilToPercent(int raw) {
  int percent = map(raw, soilDryValue, soilWetValue, 0, 100);
  percent = constrain(percent, 0, 100);
  return percent;
}

void readSensors() {
  soilRaw1 = analogRead(SOIL_PIN_1);
  soilRaw2 = analogRead(SOIL_PIN_2);
  soilRaw3 = analogRead(SOIL_PIN_3);

  soilPercent1 = soilToPercent(soilRaw1);
  soilPercent2 = soilToPercent(soilRaw2);
  soilPercent3 = soilToPercent(soilRaw3);

  float t = dht.readTemperature();
  float h = dht.readHumidity();

  if (!isnan(t)) temperature = t;
  if (!isnan(h)) humidity = h;

  // Omvänd flottär för vattenmätning
  // I vatten = OK
  // Ur vatten = LÅG NIVÅ
  waterLow = digitalRead(FLOAT_PIN) == LOW;

  Serial.println("----- SENSORER -----");

  Serial.print("Jord 1 råvärde: ");
  Serial.println(soilRaw1);
  Serial.print("Jord 1 fuktighet: ");
  Serial.print(soilPercent1);
  Serial.println(" %");

  Serial.print("Jord 2 råvärde: ");
  Serial.println(soilRaw2);
  Serial.print("Jord 2 fuktighet: ");
  Serial.print(soilPercent2);
  Serial.println(" %");

  Serial.print("Jord 3 råvärde: ");
  Serial.println(soilRaw3);
  Serial.print("Jord 3 fuktighet: ");
  Serial.print(soilPercent3);
  Serial.println(" %");

  Serial.print("Temperatur: ");
  Serial.print(temperature);
  Serial.println(" C");

  Serial.print("Luftfuktighet: ");
  Serial.print(humidity);
  Serial.println(" %");

  Serial.print("Vattennivå låg: ");
  Serial.println(waterLow ? "JA" : "NEJ");

  Serial.print("Pump: ");
  Serial.println(pumpRunning ? "PÅ" : "AV");
}

void startWatering(String reason) {
  if (pumpRunning) return;

  if (waterLow) {
    lastAction = "Pump blockerad - låg vattennivå";
    return;
  }

  setPump(true);
  lastAction = reason;
}

void handleAutomation() {
  unsigned long now = millis();

  if (pumpRunning && now - pumpStartTime >= wateringDurationMs) {
    setPump(false);
  }

  if (pumpRunning) return;
  if (waterLow) return;

  // Endast sensor 1 styr pumpen
  bool tooDry = soilPercent1 < dryThresholdPercent;
  bool timeOk = now - lastWateringTime > minTimeBetweenWateringMs;
  bool failsafe = now - lastWateringTime > failsafeIntervalMs;

  if (tooDry && timeOk) {
    startWatering("Automatisk bevattning via jordfuktighetssensor 1");
  }

  if (failsafe) {
    startWatering("Failsafe-bevattning");
  }
}

// Dashboard
String htmlPage() {
  String pumpStatus = pumpRunning ? "PÅ" : "AV";
  String waterStatus = waterLow ? "LÅG NIVÅ" : "OK";
  String autoStatus = soilPercent1 < dryThresholdPercent ?
                      "Sensor 1 är torr - automatisk bevattning kan aktiveras" :
                      "Sensor 1 är tillräckligt fuktig";

  String html = "";

  html += "<!DOCTYPE html><html><head>";
  html += "<meta charset='UTF-8'>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1.0'>";
  html += "<meta http-equiv='refresh' content='3'>";
  html += "<title>IoT Bevattningssystem</title>";

  html += "<style>";
  html += "body{font-family:Arial;background:#f2f4f7;margin:0;padding:20px;}";
  html += ".card{background:white;padding:20px;margin:12px 0;border-radius:12px;box-shadow:0 2px 8px #ccc;}";
  html += "h1{color:#1b5e20;}";
  html += ".value{font-size:28px;font-weight:bold;}";
  html += ".ok{color:green;}";
  html += ".warn{color:red;font-weight:bold;}";
  html += ".pump{color:#1565c0;}";
  html += ".alert{background:#ffebee;border-left:8px solid red;color:#b71c1c;padding:15px;margin-bottom:20px;border-radius:10px;font-size:20px;font-weight:bold;}";
  html += "button{font-size:20px;padding:14px 22px;border:0;border-radius:10px;background:#2e7d32;color:white;}";
  html += ".stop{background:#c62828;}";
  html += "</style></head><body>";

  html += "<h1>Automatiserat bevattningssystem - 1 zon</h1>";

  if (waterLow) {
    html += "<div class='alert'>";
    html += "⚠️ VARNING: Låg vattennivå! Pump blockeras.";
    html += "</div>";
  }

  html += "<div class='card'>";
  html += "<h2>Jordfuktighet</h2>";

  html += "<h3>Sensor 1 - styr pumpen</h3>";
  html += "<div class='value'>" + String(soilPercent1) + " %</div>";
  html += "<p>ADC råvärde: " + String(soilRaw1) + "</p>";
  html += "<p>" + autoStatus + "</p>";

  html += "<h3>Sensor 2 - extra mätpunkt</h3>";
  html += "<div class='value'>" + String(soilPercent2) + " %</div>";
  html += "<p>ADC råvärde: " + String(soilRaw2) + "</p>";

  html += "<h3>Sensor 3 - extra mätpunkt</h3>";
  html += "<div class='value'>" + String(soilPercent3) + " %</div>";
  html += "<p>ADC råvärde: " + String(soilRaw3) + "</p>";

  html += "</div>";

  html += "<div class='card'>";
  html += "<h2>Temperatur och luftfuktighet</h2>";
  html += "<p>Temperatur: <b>" + String(temperature, 1) + " °C</b></p>";
  html += "<p>Luftfuktighet: <b>" + String(humidity, 1) + " %</b></p>";
  html += "</div>";

  html += "<div class='card'>";
  html += "<h2>Vattennivå</h2>";
  html += "<div class='value " + String(waterLow ? "warn" : "ok") + "'>";
  html += waterStatus;
  html += "</div>";

  if (waterLow) {
    html += "<p class='warn'>Pump spärrad tills vattennivån återställs.</p>";
  } else {
    html += "<p class='ok'>Tillräcklig vattennivå upptäckt.</p>";
  }

  html += "</div>";

  html += "<div class='card'>";
  html += "<h2>Pumpstatus</h2>";
  html += "<div class='value pump'>" + pumpStatus + "</div>";
  html += "<p>Senaste händelse: " + lastAction + "</p>";

  html += "<p><a href='/water'><button>Starta bevattning</button></a></p>";
  html += "<p><a href='/stop'><button class='stop'>Stoppa pump</button></a></p>";

  html += "</div>";

  html += "<div class='card'>";
  html += "<h2>Demo-info</h2>";
  html += "<p>IoT-baserat automatiserat bevattningssystem.</p>";
  html += "<p>Sensor 1 styr automatisk bevattning.</p>";
  html += "<p>Sensor 2 och 3 visas som extra mätpunkter i samma zon.</p>";
  html += "<p>Flottörsensor skyddar pump mot torrkörning.</p>";
  html += "<p>Systemet kan byggas ut till flera zoner.</p>";
  html += "</div>";

  html += "</body></html>";

  return html;
}

void handleRoot() {
  server.send(200, "text/html", htmlPage());
}

void handleWater() {
  startWatering("Manuell bevattning via webbgränssnitt");
  server.sendHeader("Location", "/");
  server.send(303);
}

void handleStop() {
  setPump(false);
  lastAction = "Pump stoppad manuellt";
  server.sendHeader("Location", "/");
  server.send(303);
}

// Setup
void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PUMP_PIN, OUTPUT);
  pinMode(FLOAT_PIN, INPUT_PULLUP);

  if (RELAY_ACTIVE_LOW) {
    digitalWrite(RELAY_PUMP_PIN, HIGH);
  } else {
    digitalWrite(RELAY_PUMP_PIN, LOW);
  }

  dht.begin();

  Serial.println();
  Serial.println("Startar bevattningssystem...");

  WiFi.begin(ssid, password);

  Serial.print("Ansluter till WiFi");

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.print("Ansluten! IP-adress: ");
  Serial.println(WiFi.localIP());

  server.on("/", handleRoot);
  server.on("/water", handleWater);
  server.on("/stop", handleStop);

  server.begin();

  readSensors();

  lastWateringTime = millis();

  Serial.println("Webbserver startad.");
}

// Loop
void loop() {
  server.handleClient();

  unsigned long now = millis();

  if (now - lastSensorRead > 2000) {
    lastSensorRead = now;
    readSensors();
  }

  handleAutomation();
}