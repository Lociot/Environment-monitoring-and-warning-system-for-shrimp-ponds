#include <SoftwareSerial.h>

// Định nghĩa chân UART cho ESP8266
// D1 tương ứng với GPIO5 trên ESP8266
#define RX_PIN 5  // GPIO5 (D1) kết nối với TX của ESP32

SoftwareSerial espSerial(RX_PIN, -1); // Chỉ sử dụng RX để nhận simplex
String receivedData = "";
boolean newData = false;

// Biến lưu dữ liệu nhận được
float temperature = 0;
float turbidity = 0;
float pH = 0;
bool warning = false;

void setup() {
  Serial.begin(921600);  // Debug
  espSerial.begin(921600);  // Giao tiếp với ESP32
  
  Serial.println("ESP8266 Slave khoi dong");
  Serial.println("Dang cho du lieu tu ESP32...");
}

void loop() {
  // Đọc dữ liệu từ ESP32
  while (espSerial.available() > 0) {
    char c = espSerial.read();
    receivedData += c;
    
    // Kiểm tra ký tự kết thúc của gói tin
    if (c == '#') {
      newData = true;
    }
  }
  
  // Xử lý dữ liệu khi nhận đủ một gói
  if (newData) {
    Serial.print("Nhan duoc: ");
    Serial.println(receivedData);
    
    // Kiểm tra xem có phải là thông báo lỗi
    if (receivedData.indexOf("ERROR:") != -1) {
      Serial.println("Canh bao: Mat ket noi voi Node!");
    }
    else if (receivedData.startsWith("T:")) {
      // Phân tích dữ liệu
      int tempIndex = receivedData.indexOf("T:");
      int ntuIndex = receivedData.indexOf("N:");
      int phIndex = receivedData.indexOf("P:");
      int warnIndex = receivedData.indexOf("W:");

      if (tempIndex != -1 && ntuIndex != -1 && phIndex != -1 && warnIndex != -1) {
        String tempStr = receivedData.substring(tempIndex + 2, receivedData.indexOf(',', tempIndex));
        String ntuStr = receivedData.substring(ntuIndex + 2, receivedData.indexOf(',', ntuIndex));
        String phStr = receivedData.substring(phIndex + 2, receivedData.indexOf(',', phIndex));
        String warnStr = receivedData.substring(warnIndex + 2, receivedData.indexOf('#'));

        temperature = tempStr.toFloat();
        turbidity = ntuStr.toFloat();
        pH = phStr.toFloat();
        warning = (warnStr == "1");

      }
    }
    
    // Reset dữ liệu để đọc gói tiếp theo
    receivedData = "";
    newData = false;
  }
}