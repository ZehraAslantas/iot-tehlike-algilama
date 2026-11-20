#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <ESP32Servo.h>

// ================== AYARLAR ==================
const char* WIFI_ADI    = "S24 Ultra";
const char* WIFI_SIFRE  = "bwxa7598";
const char* MQTT_SUNUCU = "broker.hivemq.com";
const int   MQTT_PORT   = 1883;

// Cihaz durumu (Last Will) konusu
const char* DURUM_KONUSU = "iotekip-zehra/durum";

// YENİ: Zemin sizinti (toprak sensoru) konusu - paneldeki topic ile AYNI olmali
const char* SUTABAN_KONUSU = "iotekip-zehra/sutaban";

// Pinler
#define DHTPIN      4
#define DHTTYPE     DHT11
#define SU_PIN      34
#define GAZ_PIN     35
#define TOPRAK_PIN  32
#define LED_PIN     13
#define BUZZER_PIN  14
#define SERVO_PIN   18

// Buzzer (pasif)
#define BUZZER_FREKANS 2000
#define BUZZER_KANAL   6   // Servodan ayri bir PWM kanali

// Esikler (alarm kararlari ham degerle verilir)
#define SU_ESIGI       500
#define GAZ_ESIGI      2800
#define TOPRAK_ESIGI   3000
#define SICAKLIK_ESIGI 40
#define NEM_ESIGI      80
#define ISINMA_SURESI  60000

// Yuzde hesabi icin olcum (kalibrasyon) noktalari
#define TOPRAK_KURU   4095   // %0
#define TOPRAK_ISLAK  1850   // %100
#define SU_KURU       0      // %0
#define SU_ISLAK      1620   // %100
#define GAZ_TEMIZ     200    // %0
#define GAZ_MAKS      4095   // %100

// Pencere
#define PENCERE_KAPALI  0
#define PENCERE_ACIK    90
#define PENCERE_GECIKME 7000   // Gaz bittikten sonra 7 sn daha acik kalsin

// Baglanti deneme araliklari
#define WIFI_DENEME_ARALIGI 10000   // 10 sn
#define MQTT_DENEME_ARALIGI 5000    // 5 sn

DHT dht(DHTPIN, DHTTYPE);
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
Servo pencere;

bool manuelLed = false;
bool manuelPencere = false;
bool pencereAcik = false;
bool buzzerAcik = false;
String sonAlarm = "";
unsigned long sonGonderim = 0;
unsigned long sonGazZamani = 0;
unsigned long sonWifiDeneme = 0;
unsigned long sonMqttDeneme = 0;

// Ham degeri 0-100 arasi yuzdeye cevirir
int yuzde(int ham, int sifirNoktasi, int yuzNoktasi) {
  int p = map(ham, sifirNoktasi, yuzNoktasi, 0, 100);
  return constrain(p, 0, 100);
}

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

// ================== BAGLANTI (bloklamayan) ==================
void agiYonet() {
  // 1) Wi-Fi yoksa: belirli aralikla yeniden dene, BEKLEME
  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - sonWifiDeneme > WIFI_DENEME_ARALIGI) {
      sonWifiDeneme = millis();
      Serial.println("Wi-Fi yok, yeniden deneniyor...");
      WiFi.disconnect();
      WiFi.begin(WIFI_ADI, WIFI_SIFRE);
    }
    return;   // Wi-Fi yokken MQTT'yi hic deneme
  }

  // 2) Wi-Fi var ama MQTT yoksa: belirli aralikla TEK deneme
  if (!mqtt.connected()) {
    if (millis() - sonMqttDeneme > MQTT_DENEME_ARALIGI) {
      sonMqttDeneme = millis();
      Serial.print("MQTT baglaniyor...");
      String id = "esp32-" + String(random(10000));

      // Baglanirken vasiyet birak: (id, konu, QoS, retained, mesaj)
      if (mqtt.connect(id.c_str(), DURUM_KONUSU, 1, true, "OFFLINE")) {
        Serial.println(" Baglandi!");
        mqtt.publish(DURUM_KONUSU, "ONLINE", true);
        mqtt.subscribe("iotekip-zehra/komut/led");
        mqtt.subscribe("iotekip-zehra/komut/pencere");
        sonAlarm = "";   // Cevrimdisiyken degisen alarmi yeniden gonder
        mqtt.publish("iotekip-zehra/pencere", pencereAcik ? "ACIK" : "KAPALI");
      } else {
        Serial.print(" Hata: ");
        Serial.println(mqtt.state());
      }
    }
    return;
  }

  // 3) Her sey bagliysa gelen mesajlari isle
  mqtt.loop();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  dht.begin();

  // Servo sadece 0. zamanlayiciyi kullansin
  ESP32PWM::allocateTimer(0);
  pencere.setPeriodHertz(50);
  pencere.attach(SERVO_PIN);
  pencere.write(PENCERE_KAPALI);

  // Buzzer'i kendi kanalina bir kez bagla, sessiz basla
  bool ok = ledcAttachChannel(BUZZER_PIN, BUZZER_FREKANS, 8, BUZZER_KANAL);
  Serial.println(ok ? "Buzzer hazir" : "Buzzer HATA");
  ledcWriteTone(BUZZER_PIN, 0);

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);                  // Wi-Fi guc tasarrufunu kapat
  WiFi.begin(WIFI_ADI, WIFI_SIFRE);      // Sadece baslat, bekleme
  sonWifiDeneme = millis();

  mqtt.setServer(MQTT_SUNUCU, MQTT_PORT);
  mqtt.setCallback(mesajGeldi);
  mqtt.setSocketTimeout(3);              // Baglanti denemesi en fazla 3 sn
  mqtt.setKeepAlive(10);                 // Kopma en gec ~15 sn'de fark edilir
}

