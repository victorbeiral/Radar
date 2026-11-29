// ============================================================================
// Versão: YBYTYRA_P1_v01.00.09
// Data: 2026-10-30
// Placa: P1 (Mestre - ESP32 30 pinos)
// Ver CABECALHO_P1.txt
// ============================================================================

#include <WiFi.h>
#include <Adafruit_MQTT.h>
#include <Adafruit_MQTT_Client.h>
#include <esp_now.h>
#include "esp_wifi.h"
#include <OneWire.h>
#include <DallasTemperature.h>
#include <LiquidCrystal_I2C.h>

#define WIFI_SSID           "CLARO_2G20472C"
#define WIFI_PASSWORD       "6720472C"

#define AIO_SERVER          "io.adafruit.com"
#define AIO_SERVERPORT      1883
#define AIO_USERNAME        "Beiral"
#define AIO_KEY             "aio_YTTd19L5cYCgC8niU6gIVF1Qm21L"

#define MAC_BROADCAST       {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF}

#define PIN_DS18B20         4
#define PIN_SWITCH          18
#define PIN_SWITCH_RESET    12
#define PIN_LED1            32
#define PIN_LED2            33
#define PIN_BUZZER          15

#define LCD_I2C_ADDR        0x27
#define LCD_COLS            20
#define LCD_ROWS            4

#define DEBOUNCE_MS         50
#define TIMEOUT_ESCRAVO_MS  5000
#define PUBLISH_INTERVAL_MS 30000
#define BEACON_INTERVAL_MS  300

#define MSG_BEACON          0xBB
#define MSG_CONFIG          0xEE
#define TARGET_P3           3

#define STACK_RECV   8192
#define STACK_SENS   4096
#define STACK_DISP   4096
#define STACK_SER    8192
#define STACK_MQTT   8192
#define STACK_BEACON 2048
#define STACK_BUZZER 2048

typedef struct __attribute__((packed)) {
    uint8_t id;
    uint32_t contador;
    float temperatura;
    bool chave;
    float radar_energia;
    float radar_distancia;
    bool presenca;
    bool micro_movimento;
    uint16_t mov_dist;
    uint8_t  mov_energy;
    uint16_t sta_dist;
    uint8_t  sta_energy;
    uint8_t  config_index;
    uint16_t config_energia;
    float    config_distancia;
} DadoRadar_t;

typedef struct __attribute__((packed)) { float energia; float distancia; } ComandoRadar_t;
typedef struct __attribute__((packed)) { uint8_t target; bool led; } ComandoLed_t;
typedef struct __attribute__((packed)) { uint8_t tipo; uint8_t canal; } Beacon_t;
typedef struct __attribute__((packed)) { uint8_t tipo; uint8_t valor; } ComandoConfig_t;

OneWire oneWire(PIN_DS18B20);
DallasTemperature ds18b20(&oneWire);
LiquidCrystal_I2C lcd(LCD_I2C_ADDR, LCD_COLS, LCD_ROWS);

esp_now_peer_info_t peerBroadcast;
DadoRadar_t dadosP3 = {0};
QueueHandle_t filaESPNow;

bool atualizarLCD = true;
bool ledPresencaAtivo = false;
unsigned long ultimoPacoteP3 = 0;
uint8_t canalAtual = 1;
uint8_t bcast[] = MAC_BROADCAST;

float lastThresholdDistancia = 2.0;
float lastThresholdEnergia = 30.0;
volatile bool publicarAgora = false;

volatile bool eventoChavePendente = false;
volatile bool eventoLedPendente = false;
volatile bool eventoPresencaPendente = false; // NOVO v01.00.09
bool ultimoEstadoChavePublicado = false;
int ultimoComandoLedP3 = 0;

WiFiClient client;
Adafruit_MQTT_Client mqtt(&client, AIO_SERVER, AIO_SERVERPORT, AIO_USERNAME, AIO_KEY);

