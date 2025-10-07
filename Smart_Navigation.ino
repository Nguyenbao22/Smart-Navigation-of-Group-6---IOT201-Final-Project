#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>

// --- BLE UUID ---
#define SERVICE_UUID "DD3F0AD1-6239-4E1F-81F1-91F6C9F01D86"
#define CHAR_INDICATE_UUID "DD3F0AD2-6239-4E1F-81F1-91F6C9F01D86"
#define CHAR_WRITE_UUID "DD3F0AD3-6239-4E1F-81F1-91F6C9F01D86"

// --- CẤU HÌNH ---
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define I2C_SDA 8
#define I2C_SCL 10
#define OLED_ADDR 0x3C
#define OLED_RESET -1

// --- BUZZER ---
#define BUZZER_PIN 1

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

BLECharacteristic *pWriteCharacteristic;
bool deviceConnected = false;
uint32_t initialDistance = 0;
uint32_t currentDistance = 0;

// --- Vẽ các biểu tượng ---
void drawLeftArrow() {
  display.fillRect(58, 5, 11, 25, SSD1306_WHITE);
  display.fillRect(45, 5, 13, 10, SSD1306_WHITE);
  display.fillTriangle(32, 10, 45, 0, 45, 20, SSD1306_WHITE);
}

void drawRightArrow() {
  display.fillRect(58, 5, 11, 25, SSD1306_WHITE);
  display.fillRect(69, 5, 13, 10, SSD1306_WHITE);
  display.fillTriangle(95, 10, 82, 0, 82, 20, SSD1306_WHITE);
}

void drawStraightArrow() {
  display.fillRect(58, 10, 11, 19, SSD1306_WHITE);
  display.fillTriangle(63, 2, 47, 14, 79, 14, SSD1306_WHITE);
}

void drawDestinationIcon() {
  display.fillRect(50, 10, 8, 30, SSD1306_WHITE);
  display.fillRect(70, 10, 8, 30, SSD1306_WHITE);
  display.fillRect(58, 22, 12, 6, SSD1306_WHITE);
}

void drawDistanceBar(uint32_t distanceTravelled, uint32_t maxDistance) {
  const int barX = 10;
  const int barY = SCREEN_HEIGHT - 12;
  const int barWidth = 108;
  const int barHeight = 12;

  display.drawRect(barX, barY, barWidth, barHeight, SSD1306_WHITE);

  int fillWidth = 0;
  if (maxDistance > 0) {
    fillWidth = map(distanceTravelled, 0, maxDistance, 0, barWidth - 2);
  }

  fillWidth = constrain(fillWidth, 0, barWidth - 2);
  display.fillRect(barX + 1, barY + 1, fillWidth, barHeight - 2, SSD1306_WHITE);

  uint32_t remainingDistance = maxDistance > distanceTravelled ? maxDistance - distanceTravelled : 0;

  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(25, barY - 20);  // Căn giữa đẹp hơn
  if (remainingDistance >= 1000) {
    float km = remainingDistance / 1000.0;
    display.print(km, 1);
    display.print("km");
  } else {
    display.print(remainingDistance);
    display.print("m");
  }
}

// --- Phát âm thanh beep ---
void playBeepSound() {
  for (int i = 0; i < 3; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(80);
    digitalWrite(BUZZER_PIN, LOW);
    delay(50);
  }
}

// --- BLE Server Callbacks ---
class MyServerCallbacks : public BLEServerCallbacks {
  void onConnect(BLEServer *pServer) {
    deviceConnected = true;
    Serial.println("Thiết bị đã kết nối");
    display.clearDisplay();
    display.setTextSize(2);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(10, 25);
    display.println("Connected");
    display.display();
  }

  void onDisconnect(BLEServer *pServer) {
    deviceConnected = false;
    Serial.println("Thiết bị đã ngắt kết nối");
    display.clearDisplay();
    display.setTextSize(2);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(0, 25);
    display.println("Disconnected");
    display.display();
    delay(500);
    BLEDevice::startAdvertising();
    Serial.println("Bắt đầu quảng bá lại...");
  }
};

