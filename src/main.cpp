#include <Arduino.h>
#include <WiFi.h>
#include <time.h>

#define MQTT_MAX_PACKET_SIZE 512
#include <PubSubClient.h>
#include <DHT.h>

// =====================================================
// WIFI AND THINGSBOARD
// =====================================================

const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

const char* MQTT_SERVER = "mqtt.thingsboard.cloud";
const int MQTT_PORT = 1883;

// Enter your ThingsBoard device access token here
const char* ACCESS_TOKEN = "YOUR_THINGSBOARD_ACCESS_TOKEN";

WiFiClient espClient;
PubSubClient mqttClient(espClient);

// =====================================================
// NTP TIME CONFIGURATION - INDIA
// =====================================================

const long GMT_OFFSET_SEC = 19800;
const int DAYLIGHT_OFFSET_SEC = 0;

bool timeSynced = false;

unsigned long lastNTPAttempt = 0;
const unsigned long NTP_RETRY_INTERVAL = 30000;

// =====================================================
// BAY 1 PINS
// =====================================================

#define VOLTAGE1_PIN 34
#define CURRENT1_PIN 35

#define DHT1_PIN 15
#define DHT1_TYPE DHT22

#define RELAY1_PIN 26

#define BTN1_PLUGIN 32
#define BTN1_PLUGOUT 33

#define LED1_GREEN 18
#define LED1_YELLOW 19
#define LED1_RED 21

DHT dht1(DHT1_PIN, DHT1_TYPE);

// =====================================================
// BAY 2 PINS
// =====================================================

#define VOLTAGE2_PIN 36
#define CURRENT2_PIN 39

#define DHT2_PIN 4
#define DHT2_TYPE DHT22

#define RELAY2_PIN 27

#define BTN2_PLUGIN 14
#define BTN2_PLUGOUT 13

#define LED2_GREEN 22
#define LED2_YELLOW 23
#define LED2_RED 25

DHT dht2(DHT2_PIN, DHT2_TYPE);

// =====================================================
// CONFIGURATION
// =====================================================

const float MAX_STATION_LOAD_W = 5000.0;
const float OVERLOAD_CURRENT_A = 30.0;

const float PREDICTION_THRESHOLD = 0.50;

// Peak tariff: 6 PM to 10 PM (India time)
const int PEAK_START_HOUR = 18;
const int PEAK_END_HOUR = 22;

bool peakHour = false;

bool isPeakHour(int hour) {
    return (hour >= PEAK_START_HOUR &&
            hour < PEAK_END_HOUR);
}

// =====================================================
// SYSTEM VARIABLES
// =====================================================

bool bay1Connected = false;
bool bay2Connected = false;

float bay1EnergyWh = 0.0;
float bay2EnergyWh = 0.0;

unsigned long bay1LastTime = 0;
unsigned long bay2LastTime = 0;

unsigned long lastTelemetryTime = 0;
unsigned long lastMQTTAttempt = 0;

String loadDecision = "ALLOW";

String bay1Decision = "IDLE";
String bay2Decision = "IDLE";

String arrivalPrediction = "UNKNOWN";
String deferredBay = "NONE";

float predictedArrivalProb = 1.0;

int throttleLevel = 100;

// =====================================================
// EDGE AI - DECISION TREE
// =====================================================

String predictArrival(
    int hour,
    int dayOfWeek,
    float avgCurrent,
    int neighborOccupied
) {
    if (hour <= 16) {
        return "LOW";
    }

    if (neighborOccupied == 0) {
        if (dayOfWeek <= 4) {
            return "LOW";
        }
        else {
            return "HIGH";
        }
    }

    return "HIGH";
}

// =====================================================
// TEMPORARY NUMERIC PROBABILITY MAPPING
// =====================================================

float convertPredictionToProbability(String prediction) {

    if (prediction == "HIGH") {
        return 0.75;
    }

    if (prediction == "LOW") {
        return 0.25;
    }

    return 1.0;
}

