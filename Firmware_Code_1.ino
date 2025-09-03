#include <Wire.h>
#include <Adafruit_ADS1X15.h>
#include <ESP8266WiFi.h>
#include <DHT.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <vector>

// Pin Konfigurasi
#define RELAY_PIN D0
#define DHTPIN 2
#define DHTTYPE DHT11
#define RL_MQ2 5.0
#define RL_MQ135 20.0  
#define AIR_RATIO 9.83  

// Konfigurasi WiFi
const char* ssid = "XXX";
const char* password = "XXX";

// Konfigurasi InfluxDB 
const char* influxdb_url = "XXX";
const char* influxdb_token = "XXX"; 

// Google Sheets
const char* googleScriptUrl = "XXX";

// Telegram
const char* BOTtoken = "XXX";
std::vector<String> registeredUsers;

WiFiClientSecure wifiClientSecure;
UniversalTelegramBot bot(BOTtoken, wifiClientSecure);
HTTPClient http;
Adafruit_ADS1115 ads;
DHT dht(DHTPIN, DHTTYPE);

// Variabel Sensor
float Ro_MQ2 = 10.0;
float Ro_MQ135 = 10.0;
float RO_CLEAN_AIR_RATIO_MQ135 = 3.6;
float AIR_CLEAN_PPM_MQ135 = 400;
float exponentMQ2 = -2.8;
float exponentMQ135 = -0.42;
float lastKnownTemperature = 0.0;
float lastKnownHumidity = 0.0;

// Timer
unsigned long previousMillisMQ = 0;
unsigned long previousMillisDHT = 0;
unsigned long warmingUpStart = 0;
unsigned long lastMessageCheck = 0;
const unsigned long messageInterval = 500;
const long intervalMQ = 10000;
const long intervalDHT = 10000;
const long warmingUpTime = 10000;
bool warmingUp = true;

void setup_wifi() {
    Serial.print("Connecting to WiFi: ");
    Serial.println(ssid);
    WiFi.begin(ssid, password);
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
    }
    Serial.println("\nConnected to WiFi!");
    Serial.println("IP Address: " + WiFi.localIP().toString());
}

void setup() {
    Serial.begin(115200);
    setup_wifi();
    ads.begin();
    dht.begin();
    pinMode(RELAY_PIN, OUTPUT);
    wifiClientSecure.setInsecure();  

    warmingUpStart = millis();
    Serial.println("Warming up sensors for 10 seconds...");
}

float calibrateSensor(int channel, float cleanAirRatio, float RL) {
    float val = 0;
    for (int i = 0; i < 100; i++) {
        val += ads.readADC_SingleEnded(channel);
        delay(10);
    }
    val = val / 100.0;
    float Rs = ((32767.0 / val) - 1) * RL;
    return Rs / cleanAirRatio;
}

float getPPM(int channel, float Ro, float airCleanPPM, float cleanAirRatio, float RL, float exponent) {
    float sensorValue = ads.readADC_SingleEnded(channel);
    float Rs = ((32767.0 / sensorValue) - 1) * RL;
    float ratio = Rs / Ro;
    return airCleanPPM * pow((ratio / cleanAirRatio), exponent);
}

void sendData(float temperature, float humidity, float ppmMQ2, float ppmMQ135) {
    if (WiFi.status() == WL_CONNECTED) {
        String postData = "sensor_data";
        postData += " temperature=" + String(temperature) + ",humidity=" + String(humidity);
        postData += ",MQ2_PPM=" + String(ppmMQ2) + ",MQ2_PPB=" + String(ppmMQ2 * 1000);
        postData += ",MQ135_PPM=" + String(ppmMQ135);
        
        //Serial.println("Sending to InfluxDB: " + postData);
        http.begin(wifiClientSecure, influxdb_url);
        http.addHeader("Authorization", "Token " + String(influxdb_token));
        http.addHeader("Content-Type", "text/plain");
        http.POST(postData);
        //Serial.println("InfluxDB Response: " + String(http.POST(postData)));
        http.end();

        HTTPClient httpGoogle;
        httpGoogle.begin(wifiClientSecure, googleScriptUrl);
        httpGoogle.addHeader("Content-Type", "application/json");
        String payload = "{\"device_id\":\"alat1\",\"temperature\":" + String(temperature) + 
        ",\"humidity\":" + String(humidity) + 
        ",\"mq2_ppm\":" + String(ppmMQ2) + 
        ",\"mq2_ppb\":" + String(ppmMQ2 * 1000) + 
        ",\"mq135_ppm\":" + String(ppmMQ135) + "}";
        httpGoogle.POST(payload);
        //Serial.println("Sending to Google Sheets: " + payload);
        //Serial.println("Google Sheets Response: " + String(httpGoogle.POST(payload)));
        httpGoogle.end();
    }
}

// Fungsi untuk mengirim pesan Telegram dengan logging response
void sendTelegramMessage(String chatID, String message) {
    //Serial.println("📤 Mengirim pesan ke Telegram...");
    bool response = bot.sendMessage(chatID, message, ""); // Simpan response yang dikembalikan
    //Serial.print("📩 Status Pengiriman: ");
    //Serial.println(response ? "SUKSES ✅" : "GAGAL ❌");
}

