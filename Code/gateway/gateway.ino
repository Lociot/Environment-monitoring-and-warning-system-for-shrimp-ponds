#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <HardwareSerial.h>

// Định nghĩa các chân ESP32
#define SS_PIN 5      // GPIO5 cho NSS
#define RST_PIN 14    // GPIO14 cho RST
#define DIO0_PIN 2    // GPIO2 cho DIO0

// LED báo
#define LED_PIN 13    // GPIO13 cho LED

// Định nghĩa chân UART cho ESP32 -> ESP8266 (Simplex)
#define TXD2_PIN 17   // GPIO17 cho TX2 gửi đến ESP8266

// Khởi tạo UART2 cho giao tiếp simplex
HardwareSerial SerialESP(2); // Sử dụng UART2

// Khởi tạo LCD (địa chỉ I2C 0x27, 20 cột, 4 dòng)
LiquidCrystal_I2C lcd(0x27, 20, 4);

// Biến lưu dữ liệu
float temperature = 0;
float turbidity = 0;
float pH = 0;
bool warning = false;
unsigned long lastDataTime = 0;
unsigned long lastUartSendTime = 0;  // Thời gian gửi UART gần nhất

void setup() {
    Serial.begin(115200);
    Serial.println("LoRa Gateway (ESP32)");
    
    pinMode(LED_PIN, OUTPUT);
    
    // Khởi tạo UART cho giao tiếp với ESP8266 (chỉ TX - simplex)
    SerialESP.begin(9600, SERIAL_8N1, -1, TXD2_PIN);
    Serial.println("Khoi tao UART simplex thanh cong");
    
    // Khởi tạo LCD
    Wire.begin();
    lcd.begin();
    lcd.backlight();
    lcd.setCursor(0, 0);
    lcd.print("Gateway khoi dong...");
 // Khởi tạo SPI với các chân mặc định của ESP32
    SPI.begin(18, 19, 23, 5); // SCK, MISO, MOSI, SS
// Giới hạn tốc độ SPI xuống 8MHz (tốc độ an toàn cho LoRa)
    SPI.setFrequency(8E6);
    LoRa.setPins(SS_PIN, RST_PIN, DIO0_PIN);
    
    if (!LoRa.begin(433E6)) {
        Serial.println("Khoi tao LoRa that bai!");
        lcd.setCursor(0, 1);
        lcd.print("Loi LoRa!");
        while (1);
    }
    
    LoRa.setSpreadingFactor(10);
    LoRa.setSignalBandwidth(125E3);
    LoRa.setCodingRate4(5);
    LoRa.crc();
    
    Serial.println("Khoi tao LoRa thanh cong!");
    lcd.clear();
    lcd.setCursor(0, 0);
    lcd.print("LoRa Gateway");
    lcd.setCursor(0, 1);
    lcd.print("Dang cho du lieu...");
    
    // Báo hiệu khởi động thành công
    digitalWrite(LED_PIN, HIGH);
    delay(1000);
    digitalWrite(LED_PIN, LOW);
}

void displayData() {
    lcd.clear();
    
    // Dòng 1: Tiêu đề và thời gian
    lcd.setCursor(2, 0);
    lcd.print("He thong giam sat");
    
    // Dòng 2: Nhiệt độ
    lcd.setCursor(0, 1);
    lcd.print("Nhiet do: ");
    lcd.print(temperature, 1);
    lcd.print("C");
    
    // Dòng 3: Độ đục
    lcd.setCursor(0, 2);
    lcd.print("Do duc: ");
    lcd.print(turbidity, 1);
    
    // Dòng 4: pH và cảnh báo
    lcd.setCursor(0, 3);
    lcd.print("pH: ");
    lcd.print(pH, 2);
    
    // Hiển thị cảnh báo nếu cần
    if (warning) {
        lcd.setCursor(11, 3);
        lcd.print("CANH BAO!");
        
        // Nhấp nháy LED cảnh báo
        digitalWrite(LED_PIN, HIGH);
        delay(200);
        digitalWrite(LED_PIN, LOW);
    }
}

