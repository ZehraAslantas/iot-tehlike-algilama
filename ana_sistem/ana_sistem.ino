#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <ESP32Servo.h>
#include "secrets.h"

const char* DURUM_KONUSU   = "iotekip-zehra/durum";
const char* SUTABAN_KONUSU = "iotekip-zehra/sutaban";
const char* FAN_KONUSU     = "iotekip-zehra/fan";
const char* POMPA_KONUSU   = "iotekip-zehra/pompa";

#define DHTPIN      4
#define DHTTYPE     DHT11
#define SU_PIN      34
#define GAZ_PIN     35
#define TOPRAK_PIN  32
#define LED_PIN     13
#define BUZZER_PIN  14
#define SERVO_PIN   18
#define FAN_PIN     26
#define POMPA_PIN   27

#define BUZZER_FREKANS 2000
#define BUZZER_KANAL   6

#define SU_ESIGI       500
#define GAZ_ESIGI      2800
#define TOPRAK_ESIGI   3000
#define SICAKLIK_ESIGI 40
#define NEM_ESIGI      80
#define ISINMA_SURESI  60000

#define TOPRAK_KURU  4095
#define TOPRAK_ISLAK 1850
#define SU_KURU      0
#define SU_ISLAK     1620
#define GAZ_TEMIZ    200
#define GAZ_MAKS     4095

#define PENCERE_KAPALI  0
#define PENCERE_ACIK    90
#define PENCERE_GECIKME 7000

#define POMPA_MAKS_SURE 20000
#define POMPA_BEKLEME   10000

#define WIFI_DENEME_ARALIGI 10000
#define MQTT_DENEME_ARALIGI 5000

DHT dht(DHTPIN, DHTTYPE);
WiFiClientSecure wifiClient;
PubSubClient mqtt(wifiClient);
Servo pencere;

bool manuelLed = false;
bool manuelPencere = false;
bool manuelFan = false;
bool manuelPompa = false;
bool pencereAcik = false;
bool fanAcik = false;
bool pompaAcik = false;
bool buzzerAcik = false;
String sonAlarm = "";
unsigned long sonGonderim = 0;
unsigned long sonGazZamani = 0;
unsigned long sonWifiDeneme = 0;
unsigned long sonMqttDeneme = 0;
unsigned long pompaBaslangic = 0;
unsigned long pompaKilitZamani = 0;

void roleYaz(int pin, bool acik) {
  pinMode(pin, OUTPUT);
  digitalWrite(pin, acik ? LOW : HIGH);
}

int yuzde(int ham, int sifirNoktasi, int yuzNoktasi) {
  int p = map(ham, sifirNoktasi, yuzNoktasi, 0, 100);
  return constrain(p, 0, 100);
}

void mesajGeldi(char* topic, byte* payload, unsigned int uzunluk) {
  String mesaj = "";
  for (unsigned int i = 0; i < uzunluk; i++) mesaj += (char)payload[i];
  Serial.println("Komut geldi -> " + String(topic) + " : " + mesaj);

  if (String(topic) == "iotekip-zehra/komut/led")     manuelLed     = (mesaj == "1");
  if (String(topic) == "iotekip-zehra/komut/pencere") manuelPencere = (mesaj == "1");
  if (String(topic) == "iotekip-zehra/komut/fan")     manuelFan     = (mesaj == "1");
  if (String(topic) == "iotekip-zehra/komut/pompa")   manuelPompa   = (mesaj == "1");
}

void agiYonet() {
  if (WiFi.status() != WL_CONNECTED) {
    if (millis() - sonWifiDeneme > WIFI_DENEME_ARALIGI) {
      sonWifiDeneme = millis();
      Serial.println("Wi-Fi yok, yeniden deneniyor...");
      WiFi.disconnect();
      WiFi.begin(WIFI_ADI, WIFI_SIFRE);
    }
    return;
  }

  if (!mqtt.connected()) {
    if (millis() - sonMqttDeneme > MQTT_DENEME_ARALIGI) {
      sonMqttDeneme = millis();
      Serial.print("MQTT baglaniyor...");
      String id = "esp32-" + String(random(10000));
      if (mqtt.connect(id.c_str(), MQTT_KULLANICI, MQTT_SIFRE,
                       DURUM_KONUSU, 1, true, "OFFLINE")) {
        Serial.println(" Baglandi!");
        mqtt.publish(DURUM_KONUSU, "ONLINE", true);
        mqtt.subscribe("iotekip-zehra/komut/led");
        mqtt.subscribe("iotekip-zehra/komut/pencere");
        mqtt.subscribe("iotekip-zehra/komut/fan");
        mqtt.subscribe("iotekip-zehra/komut/pompa");
        sonAlarm = "";
        mqtt.publish("iotekip-zehra/pencere", pencereAcik ? "ACIK" : "KAPALI");
        mqtt.publish(FAN_KONUSU, fanAcik ? "CALISIYOR" : "KAPALI");
        mqtt.publish(POMPA_KONUSU, pompaAcik ? "CALISIYOR" : "KAPALI");
      } else {
        Serial.print(" Hata: ");
        Serial.println(mqtt.state());
      }
    }
    return;
  }

  mqtt.loop();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  roleYaz(FAN_PIN, false);
  roleYaz(POMPA_PIN, false);
  dht.begin();

  ESP32PWM::allocateTimer(0);
  pencere.setPeriodHertz(50);
  pencere.attach(SERVO_PIN);
  pencere.write(PENCERE_KAPALI);

  bool ok = ledcAttachChannel(BUZZER_PIN, BUZZER_FREKANS, 8, BUZZER_KANAL);
  Serial.println(ok ? "Buzzer hazir" : "Buzzer HATA");
  ledcWriteTone(BUZZER_PIN, 0);

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_ADI, WIFI_SIFRE);
  sonWifiDeneme = millis();

  wifiClient.setInsecure();
  mqtt.setServer(MQTT_SUNUCU, MQTT_PORT);
  mqtt.setCallback(mesajGeldi);
  mqtt.setSocketTimeout(5);
  mqtt.setKeepAlive(10);
}

