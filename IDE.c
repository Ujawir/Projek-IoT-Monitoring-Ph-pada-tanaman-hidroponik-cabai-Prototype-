#include <WiFi.h>
#include <WiFiClient.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <Wire.h>

// ===== KONFIGURASI WIFI =====
char ssid[] = "KEPUTIH_5G"; 
char pass[] = "watermelon"; 

// ===== KONFIGURASI PIN =====
const int PIN_POTENTIOMETER_PH = 34;
const int PIN_POTENTIOMETER_SUHU = 35; // Jika suhu dari potensiometer
const int PIN_LED_PH_UP = 23;
const int PIN_LED_PH_DOWN = 18;
const int PIN_LED_TEMP_HEAT = 19;
const int PIN_LED_TEMP_COOL = 15;

// ===== PARAMETER IDEAL TANAMAN CABAI =====
const float PH_IDEAL_MIN = 6.0;
const float PH_IDEAL_MAX = 6.5;
const float SUHU_IDEAL_MIN = 18.0;
const float SUHU_IDEAL_MAX = 25.0;
const float PH_KRITIS_LOW = 5.0;

// ===== VARIABEL SENSOR =====
int nilaiPotensioPH = 0;
int nilaiPotensioSuhu = 0; 
float nilaiPHSimulasi = 0.0;
float suhu = 0.0;
float kelembaban = 0.0; 
String statusPH = "NORMAL";
String statusSuhu = "NORMAL";

// ===== KONFIGURASI MQTT MAQIATTO =====
const char* mqtt_server = "maqiatto.com";
const int mqtt_port = 1883;
const char* mqtt_username = ""; 
const char* mqtt_password = "";         
const char* mqtt_topic_ph = "uzairheebat@gmail.com/pH";       
const char* mqtt_topic_suhu = "uzairheebat@gmail.com/Suhu Air"; 
const char* mqtt_client_id = "ESP32_Hidroponik_Client_Bintang"; 

WiFiClient espClient;
PubSubClient client(espClient);

// ===== TIMER =====
unsigned long lastMqttPublishTime = 0;
const unsigned long mqttPublishInterval = 500;

// ===== FUNGSI CALLBACK MQTT =====
void callback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Pesan diterima di topik: ");
  Serial.println(topic);
  Serial.print("Pesan: ");
  for (int i = 0; i < length; i++) {
    Serial.print((char)payload[i]);
  }
  Serial.println();
}

// ===== FUNGSI KONEKSI MQTT =====
void reconnectMQTT() {
  while (!client.connected()) {
    Serial.print("Mencoba koneksi MQTT ke Maqiatto...");
    if (client.connect(mqtt_client_id, mqtt_username, mqtt_password)) {
      Serial.println("terhubung!");
      client.subscribe(mqtt_topic_ph);
      client.subscribe(mqtt_topic_suhu);
      Serial.println("Berlangganan topik pH dan Suhu Air (jika ada command)");
    } else {
      Serial.print("gagal, rc=");
      Serial.print(client.state());
      Serial.println(" coba lagi dalam 5 detik");
      delay(5000);
    }
  }
}

// ===== FUNGSI PUBLISH DATA PH =====
void publishPHData() {
  if (!client.connected()) {
    reconnectMQTT();
    if (!client.connected()) return;
  }

  if (isnan(nilaiPHSimulasi)) {
    Serial.println("Data pH tidak valid");
    return;
  }

  DynamicJsonDocument jsonPH(256);
  jsonPH["ph"] = nilaiPHSimulasi;
  jsonPH["status"] = statusPH;
  jsonPH["led_ph_up"] = digitalRead(PIN_LED_PH_UP);
  jsonPH["led_ph_down"] = digitalRead(PIN_LED_PH_DOWN);

  bool currentPhIdeal = (nilaiPHSimulasi >= PH_IDEAL_MIN && nilaiPHSimulasi <= PH_IDEAL_MAX);
  jsonPH["phIdeal"] = currentPhIdeal;

  String jsonStringPH;
  serializeJson(jsonPH, jsonStringPH);

  Serial.print("Publish pH: ");
  Serial.println(jsonStringPH);

  if (client.publish(mqtt_topic_ph, jsonStringPH.c_str())) {
    Serial.println("✓ Data pH berhasil dipublikasikan");
  } else {
    Serial.println("✗ Gagal memublikasikan data pH");
  }
}

