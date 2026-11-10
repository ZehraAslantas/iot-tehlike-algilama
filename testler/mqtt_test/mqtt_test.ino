#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

// ---- Ayarlar ----
const char* WIFI_ADI   = "S24 Ultra";
const char* WIFI_SIFRE = "bwxa7598";
const char* MQTT_SUNUCU = "broker.hivemq.com";
const int   MQTT_PORT   = 1883;

#define DHTPIN 4
#define DHTTYPE DHT11
#define SU_PIN 34

DHT dht(DHTPIN, DHTTYPE);
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

// ---- Bağlantı fonksiyonları ----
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
    } else {
      Serial.print(" Hata: ");
      Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  dht.begin();
  wifiBaglan();
  mqtt.setServer(MQTT_SUNUCU, MQTT_PORT);
}

// ---- Sensörleri oku ve gönder ----
void loop() {
  if (!mqtt.connected()) mqttBaglan();
  mqtt.loop();

  float sicaklik = dht.readTemperature();
  float nem      = dht.readHumidity();
  int   su       = analogRead(SU_PIN);

  if (!isnan(sicaklik) && !isnan(nem)) {
    mqtt.publish("iotekip-zehra/sicaklik", String(sicaklik, 1).c_str());
    mqtt.publish("iotekip-zehra/nem",      String(nem, 0).c_str());
  }
  mqtt.publish("iotekip-zehra/su", String(su).c_str());

  Serial.print("Sicaklik: "); Serial.print(sicaklik);
  Serial.print(" | Nem: ");   Serial.print(nem);
  Serial.print(" | Su: ");    Serial.println(su);

  delay(3000);
}