// Hàm gửi dữ liệu qua UART đến ESP8266
void sendDataToESP8266() {
    // Tạo chuỗi dữ liệu theo định dạng: "T:xx.x,N:xx.x,P:xx.xx,W:x#"
    // Trong đó W là trạng thái cảnh báo (0 hoặc 1)
    String dataPacket = "T:" + String(temperature, 1) + 
                       ",N:" + String(turbidity, 1) + 
                       ",P:" + String(pH, 2) + 
                       ",W:" + String(warning ? 1 : 0) + 
                       "#";
    
    // Gửi dữ liệu qua UART đến ESP8266
    SerialESP.print(dataPacket);
    
    // In thông tin debug
    Serial.print("GUI UART: ");
    Serial.println(dataPacket);
}

void loop() {
    // Kiểm tra có gói tin nhận được không
    int packetSize = LoRa.parsePacket();
    if (packetSize) {
        String incoming = "";
        while (LoRa.available()) {
            incoming += (char)LoRa.read();
        }
        Serial.println("Nhan duoc: " + incoming);
        
        // Phân tích dữ liệu nhận được
        if (incoming.startsWith("T:")) {
            lastDataTime = millis();
            
            // Tìm các dấu phân cách
            int tempIndex = incoming.indexOf("T:");
            int ntuIndex = incoming.indexOf("N:");
            int phIndex = incoming.indexOf("P:");

            if (tempIndex != -1 && ntuIndex != -1 && phIndex != -1) {
                String tempStr = incoming.substring(tempIndex + 2, incoming.indexOf(',', tempIndex));
                String ntuStr = incoming.substring(ntuIndex + 2, incoming.indexOf(',', ntuIndex));
                String phStr = incoming.substring(phIndex + 2);

                temperature = tempStr.toFloat();
                turbidity = ntuStr.toFloat();
                pH = phStr.toFloat();

                // Kiểm tra cảnh báo
                warning = (temperature > 35.0 || turbidity > 30 || pH < 6.5 || pH > 8.5);
                
                // Hiển thị dữ liệu trên LCD
                displayData();
                
                // Gửi dữ liệu qua UART đến ESP8266
                sendDataToESP8266();
                lastUartSendTime = millis();
                
                // Gửi ACK (tùy chọn)
                LoRa.beginPacket();
                LoRa.print("ACK");
                LoRa.endPacket();
                
                // In dữ liệu lên Serial
                Serial.print("Nhiet do: "); Serial.print(temperature); Serial.println(" C");
                Serial.print("Do duc: "); Serial.print(turbidity); Serial.println(" NTU");
                Serial.print("pH: "); Serial.println(pH, 2);
                Serial.println(warning ? "CANH BAO!" : "Binh thuong");
            }
        }
    }
    
    // Kiểm tra mất kết nối
    if (millis() - lastDataTime > 30000 && lastDataTime > 0) {
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Mat ket noi!");
        lcd.setCursor(0, 1);
        lcd.print("Kiem tra Node");
        lcd.setCursor(0, 2);
        lcd.print("Lan nhan cuoi:");
        lcd.setCursor(0, 3);
        long seconds = (millis() - lastDataTime) / 1000;
        lcd.print(seconds);
        lcd.print(" giay truoc");
        
        // Nhấp nháy LED báo lỗi
        digitalWrite(LED_PIN, HIGH);
        delay(500);
        digitalWrite(LED_PIN, LOW);
        delay(500);
        
        // Gửi thông báo mất kết nối qua UART
        if (millis() - lastUartSendTime > 5000) {  // Gửi 5 giây một lần
            SerialESP.print("ERROR:DISCONNECTED#");
            lastUartSendTime = millis();
        }
    }
    
    delay(100);
}