Adafruit_MQTT_Publish pubTempP3    = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/temperatura-p3");
Adafruit_MQTT_Publish pubEnergia   = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/ld2420-energia");
Adafruit_MQTT_Publish pubDistancia = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/ld2420-distancia");
Adafruit_MQTT_Publish pubLedPres   = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/led-presenca");
Adafruit_MQTT_Publish pubComandoDistancia = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/comando-distancia");
Adafruit_MQTT_Publish pubJson      = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/temperatura-p2");
Adafruit_MQTT_Publish pubChaveP3   = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/led-conexao");
Adafruit_MQTT_Publish pubEventosP1 = Adafruit_MQTT_Publish(&mqtt, AIO_USERNAME "/feeds/eventos-p1");

Adafruit_MQTT_Subscribe subComandoDistancia = Adafruit_MQTT_Subscribe(&mqtt, AIO_USERNAME "/feeds/comando-distancia");
Adafruit_MQTT_Subscribe subLedP2            = Adafruit_MQTT_Subscribe(&mqtt, AIO_USERNAME "/feeds/led-p2");
Adafruit_MQTT_Subscribe subLedP3            = Adafruit_MQTT_Subscribe(&mqtt, AIO_USERNAME "/feeds/led-p3");

void taskReceptor(void* p);
void taskSensorLocal(void* p);
void taskDisplay(void* p);
void taskSerial(void* p);
void taskMQTT(void* p);
void taskBeacon(void* p);
void taskBuzzer(void* p);
void handleSubscription(Adafruit_MQTT_Subscribe* sub);
void connectMQTT();

void setup() {
    Serial.begin(115200);
    delay(200);

    Serial.println("\n\n=============================================");
    Serial.println("   YBYTYRA P1 - v01.00.09");
    Serial.println("   Evento de Presenca (C) adicionado");
    Serial.println("=============================================");

    pinMode(PIN_LED1, OUTPUT);
    pinMode(PIN_LED2, OUTPUT);
    pinMode(PIN_SWITCH, INPUT_PULLUP);
    pinMode(PIN_SWITCH_RESET, INPUT_PULLUP);
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_LED1, LOW);
    digitalWrite(PIN_LED2, LOW);
    noTone(PIN_BUZZER);

    ds18b20.begin();
    ds18b20.setWaitForConversion(false);
    ds18b20.requestTemperatures();

    lcd.init();
    lcd.backlight();
    lcd.clear();
    delay(100);
    lcd.setCursor(0, 0);
    lcd.print("YBYTYRA P1 v1.0.9");
    lcd.setCursor(0, 1);
    lcd.print("Iniciando Sistema...");
    delay(500);

    filaESPNow = xQueueCreate(10, sizeof(DadoRadar_t));

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    Serial.print("Conectando WiFi");
    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) {
        delay(500);
        Serial.print(".");
    }
    Serial.println();

    canalAtual = WiFi.channel();
    Serial.printf("Canal do roteador: %d\n", canalAtual);

    if (esp_now_init() != ESP_OK) {
        Serial.println("ERRO: ESP-NOW falhou!");
        return;
    }

    esp_wifi_set_channel(canalAtual, WIFI_SECOND_CHAN_NONE);
    delay(50);

    esp_now_register_send_cb([](const wifi_tx_info_t* info, esp_now_send_status_t status) {});

    esp_now_register_recv_cb([](const esp_now_recv_info_t* info, const uint8_t* data, int len) {
        DadoRadar_t r;
        memset(&r, 0, sizeof(r));
        if (len == sizeof(DadoRadar_t)) {
            memcpy(&r, data, sizeof(r));
        } else {
            return;
        }
        xQueueSendFromISR(filaESPNow, &r, NULL);
    });

    memset(&peerBroadcast, 0, sizeof(peerBroadcast));
    memcpy(peerBroadcast.peer_addr, bcast, 6);
    peerBroadcast.channel = 0;
    peerBroadcast.encrypt = false;
    esp_now_add_peer(&peerBroadcast);

    xTaskCreatePinnedToCore(taskReceptor,    "recv",   STACK_RECV,   NULL, 3, NULL, 0);
    xTaskCreatePinnedToCore(taskSensorLocal, "sens",   STACK_SENS,   NULL, 2, NULL, 1);
    xTaskCreatePinnedToCore(taskDisplay,     "disp",   STACK_DISP,   NULL, 1, NULL, 1);
    xTaskCreatePinnedToCore(taskSerial,      "ser",    STACK_SER,    NULL, 1, NULL, 1);
    xTaskCreatePinnedToCore(taskMQTT,        "mqtt",   STACK_MQTT,   NULL, 1, NULL, 1);
    xTaskCreatePinnedToCore(taskBeacon,      "beacon", STACK_BEACON, NULL, 1, NULL, 1);
    xTaskCreatePinnedToCore(taskBuzzer,      "buzz",   STACK_BUZZER, NULL, 2, NULL, 1);

    Serial.println("\nP1 pronto!\n");
}

