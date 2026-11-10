#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

const char* WIFI_ADI   = "S24 Ultra";
const char* WIFI_SIFRE = "bwxa7598";
const char* MQTT_SUNUCU = "broker.hivemq.com";
const int   MQTT_PORT   = 1883;

#define DHTPIN 4
#define DHTTYPE DHT11
#define SU_PIN 34
#define LED_PIN 13
#define BUZZER_PIN 14          // YENİ

#define SU_ESIGI 500           // YENİ: Bu değerin üstü = su var

DHT dht(DHTPIN, DHTTYPE);
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

bool manuelLed = false;        // YENİ: Telefondan gelen LED isteği
bool alarmVar  = false;        // YENİ: Şu an alarm durumunda mıyız?

void mesajGeldi(char* topic, byte* payload, unsigned int uzunluk) {
  String mesaj = "";
  for (unsigned int i = 0; i < uzunluk; i++) {
    mesaj += (char)payload[i];
  }
  Serial.print("Komut geldi -> ");
  Serial.print(topic);
  Serial.print(" : ");
  Serial.println(mesaj);

  if (String(topic) == "iotekip-zehra/komut/led") {
    manuelLed = (mesaj == "1");
  }
}

void wifiBaglan() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_ADI, WIFI_SIFRE);
  Serial.print("Wi-Fi baglaniyor");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println(" Baglandi!");
}

void mqttBaglan() {
  while (!mqtt.connected()) {
    Serial.print("MQTT baglaniyor...");
    String id = "esp32-" + String(random(10000));
    if (mqtt.connect(id.c_str())) {
      Serial.println(" Baglandi!");
      mqtt.subscribe("iotekip-zehra/komut/led");
    } else {
      Serial.print(" Hata: ");
      Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);   // YENİ
  dht.begin();
  wifiBaglan();
  mqtt.setServer(MQTT_SUNUCU, MQTT_PORT);
  mqtt.setCallback(mesajGeldi);
}

unsigned long sonGonderim = 0;

void loop() {
  if (!mqtt.connected()) mqttBaglan();
  mqtt.loop();

  int su = analogRead(SU_PIN);

  // ---- YENİ: OTONOM KURAL (her döngüde kontrol edilir) ----
  bool yeniAlarm = (su > SU_ESIGI);

  if (yeniAlarm != alarmVar) {               // Durum değiştiyse
    alarmVar = yeniAlarm;
    if (alarmVar) {
      mqtt.publish("iotekip-zehra/alarm", "SU TASKINI!");
      Serial.println(">>> ALARM: Su algilandi!");
    } else {
      mqtt.publish("iotekip-zehra/alarm", "Normal");
      Serial.println(">>> Alarm bitti, durum normal.");
    }
  }

  digitalWrite(BUZZER_PIN, alarmVar ? HIGH : LOW);
  digitalWrite(LED_PIN, (alarmVar || manuelLed) ? HIGH : LOW);
  // ----------------------------------------------------------

  if (millis() - sonGonderim > 3000) {
    sonGonderim = millis();

    float sicaklik = dht.readTemperature();
    float nem      = dht.readHumidity();

    if (!isnan(sicaklik) && !isnan(nem)) {
      mqtt.publish("iotekip-zehra/sicaklik", String(sicaklik, 1).c_str());
      mqtt.publish("iotekip-zehra/nem",      String(nem, 0).c_str());
    }
    mqtt.publish("iotekip-zehra/su", String(su).c_str());

    Serial.print("Sicaklik: "); Serial.print(sicaklik);
    Serial.print(" | Nem: ");   Serial.print(nem);
    Serial.print(" | Su: ");    Serial.println(su);
  }
}