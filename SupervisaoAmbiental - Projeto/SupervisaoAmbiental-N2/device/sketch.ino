/*

 * FESA - N2 Supervisao Ambiental IoT

 *

 * ESP32 + DHT11 fisico / DHT22 Wokwi + LDR + LED azul + Buzzer + OLED

 *

 * FLUXO DAS MEDICOES:

 * ESP32 -> MQTT -> IoT Agent -> Orion -> STH-Comet

 *

 * Topico: /ul/N2SUP/env001/attrs

 * Exemplo: t|26.3|h|61.0|l|45

 *

 * FLUXO DOS COMANDOS:

 * API -> Orion -> IoT Agent -> MQTT -> ESP32

 *

 * Topico: /N2SUP/env001/cmd

 * Exemplo: env001@alert|temperature

 *

 * Confirmacao:

 * /ul/N2SUP/env001/cmdexe

 *

 * A decisao automatica de quando alertar pertence ao servico de fundo da API ASP.NET Core.

 * O ESP32 executa os modos recebidos via MQTT.

 */

#include <Arduino.h>

#include <WiFi.h>

#include <PubSubClient.h>

#include <Wire.h>

#include <Adafruit_GFX.h>

#include <Adafruit_SSD1306.h>

#include <DHTesp.h>

// ================= CONFIGURACOES =================

// 1 = Wokwi com DHT22

// 0 = ESP32 fisico com DHT11

#define SIMULACAO_WOKWI 0

#if SIMULACAO_WOKWI

const char* WIFI_SSID = "Wokwi-GUEST";

const char* WIFI_PASSWORD = "";

#else

const char* WIFI_SSID = "SUA_REDE_WIFI_2G";

const char* WIFI_PASSWORD = "SUA_SENHA_WIFI";

#endif

// ================= MQTT / AWS =================

const char* MQTT_BROKER = "52.0.230.166";

const uint16_t MQTT_PORT = 1883;

const char* MQTT_USER = "";

const char* MQTT_PASSWORD = "";

const char* APIKEY = "N2SUP";

const char* DEVICE_ID = "env001";

// ================= PINOS =================

const uint8_t PIN_DHT = 15;

const uint8_t PIN_LDR = 34;

const uint8_t PIN_RGB_R = 25;
const uint8_t PIN_RGB_G = 26;
const uint8_t PIN_LED_AZUL = 33; // RGB de catodo comum: somente azul

const uint8_t PIN_BUZZER = 27;

const uint8_t PIN_LED_WIFI = 2;

const uint8_t PIN_OLED_SDA = 21;

const uint8_t PIN_OLED_SCL = 22;

// ================= LUMINOSIDADE =================

// 100 = muita luz

// 0 = pouca luz

// O LDR da montagem fisica foi observado com comportamento oposto
// ao utilizado na simulacao. Em ambos, 0 = escuro e 100 = muita luz.
#if SIMULACAO_WOKWI
const bool INVERTER_LDR = true;
#else
const bool INVERTER_LDR = false;
#endif

// ================= INTERVALOS =================

const unsigned long INTERVALO_LEITURA_MS = 2500UL;

const unsigned long INTERVALO_PUBLICACAO_MS = 5000UL;

const unsigned long INTERVALO_WIFI_MS = 10000UL;

const unsigned long INTERVALO_MQTT_MS = 4000UL;

const unsigned long INTERVALO_OLED_MS = 400UL;

// ================= OBJETOS =================

WiFiClient wifiClient;

PubSubClient mqtt(wifiClient);

DHTesp dht;

Adafruit_SSD1306 display(

  128,

  64,

  &Wire,

  -1

);

// ================= VARIAVEIS =================

String topicoAtributos;

String topicoComandos;

String topicoConfirmacao;

String mqttClientId;

float temperatura = NAN;

float umidade = NAN;

int luminosidade = 0;

bool leituraDhtValida = false;

bool primeiraLeituraLdr = true;

bool oledDisponivel = false;

unsigned long ultimaLeitura = 0;

unsigned long ultimaPublicacao = 0;

unsigned long ultimaTentativaWiFi = 0;

unsigned long ultimaTentativaMQTT = 0;

unsigned long ultimaTela = 0;

unsigned long inicioAlerta = 0;

// ================= MODOS DE ALERTA =================

enum class ModoAlerta {

  NORMAL,

  TEMPERATURA,

  UMIDADE,

  LUMINOSIDADE

};

ModoAlerta modoAlerta = ModoAlerta::NORMAL;

bool buzzerLigado = false;

uint16_t frequenciaAtual = 0;

// ================= NOME DO ALERTA =================

