// ============================================================================
// Versão: YBYTYRA_P3_v01.00.06
// Data: 2026-10-30
// Placa: P3 (Escravo - ESP32 38 pinos)
// Ver CABECALHO_P3.txt
// ============================================================================

#define DEVICE_IS_P3

#include <esp_now.h>
#include <WiFi.h>
#include "esp_wifi.h"
#include "esp_system.h"
#include <Preferences.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include "LD2420new.h"

#define MAC_P1              {0x24, 0x62, 0xAB, 0xE1, 0x7E, 0xD8}

#define PIN_LED             25
#define PIN_DS18B20         4
#define PIN_SWITCH          18
#define PIN_BUZZER          21 // Mantido como OUTPUT LOW, mas sem som

#define RADAR_RX            16
#define RADAR_TX            17
#define RADAR_BAUD          115200
#define RADAR_RESTART_PERIODICO_MS   180000

#define SENSOR_INTERVAL     2000
#define DEBOUNCE_MS         50

#define MSG_BEACON          0xBB
#define MSG_CONFIG          0xEE
#define SCAN_TIMEOUT_MS     700
#define P1_TIMEOUT_MS       15000

#define DISTANCIA_MINIMA_CM 140
#define DISTANCIA_MAXIMA_CM 600

struct ConfigEntry {
    uint16_t energia;
    float    distancia;
};

const ConfigEntry CONFIG_TABLE[] = {
    { 30, 2.0 },
    { 40, 3.0 },
    { 50, 4.0 },
    { 60, 5.0 },
    { 70, 6.0 }
};

const uint8_t CONFIG_TABLE_SIZE = sizeof(CONFIG_TABLE) / sizeof(CONFIG_TABLE[0]);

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

Preferences prefs;
OneWire oneWire(PIN_DS18B20);
DallasTemperature ds18b20(&oneWire);

LD2420new radar(Serial2);
float thresholdDistancia = 2.0;
float thresholdEnergia   = 30.0;
volatile bool recebeuComando = false;
volatile float cmdEnergia = -1;
volatile float cmdDistancia = -1;
unsigned long ultimoPrint = 0;
unsigned long ultimoRestartRadar = 0;
uint32_t contadorLeiturasRadar = 0;

uint8_t configIndex = 0;

esp_now_peer_info_t peerP1;

DadoRadar_t dadosEnvio = {
    .id = 3,
    .contador = 0,
    .temperatura = 0.0,
    .chave = false,
    .radar_energia = 0.0,
    .radar_distancia = 0.0,
    .presenca = false,
    .micro_movimento = false,
    .mov_dist = 0,
    .mov_energy = 0,
    .sta_dist = 0,
    .sta_energy = 0,
    .config_index = 0,
    .config_energia = 30,
    .config_distancia = 2.0
};

unsigned long ultimoSensor = 0;
unsigned long ultimoPacoteP1 = 0;
bool peerAdicionado = false;
uint8_t canalAtual = 1;
bool chaveEstavel = false;

volatile bool beaconRecebido = false;
volatile uint8_t canalBeacon = 0;

uint8_t distanciaParaGate(float distanciaMetros) {
    uint8_t maxGate = (uint8_t)(distanciaMetros / 0.5);
    if (maxGate < 3) maxGate = 3;
    if (maxGate > 12) maxGate = 12;
    return maxGate;
}

void onDataRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
    if (len == sizeof(ComandoRadar_t)) {
        ComandoRadar_t cmd;
        memcpy(&cmd, data, sizeof(cmd));
        cmdEnergia = cmd.energia;
        cmdDistancia = cmd.distancia;
        recebeuComando = true;
        ultimoPacoteP1 = millis();
        return;
    }

    if (len == 2) {
        uint8_t primeiro = data[0];

        if (primeiro == MSG_BEACON) {
            Beacon_t b;
            memcpy(&b, data, sizeof(b));
            beaconRecebido = true;
            canalBeacon = b.canal;
            ultimoPacoteP1 = millis();
            return;
        }

        if (primeiro == MSG_CONFIG) {
            configIndex++;
            if (configIndex >= CONFIG_TABLE_SIZE) configIndex = 0;

            prefs.begin("ybytyra", false);
            prefs.putUChar("cfg", configIndex);
            prefs.end();

            Serial.printf(">>> MSG_CONFIG: avancando para nivel %u - reiniciando...\n", configIndex);
            vTaskDelay(pdMS_TO_TICKS(300));
            ESP.restart();
        }

        if (primeiro == 3) {
            ComandoLed_t cmd;
            memcpy(&cmd, data, sizeof(cmd));
            if (cmd.target == 3) {
                digitalWrite(PIN_LED, cmd.led ? HIGH : LOW);
                Serial.printf("LED: %s\n", cmd.led ? "ON" : "OFF");
            }
            ultimoPacoteP1 = millis();
            return;
        }
    }
}