// ===== FUNGSI PUBLISH DATA SUHU =====
void publishSuhuData() {
  if (!client.connected()) {
    reconnectMQTT();
    if (!client.connected()) return;
  }

  if (isnan(suhu)) {
    Serial.println("Data suhu tidak valid");
    return;
  }

  DynamicJsonDocument jsonSuhu(256);
  jsonSuhu["suhu"] = suhu;
  jsonSuhu["kelembaban"] = kelembaban;
  jsonSuhu["status"] = statusSuhu;
  jsonSuhu["led_temp_heat"] = digitalRead(PIN_LED_TEMP_HEAT);
  jsonSuhu["led_temp_cool"] = digitalRead(PIN_LED_TEMP_COOL);

  bool currentSuhuIdeal = (suhu >= SUHU_IDEAL_MIN && suhu <= SUHU_IDEAL_MAX && !isnan(suhu));
  jsonSuhu["suhuIdeal"] = currentSuhuIdeal;

  String jsonStringSuhu;
  serializeJson(jsonSuhu, jsonStringSuhu);

  Serial.print("Publish Suhu: ");
  Serial.println(jsonStringSuhu);

  if (client.publish(mqtt_topic_suhu, jsonStringSuhu.c_str())) {
    Serial.println("✓ Data Suhu berhasil dipublikasikan");
  } else {
    Serial.println("✗ Gagal memublikasikan data Suhu");
  }
}

// ===== FUNGSI BACA SENSOR =====
void bacaSensor() {
  // Baca Potensiometer pH
  nilaiPotensioPH = analogRead(PIN_POTENTIOMETER_PH);
  nilaiPHSimulasi = map(nilaiPotensioPH, 0, 4095, 0, 140) / 10.0;
  if (nilaiPHSimulasi > 14.0) nilaiPHSimulasi = 14.0;
  if (nilaiPHSimulasi < 0.0) nilaiPHSimulasi = 0.0;

  // Baca Potensiometer Suhu 
  nilaiPotensioSuhu = analogRead(PIN_POTENTIOMETER_SUHU);
  suhu = map(nilaiPotensioSuhu, 0, 4095, 0, 500) / 10.0; // Misal 0-50 C
  if (suhu > 50.0) suhu = 50.0;
  if (suhu < 0.0) suhu = 0.0;
  
  kelembaban = 0.0; 

}

// ===== FUNGSI KONTROL LED DAN STATUS =====
void kontrolLED() {
  digitalWrite(PIN_LED_PH_UP, LOW);
  digitalWrite(PIN_LED_PH_DOWN, LOW);
  digitalWrite(PIN_LED_TEMP_HEAT, LOW);
  digitalWrite(PIN_LED_TEMP_COOL, LOW);

  statusPH = "NORMAL"; 
  if (nilaiPHSimulasi >= PH_IDEAL_MIN && nilaiPHSimulasi <= PH_IDEAL_MAX) {
      statusPH = "IDEAL";
  } else if (nilaiPHSimulasi < PH_IDEAL_MIN) {
    digitalWrite(PIN_LED_PH_UP, HIGH);
    statusPH = "pH Rendah: Naikkan";
    if (nilaiPHSimulasi < PH_KRITIS_LOW) {
      statusPH += " (KRITIS)";
    }
  } else if (nilaiPHSimulasi > PH_IDEAL_MAX) {
    digitalWrite(PIN_LED_PH_DOWN, HIGH);
    statusPH = "pH Tinggi: Turunkan";
  }

  statusSuhu = "NORMAL"; 
  if (suhu >= SUHU_IDEAL_MIN && suhu <= SUHU_IDEAL_MAX && !isnan(suhu)) {
      statusSuhu = "IDEAL";
  } else if (suhu < SUHU_IDEAL_MIN && !isnan(suhu)) {
    digitalWrite(PIN_LED_TEMP_HEAT, HIGH);
    statusSuhu = "Suhu Rendah: Panaskan";
  } else if (suhu > SUHU_IDEAL_MAX && !isnan(suhu)) {
    digitalWrite(PIN_LED_TEMP_COOL, HIGH);
    statusSuhu = "Suhu Tinggi: Dinginkan";
  }
}

