
#define BLYNK_TEMPLATE_ID   "TMPL3PQWajbPe"
#define BLYNK_TEMPLATE_NAME "Smart Plant Irritation system using NODEMCU"
#define BLYNK_AUTH_TOKEN    "bJvtAiyMKhHbAplrFU02qA-XGtE6hKKR"

#define BLYNK_PRINT Serial

#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>
#include <DHT.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <time.h>

// =================================================
// 1. WIFI CONFIGURATION
// =================================================

char ssid[] = "NODEMCU";
char pass[] = "00001111";

// =================================================
// 2. SENSOR PINS
// =================================================

#define SOIL_PIN A0
#define RAIN_PIN D0
#define DHT_PIN D2

#define TRIG_PIN D5
#define ECHO_PIN D6

#define DHTTYPE DHT11

DHT dht(DHT_PIN, DHTTYPE);

BlynkTimer timer;

// =================================================
// 3. RELAY CONFIGURATION
// =================================================

#define RELAY_PIN D1

// Assumes your relay module is active LOW
#define RELAY_ON LOW
#define RELAY_OFF HIGH

// =================================================
// 4. IRRIGATION THRESHOLDS
// =================================================

#define SOIL_THRESHOLD 60.0

#define TANK_THRESHOLD 40.0

// Tank calibration measurements
#define TANK_EMPTY_DISTANCE 8.0
#define TANK_FULL_DISTANCE 5.0

// =================================================
// 5. WEATHER CONFIGURATION
// =================================================

String apiKey = "2b6cad5c2f0b13dc7a782bf6ce5a99a0";

const char* weatherURL =
"https://api.openweathermap.org/data/2.5/forecast?lat=17.9927&lon=79.5403&appid=";

const float RAIN_THRESHOLD = 60.0;

// Weather status
bool forecastDataValid = false;
bool forecastRainExpected = true;

// =================================================
// 6. GLOBAL SENSOR VARIABLES
// =================================================

int lastSoilPercent = 0;
int lastRainValue = 0;

float lastTankDistance = -1;
float lastTankLevel = 0;

bool tankReadingValid = false;

// Pump state
bool pumpRunning = false;

// =================================================
// 7. PUMP CONTROL FUNCTION
// =================================================

void controlPump() {

  bool soilNeedsWater =
    (lastSoilPercent <= SOIL_THRESHOLD);

  bool physicalRain =
    (lastRainValue == 1);

  bool tankHasEnoughWater =
    tankReadingValid &&
    (lastTankLevel > TANK_THRESHOLD);

  bool weatherSafe =
    forecastDataValid &&
    !forecastRainExpected;

  bool irrigationAllowed =
    soilNeedsWater &&
    !physicalRain &&
    tankHasEnoughWater &&
    weatherSafe;

  if (irrigationAllowed) {

    digitalWrite(RELAY_PIN, RELAY_ON);

    pumpRunning = true;

  } else {

    digitalWrite(RELAY_PIN, RELAY_OFF);

    pumpRunning = false;
  }

  // BLYNK PUMP STATUS

  Blynk.virtualWrite(V0, pumpRunning ? 1 : 0);

  // SERIAL STATUS

  Serial.println("\n------ PUMP CONTROL ------");

  Serial.print("Soil Needs Water: ");
  Serial.println(soilNeedsWater ? "YES" : "NO");

  Serial.print("Physical Rain: ");
  Serial.println(physicalRain ? "YES" : "NO");

  Serial.print("Tank Level: ");
  Serial.print(lastTankLevel);
  Serial.println("%");

  Serial.print("Forecast Valid: ");
  Serial.println(forecastDataValid ? "YES" : "NO");

  Serial.print("Forecast Rain: ");
  Serial.println(forecastRainExpected ? "YES" : "NO");

  Serial.print("Pump Status: ");
  Serial.println(pumpRunning ? "ON" : "OFF");

  Serial.println("-------------------------");
}

// =================================================
// 8. SENSOR READING FUNCTION
// =================================================