const char* nomeAlerta(ModoAlerta modo) {

  switch (modo) {

    case ModoAlerta::TEMPERATURA:

      return "TEMPERATURA";

    case ModoAlerta::UMIDADE:

      return "UMIDADE";

    case ModoAlerta::LUMINOSIDADE:

      return "LUMINOSIDADE";

    default:

      return "NORMAL";

  }

}

// ================= LEITURA DOS SENSORES =================

void atualizarSensores() {

  unsigned long agora = millis();

  if (

    ultimaLeitura != 0 &&

    agora - ultimaLeitura < INTERVALO_LEITURA_MS

  ) {

    return;

  }

  ultimaLeitura = agora;

  // -------- DHT22 / DHT11 --------

  TempAndHumidity dados = dht.getTempAndHumidity();

  leituraDhtValida =

    !isnan(dados.temperature) &&

    !isnan(dados.humidity) &&

    dados.humidity >= 0.0f &&

    dados.humidity <= 100.0f;

  if (leituraDhtValida) {

    temperatura = dados.temperature;

    umidade = dados.humidity;

  } else {

    Serial.printf(

      "[SENSOR] Falha no DHT (GPIO %u): %s. Envio suspenso.\n",

      PIN_DHT,

      dht.getStatusString()

    );

  }

  // -------- LDR --------

  int valorAnalogico = analogRead(PIN_LDR);

  int luz;

  if (INVERTER_LDR) {

    luz = map(

      valorAnalogico,

      0,

      4095,

      100,

      0

    );

  } else {

    luz = map(

      valorAnalogico,

      0,

      4095,

      0,

      100

    );

  }

  luz = constrain(luz, 0, 100);

  if (primeiraLeituraLdr) {

    luminosidade = luz;

    primeiraLeituraLdr = false;

  } else {

    luminosidade =

      (luminosidade * 3 + luz) / 4;

  }

  // -------- MONITOR SERIAL --------

  if (leituraDhtValida) {

    Serial.printf(

      "[SENSOR] T=%.1f C | U=%.1f %% | Luz=%d %% | LDR ADC=%d\n",

      temperatura,

      umidade,

      luminosidade,

      valorAnalogico

    );

  }

}

// ================= PUBLICAR MEDICOES =================

void publicarMedicoes() {

  if (!mqtt.connected()) {

    return;

  }

  if (!leituraDhtValida) {

    return;

  }

  char mensagem[80];

  snprintf(

    mensagem,

    sizeof(mensagem),

    "t|%.1f|h|%.1f|l|%d",

    temperatura,

    umidade,

    luminosidade

  );

  bool publicado = mqtt.publish(

    topicoAtributos.c_str(),

    mensagem

  );

  if (publicado) {

    ultimaPublicacao = millis();

    Serial.printf(

      "[MQTT] -> %s : %s\n",

      topicoAtributos.c_str(),

      mensagem

    );

  } else {

    Serial.println(

      "[MQTT] Falha ao publicar as medicoes."

    );

  }

}

// ================= CONFIRMAR COMANDO =================

void confirmarComando(const char* resultado) {

  if (!mqtt.connected()) {

    return;

  }

  String resposta =

    String(DEVICE_ID) +

    "@alert|" +

    resultado;

  mqtt.publish(

    topicoConfirmacao.c_str(),

    resposta.c_str()

  );

  Serial.printf(

    "[MQTT] -> %s : %s\n",

    topicoConfirmacao.c_str(),

    resposta.c_str()

  );

}

// ================= RECEBER COMANDOS =================

void receberComando(

  char* topico,

  byte* payload,

  unsigned int tamanho

) {

  String mensagem;

  mensagem.reserve(tamanho);

  for (unsigned int i = 0; i < tamanho; i++) {

    mensagem += (char)payload[i];

  }

  Serial.printf(

    "[MQTT] <- %s : %s\n",

    topico,

    mensagem.c_str()

  );

  String prefixo =

    String(DEVICE_ID) + "@alert|";

  if (!mensagem.startsWith(prefixo)) {

    Serial.println(

      "[ALERTA] Comando ignorado."

    );

    return;

  }

  String modo = mensagem.substring(

    prefixo.length()

  );

  modo.trim();

  modo.toLowerCase();

  if (modo == "normal") {

    modoAlerta = ModoAlerta::NORMAL;

  } else if (modo == "temperature") {

    modoAlerta = ModoAlerta::TEMPERATURA;

  } else if (modo == "humidity") {

    modoAlerta = ModoAlerta::UMIDADE;

  } else if (modo == "luminosity") {

    modoAlerta = ModoAlerta::LUMINOSIDADE;

  } else {

    Serial.printf(

      "[ALERTA] Modo invalido: %s\n",

      modo.c_str()

    );

    confirmarComando("invalid_mode");

    return;

  }

  inicioAlerta = millis();

  Serial.printf(

    "[ALERTA] Novo modo: %s\n",

    nomeAlerta(modoAlerta)

  );

  confirmarComando("ok");

}

