#include <Arduino.h>
#include <WiFi.h>
#include <ESP_Mail_Client.h>

// ====== CẤU HÌNH WI-FI (CHỈ DÙNG BĂNG TẦN 2.4GHz) ======
#define WIFI_SSID     "WIFI_NAME"
#define WIFI_PASSWORD "WIFI_PASSWORD"

// ====== CẤU HÌNH GMAIL SMTP ======
#define SMTP_HOST       "smtp.gmail.com"
#define SMTP_PORT       465
#define AUTHOR_EMAIL    "AUTHOR_EMAIL"
#define AUTHOR_PASSWORD "AUTHOR_PASSWORD" // Mật khẩu ứng dụng 16 ký tự
#define RECIPIENT_EMAIL "CLIENT_EMAIL"

// ====== CẤU HÌNH PHẦN CỨNG ======
const int ALARM_PIN = 13;                 // Chân D13 nối sau cầu phân áp từ chân 3 NE555
const unsigned long COOLDOWN_MS = 30000;  // Giãn cách tối thiểu 30 giây giữa 2 lần gửi mail

SMTPSession smtp;
bool lastAlarmState = LOW;
bool hasSentMail = false;
unsigned long lastMailTime = 0;

// Hàm in trạng thái gửi mail lên Serial Monitor
void smtpCallback(SMTP_Status status) {
  Serial.println(status.info());
}

// Hàm kết nối lại Wi-Fi nếu bị rớt mạng
bool ensureWiFiConnected() {
  if (WiFi.status() == WL_CONNECTED) return true;

  Serial.print("Dang ket noi Wi-Fi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 15000) {
    delay(500);
    Serial.print(".");
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("Da ket noi Wi-Fi! IP: ");
    Serial.println(WiFi.localIP());
    return true;
  }

  Serial.println("Loi: Khong ket noi duoc Wi-Fi.");
  return false;
}

// Hàm gửi Email cảnh báo
bool sendAlertEmail() {
  if (!ensureWiFiConnected()) return false;

  Session_Config config;
  config.server.host_name = SMTP_HOST;
  config.server.port = SMTP_PORT;
  config.login.email = AUTHOR_EMAIL;
  config.login.password = AUTHOR_PASSWORD;
  config.login.user_domain = "";

  // Đồng bộ giờ NTP (múi giờ Việt Nam GMT+7) để tránh lỗi SSL
  config.time.ntp_server = F("pool.ntp.org,time.nist.gov");
  config.time.gmt_offset = 7;
  config.time.day_light_offset = 0;

  SMTP_Message message;
  message.sender.name = F("He thong bao dong Laser");
  message.sender.email = AUTHOR_EMAIL;
  message.subject = F("[CANH BAO] Phat hien xam nhap / Cat tia Laser!");
  message.addRecipient(F("Nguoi nhan"), RECIPIENT_EMAIL);

  String textMsg =
      "CANH BAO AN NINH!\n\n"
      "He thong bao dong Laser vua kich hoat (tia laser bi che hoac cong tac cua bi mo).\n"
      "Vui long kiem tra khu vuc bao ve ngay lap tuc.";
  message.text.content = textMsg.c_str();
  message.text.charSet = "utf-8";
  message.text.transfer_encoding = Content_Transfer_Encoding::enc_7bit;

  smtp.debug(0); // Đổi thành 1 nếu muốn xem log chi tiết quá trình SMTP
  smtp.callback(smtpCallback);

  if (!smtp.connect(&config)) {
    Serial.printf("Loi ket noi SMTP: %s\n", smtp.errorReason().c_str());
    return false;
  }

  if (!MailClient.sendMail(&smtp, &message)) {
    Serial.printf("Loi gui Email: %s\n", smtp.errorReason().c_str());
    return false;
  }

  Serial.println("=> Da gui Email canh bao thanh cong!");
  return true;
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  // Dùng INPUT (không dùng INPUT_PULLDOWN) để không làm lệch tỷ lệ cầu phân áp 10k/20k
  pinMode(ALARM_PIN, INPUT);

  MailClient.networkReconnect(true);
  ensureWiFiConnected();

  Serial.println("He thong giam sat ESP32 san sang...");
}

void loop() {
  int reading = digitalRead(ALARM_PIN);

  // Phát hiện sườn lên (từ LOW chuyển sang HIGH khi NE555 bắt đầu kích)
  if (reading == HIGH && lastAlarmState == LOW) {
    delay(150); // Chống nhiễu xung thoáng qua từ cuộn dây rơ-le

    if (digitalRead(ALARM_PIN) == HIGH) {
      unsigned long now = millis();
      if (!hasSentMail || (now - lastMailTime >= COOLDOWN_MS)) {
        Serial.println("Phat hien bao dong! Dang gui Email...");
        if (sendAlertEmail()) {
          hasSentMail = true;
          lastMailTime = millis();
        }
      } else {
        Serial.println("Dang trong thoi gian gian cach 30s, bo qua gui mail lap.");
      }
      lastAlarmState = HIGH;
    }
  } else if (reading == LOW) {
    lastAlarmState = LOW;
  }

  delay(20);
}