// ================== ANA DONGU ==================
void loop() {
  agiYonet();                            // Hicbir zaman kilitlenmez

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
  // Pasif buzzer: sadece durum degisince ac/kapat
  if (tehlike && !buzzerAcik) {
    ledcWriteTone(BUZZER_PIN, BUZZER_FREKANS);
    buzzerAcik = true;
  } else if (!tehlike && buzzerAcik) {
    ledcWriteTone(BUZZER_PIN, 0);
    buzzerAcik = false;
  }
  digitalWrite(LED_PIN, (tehlike || manuelLed) ? HIGH : LOW);

  // Pencere: gaz varsa, gaz yeni bittiyse (7 sn) VEYA telefondan istenirse ac
  if (gazVar) sonGazZamani = millis();
  bool gazYeniBitti = (sonGazZamani > 0) &&
                      (millis() - sonGazZamani < PENCERE_GECIKME);
  bool pencereAcilsin = gazVar || gazYeniBitti || manuelPencere;

  if (pencereAcilsin && !pencereAcik) {
    pencere.write(PENCERE_ACIK);
    pencereAcik = true;
    if (mqtt.connected()) mqtt.publish("iotekip-zehra/pencere", "ACIK");
    Serial.println(">>> Pencere ACILDI");
  } else if (!pencereAcilsin && pencereAcik) {
    pencere.write(PENCERE_KAPALI);
    pencereAcik = false;
    if (mqtt.connected()) mqtt.publish("iotekip-zehra/pencere", "KAPALI");
    Serial.println(">>> Pencere KAPANDI");
  }

  // 4) Durum degistiyse bildir
  if (alarm != sonAlarm) {
    sonAlarm = alarm;
    Serial.println(">>> ALARM DURUMU: " + alarm);
    if (mqtt.connected()) mqtt.publish("iotekip-zehra/alarm", alarm.c_str());
  }

  // 5) Her 3 saniyede veri yazdir / gonder
  if (millis() - sonGonderim > 3000) {
    sonGonderim = millis();

    // Telefona yuzde olarak gonder
    int suYuzde     = yuzde(su,     SU_KURU,     SU_ISLAK);
    int gazYuzde    = yuzde(gaz,    GAZ_TEMIZ,   GAZ_MAKS);
    int toprakYuzde = yuzde(toprak, TOPRAK_KURU, TOPRAK_ISLAK);

    if (mqtt.connected()) {
      if (!isnan(t) && !isnan(n)) {
        mqtt.publish("iotekip-zehra/sicaklik", String(t, 1).c_str());
        mqtt.publish("iotekip-zehra/nem",      String(n, 0).c_str());
      }
      mqtt.publish("iotekip-zehra/su",  String(suYuzde).c_str());
      mqtt.publish("iotekip-zehra/gaz", String(gazYuzde).c_str());
      mqtt.publish(SUTABAN_KONUSU,      String(toprakYuzde).c_str());   // YENİ
    }

    // Serial'de hem ham hem yuzde (kalibrasyon kontrolu icin)
    Serial.print(mqtt.connected() ? "[ONLINE] " : "[OFFLINE] ");
    Serial.print("T:"); Serial.print(t);
    Serial.print(" N:"); Serial.print(n);
    Serial.print(" Su:"); Serial.print(su);     Serial.print("(%"); Serial.print(suYuzde);     Serial.print(")");
    Serial.print(" Gaz:"); Serial.print(gaz);   Serial.print("(%"); Serial.print(gazYuzde);    Serial.print(")");
    Serial.print(" Sutaban:"); Serial.print(toprak); Serial.print("(%"); Serial.print(toprakYuzde); Serial.println(")");
  }
}