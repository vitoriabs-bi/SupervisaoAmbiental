# Arquitetura — Supervisão Ambiental IoT

## 1. Visão geral

O projeto implementa uma solução de **Internet das Coisas (IoT)** para supervisão ambiental.

O dispositivo baseado em **ESP32** coleta:

- temperatura;
- umidade;
- luminosidade.

As medições são enviadas por **MQTT** para a infraestrutura FIWARE. O **Orion Context Broker** mantém o estado atual da entidade e o **STH-Comet** registra o histórico das medições.

A aplicação web em **ASP.NET Core 8** consulta o Orion e o STH-Comet por meio de seus serviços, apresenta os dados ao usuário e participa do processo de monitoramento automático e envio de comandos de alerta. A API não acessa o MongoDB diretamente.

---

## Diagrama de arquitetura para apresentação

![Fluxos de telemetria e comandos com FIWARE e ESP32](diagrama-arquitetura.png)

- [Diagrama em SVG](diagrama-arquitetura.svg)
- [Fonte editável Graphviz](diagrama-arquitetura.dot)
- O esquema de ligação física por pinos está em `../device/diagram.json` (Wokwi), não nesta imagem.

## 2. Arquitetura em camadas

```mermaid
flowchart TB
    D["DEVICE<br/>ESP32 + DHT + LDR + LED + Buzzer + OLED"]
    M["TRANSPORTE<br/>Mosquitto / MQTT"]
    I["ADAPTAÇÃO<br/>FIWARE IoT Agent UltraLight"]
    O["CONTEXTO<br/>Orion Context Broker"]
    S["HISTÓRICO<br/>STH-Comet + MongoDB"]
    A["APLICAÇÃO<br/>ASP.NET Core 8 + Dashboard"]

    D -->|Telemetria MQTT| M
    M --> I
    I -->|NGSI-v2| O
    O -->|Notificações| S
    S --> A
    O --> A

    A -->|Comando NGSI-v2| O
    O --> I
    I -->|MQTT| M
    M -->|Comando| D
```

---

## 3. Componentes

### 3.1 ESP32

O ESP32 é responsável por:

- realizar a leitura dos sensores;
- converter a leitura do LDR para uma escala de luminosidade;
- conectar-se ao Wi-Fi;
- publicar as medições via MQTT;
- receber comandos MQTT;
- acionar o LED azul;
- acionar o buzzer;
- apresentar informações no display OLED.

No Wokwi, o código utiliza **DHT22**. No modo físico, o código está preparado para **DHT11**, conforme a seleção `SIMULACAO_WOKWI` no `sketch.ino`.

---

### 3.2 Sensores e atuadores

| Componente | GPIO | Função |
|---|---:|---|
| DHT | 15 | Temperatura e umidade |
| LDR | 34 | Luminosidade |
| LED RGB — vermelho | 25 | Canal configurado |
| LED RGB — verde | 26 | Canal configurado |
| LED azul | 33 | Alerta |
| Buzzer | 27 | Alerta sonoro |
| LED integrado | 2 | Indicação de conexão |
| OLED SDA | 21 | I²C |
| OLED SCL | 22 | I²C |

O projeto utiliza um OLED SSD1306 de 128×64 no endereço I²C `0x3C`. Os pinos RGB vermelho (25) e verde (26) são configurados, enquanto o canal azul (GPIO 33) é utilizado para os alertas.

---

## 4. Fluxo de telemetria

O caminho das medições é:

```text
ESP32
  │
  │ t|26.3|h|61.0|l|45
  ▼
MQTT / Mosquitto
  │
  ▼
FIWARE IoT Agent UltraLight
  │
  │ NGSI-v2
  ▼
Orion Context Broker
  │
  ├──────────────► Estado atual
  │
  └──────────────► STH-Comet
                       │
                       ▼
                    MongoDB
                       │
                       ▼
                 Histórico
```

### Tópico de telemetria

```text
/ul/N2SUP/env001/attrs
```

Exemplo de payload:

```text
t|26.3|h|61.0|l|45
```

Onde:

```text
t = temperatura
h = umidade
l = luminosidade
```

---

## 5. Fluxo de comandos

Os comandos seguem o caminho inverso:

```text
Dashboard / Monitoramento automático
             │
             ▼
       ASP.NET Core API
             │
             ▼
     Orion Context Broker
             │
             ▼
   IoT Agent UltraLight
             │
             ▼
       Mosquitto MQTT
             │
             ▼
            ESP32
             │
       ┌─────┴─────┐
       ▼           ▼
     LED         Buzzer
```