void readSensors() {

  // -------- SOIL MOISTURE --------

  int soilRaw = analogRead(SOIL_PIN);

  int soilPercent =
    map(soilRaw, 1023, 550, 0, 100);

  soilPercent = constrain(soilPercent, 0, 100);

  lastSoilPercent = soilPercent;

  // -------- PHYSICAL RAIN --------

  lastRainValue =
    (digitalRead(RAIN_PIN) == LOW) ? 1 : 0;

  // -------- DHT11 --------

  float temperature = dht.readTemperature();

  float humidity = dht.readHumidity();

  // -------- ULTRASONIC --------

  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG_PIN, LOW);

  long duration = pulseIn(ECHO_PIN, HIGH, 30000);

  if (duration > 0) {

    float distance =
      duration * 0.0343 / 2.0;

    lastTankDistance = distance;

    // Accept plausible sensor readings.
    // Values beyond the calibrated empty distance
    // are treated as an empty tank.

    if (distance >= 2.0 && distance <= 30.0) {

      tankReadingValid = true;

      float level =
        ((TANK_EMPTY_DISTANCE - distance) /
        (TANK_EMPTY_DISTANCE - TANK_FULL_DISTANCE))
        * 100.0;

      lastTankLevel = constrain(level, 0.0, 100.0);

    } else {

      tankReadingValid = false;
      lastTankLevel = 0;
    }

  } else {

    lastTankDistance = -1;
    tankReadingValid = false;
    lastTankLevel = 0;
  }

  // -------- SERIAL MONITOR --------

  Serial.println("\n====== SENSOR READINGS ======");

  Serial.print("Soil Raw: ");
  Serial.println(soilRaw);

  Serial.print("Soil Moisture: ");
  Serial.print(soilPercent);
  Serial.println("%");

  Serial.print("Physical Rain: ");
  Serial.println(lastRainValue);

  if (!isnan(temperature) && !isnan(humidity)) {

    Serial.print("Temperature: ");
    Serial.println(temperature);

    Serial.print("Humidity: ");
    Serial.println(humidity);

    Blynk.virtualWrite(V4, temperature);
    Blynk.virtualWrite(V7, humidity);

  } else {

    Serial.println("DHT11 reading error");
  }

  if (tankReadingValid) {

    Serial.print("Tank Distance: ");
    Serial.print(lastTankDistance);
    Serial.println(" cm");

    Serial.print("Tank Water Level: ");
    Serial.print(lastTankLevel);
    Serial.println("%");

  } else {

    Serial.println("Tank sensor invalid");
  }

  Serial.println("=============================");

  // -------- BLYNK UPDATES --------

  Blynk.virtualWrite(V5, soilPercent);

   Blynk.virtualWrite(V8,
    tankReadingValid ? lastTankLevel : 0);

  Blynk.virtualWrite(V9, lastRainValue);

  // -------- AUTOMATIC PUMP CONTROL --------

  controlPump();
}

// =================================================
// 9. WEATHER FORECAST FUNCTION
// =================================================

