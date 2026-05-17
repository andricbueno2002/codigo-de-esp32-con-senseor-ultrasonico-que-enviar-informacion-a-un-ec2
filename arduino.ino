#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// --- ✏️ CAMBIA ESTOS 3 DATOS ---
#define WIFI_SSID "RCU - ALUMNOS"
#define WIFI_PASS "UNSAACALUMNOS2025"
#define SERVER_URL "http://52.14.129.62:3000/sensor"
#define LED_URL    "http://52.14.129.62:3000/led"


// --- Pines ---
#define TRIG_PIN 12
#define ECHO_PIN 14
#define LED_PIN  27

// --- Distancia límite ---
#define DISTANCIA_ALERTA 20.0

bool ledManual = false;      // controlado desde la web
bool ledAutomatico = false;  // controlado por distancia

void conectarWiFi() {
  Serial.print("Conectando WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\n✅ WiFi conectado!");
}

float medirDistancia() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long dur = pulseIn(ECHO_PIN, HIGH, 30000);
  return (dur * 0.0343) / 2.0;
}

void consultarLED() {
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http;
  http.begin(LED_URL);
  int code = http.GET();
  if (code == 200) {
    StaticJsonDocument<100> doc;
    deserializeJson(doc, http.getString());
    ledManual = doc["led"];  // solo actualiza el manual
  }
  http.end();
}

void enviarDato(float dist, bool led) {
  if (WiFi.status() != WL_CONNECTED) return;
  HTTPClient http;
  http.begin(SERVER_URL);
  http.addHeader("Content-Type", "application/json");

  StaticJsonDocument<200> doc;
  doc["distancia"] = dist;
  doc["unidad"]    = "cm";
  doc["timestamp"] = millis();
  doc["led"]       = led;

  String body;
  serializeJson(doc, body);
  int code = http.POST(body);

  if (code == 200) {
    Serial.print("✅ Enviado: ");
    Serial.print(dist);
    Serial.print(" cm | LED: ");
    Serial.println(led ? "ON" : "OFF");
  } else {
    Serial.print("❌ Error: ");
    Serial.println(code);
  }
  http.end();
}

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(LED_PIN,  OUTPUT);
  digitalWrite(LED_PIN, LOW);
  conectarWiFi();
}

void loop() {
  // 1. Consultar estado manual desde web
  consultarLED();

  // 2. Medir distancia
  float dist = medirDistancia();

  if (dist >= 2 && dist <= 400) {
    Serial.print("📏 Distancia: ");
    Serial.print(dist, 1);
    Serial.println(" cm");

    // 3. Lógica automática — enciende Y apaga según distancia
    if (dist < DISTANCIA_ALERTA) {
      ledAutomatico = true;
      Serial.println("🚨 Cerca — LED AUTO ON");
    } else {
      ledAutomatico = false;
      Serial.println("✅ Lejos — LED AUTO OFF");
    }

    // 4. LED enciende si cualquiera de los dos está activo
    bool ledFinal = ledManual || ledAutomatico;
    digitalWrite(LED_PIN, ledFinal ? HIGH : LOW);

    // 5. Enviar estado real al servidor
    enviarDato(dist, ledFinal);

  } else {
    Serial.println("⚠️ Fuera de rango");
  }

  delay(2000);
}