#define BLYNK_TEMPLATE_ID "TMPL65_yHpAiK"
#define BLYNK_TEMPLATE_NAME "IOT BaseFarm"
#define BLYNK_AUTH_TOKEN "xRd0sDuPYqFjPI1ZSHRr7Bd1cJq3fH2Y"

#include <WiFi.h>
#include <BlynkSimpleEsp32.h>
#include <Adafruit_Sensor.h>
#include <DHT.h>

// ================= WiFi Configuration =================
char ssid[] = "Tao";
char pass[] = "21012019";
//char ssid[] = "DESKTOP-O9UIQE5 8829";
//char pass[] = "u3L9385#";

// ================= Sensor Configuration =================
#define DHTPIN 4
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// ================= Blynk Virtual Pins =================
#define VIRTUAL_PIN_TEMP V0
#define VIRTUAL_PIN_HUMID V1
#define VIRTUAL_PIN_SOIL V2
#define VIRTUAL_PIN_RAIN V3
#define VIRTUAL_PIN_LDR V4
#define VIRTUAL_PIN_PUMP V5
#define VIRTUAL_PIN_SERVO V6
#define VIRTUAL_PIN_MODE V7

// ================= Relay Configuration =================
const int RELAY_PIN = 25;            // GPIO nối với relay
const bool RELAY_ACTIVE_LOW = true;  // true nếu relay kích mức LOW
const int SOIL_ON_THRESHOLD  = 30;   // ≤30%: bật bơm
const int SOIL_OFF_THRESHOLD = 60;   // ≥60%: tắt bơm

// ================= Global Variables =================
bool pumpOn = false;
int lastSoil = -1;
bool manualMode = false;   // 0 = Auto, 1 = Manual

// ================= Timing Variables =================
unsigned long lastSendTime = 0;
const unsigned long sendInterval = 15000;  // 15 seconds

// ================= Helper: Điều khiển relay =================
void applyRelay(bool on) {
  pumpOn = on;
  if (RELAY_ACTIVE_LOW)
    digitalWrite(RELAY_PIN, on ? LOW : HIGH);
  else
    digitalWrite(RELAY_PIN, on ? HIGH : LOW);

  // Đồng bộ nút trên Blynk
  Blynk.virtualWrite(VIRTUAL_PIN_PUMP, pumpOn ? 1 : 0);

  Serial.print("💧 Pump: ");
  Serial.println(pumpOn ? "ON" : "OFF");
}

// ================= BLYNK HANDLERS =================
// 🔘 Nút điều khiển bơm
BLYNK_WRITE(VIRTUAL_PIN_PUMP) {
  int req = param.asInt(); // 0 hoặc 1
  Serial.print("🔘 Yêu cầu bơm: ");
  Serial.println(req);

  if (manualMode) {
    applyRelay(req == 1);
  } else {
    // Ở Auto, bỏ qua lệnh thủ công
    Blynk.virtualWrite(VIRTUAL_PIN_PUMP, pumpOn ? 1 : 0);
  }
}

// 🔁 Chuyển chế độ Auto / Manual
BLYNK_WRITE(VIRTUAL_PIN_MODE) {
  manualMode = (param.asInt() == 1);
  Serial.print("🔧 Chế độ: ");
  Serial.println(manualMode ? "MANUAL" : "AUTO");

  // Khi chuyển sang Auto, kiểm tra lại soil để bật/tắt bơm ngay
  if (!manualMode && lastSoil >= 0) {
    if (lastSoil <= SOIL_ON_THRESHOLD)
      applyRelay(true);
    else if (lastSoil >= SOIL_OFF_THRESHOLD)
      applyRelay(false);
  }

  // Cập nhật trạng thái bơm trên Blynk
  Blynk.virtualWrite(VIRTUAL_PIN_PUMP, pumpOn ? 1 : 0);
}

