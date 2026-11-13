#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <ESP32Servo.h>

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
#define SERVO_PIN   18

// Esikler
#define SU_ESIGI       500
#define GAZ_ESIGI      2800
#define TOPRAK_ESIGI   3000
#define SICAKLIK_ESIGI 40
#define NEM_ESIGI      80
#define ISINMA_SURESI  60000

// Pencere acilari
#define PENCERE_KAPALI 0
#define PENCERE_ACIK   90
#define PENCERE_GECIKME 7000   // Gaz bittikten sonra 7 sn daha açık kalsın

DHT dht(DHTPIN, DHTTYPE);
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
Servo pencere;

bool manuelLed = false;
bool manuelPencere = false;
bool pencereAcik = false;
String sonAlarm = "";
unsigned long sonGonderim = 0;
unsigned long sonGazZamani = 0;   // Gazın en son algılandığı an

// ================== MQTT KOMUTLARI ==================
void mesajGeldi(char* topic, byte* payload, unsigned int uzunluk) {
  String mesaj = "";
  for (unsigned int i = 0; i < uzunluk; i++) mesaj += (char)payload[i];
  Serial.println("Komut geldi -> " + String(topic) + " : " + mesaj);

  if (String(topic) == "iotekip-zehra/komut/led") {
    manuelLed = (mesaj == "1");
  }
  if (String(topic) == "iotekip-zehra/komut/pencere") {
    manuelPencere = (mesaj == "1");
  }
}

// ================== BAGLANTI ==================
void wifiBaglan() {
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(500);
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
      mqtt.subscribe("iotekip-zehra/komut/pencere");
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

  pencere.attach(SERVO_PIN);
  pencere.write(PENCERE_KAPALI);

  wifiBaglan();
  mqtt.setServer(MQTT_SUNUCU, MQTT_PORT);
  mqtt.setCallback(mesajGeldi);
}

// ================== ANA DONGU ==================
void loop() {
  if (!mqtt.connected()) mqttBaglan();
  mqtt.loop();

  // 1) Sensorleri oku
  int su     = analogRead(SU_PIN);
  int gaz    = analogRead(GAZ_PIN);
  int toprak = analogRead(TOPRAK_PIN);
  bool isindi = millis() > ISINMA_SURESI;
  float t = dht.readTemperature();
  float n = dht.readHumidity();

  bool gazVar = isindi && gaz > GAZ_ESIGI;

  // 2) Otonom karar
  String alarm = "";
  if (gazVar)                          alarm += "GAZ KACAGI! ";
  if (su > SU_ESIGI)                   alarm += "SU TASKINI! ";
  if (toprak < TOPRAK_ESIGI)           alarm += "SU SIZINTISI! ";
  if (!isnan(t) && t > SICAKLIK_ESIGI) alarm += "YUKSEK SICAKLIK! ";
  if (!isnan(n) && n > NEM_ESIGI)      alarm += "YUKSEK NEM! ";
  if (alarm == "")                     alarm = "Normal";
  bool tehlike = (alarm != "Normal");

  // 3) Otonom mudahale: buzzer ve LED
  if (tehlike) tone(BUZZER_PIN, 2000);
  else         noTone(BUZZER_PIN);
  digitalWrite(LED_PIN, (tehlike || manuelLed) ? HIGH : LOW);

  // Pencere: gaz varsa VEYA telefondan istenirse ac
    if (gazVar) sonGazZamani = millis();   // Gaz varken zamanı sürekli güncelle

  bool gazYeniBitti = (sonGazZamani > 0) &&
                      (millis() - sonGazZamani < PENCERE_GECIKME);

  bool pencereAcilsin = gazVar || gazYeniBitti || manuelPencere;

  if (pencereAcilsin && !pencereAcik) {
    pencere.write(PENCERE_ACIK);
    pencereAcik = true;
    mqtt.publish("iotekip-zehra/pencere", "ACIK");
    Serial.println(">>> Pencere ACILDI");
  } else if (!pencereAcilsin && pencereAcik) {
    pencere.write(PENCERE_KAPALI);
    pencereAcik = false;
    mqtt.publish("iotekip-zehra/pencere", "KAPALI");
    Serial.println(">>> Pencere KAPANDI");
  }

  // 4) Durum degistiyse telefona bildir
  if (alarm != sonAlarm) {
    sonAlarm = alarm;
    mqtt.publish("iotekip-zehra/alarm", alarm.c_str());
    Serial.println(">>> ALARM DURUMU: " + alarm);
  }

  // 5) Her 3 saniyede veri gonder
  if (millis() - sonGonderim > 3000) {
    sonGonderim = millis();

    if (!isnan(t) && !isnan(n)) {
      mqtt.publish("iotekip-zehra/sicaklik", String(t, 1).c_str());
      mqtt.publish("iotekip-zehra/nem",      String(n, 0).c_str());
    }
    mqtt.publish("iotekip-zehra/su",     String(su).c_str());
    mqtt.publish("iotekip-zehra/gaz",    String(gaz).c_str());
    mqtt.publish("iotekip-zehra/toprak", String(toprak).c_str());

    Serial.print("T:"); Serial.print(t);
    Serial.print(" N:"); Serial.print(n);
    Serial.print(" Su:"); Serial.print(su);
    Serial.print(" Gaz:"); Serial.print(gaz);
    Serial.print(" Toprak:"); Serial.println(toprak);
  }
}