bool escanearCanais();
void setupESPNow();

void setup() {
    Serial.begin(115200);
    vTaskDelay(pdMS_TO_TICKS(200));

    Serial.println("\n\n=============================================");
    Serial.println("   YBYTYRA P3 - v01.00.06");
    Serial.println("   Buzzer Silenciado (Apenas P1 apita)");
    Serial.println("=============================================");

    pinMode(PIN_LED, OUTPUT);
    pinMode(PIN_SWITCH, INPUT_PULLUP);
    pinMode(PIN_BUZZER, OUTPUT);
    digitalWrite(PIN_LED, LOW);
    digitalWrite(PIN_BUZZER, LOW); // Garante silêncio
    noTone(PIN_BUZZER);

    ds18b20.begin();
    ds18b20.setWaitForConversion(false);
    ds18b20.requestTemperatures();

    esp_reset_reason_t reason = esp_reset_reason();
    prefs.begin("ybytyra", false);

    if (reason == ESP_RST_POWERON || reason == ESP_RST_BROWNOUT || reason == ESP_RST_EXT) {
        configIndex = 0;
        prefs.putUChar("cfg", 0);
        Serial.printf("Reset tipo %d (power) -> config ZERADA\n", reason);
    } else {
        configIndex = prefs.getUChar("cfg", 0);
        Serial.printf("Reset tipo %d (software) -> config MANTIDA\n", reason);
    }
    prefs.end();

    if (configIndex >= CONFIG_TABLE_SIZE) configIndex = 0;

    thresholdEnergia   = CONFIG_TABLE[configIndex].energia;
    thresholdDistancia = CONFIG_TABLE[configIndex].distancia;

    dadosEnvio.config_index     = configIndex;
    dadosEnvio.config_energia   = (uint16_t)thresholdEnergia;
    dadosEnvio.config_distancia = thresholdDistancia;

    radar.begin(RADAR_RX, RADAR_TX, RADAR_BAUD);
    vTaskDelay(pdMS_TO_TICKS(2000));

    radar.setThresholdEnergy((uint16_t)thresholdEnergia);
    vTaskDelay(pdMS_TO_TICKS(50));
    uint8_t maxGate = distanciaParaGate(thresholdDistancia);
    radar.setGateRange(3, maxGate);
    vTaskDelay(pdMS_TO_TICKS(50));

    ultimoRestartRadar = millis();

    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    vTaskDelay(pdMS_TO_TICKS(100));

    setupESPNow();

    if (!escanearCanais()) {
        vTaskDelay(pdMS_TO_TICKS(5000));
        ESP.restart();
    }
}

void setupESPNow() {
    if (esp_now_init() != ESP_OK) return;
    esp_now_register_recv_cb(onDataRecv);
}

bool escanearCanais() {
    for (uint8_t ch = 1; ch <= 13; ch++) {
        esp_wifi_set_channel(ch, WIFI_SECOND_CHAN_NONE);
        vTaskDelay(pdMS_TO_TICKS(50));
        beaconRecebido = false;

        unsigned long inicio = millis();
        while (millis() - inicio < SCAN_TIMEOUT_MS) {
            if (beaconRecebido) {
                canalAtual = canalBeacon;
                esp_wifi_set_channel(canalAtual, WIFI_SECOND_CHAN_NONE);
                vTaskDelay(pdMS_TO_TICKS(50));

                memset(&peerP1, 0, sizeof(peerP1));
                uint8_t m1[] = MAC_P1;
                memcpy(peerP1.peer_addr, m1, 6);
                peerP1.channel = 0;
                peerP1.encrypt = false;

                if (esp_now_add_peer(&peerP1) == ESP_OK) {
                    peerAdicionado = true;
                    return true;
                }
            }
            vTaskDelay(pdMS_TO_TICKS(10));
        }
    }
    return false;
}

