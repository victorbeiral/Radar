# Projeto ESP01-RELE-MQTT

## 1. Apresentação

O projeto ESP01-RELE-MQTT tem como objetivo
adquirir conhecimento sobre o funcionamento,
a programação e as possibilidades de
utilização do módulo ESP-01/ESP8266.

A primeira etapa consiste em controlar
o relé de uma placa ESP-01 por meio de um
telefone celular, utilizando comunicação MQTT.

O projeto também servirá como base para
testes posteriores de comunicação ESP-NOW
e integração com sensores.

## 2. Hardware utilizado

- Módulo ESP-01/01S Relay V4.0 — TB: IOT-MCU.
- Placa com relé alimentada em 5 V.
- Adaptador USB-serial CH340 para programação
  do ESP8266.
- Botão momentâneo para seleção do modo
  de gravação.

### Procedimento de gravação

1. Com o adaptador fora da USB, pressionar
   o botão.
2. Conectar o adaptador à USB mantendo
   o botão pressionado.
3. Soltar o botão.
4. Realizar a gravação.
5. Retirar o adaptador da USB.
6. Reconectar sem pressionar o botão para
   executar o programa.

## 3. Software e comunicação

- Arduino IDE.
- Biblioteca ESP8266WiFi.
- Biblioteca PubSubClient.
- Protocolo MQTT.
- Broker MQTT utilizado pelo ESP:
  `broker.hivemq.com`.
- Porta: 1883.
- Comunicação TCP, sem TLS.

### Tópicos MQTT utilizados

- Comando:
  `rele/casa7F3A/ambiente01/comando`
- Estado:
  `rele/casa7F3A/ambiente01/estado`
- Status:
  `rele/casa7F3A/ambiente01/status`

## 4. Controle do relé pelo computador

Foi desenvolvido e gravado firmware
no ESP-01.

O controle do relé por meio do MQTT Explorer,
no Windows, foi testado e está funcionando.

Esse resultado confirma o funcionamento
básico do módulo, do firmware e da
comunicação MQTT nesse ambiente.

## 5. Controle pelo telefone celular

Equipamento utilizado:

- Motorola Edge 60 Fusion.
- Aplicativo IoT MQTT Panel, versão 3.03.22.

O telefone conseguiu estabelecer conexão
com um broker MQTT em determinados testes.
Entretanto, o comando enviado pelo painel
ainda não produz o acionamento esperado
do relé.

O problema permanece em investigação.

O desenvolvedor do IoT MQTT Panel forneceu
orientações de configuração e depuração,
incluindo a utilização de um painel Text Output
e a opção Connect IPv6 Only.

A pendência de comunicação pelo celular
é considerada bloqueante para a conclusão
da primeira etapa.

## 6. Objetivos e etapas futuras

Após concluir o controle do relé pelo
telefone celular:

1. Consolidação e documentação dos resultados
   da etapa MQTT.
2. Estudos e testes de comunicação ESP-NOW.
3. Integração entre ESP-01 e ESP32.
4. Utilização de um sensor de temperatura
   e umidade com comunicação I²C.
5. Transmissão das informações do sensor
   do ESP-01 para o ESP32 por ESP-NOW.

## 7. Resultado esperado

Ao concluir as etapas previstas, teremos
adquirido conhecimento prático sobre:

- Programação e utilização do ESP-01.
- Controle de relés por MQTT.
- Comunicação entre dispositivos.
- Integração de sensores por I²C.
- Comunicação ESP-NOW entre ESP-01 e ESP32.

Esse conhecimento será utilizado como
referência para trabalhos posteriores
de desenvolvimento de sistemas de automação.