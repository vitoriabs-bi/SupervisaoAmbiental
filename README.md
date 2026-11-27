[README.md](https://github.com/user-attachments/files/35489297/README.md)
# Supervisão Ambiental IoT — Projeto N2

**ESP32 + FIWARE (Orion, IoT Agent UltraLight, STH-Comet, Mosquitto e MongoDB) + API ASP.NET Core + dashboard web**

**Curso:** Engenharia de Computação — Faculdade Engenheiro Salvador Arena (FESA)  
**Disciplinas:** Sistemas Embarcados (Prof. Fábio Henrique Cabrini) e Linguagem de Programação I (Prof. Eduardo Rosalem)

## Sumário

1. [Objetivo](#1-objetivo)
2. [Integrantes](#2-integrantes)
3. [Arquitetura e fluxo de dados](#3-arquitetura-e-fluxo-de-dados)
4. [Hardware, pinagem e fotos](#4-hardware-pinagem-e-fotos)
5. [Monitoramento e alertas](#5-monitoramento-e-alertas)
6. [MQTT e modelo de dados FIWARE](#6-mqtt-e-modelo-de-dados-fiware)
7. [Infraestrutura AWS e Docker](#7-infraestrutura-aws-e-docker)
8. [Provisionamento FIWARE](#8-provisionamento-fiware)
9. [Execução do ESP32](#9-execução-do-esp32)
10. [Execução da API e do frontend](#10-execução-da-api-e-do-frontend)
11. [Endpoints da API](#11-endpoints-da-api)
12. [Roteiro de demonstração](#12-roteiro-de-demonstração)
13. [Registros e evidências](#13-registros-e-evidências)
14. [Solução de problemas](#14-solução-de-problemas)
15. [Estrutura do repositório](#15-estrutura-do-repositório)
16. [Encapsulamento](#16-encapsulamento)
17. [Segurança](#17-segurança)

---

## 1. Objetivo

Desenvolver uma estação de supervisão ambiental capaz de medir **temperatura, umidade e luminosidade** com ESP32, enviar os dados por MQTT, apresentar valores e históricos no dashboard e emitir alertas visuais e sonoros quando as médias das medições ultrapassarem limites configurados.

O projeto utiliza FIWARE em uma instância EC2 do AWS Learner Lab. O **Orion Context Broker** mantém o estado atual dos sensores, o **STH-Comet** armazena as medições históricas em MongoDB, e a **API ASP.NET Core** fornece os dados à interface, disponibiliza CRUD e decide os comandos automáticos de alerta.

**Tecnologias:** ESP32, DHT11, LDR, OLED SSD1306, LED e buzzer; MQTT/UltraLight; Docker Compose, Mosquitto, Orion, IoT Agent, STH-Comet e MongoDB; C#/.NET 8, HTML, CSS e JavaScript.

---

## 2. Integrantes

| Integrante | RA | Responsabilidade |
|---|---|---|
| Arnaldo José Costa Júnior | 082240011 | Design do produto e concepção visual do dispositivo |
| Bianca Santos Oliveira | 082240031 | Desenvolvimento do frontend e da interface de supervisão |
| Manuela Lima de Oliveira | 082240037 | Montagem física, soldagem e integração dos componentes |
| Renan Alexandre Pereira | 082240016 | Configuração da VM AWS/FIWARE, Wokwi, Postman, firmware e API ASP.NET Core |
| Vitória Barbosa da Silva | 082240030 | Documentação, README e organização para publicação no GitHub |

**Perfis GitHub informados:** [Arnaldo](https://github.com/CopilotArnaldo) · [Bianca](https://github.com/biawingss) · [Renan](https://github.com/renan-alexandrep) · [Vitória](https://github.com/vitoriabs-bi).

**Simulação de apoio:** [Projeto no Wokwi](https://wokwi.com/projects/480965738986858497).  
**Base da infraestrutura:** [FIWARE Made Simple](https://github.com/fabiocabrini/fiware-made-simple), do Prof. Fábio Cabrini.

---

## 3. Arquitetura e fluxo de dados

### 3.1 Camadas

| Camada | Componentes | Protocolo / porta | Responsabilidade |
|---|---|---|---|
| **Dispositivo IoT** | ESP32, DHT11, LDR, LED de alerta, buzzer, OLED SSD1306 | Wi-Fi 2,4 GHz, MQTT | Mede, publica telemetria e executa comandos de alerta |
| **Transporte** | Mosquitto 2.0.22 (broker MQTT) | MQTT `:1883` | Entrega telemetria ao IoT Agent e comandos ao ESP32 |
| **Adaptação** | FIWARE IoT Agent UltraLight 3.7.0 | MQTT (sul) · HTTP `:4041` (provisionamento) · HTTP `:7896` (ingestão HTTP, não usada) | Converte UltraLight ⇄ NGSI-v2 e expõe o comando `alert` |
| **Contexto (estado atual)** | Orion Context Broker 4.5.0 + MongoDB 8.2 de contexto | HTTP/NGSI-v2 `:1026`; MongoDB sem porta publicada (rede interna Docker) | Guarda o estado atual da entidade e encaminha comandos |
| **Histórico** | STH-Comet 2.11.0 + MongoDB 8.2 dedicado, com autenticação | HTTP `:8666`; MongoDB `:27017` no contêiner; exposição configurável no host | Persiste e consulta séries temporais |
| **Aplicação** | ASP.NET Core 8 (API + `BackgroundService`) e front-end HTML/CSS/JS em `wwwroot` | HTTP(S) `:5000` / `:7000` (execução local) | Dashboard, gráficos, médias, limites e envio de comandos |

> Regra do FIWARE Made Simple respeitada: **a aplicação não envia comandos diretamente ao ESP32**. Ela lê o estado no Orion, consulta o histórico no STH-Comet e envia comandos ao Orion, que os repassa ao IoT Agent e ao ESP32 via MQTT. A API também não acessa o MongoDB diretamente.

### 3.2 Diagrama de arquitetura (dados e comandos)

O **diagrama de arquitetura** mostra o caminho das medições e dos comandos entre ESP32, FIWARE na EC2, banco de dados e aplicação web. **Não é a mesma coisa que o diagrama elétrico** do Wokwi (`device/diagram.json`), que representa fios, componentes e pinos.

![Diagrama de arquitetura com fluxo de telemetria e comandos](docs/diagrama-arquitetura.png)

[Ver diagrama em alta qualidade (SVG)](docs/diagrama-arquitetura.svg) · [Baixar fonte editável do diagrama (Graphviz DOT)](docs/diagrama-arquitetura.dot)

O diagrama detalhado em Mermaid abaixo também pode ser visualizado e editado diretamente pelo GitHub:

```mermaid
flowchart LR
  subgraph DEV["DEVICE · ESP32 (Wi-Fi 2,4 GHz)"]
    SENS["DHT11 (GPIO15)<br/>LDR (GPIO34)"]
    ACT["LED azul (GPIO33)<br/>Buzzer (GPIO27)<br/>OLED (I2C 21/22)"]
    ESP["ESP32"]
    SENS --> ESP
    ESP --> ACT
  end

  subgraph EC2["BACK-END · EC2 no AWS Learner Lab · Docker Compose"]
    MQ["Mosquitto<br/>MQTT :1883"]
    IOTA["IoT Agent UL<br/>:4041 (prov.) · :7896"]
    ORION["Orion Context Broker<br/>NGSI-v2 :1026"]
    STH["STH-Comet<br/>:8666"]
    MCTX[("MongoDB contexto<br/>rede interna")]
    MSTH[("MongoDB histórico<br/>com senha · :27017<br/>acesso a restringir")]
    IOTA --- MQ
    IOTA <-->|"NGSI-v2"| ORION
    ORION --- MCTX
    ORION -->|"notificação (subscription)"| STH
    STH --- MSTH
  end

  subgraph APP["APLICAÇÃO · ASP.NET Core 8 + Front-end"]
    API["API REST + BackgroundService<br/>médias, limites, comandos"]
    WEB["Dashboard (HTML/JS)<br/>valores atuais + gráficos"]
    WEB <-->|"fetch JSON"| API
  end

  PM["Postman / scripts<br/>provisionamento"]

  ESP -->|"1 telemetria UL/MQTT<br/>/ul/N2SUP/env001/attrs"| MQ
  MQ -->|"2 MQTT"| IOTA
  IOTA -->|"3 atualiza entidade"| ORION
  ORION -->|"4 notifica (HTTP)"| STH
  API -->|"5 GET estado atual<br/>HTTP :1026"| ORION
  API -->|"6 GET histórico<br/>HTTP :8666"| STH
  API -->|"A PATCH comando alert<br/>HTTP :1026"| ORION
  ORION -->|"B encaminha comando"| IOTA
  IOTA -->|"C MQTT /N2SUP/env001/cmd"| MQ
  MQ -->|"C comando"| ESP
  PM -->|"provisiona :4041"| IOTA
  PM -->|"subscription :1026"| ORION
```

**Fluxo de dados (telemetria):** ESP32 → MQTT (`/ul/N2SUP/env001/attrs`) → Mosquitto → IoT Agent UL → Orion (estado atual) → notificação HTTP → STH-Comet → MongoDB de histórico. A aplicação lê o estado atual no Orion e o histórico no STH-Comet.

**Fluxo de comandos:** `BackgroundService` (API) calcula as médias → `PATCH` do atributo `alert` no Orion (`:1026`) → Orion encaminha ao IoT Agent → IoT Agent publica em `/N2SUP/env001/cmd` no Mosquitto → ESP32 recebe, aciona LED/buzzer e confirma em `/ul/N2SUP/env001/cmdexe`.

> Descrição textual detalhada e diagramas adicionais: [`docs/arquitetura.md`](docs/arquitetura.md).
> **Imagem para documentação/Forms:** [`docs/diagrama-arquitetura.png`](docs/diagrama-arquitetura.png). Fonte editável: [`docs/diagrama-arquitetura.dot`](docs/diagrama-arquitetura.dot).

### 3.3 Distribuição dos componentes

- **EC2 do AWS Learner Lab:** Orion, IoT Agent, Mosquitto, STH-Comet e os dois bancos MongoDB, executados pelo Docker Compose.
- **Aplicação ASP.NET Core:** API REST, serviço de monitoramento automático e frontend servido a partir de `wwwroot/`.
- **Dispositivo:** ESP32 físico com DHT11 e LDR; o projeto Wokwi utiliza DHT22 para simular as leituras.

---

## 4. Hardware, pinagem e fotos

### 4.1 Componentes utilizados

- **ESP32 DevKit:** microcontrolador com conectividade Wi-Fi.
- **DHT11:** sensor de temperatura e umidade no dispositivo físico. Na simulação Wokwi é utilizado o DHT22.
- **LDR:** sensor de luminosidade lido por entrada analógica.
- **OLED SSD1306 128×64:** apresenta medições, estado de alerta e conexão.
- **LED de alerta e buzzer:** sinalização visual e sonora; os padrões dependem do comando recebido.
- **Resistores, fios e conexões:** interligação e limitação de corrente dos componentes.
- **Caixa de encapsulamento:** abriga os componentes do protótipo.

### 4.2 Pinagem prevista no firmware

| Componente | GPIO do ESP32 | Observação |
|---|---|---|
| DHT11 — dados | **15** | Alimentação em 3,3 V e GND; componentes avulsos podem exigir resistor *pull-up* |
| LDR — saída analógica | **34** | ADC de 12 bits, escala de 0 a 4095 |
| LED — canal azul do RGB na simulação | **33** | GPIO usado pelo firmware para o alerta visual |
| Canais vermelho e verde do RGB | **25 e 26** | Permanecem desligados no firmware |
| Buzzer | **27** | Frequências geradas com `tone()` |
| OLED — SDA / SCL | **21 / 22** | I²C, endereço `0x3C` |
| LED integrado da placa | **2** | Indicador de conectividade, quando disponível na placa |

A tabela descreve os pinos **configurados no código**. O diagrama elétrico da simulação está em [`device/diagram.json`](device/diagram.json).

### 4.3 Registro fotográfico

**Montagem eletrônica:**

<img width="1200" height="1600" alt="Montagem" src="https://github.com/user-attachments/assets/53d25025-77a3-4f38-a626-3d74bbdc4fbf" />


**Simulação no Wokwi:**

<img width="862" height="466" alt="wokwi" src="https://github.com/user-attachments/assets/f3d58c41-4e61-47ac-93f2-5f78141acb67" />


### 4.4 Conversão da luminosidade

O valor do LDR é convertido para uma escala relativa de **0 a 100%**, em que 0% significa menos luz e 100% significa mais luz. Não se trata de uma medida calibrada em lux.

```cpp
// ESP32 físico (conversão direta):
luz = map(valorAnalogico, 0, 4095, 0, 100);

// Wokwi (conversão invertida para o sensor simulado):
luz = map(valorAnalogico, 0, 4095, 100, 0);

luz = constrain(luz, 0, 100);
```

No firmware, a conversão é escolhida pela chave `SIMULACAO_WOKWI`. A leitura é suavizada para reduzir oscilações nos valores apresentados e transmitidos.

---

## 5. Monitoramento e alertas

### 5.1 Faixas configuradas

| Grandeza | Intervalo normal | Alerta quando a média for |
|---|---|---|
| Temperatura | 15 a 35 °C | Abaixo de 15 °C ou acima de 35 °C |
| Umidade | 30 a 80% | Abaixo de 30% ou acima de 80% |
| Luminosidade | 20 a 90% | Abaixo de 20% ou acima de 90% |

Esses são os limites iniciais definidos para a demonstração, presentes em `SupervisaoAmbiental.Api/appsettings.json`. A interface permite modificar os parâmetros de monitoramento por meio da API.

### 5.2 Cálculo das médias

A decisão de alerta utiliza a **média aritmética das medições recentes**, e não apenas uma leitura isolada. O serviço `MonitoramentoAutomaticoBackgroundService` executa periodicamente a análise com dados históricos do STH-Comet.

| Parâmetro padrão | Valor |
|---|---|
| Intervalo entre avaliações | 5 segundos |
| Janela de tempo | 30 segundos |
| Quantidade de amostras consultadas | Até 6 por grandeza |
| Mínimo necessário | 3 amostras |
| Idade máxima da medição mais recente | 15 segundos |
| Prioridade de comando manual | 60 segundos |

O sistema preserva o modo anterior quando não há dados suficientes para avaliar todas as grandezas; envia um novo comando quando o modo precisa mudar. Os parâmetros podem ser salvos pela tela de configurações, em `SupervisaoAmbiental.Api/Dados/monitoramento.json`.

### 5.3 Padrões de alerta

| Condição | Comando MQTT | LED | Buzzer |
|---|---|---|---|
| Temperatura fora da faixa | `temperature` | Duas piscadas rápidas por ciclo de 700 ms | 2100 Hz, agudo |
| Umidade fora da faixa | `humidity` | Uma piscada longa a cada 1200 ms | 1300 Hz, médio |
| Luminosidade fora da faixa | `luminosity` | Três piscadas curtas a cada 1100 ms | 750 Hz, grave |
| Todas as médias dentro dos limites | `normal` | Apagado | Desligado |

**Prioridade em anomalias simultâneas:** temperatura → umidade → luminosidade. Assim, apenas o modo mais prioritário é sinalizado por vez. Um comando manual enviado pela interface prevalece durante 60 segundos, após os quais a avaliação automática volta a controlar o alerta.

A decisão automática ocorre na **API**, enquanto o ESP32 recebe o modo escolhido por MQTT e executa o padrão do LED e do buzzer.

---

## 6. MQTT e modelo de dados FIWARE

### 6.1 Identificadores do FIWARE (confirmados na EC2)

| Item | Valor |
|---|---|
| `Fiware-Service` | `environment` |
| `Fiware-ServicePath` | `/` |
| API key UltraLight | `N2SUP` (não é credencial AWS) |
| Device ID | `env001` |
| Entidade | `urn:ngsi-ld:EnvMonitor:001` |
| Tipo da entidade | `EnvMonitor` |
| Transporte / protocolo | MQTT / `PDI-IoTA-UltraLight` |
| Recurso do service group | `/iot/d` |
| Auto provisionamento | `false` |

O grupo de serviços provisionado utiliza a API key `N2SUP`; o firmware deve usar a mesma chave nos tópicos MQTT.

### 6.2 Mapeamento de atributos

| Chave UltraLight | Atributo NGSI-v2 | Tipo | Significado |
|---|---|---|---|
| `t` | `temperature` | Number | Temperatura (°C) |
| `h` | `humidity` | Number | Umidade relativa (%) |
| `l` | `luminosity` | Number | Luminosidade (0–100 %) |
| (comando) `alert` | `alert` | command | Modo de alerta: `normal`, `temperature`, `humidity`, `luminosity` |

O IoT Agent cria também os atributos de retorno do comando (`alert_status`, `alert_info`).

### 6.3 Tópicos MQTT

| Sentido | Tópico | Payload (exemplo) | Quando |
|---|---|---|---|
| ESP32 → IoT Agent | `/ul/N2SUP/env001/attrs` | `t\|26.3\|h\|61.0\|l\|45` | A cada 5 s |
| IoT Agent → ESP32 | `/N2SUP/env001/cmd` | `env001@alert\|temperature` | Quando o modo muda |
| ESP32 → IoT Agent | `/ul/N2SUP/env001/cmdexe` | `env001@alert\|ok` (resultado do comando) | Após executar o comando |

> Se o DHT falhar na leitura, o ESP32 **suspende o envio** (não publica valores inválidos).

### 6.4 Comunicação entre aplicação e FIWARE

| Operação da aplicação | Requisição | Porta |
|---|---|---|
| Ler estado atual | `GET /v2/entities/{id}?type=EnvMonitor` (Orion) | 1026 |
| Listar entidades | `GET /v2/entities?type=EnvMonitor&limit=100` (Orion) | 1026 |
| Enviar comando | `PATCH /v2/entities/{id}/attrs` com `{"alert": {"type":"command","value":"<modo>"}}` (Orion) | 1026 |
| Ler histórico | `GET /STH/v1/contextEntities/type/EnvMonitor/id/{id}/attributes/{atributo}?lastN=N` (STH-Comet) | 8666 |

Todas as chamadas levam os cabeçalhos `Fiware-Service: environment` e `Fiware-ServicePath: /`.

---

## 7. Infraestrutura AWS e Docker

### 7.1 Plataforma

A infraestrutura foi executada em uma instância **EC2 do AWS Learner Lab**, com **Ubuntu 26.04.1 LTS** observado na VM em 26/11/2026. Os serviços são administrados pelo Docker Compose. Os arquivos utilizados estão em [`infra/`](infra/).

| Contêiner | Imagem | Função | Porta do serviço |
|---|---|---|---|
| `fiware-orion` | `fiware/orion:4.5.0` | Estado atual e comandos NGSI-v2 | 1026 |
| `fiware-iot-agent` | `fiware/iotagent-ul:3.7.0` | Adaptação UltraLight/MQTT e provisionamento | 4041 / 7896 |
| `fiware-sth-comet` | `telefonicaiot/fiware-sth-comet:2.11.0` | Histórico das medições | 8666 |
| `fiware-mosquitto` | `eclipse-mosquitto:2.0.22` | Broker MQTT | 1883 / 9001 |
| `fiware-mongo-db` | `mongo:8.2` | Banco de contexto (rede Docker interna) | 27017 interna |
| `fiware-mongo-db-sth` | `mongo:8.2` | Banco de histórico com autenticação | 27017 |

**Arquivos de infraestrutura:**

- [`infra/docker-compose.yml`](infra/docker-compose.yml): definição da plataforma.
- [`infra/.env.example`](infra/.env.example): variáveis e exemplos sem senhas reais.
- [`infra/config/mosquitto/mosquitto.conf`](infra/config/mosquitto/mosquitto.conf): configuração do MQTT.
- [`infra/config/mongo-sth/init-users.js`](infra/config/mongo-sth/init-users.js): cria os usuários do MongoDB de histórico no primeiro início com volume vazio.
- [`infra/README.md`](infra/README.md): instruções adicionais da infraestrutura.

O script `init-users.js` lê as credenciais das variáveis de ambiente e cria um usuário de leitura/escrita para o STH-Comet e outro somente leitura. O histórico fica no MongoDB dedicado, e o contexto atual fica no banco usado por Orion e IoT Agent.

### 7.2 Iniciar a infraestrutura

1. Acesse o **AWS Academy Learner Lab**, inicie o laboratório e abra o console AWS.
2. Utilize uma instância EC2 Ubuntu com acesso SSH e Docker Engine com o plugin Docker Compose. Para preparar o Docker em uma instância nova, consulte a [documentação oficial para Ubuntu](https://docs.docker.com/engine/install/ubuntu/).
3. Transfira a pasta `infra/` do projeto para a instância e acesse-a pelo terminal.
4. Prepare o arquivo de ambiente e configure senhas próprias:

   ```bash
   cd infra
   cp .env.example .env
   nano .env
   ```

5. Inicie os serviços e confira os estados:

   ```bash
   docker compose up -d --wait
   docker compose ps
   ```

6. Consulte os endpoints de diagnóstico na própria instância:

   ```bash
   curl -s http://localhost:1026/version
   curl -s http://localhost:8666/version
   curl -s http://localhost:4041/iot/about
   ```

**Não publique o `.env` real nem as chaves SSH.** O script de criação de usuários roda na primeira inicialização de um MongoDB de histórico com volume vazio; não é necessário recriar o volume de uma instância já provisionada.

### 7.3 Rede e acesso

As portas utilizadas são: **22/TCP** para SSH, **1883/TCP** para MQTT, **1026/TCP** para Orion, **8666/TCP** para STH-Comet e **4041/TCP** para provisionamento do IoT Agent. As portas **7896/TCP** (ingestão HTTP) e **9001/TCP** (MQTT por WebSocket) existem na configuração, mas não são necessárias para a telemetria MQTT do dispositivo.

As regras do Security Group devem restringir as origens ao necessário. **A porta 27017 do MongoDB de histórico não precisa ficar acessível pela internet**; o exemplo fornecido usa `STH_MONGO_BIND=127.0.0.1` para limitar a publicação local.

### 7.4 Atualização do IP público

O endereço do broker e dos serviços FIWARE aparece nestes locais:

- `device/sketch.ino`: constante `MQTT_BROKER`.
- `SupervisaoAmbiental.Api/appsettings.json` e `appsettings.Development.json`: `OrionBaseUrl` e `SthCometBaseUrl`.
- Coleção Postman: variável `host`.

Após mudar o IP, atualize esses valores e, para o dispositivo físico, regrave o sketch. O IP salvo na configuração pode deixar de corresponder ao endereço atual da VM quando a instância for reiniciada, se não houver Elastic IP associado.

---

## 8. Provisionamento FIWARE

Executar **uma única vez**, em ambiente novo (sem service group, device e subscription). Em uma EC2 já provisionada, **não repita** os POSTs, pois os recursos já existem. Há duas formas de executar as requisições:

- **Postman:** importe [`postman/SupervisaoAmbiental.postman_collection.json`](postman/SupervisaoAmbiental.postman_collection.json), ajuste `{{host}}` (IP público da EC2) e execute a pasta de **reprovisionamento**, na ordem indicada.
- **curl:** comandos abaixo (substitua `<IP>` pelo IP público da EC2).

Registro do que existe na EC2 da equipe: [`docs/FIWARE_PROVISIONAMENTO_VALIDADO.md`](docs/FIWARE_PROVISIONAMENTO_VALIDADO.md).

**1. Grupo de serviço (service group)**

```bash
curl -X POST "http://<IP>:4041/iot/services" \
  -H "Content-Type: application/json" \
  -H "fiware-service: environment" -H "fiware-servicepath: /" \
  -d '{
    "services": [{
      "apikey": "N2SUP",
      "resource": "/iot/d",
      "entity_type": "EnvMonitor",
      "autoprovision": false
    }]
  }'
```

**2. Device `env001` (atributos + comando `alert`)**

```bash
curl -X POST "http://<IP>:4041/iot/devices" \
  -H "Content-Type: application/json" \
  -H "fiware-service: environment" -H "fiware-servicepath: /" \
  -d '{
    "devices": [{
      "device_id": "env001",
      "apikey": "N2SUP",
      "entity_name": "urn:ngsi-ld:EnvMonitor:001",
      "entity_type": "EnvMonitor",
      "protocol": "PDI-IoTA-UltraLight",
      "transport": "MQTT",
      "attributes": [
        { "object_id": "t", "name": "temperature", "type": "Number" },
        { "object_id": "h", "name": "humidity",    "type": "Number" },
        { "object_id": "l", "name": "luminosity",  "type": "Number" }
      ],
      "commands": [
        { "object_id": "alert", "name": "alert", "type": "command" }
      ]
    }]
  }'
```

**3. Assinatura (subscription) do Orion para o STH-Comet (histórico)**

O STH-Comet só entende notificações no formato **NGSIv1** e o Orion 4.x removeu `attrsFormat: legacy`. Por isso a assinatura usa **`httpCustom`** para montar o payload NGSIv1 e aponta para a URL **interna** do Docker (`http://sth-comet:8666/notify`, **não** usar o IP público).

```bash
curl -X POST "http://<IP>:1026/v2/subscriptions" \
  -H "Content-Type: application/json" \
  -H "fiware-service: environment" -H "fiware-servicepath: /" \
  -d '{
    "description": "Store temperature, humidity and luminosity in STH-Comet",
    "subject": {
      "entities": [{ "id": "urn:ngsi-ld:EnvMonitor:001", "type": "EnvMonitor" }],
      "condition": { "attrs": ["temperature", "humidity", "luminosity"], "notifyOnMetadataChange": true }
    },
    "notification": {
      "attrs": ["temperature", "humidity", "luminosity"],
      "onlyChangedAttrs": false,
      "attrsFormat": "normalized",
      "httpCustom": {
        "url": "http://sth-comet:8666/notify",
        "json": {
          "contextResponses": [{
            "contextElement": {
              "id": "${id}", "type": "${type}", "isPattern": "false",
              "attributes": [
                {"name":"temperature","type":"Number","value":"${temperature}"},
                {"name":"humidity","type":"Number","value":"${humidity}"},
                {"name":"luminosity","type":"Number","value":"${luminosity}"}
              ]
            },
            "statusCode": {"code":"200","reasonPhrase":"OK"}
          }]
        }
      }
    }
  }'
```

**4. Conferências (somente leitura)**

```bash
# Service group e device
curl -s -H "fiware-service: environment" -H "fiware-servicepath: /" "http://<IP>:4041/iot/services"
curl -s -H "fiware-service: environment" -H "fiware-servicepath: /" "http://<IP>:4041/iot/devices/env001"

# Subscription ativa (status active, notificação com lastSuccessCode 200)
curl -s -H "fiware-service: environment" -H "fiware-servicepath: /" "http://<IP>:1026/v2/subscriptions"

# Estado atual no Orion
curl -s -H "fiware-service: environment" -H "fiware-servicepath: /" \
  "http://<IP>:1026/v2/entities/urn:ngsi-ld:EnvMonitor:001"

# Histórico no STH-Comet
curl -s -H "fiware-service: environment" -H "fiware-servicepath: /" \
  "http://<IP>:8666/STH/v1/contextEntities/type/EnvMonitor/id/urn:ngsi-ld:EnvMonitor:001/attributes/temperature?lastN=10"
```

**5. Teste de telemetria sem o ESP32 (publica direto no broker)**

```bash
docker exec fiware-mosquitto mosquitto_pub -h 127.0.0.1 -p 1883 \
  -t '/ul/N2SUP/env001/attrs' -m 't|26.3|h|61|l|45'
```

---

## 9. Execução do ESP32

### 9.1 Ambiente de desenvolvimento

O firmware é um sketch Arduino para ESP32. Pode ser aberto no Arduino IDE com o pacote de placas ESP32 da Espressif; a simulação é executada no Wokwi. O **Monitor Serial** utiliza **115200 baud**.

Bibliotecas (também em `device/libraries.txt`):

| Biblioteca | Uso |
|---|---|
| PubSubClient | Cliente MQTT |
| Adafruit GFX Library | Gráficos do OLED |
| Adafruit SSD1306 | Driver do OLED |
| DHT sensor library for ESPx (`DHTesp`) | Leitura do DHT11/DHT22 |

### 9.2 Configuração (início de `device/sketch.ino`)

| Constante | Valor | Observação |
|---|---|---|
| `SIMULACAO_WOKWI` | `0` para o ESP32 físico | `1` apenas no Wokwi |
| `WIFI_SSID` / `WIFI_PASSWORD` | rede 2,4 GHz da equipe | O repositório traz os marcadores `SUA_REDE_WIFI_2G` / `SUA_SENHA_WIFI`. **Não versionar a senha real** |
| `MQTT_BROKER` | IP público da EC2 | Atualizar a cada início do lab (seção 7.7) |
| `MQTT_PORT` | `1883` | |
| `MQTT_USER` / `MQTT_PASSWORD` | vazios | Mosquitto sem autenticação |
| `APIKEY` | `N2SUP` | |
| `DEVICE_ID` | `env001` | |
| `INVERTER_LDR` | `false` no físico; `true` no Wokwi | Seleção automática por `SIMULACAO_WOKWI`; ver seção 4.3 |

### 9.3 Passos

1. Instale as bibliotecas e selecione a placa.
2. Ajuste a configuração da tabela acima.
3. Compile e grave no ESP32.
4. Abra o Monitor Serial (115200 baud) e confirme: conexão Wi-Fi, conexão MQTT e mensagens `[MQTT] -> /ul/N2SUP/env001/attrs : t|...|h|...|l|...`.
5. Para testar o comando sem a API:
   ```bash
   docker exec fiware-mosquitto mosquitto_pub -h 127.0.0.1 -p 1883 \
     -t '/N2SUP/env001/cmd' -m 'env001@alert|temperature'
   ```
   O serial deve mostrar `[ALERTA] Novo modo: TEMPERATURA`, o LED azul pisca e o buzzer toca a 2100 Hz.

### 9.4 Estrutura do código do device

| Trecho de `sketch.ino` | Função |
|---|---|
| Configurações e constantes | Wi-Fi, MQTT, pinos, intervalos |
| `atualizarSensores()` | Lê o DHT11 e converte o LDR para 0–100 % |
| `manterWiFi()` / `manterMQTT()` | Conexão e reconexão não bloqueantes |
| `publicarMedicoes()` | Monta `t\|..\|h\|..\|l\|..` e publica em `/ul/N2SUP/env001/attrs` |
| `receberComando()` / `confirmarComando()` | Callback MQTT: interpreta `env001@alert\|<modo>`, ajusta o modo e confirma em `cmdexe` |
| `atualizarAtuadores()` | Gera os padrões de LED e os tons do buzzer por modo (tabela 5.3) |
| `atualizarOLED()` | Exibe medidas, modo e estado de conexão |
| `setup()` / `loop()` | Inicialização e laço principal |

---

## 10. Execução da API e do frontend

### 10.1 Pré-requisitos

- Visual Studio 2022 com a workload **ASP.NET e desenvolvimento Web** (ou **.NET SDK 8** com `dotnet` na linha de comando).
- EC2 com a stack FIWARE rodando e o device provisionado (seções 7 e 8).
- O front-end não requer Node.js: está em `SupervisaoAmbiental.Api/wwwroot/` (HTML + CSS + JavaScript puro, usando `fetch`).

### 10.2 Passos

1. Clone o repositório e abra `SupervisaoAmbiental.sln`.
2. Atualize o IP em `appsettings.json` e `appsettings.Development.json` (seção 7.7).
3. Defina `SupervisaoAmbiental.Api` como projeto de inicialização.
4. Execute (F5) ou, pelo terminal:
   ```bash
   cd SupervisaoAmbiental.Api
   dotnet run --launch-profile https
   ```
5. Acesse:
   - Dashboard: `https://localhost:7000/` (ou `http://localhost:5000/`)
   - Swagger: `https://localhost:7000/swagger`
6. Testes unitários:
   ```bash
   dotnet restore
   dotnet test
   ```

> **Importante:** o monitoramento automático (envio de comandos) roda **enquanto a API estiver em execução**. Se a API for parada, os comandos automáticos deixam de ser enviados.

### 10.3 Dashboard

- **Valores atuais** de temperatura, umidade e luminosidade, atualizados automaticamente por `fetch` (sem recarregar a página).
- **Três gráficos históricos** alimentados por `GET /api/Medicoes/historico/{sensor}?lastN=N` (STH-Comet / MongoDB), com seleção de quantidade de pontos.
- **Estado do alerta:** condição calculada (médias), último comando enviado, origem (manual/automática) e prazo da prioridade manual.
- **Mensagens IoT** recentes.
- **Controles manuais** dos modos (`normal`, `temperature`, `humidity`, `luminosity`).
- **Configurações:** limites, janela, amostras e intervalos salvos no servidor; endereço da API ajustável na interface.
- **CRUD de ambientes de teste** (entidade `:002` em diante), da disciplina de Linguagem de Programação I. A entidade principal `:001` é protegida contra exclusão e recriação por operações de cadastro; as rotas do CRUD destinam-se aos ambientes de teste.

### 10.4 Onde está a lógica (para arguição e avaliação D4)

| Responsabilidade | Arquivo |
|---|---|
| Endpoints de leitura de estado e histórico | `Controllers/MedicoesController.cs` |
| Comando manual e estado do alerta | `Controllers/AlertasController.cs` |
| Configuração de limites e janela | `Controllers/ConfiguracaoController.cs` |
| Chamadas ao Orion (estado atual e comando `alert`) | `Services/OrionService.cs` |
| Chamadas ao STH-Comet (histórico) | `Services/SthCometService.cs` |
| **Cálculo das médias e decisão de modo (limites e prioridade)** | `Services/AvaliadorMonitoramentoAutomatico.cs` |
| **Ciclo de execução e envio automático de comandos** | `Services/MonitoramentoAutomaticoExecutor.cs`, `Services/MonitoramentoAutomaticoBackgroundService.cs` |
| Coordenação manual × automático (prioridade 60 s) | `Services/ControleDeAlertas.cs` |
| Persistência dos parâmetros | `Services/ConfiguracaoMonitoramentoStore.cs` |
| Front-end (chamadas, gráficos, controles) | `wwwroot/index.html`, `wwwroot/css/style.css`, `wwwroot/js/app.js` |

---

## 11. Endpoints da API

| Método | Endpoint | Finalidade |
|---|---|---|
| GET | `/api/Medicoes/atuais` | Medição atual (Orion) |
| GET | `/api/Medicoes/historico/{sensor}?lastN=60` | Histórico (STH-Comet). `sensor`: `temperature`, `humidity`, `luminosity` |
| GET | `/api/Mensagens?limite=12` | Mensagens IoT consolidadas |
| GET | `/api/Alertas/estado` | Último comando, origem, médias avaliadas e prioridade manual |
| POST | `/api/Alertas` | Comando manual `{"mode":"normal\|temperature\|humidity\|luminosity"}` |
| GET | `/api/configuracao` | Limites e janela em vigor |
| PUT | `/api/configuracao` | Alterar e salvar regras de alerta |
| GET | `/api/Ambientes` · `/api/Ambientes/{id}` | Listar e consultar entidades |
| POST · PUT · PATCH · DELETE | `/api/Ambientes[/{id}]` | CRUD de entidades de teste (exceto `:001`) |

Documentação completa: [`docs/API.md`](docs/API.md).

> `lastCommandMode` significa que a API encaminhou o comando ao Orion com sucesso. **Não comprova a execução física no ESP32**; a prova é o LED/buzzer e o monitor serial do device.

---

## 12. Roteiro de demonstração

Roteiro para o dia da prova N2, alinhado aos critérios H1–H6. Procedimentos detalhados: [`docs/testes.md`](docs/testes.md) e [`docs/alertas.md`](docs/alertas.md).

1. **Subir o ambiente (H2).** Iniciar o Learner Lab, criar/ligar a EC2, instalar Docker, `docker compose up -d --wait`, `docker compose ps`; provisionar (seção 8)..
2. **Atualizar IPs** no device, na API e no Postman (seção 7.7).
3. **Device e sensores (H1).** Monitor serial com leituras coerentes; conferir a entidade no Orion.
4. **Dashboard em tempo real (H3).** Abrir `https://localhost:7000/`; mostrar a atualização sem recarregar.
5. **Histórico (H4).** Mostrar os três gráficos e a consulta ao STH-Comet comprovando dados no MongoDB.
6. **Triggers e alertas (H5)**, provocando cada condição:

   | Provocação | Resultado esperado |
   |---|---|
   | Aquecer o DHT11 acima de 35 °C | Modo `temperature`: 2 piscadas rápidas e 2100 Hz |
   | Elevar a umidade do DHT11 acima de 80 % | Modo `humidity`: 1 piscada longa e 1300 Hz |
   | Cobrir o LDR (< 20 %) ou iluminá-lo com lanterna (> 90 %) | Modo `luminosity`: 3 piscadas curtas e 750 Hz |
   | Duas anomalias ao mesmo tempo | Prevalece temperatura > umidade > luminosidade |
   | Todas dentro dos limites | `normal`: LED e buzzer desligados |

   As médias precisam de algumas amostras (janela de 30 s, mínimo de 3), então a reação **não é instantânea**.
7. **Arguição (H6).** Qualquer integrante explica o fluxo de dados, o fluxo de comandos e o código.

---

## 13. Registros e evidências

| Registro | Evidência disponível |
|---|---|
| Infraestrutura FIWARE | Em **26/11/2026**, `docker compose ps` apresentou seis contêineres em estado saudável: Orion, IoT Agent, Mosquitto, STH-Comet e dois MongoDB. |
| Provisionamento | O service group `environment`, o device `env001` e a assinatura STH-Comet foram consultados na EC2. A assinatura apresentou status `active` e último código HTTP de sucesso `200`. |
| Dados armazenados | A consulta ao Orion retornou `temperature`, `humidity` e `luminosity`, com último timestamp exibido em **20/11/2026**. |
| Dispositivo físico | Fotografias da placa ESP32 energizada, do display OLED e do dispositivo com encapsulamento. |
| Simulação | `device/diagram.json`, `device/sketch.ino` e imagem do Wokwi. |
| Documentação | Coleção Postman do dispositivo, diagrama de arquitetura em PNG/SVG/DOT, documentação da API e configuração do Compose. |

As fotografias registram a montagem do protótipo; as respostas da EC2 documentam o estado observado nos momentos indicados. Os arquivos de documentação estão em [`docs/`](docs/).

---

## 14. Solução de problemas

| Sintoma | Verificação |
|---|---|
| Dashboard sem dados | `docker compose ps`; `curl` ao Orion; IP em `appsettings.json`; Security Group |
| ESP32 não conecta ao MQTT | IP do `MQTT_BROKER`; porta 1883 liberada; Wi-Fi 2,4 GHz; broker no ar |
| Dados chegam ao Orion mas não há histórico | Subscription existe e usa `httpCustom` (não `legacy`)? `docker compose logs sth-comet`; credenciais do MongoDB do histórico no `.env`; `init-users.js` executado no primeiro start |
| STH-Comet não autentica no MongoDB | Verificar as variáveis `STH_MONGO_*` do `.env` e as instruções em `infra/README.md`; não apague volumes com dados de histórico |
| Comando não chega ao ESP32 | `docker exec fiware-mosquitto mosquitto_sub -h 127.0.0.1 -p 1883 -t '/N2SUP/env001/cmd' -v` |
| Orion aceita `alert` mas o IoT Agent não publica | `GET /v2/registrations` no Orion; conferir o comando no device (`GET :4041/iot/devices/env001`) |
| Mensagens com a apikey padrão são ignoradas | Esperado: `IOTA_DEFAULT_KEY` está desativada; use a apikey `N2SUP` |
| Alerta não desliga | Aguardar novas amostras normais na janela; ou enviar `normal` manualmente |
| DHT retorna erro | Conferir ligação GPIO15, alimentação e pull-up (DHT11 de 4 pinos) |
| IP mudou | Seção 7.7 |

> Não exclua entidades, atributos ou volumes para diagnosticar falhas sem identificar a causa; isso pode causar perda de dados. A entidade `urn:ngsi-ld:EnvMonitor:001` representa o dispositivo principal.

---

## 15. Estrutura do repositório

```text
/
├── README.md
├── .gitignore
├── NuGet.Config
├── SupervisaoAmbiental.sln
├── SupervisaoAmbiental.Api/          # API + BackgroundService + front-end (wwwroot)
├── SupervisaoAmbiental.Tests/        # testes unitários
├── device/
│   ├── sketch.ino                    # código do ESP32 (comentado)
│   ├── libraries.txt
│   ├── diagram.json                  # circuito Wokwi
│   └── README.md
├── infra/
│   ├── docker-compose.yml            # stack FIWARE (sem segredos)
│   ├── .env.example                  # variáveis do Compose (valores fictícios)
│   ├── config/
│   │   ├── mosquitto/mosquitto.conf
│   │   └── mongo-sth/init-users.js
│   └── README.md
├── postman/
│   └── SupervisaoAmbiental.postman_collection.json
└── docs/
    ├── arquitetura.md
    ├── API.md
    ├── alertas.md
    ├── testes.md
    ├── FIWARE_PROVISIONAMENTO_VALIDADO.md
    ├── diagrama-arquitetura.png       # imagem pronta para README / Forms
    ├── diagrama-arquitetura.svg       # versão vetorial
    ├── diagrama-arquitetura.dot       # fonte editável
    ├── evidencias/
    │   ├── wokwi.png
    │   ├── montagem-eletronica.jpg
    │   └── prototipo-encapsulado.jpg
    └── referencias/rubrica-cabrini.png
```

São ignorados pelo Git arquivos locais e sensíveis, como `bin/`, `obj/`, `.vs/`, `.env`, `Dados/monitoramento.json` e chaves SSH.

---

## 16. Encapsulamento

O protótipo foi montado em uma **caixa preta**, com o DHT11, a abertura do buzzer e o display OLED visíveis na face frontal. Há ainda uma abertura lateral para interação do dispositivo com o ambiente. O encapsulamento reúne os componentes e facilita sua apresentação.

<img width="862" height="466" alt="wokwi" src="https://github.com/user-attachments/assets/cda2e439-ccf5-48ba-ace9-377197e3452d" />
<img width="712" height="814" alt="Montagem" src="https://github.com/user-attachments/assets/c5d715d4-eedf-457c-ae88-96f278e17744" />


A evolução da montagem está registrada em [`docs/evidencias/montagem-eletronica.jpg`](docs/evidencias/montagem-eletronica.jpg). **Montagem física:** Manuela Lima de Oliveira. **Design do produto:** Arnaldo José Costa Júnior.

---

## 17. Segurança

- As credenciais reais de Wi-Fi e MongoDB, o arquivo `.env` e as chaves SSH não devem ser publicados no GitHub. O repositório disponibiliza somente `.env.example`, com valores demonstrativos.
- O MongoDB de contexto fica na rede interna Docker; o MongoDB de histórico usa autenticação e deve ter a exposição da porta 27017 restrita.
- O Mosquitto está configurado para demonstração em laboratório com `allow_anonymous true`; não é uma configuração adequada para implantação pública em produção.
- A coleção Postman utiliza a API key de provisionamento `N2SUP`, distinta de credenciais AWS.
- A API foi desenvolvida para o ambiente didático; a ausência de autenticação nas rotas administrativas exigiria proteção adicional em um ambiente público.

---
