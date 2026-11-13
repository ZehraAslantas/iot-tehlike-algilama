#define TOPRAK_PIN 32

void setup() {
  Serial.begin(115200);
}

void loop() {
  int toprak = analogRead(TOPRAK_PIN);
  Serial.print("Toprak nemi (ham): ");
  Serial.println(toprak);
  delay(500);
}