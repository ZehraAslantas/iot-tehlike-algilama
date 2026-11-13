#define GAZ_PIN 35

void setup() {
  Serial.begin(115200);
  Serial.println("MQ-2 isiniyor, ilk degerler anlamsiz olabilir...");
}

void loop() {
  int gaz = analogRead(GAZ_PIN);
  Serial.print("Gaz: ");
  Serial.println(gaz);
  delay(500);
}