// Fungsi untuk memproses pesan dari Telegram
#define DEVICE_ID "alat1"  // Ganti sesuai ID perangkat

void checkNewMessages() {
    int messageCount = bot.getUpdates(bot.last_message_received + 1);
    if (messageCount == 0) return;

    //Serial.print("Pesan baru: ");
    //Serial.println(messageCount);

    for (int i = 0; i < messageCount; i++) {
        String chatID = bot.messages[i].chat_id;
        String command = bot.messages[i].text;

        // Tambahkan pengguna jika mengirim /start
        if (command.equalsIgnoreCase("/start")) {
            if (std::find(registeredUsers.begin(), registeredUsers.end(), chatID) == registeredUsers.end()) {
                registeredUsers.push_back(chatID);
                sendTelegramMessage(chatID, "✅ Anda telah terdaftar pada sistem Pemantauan Kualitas Udara Multi Ruangan.\n"
                                            "Gunakan perintah berikut:\n"
                                            "KONTROL\n"
                                            "Ruangan 1 = Technician Room\n"
                                            "Ruangan 2 = Storage & Server Room\n"
                                            "🔴 /relay1_nyala - Mengunci pintu ruangan 1\n"
                                            "⚪ /relay1_mati - Membuka kunci pintu ruangan 1\n"
                                            "ℹ /status1 - Cek status pintu ruangan 1\n"
                                            "🔴 /relay2_nyala - Mengunci pintu ruangan 2\n"
                                            "⚪ /relay2_mati - Membuka kunci pintu ruangan 2\n"
                                            "ℹ /status2 - Cek status pintu ruangan 2\n"
                                            "PEMANTAUAN\n"
                                            "📊 /kirim_link_dashboard - Lihat dashboard\n"
                                            "🗒 /kirim_link_data_sensor - Lihat data sensor");
            }
        }
            
        // Kontrol relay untuk pengguna terdaftar (khusus alat1)
        else if (std::find(registeredUsers.begin(), registeredUsers.end(), chatID) != registeredUsers.end()) {
            if (command.equalsIgnoreCase("/relay1_nyala")) {
                if (DEVICE_ID == "alat1") {
                    digitalWrite(RELAY_PIN, LOW);
                    //Serial.println("Relay alat1 menyala");
                    sendTelegramMessage(chatID, "🔴 Pintu ruangan 1 terkunci");
                }
            } 
            else if (command.equalsIgnoreCase("/relay1_mati")) {
                if (DEVICE_ID == "alat1") {
                    digitalWrite(RELAY_PIN, HIGH);
                    //Serial.println("Relay alat1 mati");
                    sendTelegramMessage(chatID, "⚪ Pintu ruangan 1 tidak terkunci");
                }
            } 
            else if (command.equalsIgnoreCase("/status1")) {
                if (DEVICE_ID == "alat1") {
                    String statusMessage = (digitalRead(RELAY_PIN) == LOW) 
                                        ? "✅ Pintu ruangan 1 dalam keadaan terkunci🔴" 
                                        : "❌ Pintu ruangan 1 dalam keadaan tidak terkunci⚪";
                    sendTelegramMessage(chatID, statusMessage);
                }
            } 
            else if (command.equalsIgnoreCase("/kirim_link_dashboard")) {
                sendTelegramMessage(chatID, "📊 Lihat dashboard: (https://bit.ly/Dashboard_MiniSCADA)");
            }
            else if (command.equalsIgnoreCase("/kirim_link_data_sensor")) {
                sendTelegramMessage(chatID, "🗒 Lihat data sensor: (https://bit.ly/DataSensor_MiniSCADA)");
            }
        }
    }
}

void loop() {
    unsigned long currentMillis = millis();

    if (currentMillis - lastMessageCheck >= messageInterval) {
        lastMessageCheck = currentMillis;
        checkNewMessages();
    }
    if (warmingUp) {
        if (currentMillis - warmingUpStart >= warmingUpTime) {
            warmingUp = false;
            Ro_MQ2 = calibrateSensor(0, AIR_RATIO, RL_MQ2);
            Ro_MQ135 = calibrateSensor(1, RO_CLEAN_AIR_RATIO_MQ135, RL_MQ135);
        }
    } 
    else {
        if (currentMillis - previousMillisDHT >= intervalDHT) {
            previousMillisDHT = currentMillis; // Reset timer DHT

            float temp = dht.readTemperature();
            float hum = dht.readHumidity();
            if (!isnan(temp) && !isnan(hum)) {
                lastKnownTemperature = temp;
                lastKnownHumidity = hum;
                Serial.println("DHT Read: T=" + String(lastKnownTemperature) + ", H=" + String(lastKnownHumidity));
            }
        }
        if (currentMillis - previousMillisMQ >= intervalMQ) {
            previousMillisMQ = currentMillis; // Reset timer MQ

            sendData(lastKnownTemperature, lastKnownHumidity, 
                     getPPM(0, Ro_MQ2, 10, AIR_RATIO, RL_MQ2, -2.8), 
                     getPPM(1, Ro_MQ135, AIR_CLEAN_PPM_MQ135, RO_CLEAN_AIR_RATIO_MQ135, RL_MQ135, -0.42));
        }
    }
}