void fetchWeatherForecast() {

  if (WiFi.status() != WL_CONNECTED) {

    Serial.println("WiFi disconnected");

    forecastDataValid = false;

    controlPump();

    return;
  }

  // Check time synchronization

  time_t currentTime = time(nullptr);

  if (currentTime < 1700000000) {

    Serial.println("NTP time not synchronized");

    forecastDataValid = false;

    controlPump();

    return;
  }

  WiFiClientSecure secureClient;

  // Prototype setting: certificate verification disabled
  secureClient.setInsecure();

  HTTPClient https;

  String url =
    String(weatherURL) + apiKey +
    "&units=metric&cnt=8";

  Serial.println("\nFetching weather forecast...");

  if (!https.begin(secureClient, url)) {

    Serial.println("HTTPS connection failed");

    forecastDataValid = false;

    controlPump();

    return;
  }

  int httpCode = https.GET();

  if (httpCode == HTTP_CODE_OK) {

    String payload = https.getString();

    DynamicJsonDocument doc(20000);

    DeserializationError error =
      deserializeJson(doc, payload);

    if (error) {

      Serial.print("JSON Error: ");
      Serial.println(error.c_str());

      forecastDataValid = false;

      controlPump();

      https.end();
      return;
    }

    float maxProbability = 0;

    float totalRainfall = 0;

    int entriesChecked = 0;

    JsonArray forecastList = doc["list"];

    for (JsonObject item : forecastList) {

      // Ignore expired forecast slots

      time_t forecastTime = item["dt"] | 0;

      if (forecastTime <= currentTime) {
        continue;
      }

      float probability =
        item["pop"] | 0.0;

      float probabilityPercent =
        probability * 100.0;

      float rainfall =
        item["rain"]["3h"] | 0.0;

      if (probabilityPercent > maxProbability) {

        maxProbability = probabilityPercent;
      }

      totalRainfall += rainfall;

      entriesChecked++;

      Serial.print("Forecast Time: ");

      Serial.println(
        item["dt_txt"].as<String>()
      );

      Serial.print("Rain Probability: ");

      Serial.print(probabilityPercent);

      Serial.println("%");

      Serial.print("Expected Rainfall: ");

      Serial.print(rainfall);

      Serial.println(" mm");
    }

    if (entriesChecked == 0) {

      Serial.println("No future forecast entries");

      forecastDataValid = false;

      controlPump();

      https.end();
      return;
    }

    // Forecast decision

    forecastRainExpected =
      (maxProbability >= RAIN_THRESHOLD) ||
      (totalRainfall > 0);

    forecastDataValid = true;

    Serial.println("\n====== WEATHER SUMMARY ======");

    Serial.print("Future Entries: ");
    Serial.println(entriesChecked);

    Serial.print("Maximum Rain Probability: ");

    Serial.print(maxProbability);

    Serial.println("%");

    Serial.print("Total Expected Rainfall: ");

    Serial.print(totalRainfall);

    Serial.println(" mm");

    Serial.print("Rain Expected: ");

    Serial.println(
      forecastRainExpected ? "YES" : "NO"
    );

    Serial.println("=============================");

    // BLYNK WEATHER UPDATES

    Blynk.virtualWrite(V10, maxProbability);

    Blynk.virtualWrite(V11, totalRainfall);

    Blynk.virtualWrite(
      V12,
      forecastRainExpected ? 1 : 0
    );

  } else {

    Serial.print("HTTP Error: ");
    Serial.println(httpCode);

    forecastDataValid = false;
  }

  https.end();

  // Reevaluate pump immediately after forecast update

  controlPump();
}

// =================================================
// 10. WEATHER RETRY
// =================================================

void retryWeatherIfNeeded() {

  if (!forecastDataValid) {

    Serial.println("Retrying weather forecast...");

    fetchWeatherForecast();
  }
}

// =================================================
// 11. SETUP
// =================================================

void setup() {

  Serial.begin(115200);

  // Ensure relay OFF at startup

  digitalWrite(RELAY_PIN, RELAY_OFF);

  pinMode(RELAY_PIN, OUTPUT);

  pinMode(RAIN_PIN, INPUT);

  pinMode(TRIG_PIN, OUTPUT);

  pinMode(ECHO_PIN, INPUT);

  dht.begin();

  Serial.println("\nSMART PLANT IRRIGATION SYSTEM");

  Serial.println("Initializing...");

  // BLYNK CONNECTION

  Blynk.begin(
    BLYNK_AUTH_TOKEN,
    ssid,
    pass
  );

  // NTP TIME CONFIGURATION

  configTime(
    0,
    0,
    "pool.ntp.org",
    "time.nist.gov"
  );

  Serial.println("Synchronizing time...");

  unsigned long startWait = millis();

  while (
    time(nullptr) < 1700000000 &&
    millis() - startWait < 10000
  ) {

    Blynk.run();

    delay(250);
  }

  // INITIAL SENSOR READING

  readSensors();

  // WEATHER FETCH

  fetchWeatherForecast();

  // SENSOR UPDATE EVERY 2 SECONDS

  timer.setInterval(2000L, readSensors);

  // WEATHER UPDATE EVERY 30 MINUTES

  timer.setInterval(1800000L, fetchWeatherForecast);

  // RETRY FAILED WEATHER FETCH EVERY 1 MINUTE

  timer.setInterval(60000L, retryWeatherIfNeeded);

  Serial.println("\nSYSTEM INITIALIZED");
}

// =================================================
// 12. MAIN LOOP
// =================================================

void loop() {

  Blynk.run();

  timer.run();
}
