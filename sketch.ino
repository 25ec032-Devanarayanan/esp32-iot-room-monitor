#include <WiFi.h>
#include <PubSubClient.h>
#include <DHTesp.h>
#include <Preferences.h>

const int DHT_PIN = 15;
const int OFFLINE_PIN = 4;                 // switch to GND = simulate no network
const int SLEEP_SECONDS = 20;
const char* MQTT_HOST = "broker.hivemq.com";
const int MQTT_PORT = 1883;

struct Reading { uint32_t seq; float temp; float hum; };
const int BUFFER_SIZE = 50;

// RTC memory survives deep sleep (lost on power off)
RTC_DATA_ATTR Reading buffer[BUFFER_SIZE];
RTC_DATA_ATTR int head = 0;
RTC_DATA_ATTR int count = 0;
RTC_DATA_ATTR uint32_t seqNo = 0;

// Loaded from flash storage, never written in this code
String ssid, pass, topic;

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
DHTesp dht;

String ask(const char* question) {
  Serial.println(question);
  while (!Serial.available()) delay(20);
  String s = Serial.readStringUntil('\n');
  s.trim();
  Serial.println("ok");
  return s;
}

void loadSettings() {
  Preferences prefs;
  prefs.begin("cfg", false);
  if (!prefs.isKey("topic")) {             // first boot only
    prefs.putString("ssid", ask("Enter WiFi name:"));
    prefs.putString("pass", ask("Enter WiFi password (Enter if none):"));
    String t = "";
    while (t.length() == 0) t = ask("Enter MQTT topic:");
    prefs.putString("topic", t);
  }
  ssid = prefs.getString("ssid");
  pass = prefs.getString("pass");
  topic = prefs.getString("topic");
  prefs.end();
}

void takeReading() {
  TempAndHumidity d = dht.getTempAndHumidity();
  if (isnan(d.temperature) || isnan(d.humidity)) {
    Serial.println("Sensor read failed");
    return;
  }
  if (count == BUFFER_SIZE) {              // full: drop the oldest
    head = (head + 1) % BUFFER_SIZE;
    count--;
  }
  buffer[(head + count) % BUFFER_SIZE] = { ++seqNo, d.temperature, d.humidity };
  count++;
  Serial.printf("Read #%u (waiting: %d)\n", (unsigned)seqNo, count);
}

bool connectNetwork() {
  if (digitalRead(OFFLINE_PIN) == LOW) {
    Serial.println("Offline switch is on");
    return false;
  }
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());
  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - start > 10000) {        // give up to save power
      Serial.println("WiFi timeout");
      return false;
    }
    delay(100);
  }
  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setSocketTimeout(5);
  String id = "esp32-" + String((uint32_t)esp_random(), HEX);
  for (int i = 0; i < 3; i++) {
    if (mqtt.connect(id.c_str())) return true;
    delay(1000);
  }
  Serial.println("MQTT failed");
  return false;
}

void sendBuffered() {
  while (count > 0 && mqtt.connected()) {
    Reading r = buffer[head];
    char msg[96];
    snprintf(msg, sizeof(msg), "{\"seq\":%u,\"temp\":%.1f,\"hum\":%.1f}",
             (unsigned)r.seq, r.temp, r.hum);
    if (!mqtt.publish(topic.c_str(), msg)) break;   // keep it for next time
    Serial.printf("Sent %s\n", msg);
    head = (head + 1) % BUFFER_SIZE;
    count--;
    mqtt.loop();
    delay(100);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(OFFLINE_PIN, INPUT_PULLUP);
  dht.setup(DHT_PIN, DHTesp::DHT22);
  loadSettings();
  delay(2000);                             // DHT22 needs time after power up

  takeReading();
  if (connectNetwork()) {
    sendBuffered();
    mqtt.disconnect();
    delay(200);
  }
  WiFi.disconnect(true);                   // radio off

  Serial.println("Sleeping...");
  Serial.flush();
  esp_sleep_enable_timer_wakeup(SLEEP_SECONDS * 1000000ULL);
  esp_deep_sleep_start();
}

void loop() {}   // never reached
