#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

// ================== AYARLAR ==================
const char* WIFI_ADI    = "S24 Ultra";
const char* WIFI_SIFRE  = "bwxa7598";
const char* MQTT_SUNUCU = "broker.hivemq.com";
const int   MQTT_PORT   = 1883;

// Pinler
#define DHTPIN      4
#define DHTTYPE     DHT11
#define SU_PIN      34
#define GAZ_PIN     35
#define TOPRAK_PIN  32
#define LED_PIN     13
#define BUZZER_PIN  14

// Eşikler (ölçümlerimize göre)
#define SU_ESIGI      500    // üstü = taşma
#define GAZ_ESIGI     2800   // üstü = gaz kaçağı
#define TOPRAK_ESIGI  3000   // ALTI = sızıntı (sensör ters çalışır)
#define ISINMA_SURESI 60000  // MQ-2 ilk 60 sn ısınır, bu sürede gaz alarmı yok

DHT dht(DHTPIN, DHTTYPE);
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

bool manuelLed = false;
String sonAlarm = "";
unsigned long sonGonderim = 0;

// ================== MQTT KOMUTLARI ==================
void mesajGeldi(char* topic, byte* payload, unsigned int uzunluk) {
  String mesaj = "";
  for (unsigned int i = 0; i < uzunluk; i++) mesaj += (char)payload[i];
  Serial.println("Komut geldi -> " + String(topic) + " : " + mesaj);

  if (String(topic) == "iotekip-zehra/komut/led") {
    manuelLed = (mesaj == "1");
  }
}

// ================== BAĞLANTI (hazır) ==================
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
  pinMode(BUZZER_PIN, OUTPUT);
  dht.begin();
  wifiBaglan();
  mqtt.setServer(MQTT_SUNUCU, MQTT_PORT);
  mqtt.setCallback(mesajGeldi);
}

// ================== ANA DÖNGÜ ==================
void loop() {
  if (!mqtt.connected()) mqttBaglan();
  mqtt.loop();

  // 1) Sensörleri oku
  int su     = analogRead(SU_PIN);
  int gaz    = analogRead(GAZ_PIN);
  int toprak = analogRead(TOPRAK_PIN);
  bool isindi = millis() > ISINMA_SURESI;

  // 2) OTONOM KARAR: hangi tehlikeler var?
  String alarm = "";
  if (isindi && gaz > GAZ_ESIGI) alarm += "GAZ KACAGI! ";
  if (su > SU_ESIGI)             alarm += "SU TASKINI! ";
  if (toprak < TOPRAK_ESIGI)     alarm += "SU SIZINTISI! ";
  if (alarm == "")               alarm = "Normal";

  bool tehlike = (alarm != "Normal");

  // 3) OTONOM MÜDAHALE
  if (tehlike) tone(BUZZER_PIN, 2000);
  else         noTone(BUZZER_PIN);
  digitalWrite(LED_PIN, (tehlike || manuelLed) ? HIGH : LOW);

  // 4) Durum değiştiyse telefona bildir
  if (alarm != sonAlarm) {
    sonAlarm = alarm;
    mqtt.publish("iotekip-zehra/alarm", alarm.c_str());
    Serial.println(">>> ALARM DURUMU: " + alarm);
  }

  // 5) Her 3 saniyede sensör verilerini gönder
  if (millis() - sonGonderim > 3000) {
    sonGonderim = millis();

    float sicaklik = dht.readTemperature();
    float nem      = dht.readHumidity();
    if (!isnan(sicaklik) && !isnan(nem)) {
      mqtt.publish("iotekip-zehra/sicaklik", String(sicaklik, 1).c_str());
      mqtt.publish("iotekip-zehra/nem",      String(nem, 0).c_str());
    }
    mqtt.publish("iotekip-zehra/su",