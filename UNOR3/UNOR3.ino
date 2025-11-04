#include <Servo.h>
#include <SoftwareSerial.h>

#define LDR_PIN A0   // Cảm biến quang trở ở chân A0
#define SERVO_PIN 6  // Servo SG90 ở chân D6
#define RAIN_SENSOR_PIN A1
#define RAIN_DIGITAL_PIN 4
#define SOIL_SENSOR_PIN A2  // Cảm biến độ ẩm đất
#define RELAY_PIN 7         // Relay điều khiển máy bơm

Servo myServo;
SoftwareSerial Serial1(10, 11);  // TX=10, RX=11 (Kết nối ESP32)
bool manualMode = false;         // true = điều khiển thủ công từ Blynk

void setup() {
  pinMode(RELAY_PIN, OUTPUT);
  Serial.begin(9600);
  Serial1.begin(9600);
  myServo.attach(SERVO_PIN);
  pinMode(RAIN_DIGITAL_PIN, INPUT);
  myServo.write(90);
  digitalWrite(RELAY_PIN, HIGH);  // Ban đầu tắt bơm
}

unsigned long lastSendTime = 0;
const unsigned long sendInterval = 10000;  // 10 giây

void loop() {
  // 🧠 1️⃣ LUÔN kiểm tra xem có dữ liệu từ ESP32 không
  if (Serial1.available()) {
    String command = Serial1.readStringUntil('\n');
    command.trim();

    Serial.print("📩 Received from ESP: ");
    Serial.println(command);

    if (command.startsWith("STATE,")) {
      int modeIndex = command.indexOf("MODE=");
      int pumpIndex = command.indexOf("PUMP=");
      int servoIndex = command.indexOf("SERVO=");

      if (modeIndex == -1 || pumpIndex == -1 || servoIndex == -1) {
        Serial.println("⚠️ Lỗi định dạng STATE từ ESP!");
      } else {
        int modeVal = command.substring(modeIndex + 5, command.indexOf(",PUMP=")).toInt();
        int pumpVal = command.substring(pumpIndex + 5, command.indexOf(",SERVO=")).toInt();
        int servoVal = command.substring(servoIndex + 6).toInt();

        manualMode = (modeVal == 1);
        Serial.println(manualMode ? "🔧 MODE = MANUAL" : "🤖 MODE = AUTO");

        // Nếu đang ở chế độ Manual → thực thi lệnh bơm và servo
        if (manualMode) {
          digitalWrite(RELAY_PIN, pumpVal == 1 ? LOW : HIGH);
          myServo.write(servoVal);
          Serial.print("💧 Pump: ");
          Serial.println(pumpVal == 1 ? "ON" : "OFF");
          Serial.print("⚙️ Servo: ");
          Serial.print(servoVal);
          Serial.println("°");
        }
      }
    } else {
      Serial.println("ℹ️ Lệnh không hợp lệ hoặc không phải STATE.");
    }
  }

  unsigned long currentMillis = millis();
  if (currentMillis - lastSendTime >= sendInterval) {
    lastSendTime = currentMillis;

    int ldrValue = analogRead(LDR_PIN);
    int rainValue = analogRead(RAIN_SENSOR_PIN);
    int rainPercentage = map(rainValue, 0, 1023, 100, 0);
    int isRaining = digitalRead(RAIN_DIGITAL_PIN);
    int soilValue = analogRead(SOIL_SENSOR_PIN);
    int soilPercentage = map(soilValue, 0, 1023, 100, 0);

    Serial.print(ldrValue);
    Serial.print(",");
    Serial.print(rainPercentage);
    Serial.print(",");
    Serial.print(isRaining);
    Serial.print(",");
    Serial.println(soilPercentage);

    if (!manualMode) {
      if (isRaining == LOW) {
        digitalWrite(RELAY_PIN, HIGH);
      } else {
        digitalWrite(RELAY_PIN, soilPercentage <= 30 ? LOW : HIGH);
      }

      if (ldrValue > 300) myServo.write(0);
      else if (ldrValue < 150) myServo.write(180);
      else myServo.write(90);
    }
  }
}
