#define BLYNK_TEMPLATE_ID ""
#define BLYNK_TEMPLATE_NAME ""
#define BLYNK_AUTH_TOKEN ""

#include <ESP8266WiFi.h>
#include <Firebase_ESP_Client.h>
#include <BlynkSimpleEsp8266.h>
#include <time.h>

// WIFI
#define WIFI_SSID ""
#define WIFI_PASSWORD ""

// FIREBASE
#define API_KEY ""
#define DATABASE_URL ""

FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

// SYSTEM STATE
bool intrusionFlag = false;
bool firebaseDone = false;
bool blynkDone = false;

String intrusionTime = "";

// 🔥 ADD COOLDOWN
unsigned long lastTrigger = 0;
const int cooldown = 3000; // 3 seconds

void setup() {

  Serial.begin(9600);

  Serial.println("START");

  // WIFI
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi OK");

  // FIREBASE
  config.api_key = API_KEY;
  config.database_url = DATABASE_URL;

  Firebase.signUp(&config, &auth, "", "");
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  Serial.println("Firebase OK");

  // BLYNK
  Blynk.config(BLYNK_AUTH_TOKEN);
  Blynk.connect();

  Serial.println("Blynk OK");

  // TIME
  configTime(8 * 3600, 0, "pool.ntp.org", "time.nist.gov");

  Serial.println("READY");
}

void loop() {

  Blynk.run();
  yield();

  checkReset();

  // 🔥 RECEIVE FROM ARDUINO
  if (Serial.available()) {

    String msg = Serial.readStringUntil('\n');
    msg.trim();

    // 🔥 ADD COOLDOWN CONTROL
    if (msg == "INTRUSION" && millis() - lastTrigger > cooldown) {

      lastTrigger = millis();

      Serial.println("INTRUSION DETECTED");

      intrusionFlag = true;
      firebaseDone = false;
      blynkDone = false;

      // SET STATUS
      Firebase.RTDB.setString(&fbdo, "/system/status", "alert");

      // SAVE TIME
      time_t now = time(nullptr);
      struct tm *t = localtime(&now);

      char timeStr[25];
      sprintf(timeStr, "%02d-%02d-%04d %02d:%02d:%02d",
              t->tm_mday, t->tm_mon + 1, t->tm_year + 1900,
              t->tm_hour, t->tm_min, t->tm_sec);

      intrusionTime = String(timeStr);
    }
  }

  // 🔥 STEP 1: BLYNK
  if (intrusionFlag && !blynkDone) {

    Serial.println("Sending Blynk...");

    Blynk.logEvent("intrusion", "🚨 Laser Intrusion Detected!");

    blynkDone = true;

    delay(200);
  }

  // 🔥 STEP 2: FIREBASE
  if (intrusionFlag && blynkDone && !firebaseDone) {

    Serial.println("Sending Firebase...");

    FirebaseJson json;
    json.set("time", intrusionTime);

    String path = "/intrusions/" + String(millis());

    if (Firebase.RTDB.setJSON(&fbdo, path, &json)) {
      Serial.println("Firebase SUCCESS");
    } else {
      Serial.println("Firebase ERROR:");
      Serial.println(fbdo.errorReason());
    }

    firebaseDone = true;
  }

  // 🔥 RESET FLAG
  if (firebaseDone && blynkDone) {
    intrusionFlag = false;
  }
}

// 🔥 RESET FUNCTION
void checkReset() {

  if (Firebase.RTDB.getString(&fbdo, "/system/status")) {

    String status = fbdo.stringData();

    if (status == "reset") {

      Serial.println("RESET RECEIVED");

      Firebase.RTDB.setString(&fbdo, "/system/status", "armed");
    }
  }
}