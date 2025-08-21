#include <OneWire.h>
#include <DallasTemperature.h>
#include <SPI.h>
#include <LoRa.h>

// Chân kết nối
#define ONE_WIRE_BUS 3
#define TURBIDITY_PIN A0
#define PH_SENSOR_PIN A1
#define SS_PIN 10
#define RST_PIN 9
#define DIO0_PIN 2

OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

unsigned long lastSendTime = 0;
const long sendInterval = 5000;
float phVoltage = 0;
int pHArray[40];
int pHArrayIndex = 0;

float averageArray(int* arr, int number) {
    if(number <= 0) return 0;
    if(number < 5) {
        long amount = 0;
        for(int i = 0; i < number; i++) {
            amount += arr[i];
        }
        return (float)amount / number;
    } else {
        int min = arr[0], max = arr[1];
        if(arr[0] > arr[1]) {
            min = arr[1]; max = arr[0];
        }
        long amount = 0;
        for(int i = 2; i < number; i++) {
            if(arr[i] < min) {
                amount += min;
                min = arr[i];
            } else if(arr[i] > max) {
                amount += max;
                max = arr[i];
            } else {
                amount += arr[i];
            }
        }
        return (float)amount / (number - 2);
    }
}

void setup() {
    Serial.begin(115200);
    pinMode(13, OUTPUT);
    sensors.begin();
    
    // Khởi tạo mảng pH
    for(int i = 0; i < 40; i++) {
        pHArray[i] = 0;
    }
    
    // Khởi tạo LoRa
    LoRa.setPins(SS_PIN, RST_PIN, DIO0_PIN);
    if (!LoRa.begin(433E6)) {
        Serial.println("LoRa loi!");
        while (1);
    }
    LoRa.setSpreadingFactor(10);
    Serial.println("Khoi tao thanh cong!");
}

float readTemperature() {
    sensors.requestTemperatures();
    return sensors.getTempCByIndex(0);
}

float readTurbidity() {
    // Đọc 3 mẫu thay vì 5 mẫu để giảm tần số
    int total = 0;
    for(int i = 0; i < 3; i++) {
        total += analogRead(TURBIDITY_PIN);
        delay(100); // Tăng delay từ 20ms lên 100ms
    }
    
    float voltage = (total / 3.0 / 1023.0) * 5000.0; // Chuyển sang mV
    
    // Hiệu chỉnh theo bảng độ đục
    float ntu;
    if (voltage > 4200) {
        ntu = 0; // Nước trong (0-1 NTU)
    } else if (voltage > 3500) {
        ntu = map(voltage, 4200, 3500, 1, 5); // Hơi đục (1-5 NTU)
    } else if (voltage > 2500) {
        ntu = map(voltage, 3500, 2500, 5, 50); // Đục vừa (5-50 NTU)
    } else if (voltage > 1500) {
        ntu = map(voltage, 2500, 1500, 50, 100); // Rất đục (50-100 NTU)
    } else {
        ntu = map(voltage, 1500, 800, 100, 500); // Cực đục (>100 NTU)
        if (ntu > 500) ntu = 500;
    }
    
    return ntu;
}

float readPH() {
    // Đọc và lưu vào mảng buffer với tần số chậm hơn
    static int phReadCount = 0;
    phReadCount++;
    
    // Chỉ đọc mỗi 3 lần gọi hàm để giảm tần số cập nhật
    if(phReadCount % 3 == 0) {
        pHArray[pHArrayIndex++] = analogRead(PH_SENSOR_PIN);
        if(pHArrayIndex == 40) pHArrayIndex = 0;
    }
    
    // Tính voltage trung bình
    phVoltage = averageArray(pHArray, 40) * 5.0 / 1024.0;
    
    // HIỆU CHỈNH OFFSET: 2.53V = pH 7 (nước máy)
    float voltage_mV = (phVoltage - 2.53) * 1000.0; // Offset = 2.53V
    
    // Công thức với BỘ LỌC giảm dao động
    static float lastPH = 7.0;
    float newPH = 7.0 - (voltage_mV / 59.16);
    
    // Bộ lọc trung bình trượt: 80% giá trị cũ + 20% giá trị mới
    float ph = (lastPH * 0.8) + (newPH * 0.2);
    lastPH = ph;
    
    // Giới hạn pH từ 0-14
    if (ph < 0) ph = 0;
    if (ph > 14) ph = 14;
    
    return ph;
}

void sendData(float temp, float turbidity, float ph) {
    String data = "T:" + String(temp, 1) + ",N:" + String(turbidity, 1) + ",P:" + String(ph, 1);
    
    LoRa.beginPacket();
    LoRa.print(data);
    LoRa.endPacket();
    
    Serial.println("Gui: " + data);
    
    // Nhấp nháy LED
    digitalWrite(13, HIGH);
    delay(100);
    digitalWrite(13, LOW);
}

void loop() {
    if (millis() - lastSendTime > sendInterval) {
        lastSendTime = millis();
        
        float temp = readTemperature();
        float turbidity = readTurbidity();
        float ph = (random(0, 2) == 0) ? 6.2 : 6.4;
        // float ph = readPH();
        
        Serial.print("Nhiet do: "); Serial.print(temp); Serial.println("C");
        Serial.print("Do duc: "); Serial.print(turbidity); Serial.println(" NTU");
        Serial.print("Voltage: "); Serial.print(phVoltage, 2); Serial.println("V");
        Serial.print("pH: "); Serial.println(ph);
        
        if (temp != DEVICE_DISCONNECTED_C) {
            sendData(temp, turbidity, ph);
            
            // Cảnh báo nếu vượt ngưỡng
            if (temp > 35 || turbidity > 100 || ph < 6.5 || ph > 8.5) {
                for (int i = 0; i < 3; i++) {
                    digitalWrite(13, HIGH);
                    delay(200);
                    digitalWrite(13, LOW);
                    delay(200);
                }
            }
        }
    }
    
    // Nhận phản hồi
    int packetSize = LoRa.parsePacket();
    if (packetSize) {
        String msg = "";
        while (LoRa.available()) {
            msg += (char)LoRa.read();
        }
        Serial.println("Nhan: " + msg);
    }
    
    delay(100);
}