void loop() {
  agiYonet();

  int su     = analogRead(SU_PIN);
  int gaz    = analogRead(GAZ_PIN);
  int toprak = analogRead(TOPRAK_PIN);
  bool isindi = millis() > ISINMA_SURESI;
  float t = dht.readTemperature();
  float n = dht.readHumidity();

  bool gazVar     = isindi && gaz > GAZ_ESIGI;
  bool sicakVar   = !isnan(t) && t > SICAKLIK_ESIGI;
  bool sizintiVar = su > SU_ESIGI;
  bool taskinVar  = toprak < TOPRAK_ESIGI;

  String alarm = "";
  if (gazVar)                     alarm += "GAZ KACAGI! ";
  if (sizintiVar)                 alarm += "SU SIZINTISI! ";
  if (taskinVar)                  alarm += "SU TASKINI! ";
  if (sicakVar)                   alarm += "YUKSEK SICAKLIK! ";
  if (!isnan(n) && n > NEM_ESIGI) alarm += "YUKSEK NEM! ";
  if (alarm == "")                alarm = "Normal";
  bool tehlike = (alarm != "Normal");

  if (tehlike && !buzzerAcik) {
    ledcWriteTone(BUZZER_PIN, BUZZER_FREKANS);
    buzzerAcik = true;
  } else if (!tehlike && buzzerAcik) {
    ledcWriteTone(BUZZER_PIN, 0);
    buzzerAcik = false;
  }
  digitalWrite(LED_PIN, (tehlike || manuelLed) ? HIGH : LOW);

  if (gazVar) sonGazZamani = millis();
  bool gazYeniBitti = (sonGazZamani > 0) && (millis() - sonGazZamani < PENCERE_GECIKME);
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

  bool fanCalissin = gazVar || gazYeniBitti || sicakVar || manuelFan;

  if (fanCalissin && !fanAcik) {
    roleYaz(FAN_PIN, true);
    fanAcik = true;
    if (mqtt.connected()) mqtt.publish(FAN_KONUSU, "CALISIYOR");
    Serial.println(">>> Fan CALISTI");
  } else if (!fanCalissin && fanAcik) {
    roleYaz(FAN_PIN, false);
    fanAcik = false;
    if (mqtt.connected()) mqtt.publish(FAN_KONUSU, "KAPALI");
    Serial.println(">>> Fan DURDU");
  }

  bool pompaIstek = taskinVar || manuelPompa;
  bool pompaKilitli = (pompaKilitZamani > 0) && (millis() - pompaKilitZamani < POMPA_BEKLEME);
  bool sureDoldu = pompaAcik && (millis() - pompaBaslangic > POMPA_MAKS_SURE);

  if (pompaIstek && !pompaAcik && !pompaKilitli) {
    roleYaz(POMPA_PIN, true);
    pompaAcik = true;
    pompaBaslangic = millis();
    if (mqtt.connected()) mqtt.publish(POMPA_KONUSU, "CALISIYOR");
    Serial.println(">>> Pompa CALISTI");
  } else if (pompaAcik && (!pompaIstek || sureDoldu)) {
    roleYaz(POMPA_PIN, false);
    pompaAcik = false;
    if (sureDoldu) pompaKilitZamani = millis();
    if (mqtt.connected()) mqtt.publish(POMPA_KONUSU, sureDoldu ? "SURE DOLDU" : "KAPALI");
    Serial.println(sureDoldu ? ">>> Pompa DURDU (20 sn siniri)" : ">>> Pompa DURDU");
  }

  if (alarm != sonAlarm) {
    sonAlarm = alarm;
    Serial.println(">>> ALARM DURUMU: " + alarm);
    if (mqtt.connected()) mqtt.publish("iotekip-zehra/alarm", alarm.c_str());
  }

  if (millis() - sonGonderim > 3000) {
    sonGonderim = millis();

    int suYuzde     = yuzde(su, SU_KURU, SU_ISLAK);
    int gazYuzde    = yuzde(gaz, GAZ_TEMIZ, GAZ_MAKS);
    int toprakYuzde = yuzde(toprak, TOPRAK_KURU, TOPRAK_ISLAK);

    if (mqtt.connected()) {
      if (!isnan(t) && !isnan(n)) {
        mqtt.publish("iotekip-zehra/sicaklik", String(t, 1).c_str());
        mqtt.publish("iotekip-zehra/nem",      String(n, 0).c_str());
      }
      mqtt.publish("iotekip-zehra/su",  String(suYuzde).c_str());
      mqtt.publish("iotekip-zehra/gaz", String(gazYuzde).c_str());
      mqtt.publish(SUTABAN_KONUSU,      String(toprakYuzde).c_str());
    }

    Serial.print(mqtt.connected() ? "[ONLINE] " : "[OFFLINE] ");
    Serial.print("T:");         Serial.print(t);
    Serial.print(" N:");        Serial.print(n);
    Serial.print(" Sizinti:%"); Serial.print(suYuzde);
    Serial.print(" Gaz:%");     Serial.print(gazYuzde);
    Serial.print(" Taskin:%");  Serial.print(toprakYuzde);
    Serial.print(" Fan:");      Serial.print(fanAcik ? "ACIK" : "KAPALI");
    Serial.print(" Pompa:");    Serial.println(pompaAcik ? "ACIK" : "KAPALI");
  }
}