void loop() {
    vTaskDelay(pdMS_TO_TICKS(1000));
}

void taskReceptor(void* p) {
    DadoRadar_t r;
    while (1) {
        if (xQueueReceive(filaESPNow, &r, pdMS_TO_TICKS(100))) {
            if (r.id == 3) {
                // Detecção de borda para os eventos
                if (r.chave && !dadosP3.chave) eventoChavePendente = true;
                if (r.presenca && !dadosP3.presenca) eventoPresencaPendente = true; // NOVO v01.00.09
                
                memcpy(&dadosP3, &r, sizeof(DadoRadar_t));
                ultimoPacoteP3 = millis();
                atualizarLCD = true;
                
                if (dadosP3.presenca && !ledPresencaAtivo) {
                    ledPresencaAtivo = true;
                    digitalWrite(PIN_LED1, HIGH);
                }
            }
        }
    }
}

void taskSensorLocal(void* p) {
    bool botaoEstavel = true;
    bool botaoAnterior = true;
    unsigned long tMudanca = 0;

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(50));

        bool leituraBotao = (digitalRead(PIN_SWITCH_RESET) == LOW);
        if (leituraBotao != botaoAnterior) {
            tMudanca = millis();
            botaoAnterior = leituraBotao;
        }
        if ((millis() - tMudanca) >= DEBOUNCE_MS) {
            if (botaoEstavel != botaoAnterior) {
                botaoEstavel = botaoAnterior;
                if (botaoEstavel && ledPresencaAtivo) {
                    ledPresencaAtivo = false;
                    digitalWrite(PIN_LED1, LOW);
                }
            }
        }

        unsigned long agora = millis();
        bool p3Online = (ultimoPacoteP3 > 0) && ((agora - ultimoPacoteP3) < TIMEOUT_ESCRAVO_MS);

        static unsigned long ultimoBlink = 0;
        if (p3Online) {
            if (agora - ultimoBlink >= 1000) {
                ultimoBlink = agora;
                digitalWrite(PIN_LED2, !digitalRead(PIN_LED2));
            }
        } else {
            digitalWrite(PIN_LED2, LOW);
        }

        static unsigned long ultimaLeitura = 0;
        if (agora - ultimaLeitura >= 2000) {
            ultimaLeitura = agora;
            ds18b20.requestTemperatures();
            atualizarLCD = true;
        }
    }
}

void taskDisplay(void* p) {
    char line[21];

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(250));
        if (atualizarLCD) {
            atualizarLCD = false;

            snprintf(line, sizeof(line), "P1 - MQTT: %-3s    ", mqtt.connected() ? "OK" : "ERR");
            lcd.setCursor(0, 0);
            lcd.print(line);

            snprintf(line, sizeof(line), "T:%.1fC  Cfg:%u       ", dadosP3.temperatura, dadosP3.config_index);
            lcd.setCursor(0, 1);
            lcd.print(line);

            snprintf(line, sizeof(line), "P:%-3s M:%-3s Ch:%u    ", 
                     dadosP3.presenca ? "SIM" : "NAO", 
                     dadosP3.micro_movimento ? "SIM" : "NAO",
                     dadosP3.chave ? 1 : 0);
            lcd.setCursor(0, 2);
            lcd.print(line);

            snprintf(line, sizeof(line), "D:%.1fm E:%.0f       ", 
                     dadosP3.radar_distancia, dadosP3.radar_energia);
            lcd.setCursor(0, 3);
            lcd.print(line);
        }
    }
}