// ================= CONEXAO WIFI =================

void manterWiFi() {

  if (WiFi.status() == WL_CONNECTED) {

    return;

  }

  unsigned long agora = millis();

  if (

    ultimaTentativaWiFi != 0 &&

    agora - ultimaTentativaWiFi < INTERVALO_WIFI_MS

  ) {

    return;

  }

  ultimaTentativaWiFi = agora;

  WiFi.mode(WIFI_STA);

  WiFi.begin(

    WIFI_SSID,

    WIFI_PASSWORD

  );

  Serial.printf(

    "[WIFI] Conectando a %s...\n",

    WIFI_SSID

  );

}

// ================= CONEXAO MQTT =================

void manterMQTT() {

  if (WiFi.status() != WL_CONNECTED) {

    return;

  }

  if (mqtt.connected()) {

    return;

  }

  unsigned long agora = millis();

  if (

    ultimaTentativaMQTT != 0 &&

    agora - ultimaTentativaMQTT < INTERVALO_MQTT_MS

  ) {

    return;

  }

  ultimaTentativaMQTT = agora;

  Serial.printf(

    "[MQTT] Conectando a %s:%u...\n",

    MQTT_BROKER,

    MQTT_PORT

  );

  bool conectado;

  if (strlen(MQTT_USER) > 0) {

    conectado = mqtt.connect(

      mqttClientId.c_str(),

      MQTT_USER,

      MQTT_PASSWORD

    );

  } else {

    conectado = mqtt.connect(

      mqttClientId.c_str()

    );

  }

  if (!conectado) {

    Serial.printf(

      "[MQTT] Falhou (codigo %d).\n",

      mqtt.state()

    );

    return;

  }

  Serial.println("[MQTT] Conectado.");

  if (mqtt.subscribe(topicoComandos.c_str())) {

    Serial.printf(

      "[MQTT] Ouvindo %s\n",

      topicoComandos.c_str()

    );

  } else {

    Serial.println(

      "[MQTT] Falha ao assinar comandos."

    );

  }

  publicarMedicoes();

}

// ================= LED E BUZZER =================

void atualizarAtuadores() {

  unsigned long fase =

    millis() - inicioAlerta;

  bool ligar = false;

  uint16_t frequencia = 0;

  switch (modoAlerta) {

    case ModoAlerta::TEMPERATURA: {

      unsigned long t = fase % 700UL;

      ligar =

        (t < 160UL) ||

        (t >= 250UL && t < 410UL);

      frequencia = 2100;

      break;

    }

    case ModoAlerta::UMIDADE: {

      ligar =

        (fase % 1200UL) < 380UL;

      frequencia = 1300;

      break;

    }

    case ModoAlerta::LUMINOSIDADE: {

      unsigned long t = fase % 1100UL;

      ligar =

        (t < 120UL) ||

        (t >= 240UL && t < 360UL) ||

        (t >= 480UL && t < 600UL);

      frequencia = 750;

      break;

    }

    default: {

      ligar = false;

      break;

    }

  }

  // -------- LED AZUL --------

  digitalWrite(

    PIN_LED_AZUL,

    ligar ? HIGH : LOW

  );

  // -------- BUZZER --------

  if (

    ligar &&

    (!buzzerLigado || frequenciaAtual != frequencia)

  ) {

    tone(

      PIN_BUZZER,

      frequencia

    );

    buzzerLigado = true;

    frequenciaAtual = frequencia;

  } else if (!ligar && buzzerLigado) {

    noTone(PIN_BUZZER);

    buzzerLigado = false;

    frequenciaAtual = 0;

  }

  // -------- LED INTEGRADO --------

  bool estadoWiFi =

    mqtt.connected() ||

    ((millis() / 500UL) % 2UL == 0UL);

  digitalWrite(

    PIN_LED_WIFI,

    estadoWiFi ? HIGH : LOW

  );

}

// ================= DISPLAY OLED =================

