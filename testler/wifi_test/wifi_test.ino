#include <WiFi.h>
#include <PubSubClient.h>

const char* WIFI_ADI   = "S24 Ultra";
const char* WIFI_SIFRE = "bwxa7598";

const char* MQTT_SUNUCU = "broker.hivemq.com";
const int   MQTT_PORT   = 1883;

WiFiClient wifiClient;                 // İnternet bağlantısı
PubSubClient mqtt(wifiClient);         // Bu bağlantı üzerinden MQTT

int sayac = 0;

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
    String id = "esp32-" + String(random(10000));   // Her cihazın benzersiz bir adı olmalı
    if (mqtt.connect(id.c_str())) {
      Serial.println(" Baglandi!");
    } else {
      Serial.print(" Hata, kod: ");
      Serial.println(mqtt.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  wifiBaglan();
  mqtt.setServer(MQTT_SUNUCU, MQTT_PORT);
}

void loop() {
  if (!mqtt.connected()) mqttBaglan();   // Bağlantı koparsa yeniden bağlan
  mqtt.loop();                           // MQTT'nin arka plan işlerini yürütür

  sayac++;
  String mesaj = "Merhaba " + String(sayac);
  mqtt.publish("iotekip-zehra/test", mesaj.c_str());   // Topic'e mesaj yayınla
  Serial.println("Gonderildi: " + mesaj);

  delay(3000);
}