void loop() {
    unsigned long agora = millis();

    if (peerAdicionado && (agora - ultimoPacoteP1 > P1_TIMEOUT_MS)) {
        esp_now_del_peer(peerP1.peer_addr);
        peerAdicionado = false;
        if (!escanearCanais()) {
            vTaskDelay(pdMS_TO_TICKS(5000));
            ESP.restart();
        }
        ultimoPacoteP1 = millis();
    }

    if (recebeuComando) {
        recebeuComando = false;
        if (cmdEnergia >= 0) {
            thresholdEnergia = cmdEnergia;
            radar.setThresholdEnergy((uint16_t)thresholdEnergia);
        }
        if (cmdDistancia >= 0) {
            thresholdDistancia = cmdDistancia;
            uint8_t maxGate = distanciaParaGate(thresholdDistancia);
            radar.setGateRange(3, maxGate);
        }
    }

    if (agora - ultimoRestartRadar >= RADAR_RESTART_PERIODICO_MS) {
        ultimoRestartRadar = agora;
        radar.restart();
        vTaskDelay(pdMS_TO_TICKS(100));
        Serial2.end();
        vTaskDelay(pdMS_TO_TICKS(50));
        radar.begin(RADAR_RX, RADAR_TX, RADAR_BAUD);
        vTaskDelay(pdMS_TO_TICKS(500));
        radar.setThresholdEnergy((uint16_t)thresholdEnergia);
        vTaskDelay(pdMS_TO_TICKS(50));
        uint8_t maxGate = distanciaParaGate(thresholdDistancia);
        radar.setGateRange(3, maxGate);
        vTaskDelay(pdMS_TO_TICKS(50));
        contadorLeiturasRadar = 0;
    }

    if (radar.read()) {
        contadorLeiturasRadar++;

        uint16_t movDist = radar.getMovingDistance();
        uint8_t movEnergy = radar.getMovingTargetEnergy();
        bool movDetectado = (movDist > DISTANCIA_MINIMA_CM && movDist < DISTANCIA_MAXIMA_CM) && (movEnergy >= thresholdEnergia);

        uint16_t staDist = radar.getStaticDistance();
        uint8_t staEnergy = radar.getMaxStaticEnergy();
        bool staDetectado = (staDist > DISTANCIA_MINIMA_CM && staDist < DISTANCIA_MAXIMA_CM) && (staEnergy >= thresholdEnergia);

        uint16_t dist;
        uint8_t energia;

        if (movDetectado && staDetectado) {
            if (movDist < staDist) { dist = movDist; energia = movEnergy; }
            else { dist = staDist; energia = staEnergy; }
        } else if (movDetectado) { dist = movDist; energia = movEnergy; }
        else if (staDetectado) { dist = staDist; energia = staEnergy; }
        else { dist = movDist; energia = movEnergy; }

        bool presencaFinal = movDetectado || staDetectado;
        if (presencaFinal && (dist / 100.0) > thresholdDistancia) presencaFinal = false;

        bool microMov = staDetectado && !movDetectado && staEnergy >= (thresholdEnergia / 2);

        dadosEnvio.radar_energia = energia;
        dadosEnvio.radar_distancia = dist / 100.0;
        dadosEnvio.presenca = presencaFinal;
        dadosEnvio.micro_movimento = microMov;
        dadosEnvio.mov_dist   = movDist;
        dadosEnvio.mov_energy = movEnergy;
        dadosEnvio.sta_dist   = staDist;
        dadosEnvio.sta_energy = staEnergy;
        dadosEnvio.config_index     = configIndex;
        dadosEnvio.config_energia   = (uint16_t)thresholdEnergia;
        dadosEnvio.config_distancia = thresholdDistancia;
        
        // BUZZER REMOVIDO DESTE BLOCO (Regra: Apenas P1 apita)
    }

    static bool leituraAnterior = true;
    static unsigned long tMudanca = 0;
    bool leituraAtual = (digitalRead(PIN_SWITCH) == LOW);
    if (leituraAtual != leituraAnterior) {
        tMudanca = agora;
        leituraAnterior = leituraAtual;
    }
    if ((agora - tMudanca) >= DEBOUNCE_MS) {
        chaveEstavel = leituraAnterior;
    }

    if (peerAdicionado && (agora - ultimoSensor >= SENSOR_INTERVAL)) {
        ultimoSensor = agora;

        ds18b20.requestTemperatures();
        float temp = ds18b20.getTempCByIndex(0);
        dadosEnvio.temperatura = (temp != DEVICE_DISCONNECTED_C) ? temp : -999.0;
        dadosEnvio.chave = chaveEstavel;
        dadosEnvio.contador++;

        esp_now_send(peerP1.peer_addr, (uint8_t*)&dadosEnvio, sizeof(dadosEnvio));
    }

    vTaskDelay(pdMS_TO_TICKS(10));
}