// =====================================================
// NTP INITIALIZATION
// =====================================================

void initializeNTP() {

    configTime(
        GMT_OFFSET_SEC,
        DAYLIGHT_OFFSET_SEC,
        "pool.ntp.org",
        "time.google.com"
    );

    Serial.println("Synchronizing NTP time...");

    struct tm timeInfo;

    for (int i = 0; i < 10; i++) {

        if (getLocalTime(&timeInfo, 1000)) {

            timeSynced = true;

            Serial.println("NTP time synchronized!");

            Serial.print("Current time: ");

            Serial.println(
                &timeInfo,
                "%d-%m-%Y %H:%M:%S"
            );

            return;
        }
    }

    timeSynced = false;

    Serial.println("NTP synchronization failed!");
}

// =====================================================
// WIFI CONNECTION
// =====================================================

void connectWiFi() {

    Serial.println();
    Serial.println("Connecting to Wokwi WiFi...");

    WiFi.mode(WIFI_STA);

    WiFi.begin(
        WIFI_SSID,
        WIFI_PASSWORD,
        6
    );

    int attempts = 0;

    while (
        WiFi.status() != WL_CONNECTED &&
        attempts < 20
    ) {
        delay(500);
        Serial.print(".");
        attempts++;
    }

    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {

        Serial.println("WiFi connected!");

        Serial.print("IP Address: ");
        Serial.println(WiFi.localIP());
    }
    else {
        Serial.println("WiFi connection failed!");
    }
}

// =====================================================
// MQTT CONNECTION
// =====================================================

bool connectMQTT() {

    if (WiFi.status() != WL_CONNECTED) {
        return false;
    }

    mqttClient.setServer(
        MQTT_SERVER,
        MQTT_PORT
    );

    mqttClient.setBufferSize(1024);

    Serial.println("Connecting to ThingsBoard...");

    if (
        mqttClient.connect(
            "EV_Charging_Station",
            ACCESS_TOKEN,
            ""
        )
    ) {
        Serial.println("MQTT connected!");
        return true;
    }

    Serial.print("MQTT connection failed. State: ");
    Serial.println(mqttClient.state());

    return false;
}

// =====================================================
// BAY 1 LED CONTROL
// =====================================================

void setBay1LED(String decision) {

    if (decision == "ALLOW") {

        digitalWrite(LED1_GREEN, LOW);
        digitalWrite(LED1_YELLOW, HIGH);
        digitalWrite(LED1_RED, LOW);
    }
    else if (decision == "THROTTLE") {

        digitalWrite(LED1_GREEN, LOW);
        digitalWrite(LED1_YELLOW, LOW);
        digitalWrite(LED1_RED, HIGH);
    }
    else if (decision == "DEFER") {

        digitalWrite(LED1_GREEN, LOW);
        digitalWrite(LED1_YELLOW, HIGH);
        digitalWrite(LED1_RED, LOW);
    }
    else {

        digitalWrite(LED1_GREEN, HIGH);
        digitalWrite(LED1_YELLOW, LOW);
        digitalWrite(LED1_RED, LOW);
    }
}

// =====================================================
// BAY 2 LED CONTROL
// =====================================================

void setBay2LED(String decision) {

    if (decision == "ALLOW") {

        digitalWrite(LED2_GREEN, LOW);
        digitalWrite(LED2_YELLOW, HIGH);
        digitalWrite(LED2_RED, LOW);
    }
    else if (decision == "THROTTLE") {

        digitalWrite(LED2_GREEN, LOW);
        digitalWrite(LED2_YELLOW, LOW);
        digitalWrite(LED2_RED, HIGH);
    }
    else if (decision == "DEFER") {

        digitalWrite(LED2_GREEN, LOW);
        digitalWrite(LED2_YELLOW, HIGH);
        digitalWrite(LED2_RED, LOW);
    }
    else {

        digitalWrite(LED2_GREEN, HIGH);
        digitalWrite(LED2_YELLOW, LOW);
        digitalWrite(LED2_RED, LOW);
    }
}

