#include <WiFi.h>
#include <PubSubClient.h>
#include "DHT.h"

// 🧩 Cấu hình chân kết nối
#define DHTPIN 4
#define DHTTYPE DHT11
#define LED_PIN 2
#define FAN_PIN 5
#define RPWM_PIN 6   // BTS7960 RPWM
#define REN_PIN 7    // BTS7960 R_EN

// 🌐 WiFi và MQTT
const char* ssid = "123";
const char* password = "22223333";
const char* mqtt_server = "10.190.55.82"; // Địa chỉ IP của broker EMQX trong mạng LAN
const int mqtt_port = 1883;

// 🔧 Đối tượng
WiFiClient espClient;
PubSubClient client(espClient);
DHT dht(DHTPIN, DHTTYPE);

// 🕹️ Callback khi nhận tin MQTT
void callback(char* topic, byte* message, unsigned int length) {
  String msg;
  for (int i = 0; i < length; i++) msg += (char)message[i];

  Serial.print("📩 MQTT [");
  Serial.print(topic);
  Serial.print("] => ");
  Serial.println(msg);

  // Xử lý lệnh theo topic
  if (String(topic) == "home/led") {
    digitalWrite(LED_PIN, msg == "ON" ? HIGH : LOW);
  } 
  else if (String(topic) == "home/fan") {
    digitalWrite(FAN_PIN, msg == "ON" ? HIGH : LOW);
  } 
  else if (String(topic) == "home/pump") {
    if (msg == "ON") {
      digitalWrite(REN_PIN, HIGH);
      analogWrite(RPWM_PIN, 255);  // Chạy full tốc độ
    } else {
      digitalWrite(REN_PIN, LOW);
      analogWrite(RPWM_PIN, 0);    // Tắt bơm
    }
  }
}

// 🔁 Hàm tự động kết nối lại MQTT nếu mất kết nối
void reconnect() {
  while (!client.connected()) {
    Serial.print("🔄 Kết nối lại MQTT...");
    if (client.connect("ESP32Client")) {
      Serial.println("✅ Đã kết nối MQTT");
      // Đăng ký (subscribe) các topic cần nhận
      client.subscribe("home/led");
      client.subscribe("home/fan");
      client.subscribe("home/pump");
    } else {
      Serial.print("❌ Thất bại, mã lỗi: ");
      Serial.print(client.state());
      Serial.println(" → thử lại sau 3 giây");
      delay(3000);
    }
  }
}

// ⚙️ Setup ban đầu
void setup() {
  Serial.begin(115200);

  pinMode(LED_PIN, OUTPUT);
  pinMode(FAN_PIN, OUTPUT);
  pinMode(RPWM_PIN, OUTPUT);
  pinMode(REN_PIN, OUTPUT);

  digitalWrite(LED_PIN, LOW);
  digitalWrite(FAN_PIN, LOW);
  analogWrite(RPWM_PIN, 0);
  digitalWrite(REN_PIN, LOW);

  dht.begin();

  // Kết nối WiFi
  Serial.print("🔌 Kết nối WiFi tới ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n📶 WiFi đã kết nối!");
  Serial.print("IP ESP32: ");
  Serial.println(WiFi.localIP());

  // Cấu hình MQTT
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);
}

// 🚀 Vòng lặp chính
void loop() {
  if (!client.connected()) reconnect();
  client.loop();

  // Đọc DHT11 mỗi 5 giây
  static unsigned long lastMsg = 0;
  unsigned long now = millis();

  if (now - lastMsg > 5000) {
    lastMsg = now;

    float h = dht.readHumidity();
    float t = dht.readTemperature();

    if (!isnan(h) && !isnan(t)) {
      String payload = "{\"temperature\": " + String(t, 1) + ", \"humidity\": " + String(h, 1) + "}";
      client.publish("home/sensor", payload.c_str());
      Serial.println("📤 Gửi dữ liệu: " + payload);
    } else {
      Serial.println("⚠️ Lỗi đọc DHT11!");
    }
  }
}