// ================= Setup =================
void setup() {
  Serial.begin(9600);
  Serial2.begin(9600, SERIAL_8N1, 16, 17);  // TX=16, RX=17

  dht.begin();

  // **Khởi tạo relay**
  pinMode(RELAY_PIN, OUTPUT);
  if (RELAY_ACTIVE_LOW)
    digitalWrite(RELAY_PIN, HIGH);  // tắt relay lúc khởi động
  else
    digitalWrite(RELAY_PIN, LOW);
  pumpOn = false;

  Serial.println("Đang kết nối WiFi...");
  WiFi.begin(ssid, pass);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    if (++attempts > 20) {
      Serial.println("\n❌ Không thể kết nối WiFi!");
      break; // tiếp tục chạy (Blynk sẽ cố reconnect)
    }
  }

  if (WiFi.status() == WL_CONNECTED) Serial.println("\n✅ WiFi đã kết nối!");
  else Serial.println("\n⚠️ WiFi chưa kết nối (tiếp tục, Blynk sẽ cố reconnect).");

  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);
  Serial.println("🚀 ESP32 đã sẵn sàng.");
}

// ================= LOOP =================
void loop() {
  Blynk.run(); // luôn xử lý event Blynk

  // 🧭 Nhận dữ liệu cảm biến từ UNO
  if (Serial2.available()) {
    String data = Serial2.readStringUntil('\n');
    data.trim();
    if (data.length() > 0) {
      Serial.print("📨 Dữ liệu từ UNO: ");
      Serial.println(data);
      handleUNOData(data);
    }
  }

  // ⏱️ Gửi dữ liệu DHT mỗi 15 giây (dùng millis, KHÔNG dùng delay)
  unsigned long currentMillis = millis();
  if (currentMillis - lastSendTime >= sendInterval) {
    lastSendTime = currentMillis;
    sendDHTData();
  }
}

// ================= GỬI DỮ LIỆU DHT =================
void sendDHTData() {
  float temperature = dht.readTemperature();
  float humidity = dht.readHumidity();

  if (isnan(temperature) || isnan(humidity)) {
    Serial.println("⚠️ Lỗi đọc DHT11!");
    return;
  }

  Serial2.print(temperature);
  Serial2.print(",");
  Serial2.println(humidity);

  Serial.print("🌡️ Gửi: ");
  Serial.print(temperature);
  Serial.print("°C, ");
  Serial.print(humidity);
  Serial.println("%");

  Blynk.virtualWrite(VIRTUAL_PIN_TEMP, temperature);
  Blynk.virtualWrite(VIRTUAL_PIN_HUMID, humidity);
}

// ================= XỬ LÝ DỮ LIỆU TỪ UNO =================
void handleUNOData(String data) {
  int values[4];
  int index = 0;

  while (data.length() > 0 && index < 4) {
    int commaIndex = data.indexOf(',');
    if (commaIndex == -1) {
      values[index++] = data.toInt();
      break;
    } else {
      values[index++] = data.substring(0, commaIndex).toInt();
      data = data.substring(commaIndex + 1);
    }
  }

  if (index == 4) {
    int ldrValue = values[0];
    int rainPercentage = values[1];
    int isRaining = values[2];
    int soilPercentage = values[3];

    // **CẬP NHẬT lastSoil để AUTO hoạt động**
    lastSoil = soilPercentage;

    Serial.print("💡 Ánh sáng: "); Serial.println(ldrValue);
    Serial.print("🌧️ Mưa (%): "); Serial.println(rainPercentage);
    Serial.print("🌦️ Có mưa (1/0): "); Serial.println(isRaining);
    Serial.print("🌱 Độ ẩm đất (%): "); Serial.println(soilPercentage);

    Blynk.virtualWrite(VIRTUAL_PIN_LDR, ldrValue);
    Blynk.virtualWrite(VIRTUAL_PIN_RAIN, rainPercentage);
    Blynk.virtualWrite(VIRTUAL_PIN_SOIL, soilPercentage);

    // **AUTO logic:** nếu đang Auto thì bật/tắt bơm ngay theo ngưỡng
    if (!manualMode) {
      if (soilPercentage <= SOIL_ON_THRESHOLD) {
        applyRelay(true);
      } else if (soilPercentage >= SOIL_OFF_THRESHOLD) {
        applyRelay(false);
      }
      // nếu ở giữa 2 ngưỡng thì giữ nguyên trạng thái
    }
  } else {
    Serial.println("⚠️ Lỗi định dạng dữ liệu từ UNO!");
  }
}