// =====================================================
// APPLY RELAY DECISIONS
// HIGH = ON
// LOW = OFF
// =====================================================

void applyRelayDecisions() {

    digitalWrite(
        RELAY1_PIN,
        (
            bay1Connected &&
            bay1Decision == "ALLOW"
        ) ? HIGH : LOW
    );

    digitalWrite(
        RELAY2_PIN,
        (
            bay2Connected &&
            bay2Decision == "ALLOW"
        ) ? HIGH : LOW
    );

    setBay1LED(
        bay1Connected ? bay1Decision : "IDLE"
    );

    setBay2LED(
        bay2Connected ? bay2Decision : "IDLE"
    );
}

// =====================================================
// LOAD MANAGEMENT
// PRIORITY:
// 1. LOCAL OVERCURRENT
// 2. STATION OVERLOAD
// 3. DEFER
// 4. ALLOW
// =====================================================

void optimizeCharging(
    float current1,
    float current2,
    float totalPower
) {

    deferredBay = "NONE";

    bay1Decision = bay1Connected ? "ALLOW" : "IDLE";
    bay2Decision = bay2Connected ? "ALLOW" : "IDLE";

    // PRIORITY 1: LOCAL OVERCURRENT

    if (
        (bay1Connected && current1 > OVERLOAD_CURRENT_A) ||
        (bay2Connected && current2 > OVERLOAD_CURRENT_A)
    ) {

        loadDecision = "THROTTLE";
        throttleLevel = 50;

        if (bay1Connected) {
            bay1Decision = "THROTTLE";
        }

        if (bay2Connected) {
            bay2Decision = "THROTTLE";
        }

        Serial.println("LOCAL OVERCURRENT DETECTED");
    }

    // PRIORITY 2: STATION OVERLOAD

    else if (totalPower > MAX_STATION_LOAD_W) {

        loadDecision = "THROTTLE";
        throttleLevel = 50;

        if (bay1Connected) {
            bay1Decision = "THROTTLE";
        }

        if (bay2Connected) {
            bay2Decision = "THROTTLE";
        }

        Serial.println("STATION OVERLOAD DETECTED");
    }

    // PRIORITY 3: PEAK-HOUR DEFER

    else if (
        timeSynced &&
        peakHour &&
        predictedArrivalProb < PREDICTION_THRESHOLD &&
        (!bay1Connected || !bay2Connected)
    ) {

        loadDecision = "DEFER";
        throttleLevel = 0;

        if (!bay1Connected) {
            deferredBay = "BAY1";
        }
        else if (!bay2Connected) {
            deferredBay = "BAY2";
        }

        if (bay1Connected) {
            bay1Decision = "ALLOW";
        }

        if (bay2Connected) {
            bay2Decision = "ALLOW";
        }

        Serial.println("PEAK HOUR: DEFER DECISION");
    }

    // PRIORITY 4: NORMAL ALLOW

    else {

        loadDecision = "ALLOW";
        throttleLevel = 100;

        bay1Decision = bay1Connected ? "ALLOW" : "IDLE";
        bay2Decision = bay2Connected ? "ALLOW" : "IDLE";

        Serial.println("LOAD DECISION: ALLOW");
    }

    applyRelayDecisions();
}

// =====================================================
// SEND THINGSBOARD TELEMETRY
// =====================================================