// ===== SETUP =====
void setup() {
  Serial.begin(115200);
  Serial.println("===== ESP32 HIDROPONIK MAQIATTO MQTT (Rating Bintang) =====");

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, pass);
  Serial.print("Menghubungkan ke WiFi ");
  Serial.print(ssid);
  unsigned long wifiConnectStart = millis();
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
    if (millis() - wifiConnectStart > 20000) { 
      Serial.println("\n✗ Gagal terhubung ke WiFi. Periksa SSID/Password.");
      
      while(true) { delay(1000); }
    }
  }
  Serial.println("\n✓ WiFi terhubung!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);

  pinMode(PIN_LED_PH_UP, OUTPUT);
  pinMode(PIN_LED_PH_DOWN, OUTPUT);
  pinMode(PIN_LED_TEMP_HEAT, OUTPUT);
  pinMode(PIN_LED_TEMP_COOL, OUTPUT);
  digitalWrite(PIN_LED_PH_UP, LOW);
  digitalWrite(PIN_LED_PH_DOWN, LOW);
  digitalWrite(PIN_LED_TEMP_HEAT, LOW);
  digitalWrite(PIN_LED_TEMP_COOL, LOW);


  Serial.println("✓ Setup selesai.");
  Serial.println("==========================================");
}

// ===== LOOP UTAMA =====
void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("Koneksi WiFi terputus. Mencoba menghubungkan kembali...");
    WiFi.disconnect(); 
    delay(100);
    WiFi.begin(ssid, pass); 
    unsigned long wifiReconnectStart = millis();
    while (WiFi.status() != WL_CONNECTED) {
      delay(500);
      Serial.print(".");
      if (millis() - wifiReconnectStart > 20000) {
        Serial.println(" Gagal menghubungkan kembali ke WiFi setelah terputus.");
        delay(10000); 
        return; 
      }
    }
    Serial.println("✓ WiFi terhubung kembali!");
  }

  if (!client.connected()) {
    reconnectMQTT();
  }
  client.loop(); 

  static unsigned long lastSensorReadTime = 0;
  const unsigned long sensorReadInterval = 400; // Interval baca sensor (ms)

  if (millis() - lastSensorReadTime >= sensorReadInterval) {
    lastSensorReadTime = millis();
    bacaSensor();
    kontrolLED();
    
    // Serial print untuk debugging lokal
    Serial.println("--- Data Sensor Lokal ---");
    Serial.print("pH: "); Serial.print(nilaiPHSimulasi);
    Serial.print(" | Status Teks: "); Serial.println(statusPH);
    Serial.print(" | pH Ideal (bool): "); Serial.println(nilaiPHSimulasi >= PH_IDEAL_MIN && nilaiPHSimulasi <= PH_IDEAL_MAX);
    
    Serial.print("Suhu: "); Serial.print(suhu); Serial.print("°C");
    Serial.print(" | Kelembaban: "); Serial.print(kelembaban); Serial.print("%");
    Serial.print(" | Status Teks: "); Serial.println(statusSuhu);
    Serial.print(" | Suhu Ideal (bool): "); Serial.println(suhu >= SUHU_IDEAL_MIN && suhu <= SUHU_IDEAL_MAX && !isnan(suhu));
    Serial.println("-------------------------");
  }

  if (millis() - lastMqttPublishTime >= mqttPublishInterval) {
    lastMqttPublishTime = millis();
    publishPHData();
    delay(100); 
    publishSuhuData();
    Serial.println("==========================================");
  }
}