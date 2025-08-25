#include <WiFi.h>
#include "esp_camera.h"
#include <Wire.h>
#include "RTClib.h"
#include <Preferences.h>

const char* ssid = "espAP";
const char* password = "123456789";
WiFiServer server(3334);
String appIp = "192.168.4.4";

// Pines
#define FLASH_LED_PIN 4
#define PIR_SENSOR_PIN 13
#define I2C_SDA 15
#define I2C_SCL 14

RTC_DS3231 rtc;
Preferences preferences;

// Horario
int horaInicio = 0;
int horaFin = 6;

// Pines cámara AI Thinker
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

void configInitCamera() {
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sscb_sda = SIOD_GPIO_NUM;
  config.pin_sscb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;

  if (psramFound()) {
    config.frame_size = FRAMESIZE_SVGA;
    config.jpeg_quality = 10;
    config.fb_count = 2;
  } else {
    config.frame_size = FRAMESIZE_QVGA;
    config.jpeg_quality = 12;
    config.fb_count = 1;
  }

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("❌ Error al iniciar cámara: 0x%x\n", err);
    delay(2000);
    ESP.restart();
  }
}

void enviarFotoApp() {
  camera_fb_t* fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("❌ Error al capturar imagen");
    return;
  }

  WiFiClient cliente;
  Serial.println("🔄 Conectando a app...");
  if (cliente.connect(appIp.c_str(), 5000)) {
    Serial.printf("📤 Enviando %d bytes de imagen...\n", fb->len);
    cliente.write(fb->buf, fb->len);
    cliente.flush();
    delay(200);
    cliente.stop();
    Serial.println("✅ Imagen enviada");
  } else {
    Serial.println("❌ Fallo al conectar con la app");
  }

  esp_camera_fb_return(fb);
}

void notificarAlarma() {
  WiFiClient client;
  if (client.connect("192.168.4.1", 3333)) {
    client.println("ALARMA_ON");
    client.stop();
    Serial.println("🚨 Señal enviada a ESP32 principal");
  } else {
    Serial.println("❌ No se pudo notificar a ESP32 principal");
  }
}

void ejecutarComando(String cmd) {
  cmd.trim();
  cmd.toUpperCase();
  Serial.println("📥 Ejecutando comando: " + cmd);

  if (cmd == "FOTO") {
    Serial.println("📸 Ejecutando captura de imagen");
    enviarFotoApp();
  } else if (cmd == "FOCO_ON") {
    digitalWrite(FLASH_LED_PIN, HIGH);
    Serial.println("💡 Flash encendido");
  } else if (cmd == "FOCO_OFF") {
    digitalWrite(FLASH_LED_PIN, LOW);
    Serial.println("🔕 Flash apagado");
  } else if (cmd == "ALARMA_ON") {
    digitalWrite(FLASH_LED_PIN, HIGH);
    Serial.println("🚨 Alarma activada (flash)");
  } else if (cmd == "ALARMA_OFF") {
    digitalWrite(FLASH_LED_PIN, LOW);
    Serial.println("🔕 Alarma desactivada (flash)");
  } else if (cmd == "RESET") {
    Serial.println("🔁 Reiniciando...");
    ESP.restart();
  } else if (cmd.startsWith("HORARIO:")) {
    Serial.println("⏰ Procesando nuevo horario: " + cmd);
    int sep1 = cmd.indexOf(':');
    int sep2 = cmd.indexOf('-');
    if (sep1 != -1 && sep2 != -1) {
      int hInicio = cmd.substring(sep1 + 1, sep2).substring(0, 2).toInt();
      int hFin = cmd.substring(sep2 + 1).substring(0, 2).toInt();
      preferences.begin("horario", false);
      preferences.putInt("inicio", hInicio);
      preferences.putInt("fin", hFin);
      preferences.end();
      horaInicio = hInicio;
      horaFin = hFin;
      Serial.printf("✅ Nuevo horario guardado: %02d:00 - %02d:00\n", horaInicio, horaFin);
    }
  } else {
    Serial.println("❓ Comando desconocido: " + cmd);
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println("🔁 Iniciando sistema...");

  pinMode(FLASH_LED_PIN, OUTPUT);
  pinMode(PIR_SENSOR_PIN, INPUT);
  digitalWrite(FLASH_LED_PIN, LOW);

  // Primero cámara
  configInitCamera();
  Serial.println("✅ Cámara lista");

  // Luego I2C y RTC
  Wire.begin(I2C_SDA, I2C_SCL);
  if (!rtc.begin()) {
    Serial.println("❌ RTC no detectado");
    while (true);
  }
  Serial.println("✅ RTC detectado");

  preferences.begin("horario", true);
  horaInicio = preferences.getInt("inicio", 0);
  horaFin = preferences.getInt("fin", 6);
  preferences.end();

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(300);
    Serial.print(".");
  }

  Serial.println("\n📶 Conectado a ESP32 principal");
  Serial.print("📍 IP local: ");
  Serial.println(WiFi.localIP());

  server.begin();
}

void loop() {
  DateTime now = rtc.now();
  int hora = now.hour();

  bool activo = (horaInicio < horaFin)
    ? (hora >= horaInicio && hora < horaFin)
    : (hora >= horaInicio || hora < horaFin);

  static bool pirPrev = LOW;
  bool pirState = digitalRead(PIR_SENSOR_PIN);

  if (activo && pirState == HIGH && pirPrev == LOW) {
    Serial.println("🔔 Movimiento detectado");
    enviarFotoApp();
    notificarAlarma();
  }

  pirPrev = pirState;

  WiFiClient client = server.available();
  if (client) {
    Serial.println("🟢 Cliente conectado");

    String comando = "";
    unsigned long timeout = millis() + 3000;

    while (client.connected() && millis() < timeout) {
      while (client.available()) {
        char c = client.read();
        comando += c;
      }
    }

    if (comando.length() > 0) {
      Serial.println("📨 Comando recibido por TCP: " + comando);
      ejecutarComando(comando);
    } else {
      Serial.println("⚠️ Cliente conectado pero no se recibió ningún comando.");
    }

    client.stop();
    Serial.println("🔴 Cliente desconectado");
  }

  delay(200);
}