O tópico de comando utilizado pelo dispositivo é:

```text
/N2SUP/env001/cmd
```

Exemplo:

```text
env001@alert|temperature
```

A confirmação publicada pelo ESP32 utiliza:

```text
/ul/N2SUP/env001/cmdexe
```

Exemplo:

```text
env001@alert|ok
```

---

## 6. Entidade FIWARE

A entidade principal utilizada pelo projeto é:

```text
ID:
urn:ngsi-ld:EnvMonitor:001

Tipo:
EnvMonitor
```

Os atributos ambientais principais são:

```text
temperature
humidity
luminosity
```

A comunicação entre a aplicação e o FIWARE utiliza o modelo **NGSI-v2**.

---

## 7. Orion Context Broker

O Orion é responsável pelo **estado atual** da entidade.

A API utiliza o Orion para:

- consultar a medição atual;
- listar entidades;
- consultar uma entidade;
- criar entidades;
- atualizar entidades;
- excluir entidades;
- enviar o comando de alerta.

O Orion também encaminha o comando recebido para o IoT Agent.

---

## 8. IoT Agent UltraLight

O IoT Agent funciona como camada de adaptação entre:

```text
MQTT / UltraLight
```

e:

```text
NGSI-v2
```

No fluxo de provisionamento, a aplicação/infraestrutura utiliza a interface HTTP do IoT Agent.

No fluxo normal:

```text
ESP32
  ↓
MQTT UltraLight
  ↓
IoT Agent
  ↓
NGSI-v2
  ↓
Orion
```

---

## 9. Mosquitto

O Mosquitto é o broker MQTT.

Ele recebe:

```text
Telemetria do ESP32
```

e entrega:

```text
Telemetria → IoT Agent
Comandos → ESP32
```

Os tópicos utilizados pelo dispositivo são:

```text
/ul/N2SUP/env001/attrs
/N2SUP/env001/cmd
/ul/N2SUP/env001/cmdexe
```

---

## 10. STH-Comet e histórico

O STH-Comet é utilizado para persistir e consultar o histórico das medições.

O fluxo é:

```text
Orion
  ↓
notificação
  ↓
STH-Comet
  ↓
MongoDB
```

A API consulta o **STH-Comet** para:

- apresentar gráficos históricos;
- obter as amostras utilizadas pelo monitoramento automático;
- consolidar mensagens de temperatura, umidade e luminosidade.

---

## 11. ASP.NET Core

A aplicação foi desenvolvida em:

```text
ASP.NET Core 8
C#
```

A estrutura principal é:

```text
Controllers
    ↓
Services
    ↓
FIWARE
```

Os controllers recebem as requisições HTTP.

Os services concentram a comunicação com:

- Orion;
- STH-Comet;
- monitoramento automático;
- controle de alertas;
- configuração.

O front-end está dentro de:

```text
wwwroot/
```

e utiliza:

```text
HTML
CSS
JavaScript
```

---

## 12. Monitoramento automático

O monitoramento automático é executado pela API por meio de um `BackgroundService`.

O ciclo é:

```text
STH-Comet
   ↓
últimas amostras
   ↓
janela de análise
   ↓
cálculo das médias
   ↓
comparação com limites
   ↓
modo de alerta
   ↓
Orion
   ↓
ESP32
```

### Configuração padrão

```text
Intervalo de avaliação: 5 s
Janela de análise: 30 s
Últimas amostras: 6
Mínimo de amostras: 3
Idade máxima da amostra mais recente: 15 s
Prioridade manual: 60 s
```

---

## 13. Regra de decisão

A avaliação automática verifica as grandezas nesta ordem:

```text
Temperatura
    ↓
Umidade
    ↓
Luminosidade
```

Os limites padrão são:

| Grandeza | Mínimo | Máximo |
|---|---:|---:|
| Temperatura | 15 °C | 35 °C |
| Umidade | 30 % | 80 % |
| Luminosidade | 20 % | 90 % |

Exemplo:

```text
Média de temperatura = 38 °C
Média de umidade = 60 %
Média de luminosidade = 50 %
```

Resultado:

```text
temperature
```

Se todas as médias estiverem disponíveis e dentro dos limites:

```text
normal
```

Se não houver dados confiáveis suficientes para todas as grandezas, o sistema não força o estado `normal` e preserva o comando anterior.

---

## 14. Controle de alertas

Os modos suportados são:

```text
normal
temperature
humidity
luminosity
```