void sendTelemetry(
    float voltage1,
    float current1,
    float power1,
    float temperature1,

    float voltage2,
    float current2,
    float power2,
    float temperature2,

    float totalPower
) {

    String payload = "{";

    payload += "\"bay1Status\":\"";
    payload += bay1Connected ? "CHARGING" : "FREE";
    payload += "\",";

    payload += "\"bay1Voltage\":";
    payload += String(voltage1, 2);
    payload += ",";

    payload += "\"bay1Current\":";
    payload += String(current1, 2);
    payload += ",";

    payload += "\"bay1Power\":";
    payload += String(power1, 2);
    payload += ",";

    payload += "\"bay1EnergyWh\":";
    payload += String(bay1EnergyWh, 2);
    payload += ",";

    payload += "\"bay1Temperature\":";
    payload += String(temperature1, 2);
    payload += ",";

    payload += "\"bay2Status\":\"";
    payload += bay2Connected ? "CHARGING" : "FREE";
    payload += "\",";

    payload += "\"bay2Voltage\":";
    payload += String(voltage2, 2);
    payload += ",";

    payload += "\"bay2Current\":";
    payload += String(current2, 2);
    payload += ",";

    payload += "\"bay2Power\":";
    payload += String(power2, 2);
    payload += ",";

    payload += "\"bay2EnergyWh\":";
    payload += String(bay2EnergyWh, 2);
    payload += ",";

    payload += "\"bay2Temperature\":";
    payload += String(temperature2, 2);
    payload += ",";

    payload += "\"totalStationPower\":";
    payload += String(totalPower, 2);
    payload += ",";

    payload += "\"loadDecision\":\"";
    payload += loadDecision;
    payload += "\",";

    payload += "\"bay1Decision\":\"";
    payload += bay1Decision;
    payload += "\",";

    payload += "\"bay2Decision\":\"";
    payload += bay2Decision;
    payload += "\",";

    payload += "\"throttleLevel\":";
    payload += String(throttleLevel);
    payload += ",";

    payload += "\"predictedArrivalProb\":";
    payload += String(predictedArrivalProb, 2);
    payload += ",";

    payload += "\"deferredBay\":\"";
    payload += deferredBay;
    payload += "\",";

    payload += "\"timeSynced\":";
    payload += timeSynced ? "true" : "false";
    payload += ",";

    payload += "\"peakHour\":";
    payload += peakHour ? "true" : "false";

    payload += "}";

    bool success = mqttClient.publish(
        "v1/devices/me/telemetry",
        payload.c_str()
    );

    if (success) {
        Serial.println("TELEMETRY SENT SUCCESSFULLY");
    }
    else {
        Serial.println("TELEMETRY SEND FAILED");
    }
}

// =====================================================
// SETUP
// =====================================================

void setup() {

    Serial.begin(115200);

    delay(1000);

    Serial.println();
    Serial.println("================================");
    Serial.println(" SMART EV CHARGING STATION");
    Serial.println(" TWO BAY EDGE AI SYSTEM");
    Serial.println("================================");

    // RELAYS

    pinMode(RELAY1_PIN, OUTPUT);
    pinMode(RELAY2_PIN, OUTPUT);

    digitalWrite(RELAY1_PIN, LOW);
    digitalWrite(RELAY2_PIN, LOW);

    // BUTTONS

    pinMode(BTN1_PLUGIN, INPUT_PULLDOWN);
    pinMode(BTN1_PLUGOUT, INPUT_PULLDOWN);

    pinMode(BTN2_PLUGIN, INPUT_PULLDOWN);
    pinMode(BTN2_PLUGOUT, INPUT_PULLDOWN);

    // LEDS

    pinMode(LED1_GREEN, OUTPUT);
    pinMode(LED1_YELLOW, OUTPUT);
    pinMode(LED1_RED, OUTPUT);

    pinMode(LED2_GREEN, OUTPUT);
    pinMode(LED2_YELLOW, OUTPUT);
    pinMode(LED2_RED, OUTPUT);

    setBay1LED("IDLE");
    setBay2LED("IDLE");

    // DHT SENSORS

    dht1.begin();
    dht2.begin();

    // WIFI

    connectWiFi();

    // NTP

    if (WiFi.status() == WL_CONNECTED) {

        initializeNTP();

        connectMQTT();
    }

    bay1LastTime = millis();
    bay2LastTime = millis();

    Serial.println("SYSTEM READY");
}

// =====================================================
// MAIN LOOP
// =====================================================

