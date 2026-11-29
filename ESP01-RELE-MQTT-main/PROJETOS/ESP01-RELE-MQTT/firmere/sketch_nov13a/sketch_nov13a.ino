
/*
  ESP-01 Relay V4.0
  PLACA 1 - AMBIENTE 01

  BROKER: HiveMQ Public Broker
  HOST: broker.hivemq.com
  PORTA: 1883
  MQTT: 3.1.1

  Bibliotecas:
  - ESP8266WiFi
  - PubSubClient
*/

#include <ESP8266WiFi.h>
#include <PubSubClient.h>

// =================================================
// 1. WI-FI
// =================================================

const char* WIFI_SSID = "xxxxxxxxxx";
const char* WIFI_PASSWORD = "xxxxxxxxxx";

// =================================================
// 2. MQTT - HIVEMQ
// =================================================

const char* MQTT_SERVER = "broker.hivemq.com";
const uint16_t MQTT_PORT = 1883;

const char* MQTT_CLIENT_ID = "ESP01_AMBIENTE_01";

// Tópicos da Placa 1

const char* TOPIC_COMMAND =
  "rele/casa7F3A/ambiente01/comando";

const char* TOPIC_STATE =
  "rele/casa7F3A/ambiente01/estado";

const char* TOPIC_STATUS =
  "rele/casa7F3A/ambiente01/status";

// =================================================
// 3. CONFIGURAÇÃO DO RELÉ
// =================================================

// Mantida a configuração do firmware anterior.
// GPIO0 e nível LOW precisam corresponder à placa.

const uint8_t RELAY_PIN = 0;

const uint8_t RELAY_ACTIVE_LEVEL = LOW;

const uint8_t RELAY_INACTIVE_LEVEL =
  (RELAY_ACTIVE_LEVEL == LOW) ? HIGH : LOW;

// =================================================
// 4. OBJETOS
// =================================================

WiFiClient espClient;
PubSubClient mqtt(espClient);

bool relayState = false;

unsigned long lastWiFiAttempt = 0;
unsigned long lastMQTTAttempt = 0;

const unsigned long WIFI_RETRY_INTERVAL = 10000;
const unsigned long MQTT_RETRY_INTERVAL = 5000;

// =================================================
// 5. CONTROLE DO RELÉ
// =================================================

void setRelay(bool turnOn) {

  relayState = turnOn;

  digitalWrite(
    RELAY_PIN,
    turnOn ? RELAY_ACTIVE_LEVEL : RELAY_INACTIVE_LEVEL
  );

  Serial.println(turnOn ? "RELE LIGADO" : "RELE DESLIGADO");

  if (mqtt.connected()) {
    mqtt.publish(
      TOPIC_STATE,
      turnOn ? "ON" : "OFF",
      true
    );
  }
}

// =================================================
// 6. RECEBIMENTO DE COMANDOS
// =================================================

void mqttCallback(char* topic, byte* payload,
                  unsigned int length) {

  String message;

  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }

  message.trim();
  message.toUpperCase();

  if (String(topic) == TOPIC_COMMAND) {

    if (message == "ON") {
      setRelay(true);
    }
    else if (message == "OFF") {
      setRelay(false);
    }
  }
}

// =================================================
// 7. WI-FI
// =================================================

void connectWiFi() {

  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  unsigned long now = millis();

  if (lastWiFiAttempt != 0 &&
      now - lastWiFiAttempt < WIFI_RETRY_INTERVAL) {
    return;
  }

  lastWiFiAttempt = now;

  Serial.println("Conectando ao Wi-Fi...");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
}

// =================================================
// 8. MQTT
// =================================================

void connectMQTT() {

  if (WiFi.status() != WL_CONNECTED ||
      mqtt.connected()) {
    return;
  }

  unsigned long now = millis();

  if (lastMQTTAttempt != 0 &&
      now - lastMQTTAttempt < MQTT_RETRY_INTERVAL) {
    return;
  }

  lastMQTTAttempt = now;

  Serial.println("Conectando ao HiveMQ...");

  bool connected = mqtt.connect(
    MQTT_CLIENT_ID,
    TOPIC_STATUS,
    1,
    true,
    "offline"
  );

  if (connected) {

    Serial.println("HIVEMQ CONECTADO!");

    // Limpa eventual comando retido antigo.
    mqtt.publish(TOPIC_COMMAND, "", true);

    // Assina o tópico de comandos.
    mqtt.subscribe(TOPIC_COMMAND, 1);

    // Informa que está online.
    mqtt.publish(TOPIC_STATUS, "online", true);

    // Informa o estado atual do relé.
    mqtt.publish(
      TOPIC_STATE,
      relayState ? "ON" : "OFF",
      true
    );

    Serial.println("Aguardando comandos MQTT...");
  }
  else {

    Serial.print("Erro MQTT: ");
    Serial.println(mqtt.state());
  }
}

// =================================================
// 9. INICIALIZAÇÃO
// =================================================

void setup() {

  Serial.begin(115200);
  delay(100);

  Serial.println();
  Serial.println("==============================");
  Serial.println("ESP-01 - AMBIENTE 01");
  Serial.println("BROKER HIVEMQ");
  Serial.println("==============================");

  pinMode(RELAY_PIN, OUTPUT);

  digitalWrite(RELAY_PIN, RELAY_INACTIVE_LEVEL);

  relayState = false;

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.persistent(false);

  mqtt.setServer(MQTT_SERVER, MQTT_PORT);
  mqtt.setCallback(mqttCallback);

  mqtt.setKeepAlive(30);
  mqtt.setSocketTimeout(5);

  connectWiFi();
}

// =================================================
// 10. LOOP PRINCIPAL
// =================================================

void loop() {

  connectWiFi();

  if (WiFi.status() == WL_CONNECTED) {
    connectMQTT();
  }

  if (mqtt.connected()) {
    mqtt.loop();
  }

  delay(10);
}