### Temperatura

O ESP32 utiliza:

```text
LED azul
Buzzer: 2100 Hz
```

### Umidade

O ESP32 utiliza:

```text
LED azul
Buzzer: 1300 Hz
```

### Luminosidade

O ESP32 utiliza:

```text
LED azul
Buzzer: 750 Hz
```

### Normal

```text
LED desligado
Buzzer desligado
```

Os padrões de acionamento do LED e do buzzer são implementados diretamente no `sketch.ino`.

---

## 15. Prioridade de comando manual

Quando um usuário envia um comando manual pela API, o sistema registra temporariamente a prioridade manual.

O período padrão é:

```text
60 segundos
```

Durante esse período, o monitoramento automático não substitui o comando manual.

Isso permite realizar testes pelo Swagger sem que a automação altere imediatamente o modo escolhido.

---

## 16. Comunicação entre as partes

| Origem | Destino | Tecnologia | Finalidade |
|---|---|---|---|
| ESP32 | Mosquitto | MQTT | Telemetria |
| Mosquitto | IoT Agent | MQTT | Entrega da telemetria |
| IoT Agent | Orion | NGSI-v2 | Atualização de contexto |
| Orion | STH-Comet | Notificação | Persistência histórica |
| API | Orion | HTTP / NGSI-v2 | Estado e comandos |
| API | STH-Comet | HTTP | Histórico |
| Orion | IoT Agent | NGSI-v2 | Encaminhamento de comandos |
| IoT Agent | Mosquitto | MQTT | Comandos |
| Mosquitto | ESP32 | MQTT | Execução dos comandos |
| Dashboard | API | HTTP/JSON | Consulta e controle |

---

## 17. Onde os componentes são executados

### Dispositivo

```text
ESP32 físico
```

ou:

```text
Wokwi
```

### Infraestrutura IoT

Os serviços FIWARE e o broker MQTT são executados na infraestrutura EC2 utilizada pelo projeto:

```text
AWS Learner Lab
```

com os serviços organizados por Docker Compose.

### Aplicação

A API ASP.NET Core e o dashboard podem ser executados localmente pela equipe, conforme a configuração do projeto.

---

## 18. Visão completa

```mermaid
flowchart LR
    ESP["ESP32<br/>DHT + LDR<br/>LED + Buzzer + OLED"]
    MQTT["Mosquitto<br/>MQTT :1883"]
    IOTA["IoT Agent<br/>UltraLight"]
    ORION["Orion Context Broker<br/>:1026"]
    STH["STH-Comet<br/>:8666"]
    DB[("MongoDB")]
    API["ASP.NET Core 8<br/>API + BackgroundService"]
    WEB["Dashboard<br/>HTML/CSS/JS"]

    ESP -->|"telemetria"| MQTT
    MQTT -->|"MQTT"| IOTA
    IOTA -->|"NGSI-v2"| ORION
    ORION -->|"notificação"| STH
    STH --> DB

    WEB -->|"HTTP/JSON"| API
    API -->|"estado atual"| ORION
    API -->|"histórico"| STH

    API -->|"comando alert"| ORION
    ORION --> IOTA
    IOTA --> MQTT
    MQTT -->|"comando"| ESP
```

---

## 19. Resumo do fluxo

### Telemetria

```text
Sensores
→ ESP32
→ MQTT
→ Mosquitto
→ IoT Agent
→ Orion
→ STH-Comet
→ MongoDB
```

### Consulta

```text
Dashboard
→ API
→ Orion / STH-Comet
→ API
→ Dashboard
```

### Alerta automático

```text
STH-Comet
→ médias
→ limites
→ decisão
→ API
→ Orion
→ IoT Agent
→ MQTT
→ ESP32
→ LED/Buzzer
```

### Alerta manual

```text
Dashboard
→ POST /api/Alertas
→ API
→ Orion
→ IoT Agent
→ MQTT
→ ESP32
```

---

## 20. Separação de responsabilidades

A arquitetura mantém as responsabilidades separadas:

- **ESP32:** aquisição e atuação;
- **MQTT/Mosquitto:** transporte das mensagens;
- **IoT Agent:** adaptação do protocolo;
- **Orion:** contexto e estado atual;
- **STH-Comet/MongoDB:** histórico;
- **ASP.NET Core:** regras de aplicação, consultas, configuração e automação;
- **Dashboard:** apresentação e interação com o usuário.

Essa separação evita que o dashboard ou a API precisem acessar diretamente o hardware ou o banco de dados do FIWARE.
