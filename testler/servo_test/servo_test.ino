#define ROLE_PIN 26

void setup() {
  Serial.begin(115200);
  pinMode(ROLE_PIN, OUTPUT);
}

void loop() {
  digitalWrite(ROLE_PIN, LOW);
  Serial.println("Pin LOW");
  delay(2000);

  digitalWrite(ROLE_PIN, HIGH);
  Serial.println("Pin HIGH");
  delay(2000);
}