#include <DHT.h>

#define DHTPIN 4
#define DHTTYPE DHT11

DHT dht(DHTPIN, DHTTYPE);

void setup() {
  Serial.begin(115200);
  dht.begin();
  Serial.println("DHT11 testi basladi");
}

void loop() {
  float sicaklik = dht.readTemperature();
  float nem = dht.readHumidity();

  if (isnan(sicaklik) || isnan(nem)) {
    Serial.println("DHT okunamadi! Baglantiyi kontrol et.");
  } else {
    Serial.print("Sicaklik: ");
    Serial.print(sicaklik);
    Serial.print(" C  |  Nem: ");
    Serial.print(nem);
    Serial.println(" %");
  }
  delay(2000);
}