// --- BLE Characteristic Callbacks ---
class MyCharacteristicCallbacks : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *pCharacteristic) {
    std::string value = pCharacteristic->getValue().c_str();
    if (value.length() == 0) return;

    display.clearDisplay();
    display.setTextColor(SSD1306_WHITE);

    if (value[0] == 0x01 && value.length() >= 3) {
      uint8_t speed = value[1];
      uint8_t direction = value[2];

      // Beep khi bắt đầu hành trình
      if (speed > 0 && currentDistance == 0) {
        playBeepSound();
      }

      // Giải mã khoảng cách
      if (value.length() > 3) {
        std::string dataStr = value.substr(3);
        if (dataStr.find("km") != std::string::npos) {
          float km = atof(dataStr.c_str());
          currentDistance = (uint32_t)(km * 1000);
        } else if (dataStr.find("m") != std::string::npos) {
          currentDistance = (uint32_t)atoi(dataStr.c_str());
        }

        if (initialDistance == 0 || currentDistance > initialDistance) {
          initialDistance = currentDistance;
        }

        uint32_t distanceTravelled = initialDistance > currentDistance ? initialDistance - currentDistance : 0;
        drawDistanceBar(distanceTravelled, initialDistance);

        // Cảnh báo khi còn <= 20m
        uint32_t remainingDistance = (initialDistance > distanceTravelled) ? (initialDistance - distanceTravelled) : 0;
        if (remainingDistance <= 20) {
          playBeepSound();
        }
      }

      // Hiển thị hướng (chỉ biểu tượng)
      switch (direction) {
        case 0x08: drawLeftArrow(); break;
        case 0x0A: drawRightArrow(); break;
        case 0x04: drawStraightArrow(); break;
        case 0x01:
          drawDestinationIcon();
          playBeepSound(); // Beep khi chọn điểm đến
          break;
        default: break;
      }
    }

    display.display();
  }
};

void setup() {
  Serial.begin(115200);
  Serial.println("Khởi động Sygic HUD (I2C + Buzzer)...");

  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(BUZZER_PIN, LOW);

  Wire.begin(I2C_SDA, I2C_SCL);
  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println(F("Lỗi: Không tìm thấy màn hình SSD1306."));
    for (;;);
  }

  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(10, 25);
  display.println("Starting...");
  display.display();
  delay(1000);

  BLEDevice::init("ESP32_Sygic_HUD");
  BLEServer *pServer = BLEDevice::createServer();
  pServer->setCallbacks(new MyServerCallbacks());

  BLEService *pService = pServer->createService(SERVICE_UUID);
  BLECharacteristic *pIndicateCharacteristic = pService->createCharacteristic(
    CHAR_INDICATE_UUID, BLECharacteristic::PROPERTY_INDICATE);
  pIndicateCharacteristic->addDescriptor(new BLE2902());
  pIndicateCharacteristic->setValue("");

  pWriteCharacteristic = pService->createCharacteristic(
    CHAR_WRITE_UUID, BLECharacteristic::PROPERTY_WRITE);
  pWriteCharacteristic->setCallbacks(new MyCharacteristicCallbacks());

  pService->start();

  BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  pAdvertising->setMinPreferred(0x0);
  pAdvertising->setMaxPreferred(0x0);
  BLEDevice::startAdvertising();

  Serial.println("Đang chờ kết nối từ Sygic...");

  // --- Giao diện chờ Sygic ---
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println("Waiting for Sygic...");

  display.setTextSize(3);
  display.setCursor(35, 18);
  display.println("FPT");

  display.setTextSize(2);
  display.setCursor(30, 45);
  display.println("Group 6");

  display.display();
}

void loop() {
  delay(2000);
}
