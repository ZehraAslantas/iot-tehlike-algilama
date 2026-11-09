#include <ESP32Servo.h>   // ESP32 için servo kütüphanesi

#define SERVO_PIN 18

Servo servo;              // Servo nesnesi oluştur

void setup() {
  servo.attach(SERVO_PIN);   // Servoyu GPIO 18'e bağla
}

void loop() {
  servo.write(0);     // 0 dereceye dön
  delay(1000);
  servo.write(90);    // 90 dereceye dön
  delay(1000);
  servo.write(180);   // 180 dereceye dön
  delay(1000);
}