void taskSerial(void* p) {
    char buf[32];
    int idx = 0;
    Serial.setTimeout(10);

    while (1) {
        while (Serial.available()) {
            char c = Serial.read();
            if (c == '\n' || c == '\r') {
                if (idx) {
                    buf[idx] = 0;
                    if (strcmp(buf, "HELP") == 0) {
                        Serial.println("HELP, STATUS, ENERGIA=<0-255>, DISTANCIA=<0.5-6.0>");
                    } else if (strcmp(buf, "STATUS") == 0) {
                        Serial.printf("Canal: %d | MQTT: %s\n", WiFi.channel(), mqtt.connected() ? "OK" : "OFF");
                        Serial.printf("P3: T=%.2f C=%s E=%.1f D=%.2f P=%s M=%s cfg=%u\n",
                                      dadosP3.temperatura, dadosP3.chave ? "P" : "S",
                                      dadosP3.radar_energia, dadosP3.radar_distancia,
                                      dadosP3.presenca ? "SIM" : "NAO",
                                      dadosP3.micro_movimento ? "SIM" : "NAO",
                                      dadosP3.config_index);
                    } else if (strncmp(buf, "ENERGIA=", 8) == 0) {
                        float v = atof(buf + 8);
                        if (v >= 0 && v <= 255) {
                            ComandoRadar_t cmd;
                            cmd.energia = v;
                            cmd.distancia = -1;
                            esp_now_send(bcast, (uint8_t*)&cmd, sizeof(cmd));
                            lastThresholdEnergia = v;
                            publicarAgora = true;
                            Serial.printf("ENERGIA=%.1f enviada\n", v);
                        }
                    } else if (strncmp(buf, "DISTANCIA=", 10) == 0) {
                        float v = atof(buf + 10);
                        if (v >= 0.5 && v <= 6.0) {
                            ComandoRadar_t cmd;
                            cmd.energia = -1;
                            cmd.distancia = v;
                            esp_now_send(bcast, (uint8_t*)&cmd, sizeof(cmd));
                            lastThresholdDistancia = v;
                            publicarAgora = true;
                            Serial.printf("DISTANCIA=%.2f enviada\n", v);
                        }
                    } else {
                        Serial.printf("Desconhecido: %s\n", buf);
                    }
                    idx = 0;
                    memset(buf, 0, sizeof(buf));
                }
            } else if (idx < sizeof(buf) - 1) {
                buf[idx++] = c;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void taskBeacon(void* p) {
    Beacon_t beacon;
    beacon.tipo = MSG_BEACON;

    while (1) {
        vTaskDelay(pdMS_TO_TICKS(BEACON_INTERVAL_MS));

        uint8_t novoCanal = WiFi.channel();
        if (novoCanal != canalAtual && novoCanal >= 1 && novoCanal <= 13) {
            canalAtual = novoCanal;
            esp_wifi_set_channel(canalAtual, WIFI_SECOND_CHAN_NONE);
        }

        beacon.canal = canalAtual;
        esp_now_send(bcast, (uint8_t*)&beacon, sizeof(beacon));
    }
}

void taskBuzzer(void* p) {
    unsigned long ultimoBip = 0;

    while (1) {
        if (dadosP3.presenca && dadosP3.radar_distancia > 0.1 && dadosP3.radar_distancia < 6.0) {
            if (millis() - ultimoBip >= 500) {
                ultimoBip = millis();
                tone(PIN_BUZZER, 2050, 150); // Regra 6
            }
        } else {
            noTone(PIN_BUZZER);
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

void taskMQTT(void* p) {
    mqtt.subscribe(&subComandoDistancia);
    mqtt.subscribe(&subLedP2);
    mqtt.subscribe(&subLedP3);

    unsigned long ultimoPublish = 0;
    unsigned long ultimoPing = 0;
    bool primeiraPub = true;

    while (1) {
        if (WiFi.status() != WL_CONNECTED) {
            WiFi.reconnect();
            vTaskDelay(pdMS_TO_TICKS(3000));
            continue;
        }

        if (!mqtt.connected()) {
            connectMQTT();
        }

        Adafruit_MQTT_Subscribe *sub;
        while ((sub = mqtt.readSubscription(1000))) {
            handleSubscription(sub);
        }

        // Processamento de Eventos
        if (eventoChavePendente) {
            Serial.println("Evento: Chave P3 acionada (A)");
            pubEventosP1.publish("A");
            eventoChavePendente = false;
        }

        if (eventoLedPendente) {
            Serial.println("Evento: LED P3 acionado (B)");
            pubEventosP1.publish("B");
            eventoLedPendente = false;
        }

        if (eventoPresencaPendente) {
            Serial.println("Evento: Presenca P3 detectada (C)");
            pubEventosP1.publish("C");
            eventoPresencaPendente = false;
        }

        if (dadosP3.chave != ultimoEstadoChavePublicado) {
            pubChaveP3.publish((int32_t)(dadosP3.chave ? 1 : 0));
            ultimoEstadoChavePublicado = dadosP3.chave;
        }

        unsigned long agora = millis();

        if (agora - ultimoPing >= 20000) {
            ultimoPing = agora;
            mqtt.ping();
        }

        bool publicarPorTempo = (agora - ultimoPublish >= PUBLISH_INTERVAL_MS);
        bool publicarPorMudanca = publicarAgora;

        if (primeiraPub || publicarPorTempo || publicarPorMudanca) {
            primeiraPub = false;
            ultimoPublish = agora;
            publicarAgora = false;

            uint32_t vLedPres = (ledPresencaAtivo ? 1 : 0);

            pubTempP3.publish(dadosP3.temperatura);
            pubEnergia.publish(dadosP3.radar_energia);
            pubDistancia.publish(dadosP3.radar_distancia);
            pubLedPres.publish(vLedPres);
            pubComandoDistancia.publish(lastThresholdDistancia);

            char json[64];
            snprintf(json, sizeof(json), "{\"n\":%u,\"e\":%u,\"d\":%.1f,\"c\":%u}",
                     dadosP3.config_index, dadosP3.config_energia,
                     dadosP3.config_distancia, dadosP3.chave ? 1 : 0);
            pubJson.publish(json);
        }

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

void connectMQTT() {
    int8_t ret;
    uint8_t tentativas = 0;
    while ((ret = mqtt.connect()) != 0 && tentativas < 3) {
        Serial.printf("MQTT: %s\n", mqtt.connectErrorString(ret));
        mqtt.disconnect();
        vTaskDelay(pdMS_TO_TICKS(3000));
        tentativas++;
    }
    if (ret == 0) Serial.println("MQTT conectado!");
}

void handleSubscription(Adafruit_MQTT_Subscribe* sub) {
    if (sub == &subComandoDistancia) {
        float v = atof((char*)sub->lastread);
        ComandoRadar_t cmd;
        cmd.energia = -1;
        cmd.distancia = v;
        esp_now_send(bcast, (uint8_t*)&cmd, sizeof(cmd));
        lastThresholdDistancia = v;
        Serial.printf("Dashboard: DISTANCIA=%.2f\n", v);

    } else if (sub == &subLedP2) {
        Serial.println("Dashboard: led-p2 -> AVANCAR CONFIG");
        ComandoConfig_t cmd;
        cmd.tipo = MSG_CONFIG;
        cmd.valor = 0;
        esp_now_send(bcast, (uint8_t*)&cmd, sizeof(cmd));

    } else if (sub == &subLedP3) {
        int v = atoi((char*)sub->lastread);
        if (v != 0 && ultimoComandoLedP3 == 0) {
            eventoLedPendente = true;
        }
        ultimoComandoLedP3 = v;

        ComandoLed_t cmd;
        cmd.target = TARGET_P3;
        cmd.led = (v != 0);
        esp_now_send(bcast, (uint8_t*)&cmd, sizeof(cmd));
        Serial.printf("Dashboard: led-p3 = %d\n", v);
    }
}