void atualizarOLED() {

  if (!oledDisponivel) {

    return;

  }

  unsigned long agora = millis();

  if (

    ultimaTela != 0 &&

    agora - ultimaTela < INTERVALO_OLED_MS

  ) {

    return;

  }

  ultimaTela = agora;

  display.clearDisplay();

  // -------- CABECALHO --------

  display.fillRect(

    0,

    0,

    128,

    12,

    SSD1306_WHITE

  );

  display.setTextSize(1);

  display.setTextColor(

    SSD1306_BLACK

  );

  display.setCursor(11, 2);

  display.print(

    "MONITOR AMBIENTAL"

  );

  display.setTextColor(

    SSD1306_WHITE

  );

  // -------- TEMPERATURA --------

  display.setCursor(0, 16);

  display.print("TEMP:  ");

  if (leituraDhtValida) {

    display.print(

      temperatura,

      1

    );

  } else {

    display.print("--.-");

  }

  display.print(" C");

  // -------- UMIDADE --------

  display.setCursor(0, 26);

  display.print("UMID:  ");

  if (leituraDhtValida) {

    display.print(

      umidade,

      1

    );

  } else {

    display.print("--.-");

  }

  display.print(" %");

  // -------- LUMINOSIDADE --------

  display.setCursor(0, 36);

  display.print("LUZ:   ");

  display.print(luminosidade);

  display.print(" %");

  // -------- ALERTA --------

  display.setCursor(0, 46);

  display.print("ALERTA: ");

  display.print(

    nomeAlerta(modoAlerta)

  );

  // -------- CONEXAO --------

  display.setCursor(0, 56);

  if (WiFi.status() != WL_CONNECTED) {

    display.print(

      "WIFI: DESCONECTADO"

    );

  } else {

    if (mqtt.connected()) {

      display.print(

        "MQTT: CONECTADO"

      );

    } else {

      display.print(

        "MQTT: OFFLINE"

      );

    }

  }

  display.display();

}

// ================= SETUP =================

void setup() {

  Serial.begin(115200);

  Serial.println();

  Serial.println(

    "=== N2 MONITORAMENTO AMBIENTAL ==="

  );

  // -------- PINOS --------
  pinMode(PIN_RGB_R, OUTPUT);
  pinMode(PIN_RGB_G, OUTPUT);
  digitalWrite(PIN_RGB_R, LOW);
  digitalWrite(PIN_RGB_G, LOW);

  pinMode(

    PIN_LED_AZUL,

    OUTPUT

  );

  pinMode(

    PIN_LED_WIFI,

    OUTPUT

  );

  pinMode(

    PIN_BUZZER,

    OUTPUT

  );

  digitalWrite(

    PIN_LED_AZUL,

    LOW

  );

  digitalWrite(

    PIN_LED_WIFI,

    LOW

  );

  noTone(PIN_BUZZER);

  analogReadResolution(12);

  // -------- SENSOR DHT --------

#if SIMULACAO_WOKWI

  dht.setup(

    PIN_DHT,

    DHTesp::DHT22

  );

#else

  dht.setup(

    PIN_DHT,

    DHTesp::DHT11

  );

#endif

  // -------- OLED --------

  Wire.begin(

    PIN_OLED_SDA,

    PIN_OLED_SCL

  );

  oledDisponivel = display.begin(

    SSD1306_SWITCHCAPVCC,

    0x3C

  );

  if (!oledDisponivel) {

    Serial.println(

      "[OLED] Tela nao encontrada."

    );

  }

  // -------- TOPICOS MQTT --------

  String base =

    String("/") +

    APIKEY +

    "/" +

    DEVICE_ID;

  topicoAtributos =

    String("/ul") +

    base +

    "/attrs";

  topicoComandos =

    base +

    "/cmd";

  topicoConfirmacao =

    String("/ul") +

    base +

    "/cmdexe";

  // -------- IDENTIFICADOR MQTT --------

  mqttClientId =

    String("n2-") +

    DEVICE_ID +

    "-" +

    String(

      (uint32_t)ESP.getEfuseMac(),

      HEX

    );

  // -------- CONFIGURAR MQTT --------

  mqtt.setServer(

    MQTT_BROKER,

    MQTT_PORT

  );

  mqtt.setCallback(

    receberComando

  );

  mqtt.setKeepAlive(60);

  mqtt.setBufferSize(512);

  // -------- INICIAR WIFI --------

  manterWiFi();

  // Aguarda o tempo minimo para a primeira leitura.

  ultimaLeitura = millis();

  atualizarOLED();

}

// ================= LOOP =================

void loop() {

  // Sensores e componentes continuam

  // funcionando mesmo sem conexao.

  atualizarSensores();

  atualizarAtuadores();

  atualizarOLED();

  // -------- WIFI --------

  manterWiFi();

  if (WiFi.status() != WL_CONNECTED) {

    return;

  }

  // -------- MQTT --------

  manterMQTT();

  if (!mqtt.connected()) {

    return;

  }

  mqtt.loop();

  // -------- PUBLICACAO AUTOMATICA --------

  unsigned long agora = millis();

  if (

    ultimaPublicacao == 0 ||

    agora - ultimaPublicacao >= INTERVALO_PUBLICACAO_MS

  ) {

    publicarMedicoes();

  }

}