void loop() {

    // WIFI CHECK

    if (WiFi.status() != WL_CONNECTED) {

        connectWiFi();

        if (WiFi.status() == WL_CONNECTED) {
            initializeNTP();
        }

        delay(1000);
        return;
    }

    // MQTT CHECK

    if (!mqttClient.connected()) {

        if (millis() - lastMQTTAttempt >= 2000) {

            lastMQTTAttempt = millis();

            connectMQTT();
        }
    }

    mqttClient.loop();

    // NTP RETRY

    if (
        !timeSynced &&
        millis() - lastNTPAttempt >= NTP_RETRY_INTERVAL
    ) {

        lastNTPAttempt = millis();

        initializeNTP();
    }

    // BUTTON HANDLING

    static bool previousB1In = LOW;
    static bool previousB1Out = LOW;
    static bool previousB2In = LOW;
    static bool previousB2Out = LOW;

    bool b1In = digitalRead(BTN1_PLUGIN);
    bool b1Out = digitalRead(BTN1_PLUGOUT);

    bool b2In = digitalRead(BTN2_PLUGIN);
    bool b2Out = digitalRead(BTN2_PLUGOUT);

    if (b1In && !previousB1In) {

        bay1Connected = true;
        bay1LastTime = millis();

        Serial.println("BAY 1: EV PLUGGED IN");
    }

    if (b1Out && !previousB1Out) {

        bay1Connected = false;
        bay1EnergyWh = 0;

        bay1Decision = "IDLE";

        digitalWrite(RELAY1_PIN, LOW);

        Serial.println("BAY 1: EV PLUGGED OUT");
    }

    if (b2In && !previousB2In) {

        bay2Connected = true;
        bay2LastTime = millis();

        Serial.println("BAY 2: EV PLUGGED IN");
    }

    if (b2Out && !previousB2Out) {

        bay2Connected = false;
        bay2EnergyWh = 0;

        bay2Decision = "IDLE";

        digitalWrite(RELAY2_PIN, LOW);

        Serial.println("BAY 2: EV PLUGGED OUT");
    }

    previousB1In = b1In;
    previousB1Out = b1Out;

    previousB2In = b2In;
    previousB2Out = b2Out;

    // READ BAY 1 SENSORS

    int voltage1Raw = analogRead(VOLTAGE1_PIN);
    int current1Raw = analogRead(CURRENT1_PIN);

    float voltage1 =
        (voltage1Raw / 4095.0) * 250.0;

    float current1 =
        (current1Raw / 4095.0) * 32.0;

    float power1 =
        voltage1 * current1;

    float temperature1 =
        dht1.readTemperature();

    if (isnan(temperature1)) {
        temperature1 = 25.0;
    }

    // READ BAY 2 SENSORS

    int voltage2Raw = analogRead(VOLTAGE2_PIN);
    int current2Raw = analogRead(CURRENT2_PIN);

    float voltage2 =
        (voltage2Raw / 4095.0) * 250.0;

    float current2 =
        (current2Raw / 4095.0) * 32.0;

    float power2 =
        voltage2 * current2;

    float temperature2 =
        dht2.readTemperature();

    if (isnan(temperature2)) {
        temperature2 = 25.0;
    }

    // ENERGY CALCULATION

    unsigned long currentTime = millis();

    if (bay1Connected) {

        float elapsedHours =
            (currentTime - bay1LastTime) / 3600000.0;

        bay1EnergyWh += power1 * elapsedHours;
    }

    if (bay2Connected) {

        float elapsedHours =
            (currentTime - bay2LastTime) / 3600000.0;

        bay2EnergyWh += power2 * elapsedHours;
    }

    bay1LastTime = currentTime;
    bay2LastTime = currentTime;

    // TOTAL STATION POWER

    float totalPower = 0.0;

    if (bay1Connected) {
        totalPower += power1;
    }

    if (bay2Connected) {
        totalPower += power2;
    }

    // EDGE AI WITH REAL NTP TIME

    struct tm timeInfo;

    if (getLocalTime(&timeInfo, 100)) {

        timeSynced = true;

        int currentHour = timeInfo.tm_hour;

        // tm_wday:
        // Sunday = 0
        // Monday = 1 ... Saturday = 6

        int currentDay =
            (timeInfo.tm_wday == 0)
            ? 7
            : timeInfo.tm_wday;

        int neighborOccupied = 0;

        if (bay1Connected && bay2Connected) {
            neighborOccupied = 1;
        }

        float averageCurrent =
            (current1 + current2) / 2.0;

        arrivalPrediction = predictArrival(
            currentHour,
            currentDay,
            averageCurrent,
            neighborOccupied
        );

        predictedArrivalProb =
            convertPredictionToProbability(
                arrivalPrediction
            );

        Serial.print("NTP Hour: ");
        Serial.println(currentHour);

        Serial.print("NTP Day: ");
        Serial.println(currentDay);

        Serial.print("Current Time: ");

        Serial.println(
            &timeInfo,
            "%d-%m-%Y %H:%M:%S"
        );
    }

    else {

        timeSynced = false;

        arrivalPrediction = "UNKNOWN";

        predictedArrivalProb = 1.0;

        Serial.println("NTP TIME NOT AVAILABLE");
    }

    // AUTOMATIC PEAK-HOUR DETECTION

    if (timeSynced) {

        peakHour = isPeakHour(timeInfo.tm_hour);
    }
    else {

        // Do not apply DEFER if time is unavailable.
        peakHour = false;
    }

    // LOAD OPTIMIZATION

    optimizeCharging(
        current1,
        current2,
        totalPower
    );

    // SEND TELEMETRY EVERY 5 SECONDS

    if (millis() - lastTelemetryTime >= 5000) {

        lastTelemetryTime = millis();

        if (mqttClient.connected()) {

            sendTelemetry(
                voltage1,
                current1,
                power1,
                temperature1,

                voltage2,
                current2,
                power2,
                temperature2,

                totalPower
            );
        }
        else {

            Serial.println("MQTT NOT CONNECTED");
        }
    }

    // DEBUG INFORMATION

    Serial.println();

    Serial.println("========== EV STATION ==========");

    Serial.print("Bay 1: ");

    Serial.print(
        bay1Connected ? "CONNECTED" : "FREE"
    );

    Serial.print(" | Decision: ");

    Serial.println(bay1Decision);

    Serial.print("Bay 1 Current: ");
    Serial.print(current1);
    Serial.println(" A");

    Serial.print("Bay 1 Power: ");
    Serial.print(power1);
    Serial.println(" W");

    Serial.print("Bay 1 Energy: ");
    Serial.print(bay1EnergyWh);
    Serial.println(" Wh");

    Serial.println();

    Serial.print("Bay 2: ");

    Serial.print(
        bay2Connected ? "CONNECTED" : "FREE"
    );

    Serial.print(" | Decision: ");

    Serial.println(bay2Decision);

    Serial.print("Bay 2 Current: ");
    Serial.print(current2);
    Serial.println(" A");

    Serial.print("Bay 2 Power: ");
    Serial.print(power2);
    Serial.println(" W");

    Serial.print("Bay 2 Energy: ");
    Serial.print(bay2EnergyWh);
    Serial.println(" Wh");

    Serial.println();

    Serial.print("Total Station Power: ");
    Serial.print(totalPower);
    Serial.println(" W");

    Serial.print("AI Prediction: ");
    Serial.println(arrivalPrediction);

    Serial.print("Predicted Arrival Value: ");
    Serial.println(predictedArrivalProb);

    Serial.print("NTP Status: ");
    Serial.println(timeSynced ? "SYNCED" : "NOT SYNCED");

    Serial.print("Peak Hour: ");
    Serial.println(peakHour ? "YES" : "NO");

    Serial.print("Load Decision: ");
    Serial.println(loadDecision);

    Serial.print("Throttle Level: ");
    Serial.print(throttleLevel);
    Serial.println("%");

    Serial.print("Deferred Bay: ");
    Serial.println(deferredBay);

    Serial.println("================================");

    delay(1000);
}
