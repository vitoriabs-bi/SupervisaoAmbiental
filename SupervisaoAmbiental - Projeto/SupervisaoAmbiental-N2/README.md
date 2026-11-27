<!--
INSTRUÇÕES PARA A EQUIPE (APAGUE ESTE BLOCO ANTES DA ENTREGA)
- Procure por "PREENCHER" (Ctrl+F). Cada ocorrência é um dado que só a equipe conhece.
- Não deixe nenhum "PREENCHER" no arquivo final.
- NUNCA coloque senhas reais, chaves .pem ou credenciais Wi-Fi neste arquivo.
-->

# Supervisão Ambiental IoT — Projeto N2

**Aplicação de Supervisão para IoT com ESP32 + FIWARE (Orion, IoT Agent UltraLight, STH-Comet, Mosquitto e MongoDB) no AWS Learner Lab**

Engenharia de Computação · Faculdade Engenheiro Salvador Arena (FESA)
Disciplina: Sistemas Embarcados · 2º Bimestre (N2) · Prof. Dr. Fábio Henrique Cabrini
Projeto interdisciplinar com Linguagem de Programação I (Prof. Eduardo Rosalém), responsável pelo dashboard/front-end.

---

## Sumário

1. [Objetivo](#1-objetivo)
2. [Integrantes](#2-integrantes)
3. [Visão geral e arquitetura](#3-visão-geral-e-arquitetura)
4. [Componentes de hardware e pinagem](#4-componentes-de-hardware-e-pinagem)
5. [Limites, janela de média e tabela de alertas](#5-limites-janela-de-média-e-tabela-de-alertas)
6. [Protocolos, tópicos MQTT e modelo de dados NGSI-v2](#6-protocolos-tópicos-mqtt-e-modelo-de-dados-ngsi-v2)
7. [Deploy no AWS Learner Lab (passo a passo)](#7-deploy-no-aws-learner-lab-passo-a-passo)
8. [Provisionamento do FIWARE](#8-provisionamento-do-fiware)
9. [Como executar o device (ESP32)](#9-como-executar-o-device-esp32)
10. [Como executar o back-end e o front-end](#10-como-executar-o-back-end-e-o-front-end)
11. [API da aplicação](#11-api-da-aplicação)
12. [Roteiro de demonstração (hands-on)](#12-roteiro-de-demonstração-hands-on)
13. [Estado de validação e evidências](#13-estado-de-validação-e-evidências)
14. [Diagnóstico de problemas](#14-diagnóstico-de-problemas)
15. [Estrutura do repositório](#15-estrutura-do-repositório)
16. [Encapsulamento do device (bônus)](#16-encapsulamento-do-device-bônus)
17. [Segurança](#17-segurança)
18. [Mapa de conformidade com a rubrica](#18-mapa-de-conformidade-com-a-rubrica)

---

## 1. Objetivo

Monitorar em tempo real **temperatura, umidade e luminosidade** medidas por um **ESP32**, guardar o histórico e reagir a valores fora dos limites com **alertas visuais (LED azul) e sonoros (buzzer)**, usando a API do **FIWARE** em uma instância EC2 do **AWS Learner Lab**.

O sistema cumpre os requisitos mínimos do kickoff (12/11/2026):

| Requisito do kickoff | Como é atendido |
|---|---|
| Sensores DHT11 e LDR (luminosidade em escala documentada) | DHT11 (temperatura e umidade; DHT22 apenas no simulador Wokwi) e LDR convertido para **0–100 %** (100 = muita luz, 0 = pouca luz) |
| ESP32 publica via MQTT no IoT Agent; device e entidade provisionados | Publicação em `/ul/N2SUP/env001/attrs`; device `env001` e entidade `urn:ngsi-ld:EnvMonitor:001` |
| STH-Comet persistindo no MongoDB e consultado por API | STH-Comet (`:8666`) + MongoDB de histórico (com autenticação), consultado pelo back-end |
| Dashboard com valores atuais e gráfico histórico das três grandezas | Front-end web com atualização automática (sem recarregar) e três gráficos |
| Controle: análise de médias (janela da equipe) e comando ao ESP32 | Serviço em segundo plano na API calcula médias (janela de 30 s) e envia o comando `alert` via Orion |
| Alertas: LED azul e buzzer com frequências distintas por grandeza; prioridade | Tabela de alertas na [seção 5.3](#53-tabela-de-alertas-condição--led--buzzer); prioridade temperatura > umidade > luminosidade |
| Normalidade: LED e buzzer desligados | Modo `normal` desliga LED e buzzer |
| Endereço configurável no device e no front-end | IP do broker no sketch (`MQTT_BROKER`), URLs do FIWARE em `appsettings.json` e campo de endereço da API na tela de configurações do front-end |

---

## 2. Integrantes

| Nome completo | RA | Responsabilidade principal | Perfil GitHub |
|---|---|---|---|
| Arnaldo José Costa Júnior | 082240011 | Design do produto e concepção visual do dispositivo | [@CopilotArnaldo](https://github.com/CopilotArnaldo) |
| Bianca Santos Oliveira | 082240031 | Desenvolvimento do front-end e da interface de supervisão | [@biawingss](https://github.com/biawingss) |
| Manuela Lima de Oliveira | 082240037 | Montagem física do projeto, integração e organização dos componentes | Não informado |
| Renan Alexandre Pereira | 082240016 | Configuração da VM AWS/FIWARE, simulação no Wokwi, Postman e desenvolvimento do código e da API ASP.NET Core | [@renan-alexandrep](https://github.com/renan-alexandrep) |
| Vitória Barbosa da Silva | 082240030 | Documentação técnica, organização do README e publicação no GitHub | [@vitoriabs-bi](https://github.com/vitoriabs-bi) |

> Todos os integrantes devem saber explicar o fluxo de dados, o fluxo de comandos e o código (critério H6).

- **Turma / grupo:** ⚠️ **[PREENCHER: turma e nome ou número do grupo]**
- **Repositório GitHub do projeto:** ⚠️ **[PREENCHER: URL do repositório final; os links dos integrantes acima são perfis pessoais, não o repositório do trabalho]**
- **Projeto Wokwi (simulação de apoio):** https://wokwi.com/projects/480965738986858497
- **Plataforma FIWARE utilizada:** [FIWARE Made Simple](https://github.com/fabiocabrini/fiware-made-simple), do Prof. Fábio Cabrini

---

## 3. Visão geral e arquitetura

### 3.1 Camadas

| Camada | Componentes | Protocolo / porta | Responsabilidade |
|---|---|---|---|
| **Device (IoT)** | ESP32, DHT11, LDR, LED azul, buzzer, OLED SSD1306 | Wi-Fi 2,4 GHz, MQTT | Mede, publica telemetria e executa comandos de alerta |
| **Transporte** | Mosquitto 2.0.22 (broker MQTT) | MQTT `:1883` | Entrega telemetria ao IoT Agent e comandos ao ESP32 |
| **Adaptação** | FIWARE IoT Agent UltraLight 3.7.0 | MQTT (sul) · HTTP `:4041` (provisionamento) · HTTP `:7896` (ingestão HTTP, não usada) | Converte UltraLight ⇄ NGSI-v2 e expõe o comando `alert` |
| **Contexto (estado atual)** | Orion Context Broker 4.5.0 + MongoDB 8.2 de contexto | HTTP/NGSI-v2 `:1026`; MongoDB sem porta publicada (rede interna Docker) | Guarda o estado atual da entidade e encaminha comandos |
| **Histórico** | STH-Comet 2.11.0 + MongoDB 8.2 dedicado, com autenticação | HTTP `:8666`; MongoDB `:27017` (publicado no host; **a exposição depende do `STH_MONGO_BIND` efetivo e do Security Group**, conferir antes da demonstração) | Persiste e consulta séries temporais |
| **Aplicação** | ASP.NET Core 8 (API + `BackgroundService`) e front-end HTML/CSS/JS em `wwwroot` | HTTP(S) `:5000` / `:7000` (execução local) | Dashboard, gráficos, médias, limites e envio de comandos |

> Regra do FIWARE Made Simple respeitada: **a aplicação nunca fala direto com o ESP32**. Ela lê o estado no Orion, consulta o histórico no STH-Comet e envia comandos ao Orion, que os repassa ao IoT Agent e ao ESP32 via MQTT. A API também não acessa o MongoDB diretamente.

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

### 3.3 Onde cada parte roda

| Parte | Onde roda no hands-on |
|---|---|
| Orion, IoT Agent, STH-Comet, Mosquitto, MongoDB | EC2 do AWS Learner Lab (Docker Compose) |
| API ASP.NET Core + front-end | Computador da equipe, via Visual Studio 2022 (`https://localhost:7000`), apontando para o IP público da EC2 ⚠️ **[PREENCHER: confirmar; se rodar na EC2, descrever]** |
| ESP32 | ⚠️ **[PREENCHER: ESP32 físico com DHT11 no hands-on? Sim/Não]**; o Wokwi (DHT22) é a simulação de apoio |

---

## 4. Componentes de hardware e pinagem

### 4.1 Lista de materiais

| Item | Modelo / especificação | Qtde | Função |
|---|---|---|---|
| Microcontrolador | ESP32 DevKit ⚠️ **[PREENCHER: modelo exato da placa]** | 1 | Leitura, MQTT, atuação |
| Sensor de temperatura e umidade | DHT11 ⚠️ **[PREENCHER: módulo de 3 pinos ou componente de 4 pinos]** (DHT22 só no Wokwi) | 1 | Temperatura (°C) e umidade (%) |
| Sensor de luminosidade | LDR em módulo com saída analógica (AO) ⚠️ **[PREENCHER: confirmar o módulo físico]** | 1 | Luminosidade 0–100 % |
| LED de alerta | Canal **azul** de LED RGB de cátodo comum (GPIO 33) ⚠️ **[PREENCHER: confirmar se o físico é RGB ou LED azul avulso]** | 1 | Alerta visual |
| Resistores do LED | ⚠️ **[PREENCHER: valor usado; ex.: 220 Ω]** | 1–3 | Limitação de corrente |
| Buzzer | ⚠️ **[PREENCHER: passivo ou ativo]** — o código usa `tone()` e **exige buzzer passivo** para gerar frequências distintas | 1 | Alerta sonoro |
| Display OLED | SSD1306 128×64 I²C, endereço `0x3C` | 1 | Estado local |
| Protoboard e jumpers | ⚠️ **[PREENCHER: quantidade/tipo]** | — | Montagem |
| Alimentação | USB 5 V do computador ou power bank | — | Energia do ESP32 |

### 4.2 Pinagem

| Item | Pino do ESP32 | Ligação | Observações |
|---|---|---|---|
| DHT11 (dados) | **GPIO 15** | VCC → 3V3 · GND → GND · DATA → GPIO15 | DHT11 avulso de 4 pinos pode precisar de pull-up (≈10 kΩ) entre DATA e 3V3 |
| LDR (saída analógica) | **GPIO 34 (ADC1)** | VCC → 3V3 · GND → GND · AO → GPIO34 | Leitura ADC 12 bits (0–4095), convertida para 0–100 % |
| LED azul | **GPIO 33** | GPIO33 → resistor → canal azul do LED RGB → GND | RGB de cátodo comum: apenas o canal **azul** é usado nos alertas |
| LED RGB vermelho / verde | GPIO 25 / GPIO 26 | Configurados como saída, mantidos em LOW | Canais sem uso nos alertas |
| Buzzer | **GPIO 27** | GPIO27 → buzzer (+) · buzzer (−) → GND | Tons gerados por `tone()` |
| OLED SSD1306 | **SDA GPIO 21 · SCL GPIO 22** | VCC → 3V3 · GND → GND | Endereço I²C `0x3C` |
| LED integrado | GPIO 2 | — | Indica estado da conexão |

- Esquema do circuito (Wokwi): [`device/diagram.json`](device/diagram.json) e [`docs/evidencias/wokwi.png`](docs/evidencias/wokwi.png).
- **Fotos reais fornecidas pela equipe:** [`montagem-eletronica.jpg`](docs/evidencias/montagem-eletronica.jpg) e [`prototipo-encapsulado.jpg`](docs/evidencias/prototipo-encapsulado.jpg).
- **A confirmar na montagem:** a pinagem real corresponde à tabela acima; validar com medições e teste dos atuadores. As imagens, isoladamente, não comprovam a operação completa.

**Simulação no Wokwi:**

![Circuito no Wokwi](docs/evidencias/wokwi.png)

**Montagem eletrônica física (antes do encapsulamento):**

<img src="docs/evidencias/montagem-eletronica.jpg" alt="ESP32 com OLED, DHT11, buzzer e outros componentes na etapa de montagem" width="390">

**Protótipo com caixa de encapsulamento:**

<img src="docs/evidencias/prototipo-encapsulado.jpg" alt="Caixa preta com sensor DHT11, buzzer e display OLED na face frontal" width="390">

### 4.3 Conversão do LDR

```text
ESP32 físico: luz = map(ADC, 0, 4095, 0, 100)   // INVERTER_LDR = false
Wokwi:        luz = map(ADC, 0, 4095, 100, 0) // INVERTER_LDR = true
luz = constrain(luz, 0, 100)
```

- Escala documentada: **0 % = escuro · 100 % = muita luz** (porcentagem relativa, não medição calibrada em lux).
- Na montagem física, foi relatado que **cobrir o LDR aumentava a porcentagem** usando a conversão invertida. Por isso o sketch agora utiliza conversão direta quando `SIMULACAO_WOKWI = 0`. **Confirme no hardware:** cobrir deve diminuir a porcentagem e iluminar deve aumentá-la.
- O Wokwi mantém a conversão invertida para a configuração do sensor simulado. Caso a ligação real tenha resposta diferente, verifique a saída analógica e a fiação antes de alterar a lógica.
- A leitura de luminosidade é suavizada no código antes da publicação.

### 4.4 Simulação (Wokwi) × hardware físico

O sketch possui a chave `#define SIMULACAO_WOKWI`:

| Valor | Ambiente | Sensor | Wi-Fi |
|---|---|---|---|
| `1` | Simulação no Wokwi | DHT22 (o Wokwi não simula DHT11) | `Wokwi-GUEST` |
| `0` | **ESP32 físico** | **DHT11** | SSID e senha da rede 2,4 GHz da equipe |

A biblioteca `DHTesp` seleciona o modelo (DHT11/DHT22), de modo que a troca é feita pela chave acima. Arquivos: `device/diagram.json`, `device/libraries.txt` e `device/sketch.ino`.

---

## 5. Limites, janela de média e tabela de alertas

### 5.1 Limites definidos pela equipe

| Grandeza | Faixa normal (limites inclusivos) | Unidade |
|---|---|---|
| Temperatura | **15 a 35** | °C |
| Umidade | **30 a 80** | % |
| Luminosidade | **20 a 90** | % |

Valores iniciais em `appsettings.json` (seção `MonitoramentoAutomatico`); podem ser alterados em tempo de execução no dashboard. ⚠️ **[PREENCHER: uma frase justificando as faixas, ex.: "35 °C por risco ao equipamento"]**

### 5.2 Médias e janela

O controle **não usa a leitura instantânea**: usa a **média aritmética** das amostras recentes de cada grandeza, obtidas no STH-Comet.

| Parâmetro | Valor padrão |
|---|---|
| Intervalo de avaliação | 5 s |
| Janela de tempo | 30 s |
| Últimas amostras consultadas por grandeza | 6 |
| Mínimo de amostras para valer a média | 3 |
| Idade máxima da última medição | 15 s |
| Prioridade do comando manual | 60 s |

Regras:
- Se alguma média sai do limite, a API envia o modo da grandeza em anomalia.
- **`normal` só é enviado com dados suficientes das três grandezas.** Sem dados suficientes, o comando anterior é preservado (não desliga o alerta sem justificativa).
- O comando só é reenviado quando o **modo muda**, reduzindo tráfego MQTT.
- Um comando **manual** do front-end tem prioridade por 60 s; depois a automação volta a governar.
- Todos os parâmetros podem ser alterados no botão **Configurações** do dashboard (`PUT /api/configuracao`), sem reiniciar a API, e ficam salvos em `SupervisaoAmbiental.Api/Dados/monitoramento.json`.

### 5.3 Tabela de alertas (condição → LED → buzzer)

| Condição (média fora da faixa) | Modo enviado | LED azul (padrão de piscar) | Buzzer (tom) |
|---|---|---|---|
| Temperatura < 15 °C ou > 35 °C | `temperature` | **2 piscadas rápidas** por ciclo de 700 ms (160 ms aceso, 90 ms apagado, 160 ms aceso, 290 ms apagado) | **2100 Hz** (agudo) durante os pulsos |
| Umidade < 30 % ou > 80 % | `humidity` | **1 piscada longa** de 380 ms a cada 1200 ms | **1300 Hz** (médio) |
| Luminosidade < 20 % ou > 90 % | `luminosity` | **3 piscadas curtas** por ciclo de 1100 ms (120 ms aceso, 120 ms apagado, ×3) | **750 Hz** (grave) |
| As três médias dentro dos limites | `normal` | **Apagado** | **Desligado** |

### 5.4 Prioridade com anomalias simultâneas

**Temperatura > Umidade > Luminosidade.** Se duas ou mais grandezas estão fora dos limites, é enviado o modo da de maior prioridade. Quando ela volta ao normal, o alerta passa para a próxima grandeza ainda em anomalia. ⚠️ **[PREENCHER: uma frase justificando a ordem]**

---

## 6. Protocolos, tópicos MQTT e modelo de dados NGSI-v2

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

A chave padrão do IoT Agent (`TEF`) foi desativada no Compose (`IOTA_DEFAULT_KEY: default-key-disabled`): só mensagens com a apikey `N2SUP` são aceitas.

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
| ESP32 → IoT Agent | `/ul/N2SUP/env001/cmdexe` | `env001@alert\|OK` (resultado do comando) | Após executar o comando |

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

## 7. Deploy no AWS Learner Lab (passo a passo)

> **Atenção:** a sessão do Learner Lab expira e o **IP público pode mudar a cada início**. Por isso o endereço é configurável no device e na aplicação (seção 7.7). No dia da prova, a equipe sobe o ambiente do zero.

### 7.1 Iniciar o Learner Lab

1. Acesse o AWS Academy ⚠️ **[PREENCHER: link ou nome do curso]** → **Learner Lab** → **Start Lab**.
2. Aguarde o indicador ficar **verde** e clique em **AWS** para abrir o console.
3. Confirme a região: ⚠️ **[PREENCHER: ex.: us-east-1 (N. Virginia)]**.

### 7.2 Criar a instância EC2

| Parâmetro | Valor utilizado |
|---|---|
| AMI / sistema | Ubuntu (SO observado na VM: **Ubuntu 26.04.1**) ⚠️ **[PREENCHER: nome exato da AMI]** |
| Tipo da instância | ⚠️ **[PREENCHER: ex.: t3.medium]** |
| Armazenamento | ⚠️ **[PREENCHER: ex.: 20 GiB gp3]** |
| Par de chaves | ⚠️ **[PREENCHER: nome do key pair; o arquivo `.pem` NÃO vai ao GitHub]** |
| Security Group | ver 7.3 |
| IP público | ⚠️ **[PREENCHER: Elastic IP ou IP automático]** |

> O Compose limita o cache do MongoDB a 256 MB (`--wiredTigerCacheSizeGB 0.25`), o que permite rodar a plataforma em máquinas pequenas.

### 7.3 Security Group (somente as portas usadas)

| Porta | Protocolo | Serviço | Origem permitida | Situação |
|---|---|---|---|---|
| 22 | TCP | SSH | ⚠️ **[PREENCHER: IP da equipe]** | Aberta |
| 1883 | TCP | Mosquitto (MQTT), acesso do ESP32 | ⚠️ **[PREENCHER: 0.0.0.0/0 ou faixa da rede do ESP32]** | Aberta |
| 1026 | TCP | Orion | ⚠️ **[PREENCHER: IP da máquina que roda a API]** | Aberta (a API acessa de fora da EC2) |
| 8666 | TCP | STH-Comet | ⚠️ **[PREENCHER: IP da máquina que roda a API]** | Aberta (a API acessa de fora da EC2) |
| 4041 | TCP | IoT Agent (provisionamento) | ⚠️ **[PREENCHER: IP da equipe]** | Somente durante o provisionamento externo |
| 7896 | TCP | IoT Agent (ingestão HTTP) | — | **Fechada** (telemetria vai por MQTT) |
| 9001 | TCP | Mosquitto WebSocket | — | **Fechada** (não utilizada) |
| 27017 | TCP | MongoDB do histórico | — | **Deve permanecer fechada** no Security Group; confirmar configuração efetiva (a VM anunciou `0.0.0.0:27017`) |

### 7.4 Instalar Docker na EC2

```bash
ssh -i <arquivo.pem> ubuntu@<IP_PUBLICO_EC2>

# ⚠️ [PREENCHER: confirmar os comandos que a equipe realmente usou]
curl -fsSL https://get.docker.com | sudo sh
sudo usermod -aG docker $USER && newgrp docker
docker --version && docker compose version
```

### 7.5 Subir a stack FIWARE

A plataforma é o **FIWARE Made Simple** (Docker Compose). Há duas formas equivalentes; o hands-on usa a **A**.

**A. Clonando o repositório da disciplina (usado na EC2 da equipe, em `/home/ubuntu/fiware-made-simple`):**

```bash
git clone https://github.com/fabiocabrini/fiware-made-simple.git
cd fiware-made-simple
cp .env.example .env        # edite e troque as senhas
docker compose up -d --wait
docker compose ps
```

**B. Usando a cópia da configuração versionada neste repositório (`infra/`):**

```bash
git clone <URL deste repositório>
cd <pasta>/infra
cp .env.example .env        # edite e troque as senhas
docker compose up -d --wait
docker compose ps
```

Detalhes e variáveis: [`infra/README.md`](infra/README.md). O Compose aborta com mensagem clara se o `.env` estiver ausente ou incompleto, e `--wait` só retorna quando todos os serviços estão saudáveis.

Serviços esperados (todos `healthy`):

| Container | Imagem / versão | Porta publicada | Função |
|---|---|---|---|
| `fiware-orion` | `fiware/orion:4.5.0` | 1026 | Orion (CORS liberado: `-corsOrigin __ALL`) |
| `fiware-iot-agent` | `fiware/iotagent-ul:3.7.0` | 4041, 7896 | IoT Agent UL (MQTT para `mosquitto:1883`, registro no MongoDB `iotagentul`) |
| `fiware-sth-comet` | `telefonicaiot/fiware-sth-comet:2.11.0` | 8666 | STH-Comet (bancos `sth_<service>`) |
| `fiware-mosquitto` | `eclipse-mosquitto:2.0.22` | 1883, 9001 | Mosquitto (`allow_anonymous true`, laboratório) |
| `fiware-mongo-db` | `mongo:8.2` | não publicada | MongoDB de contexto (Orion e IoT Agent), sem senha, só rede interna |
| `fiware-mongo-db-sth` | `mongo:8.2` | 27017 (restrição depende do `STH_MONGO_BIND` efetivo) | MongoDB de histórico, **com autenticação** |

Arquivos de infraestrutura neste repositório (sem segredos):

- [`infra/docker-compose.yml`](infra/docker-compose.yml): Compose real da EC2.
- [`infra/config/mosquitto/mosquitto.conf`](infra/config/mosquitto/mosquitto.conf): configuração real do Mosquitto.
- [`infra/.env.example`](infra/.env.example): todas as variáveis do Compose, com valores fictícios.
- `infra/config/mongo-sth/init-users.js`: script real de inicialização dos usuários do MongoDB de histórico, recuperado da EC2; utiliza variáveis de ambiente (ver `infra/README.md`).

**MongoDB do histórico com senha:**

- Subido com `--auth`; o superusuário vem de `STH_MONGO_ROOT_USER`/`STH_MONGO_ROOT_PASSWORD`.
- No primeiro start, **o script `config/mongo-sth/init-users.js` (incluído neste repositório)** cria um usuário de leitura/escrita (`STH_MONGO_USER`/`STH_MONGO_PASSWORD`), usado pelo STH-Comet (`DB_USERNAME`/`DB_PASSWORD`, `DB_AUTH_SOURCE: admin`), e um usuário somente leitura (`STH_MONGO_READER_USER`/`STH_MONGO_READER_PASSWORD`).
- Nenhuma senha está versionada: todas vêm do `.env`.
- A porta 27017 **não deve ser liberada** no Security Group; confirmar as regras efetivas da EC2 antes da entrega.

### 7.6 Validar a stack na própria EC2

```bash
docker compose ps
curl -s http://localhost:1026/version
curl -s http://localhost:8666/version
curl -s http://localhost:4041/iot/about
```

### 7.7 Atualizar o endereço IP (a cada novo início do lab)

1. **Device:** em `device/sketch.ino`, ajuste `const char* MQTT_BROKER = "<IP_PUBLICO_EC2>";` e regrave o ESP32. (O Wokwi usa o mesmo valor.)
2. **Aplicação:** em `SupervisaoAmbiental.Api/appsettings.json` e `appsettings.Development.json` (este sobrescreve o primeiro em ambiente Development):
   ```json
   "Fiware": {
     "OrionBaseUrl": "http://<IP_PUBLICO_EC2>:1026",
     "SthCometBaseUrl": "http://<IP_PUBLICO_EC2>:8666"
   }
   ```
3. **Postman:** variável `host` da coleção (apenas o IP, sem `http://`).
4. **Security Group:** confira se o IP de origem da equipe continua o mesmo.

---

## 8. Provisionamento do FIWARE

Executar **uma única vez**, em ambiente novo (sem service group, device e subscription). Em uma EC2 já provisionada, **não repita** os POSTs (gera registros duplicados). Há duas formas:

- **Postman:** importe [`postman/SupervisaoAmbiental.postman_collection.json`](postman/SupervisaoAmbiental.postman_collection.json), ajuste `{{host}}` (IP público da EC2) e execute a pasta **06 – REPROVISIONAMENTO**, na ordem 1 → 2 → 3.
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

## 9. Como executar o device (ESP32)

### 9.1 Ambiente de desenvolvimento

| Item | Valor |
|---|---|
| IDE | ⚠️ **[PREENCHER: Arduino IDE 2.x / PlatformIO / Wokwi]** |
| Placa | ⚠️ **[PREENCHER: ex.: "ESP32 Dev Module" (pacote esp32 da Espressif, versão X)]** |
| Baud rate do monitor serial | **115200** |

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

## 10. Como executar o back-end e o front-end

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
- **Configurações:** limites, janela, amostras, intervalos e endereço da API (persistidos no servidor).
- **CRUD de ambientes de teste** (entidade `:002` em diante), da disciplina de Linguagem de Programação I. A entidade principal `:001` é protegida contra edição e exclusão.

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

## 11. API da aplicação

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

## 12. Roteiro de demonstração (hands-on)

Roteiro para o dia da prova N2, alinhado aos critérios H1–H6. Procedimentos detalhados: [`docs/testes.md`](docs/testes.md) e [`docs/alertas.md`](docs/alertas.md).

1. **Subir o ambiente (H2).** Iniciar o Learner Lab, criar/ligar a EC2, instalar Docker, `docker compose up -d --wait`, `docker compose ps`; provisionar (seção 8). Tempo estimado: ⚠️ **[PREENCHER: tempo medido em ensaio]**.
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

   As médias precisam de algumas amostras (janela de 30 s, mínimo de 3), então a reação **não é instantânea**. ⚠️ **[PREENCHER: ajuste as provocações aos métodos que a equipe realmente usará]**
7. **Arguição (H6).** Qualquer integrante explica o fluxo de dados, o fluxo de comandos e o código.

---

## 13. Estado de validação e evidências

| Item | Estado | Evidência |
|---|---|---|
| Stack FIWARE (6 containers) | Verificada na EC2 em **26/11/2026** com `docker compose ps` (Orion 4.5.0, IoT Agent 3.7.0, STH-Comet 2.11.0, Mosquitto 2.0.22, 2 × MongoDB 8.2, todos saudáveis) | [`docs/FIWARE_PROVISIONAMENTO_VALIDADO.md`](docs/FIWARE_PROVISIONAMENTO_VALIDADO.md) |
| Service group, device `env001` e subscription STH-Comet | Confirmados por consultas somente leitura (subscription `active`, `lastSuccessCode: 200`) | mesmo documento; coleção Postman |
| Telemetria e histórico | Dados registrados no Orion e no STH-Comet com último timestamp em 20/11/2026. ⚠️ **[PREENCHER: reconfirmar com novas medições e anotar a data]** | Dashboard e `curl` da seção 8 |
| Simulação no Wokwi (DHT22) | Circuito e sketch em [`device/`](device/) | [`docs/evidencias/wokwi.png`](docs/evidencias/wokwi.png) |
| ESP32 físico com DHT11 | Há evidência fotográfica de placa energizada e display OLED ligado (26/11/2026); **leitura correta, MQTT e alertas físicos ainda requerem teste registrado** | [Montagem física](docs/evidencias/montagem-eletronica.jpg) · [Protótipo na caixa](docs/evidencias/prototipo-encapsulado.jpg); anexar Monitor Serial em seguida |
| Testes unitários C# | ⚠️ **[PREENCHER: resultado do `dotnet test`, ex.: "N testes aprovados em __/__"]** | Saída do terminal |
| Alertas automáticos (3 grandezas + normalidade) | ⚠️ **[PREENCHER: data e ambiente em que foram demonstrados]** | [`docs/alertas.md`](docs/alertas.md) |

---

## 14. Diagnóstico de problemas

| Sintoma | Verificação |
|---|---|
| Dashboard sem dados | `docker compose ps`; `curl` ao Orion; IP em `appsettings.json`; Security Group |
| ESP32 não conecta ao MQTT | IP do `MQTT_BROKER`; porta 1883 liberada; Wi-Fi 2,4 GHz; broker no ar |
| Dados chegam ao Orion mas não há histórico | Subscription existe e usa `httpCustom` (não `legacy`)? `docker compose logs sth-comet`; credenciais do MongoDB do histórico no `.env`; `init-users.js` executado no primeiro start |
| STH-Comet não autentica no MongoDB | Variáveis `STH_MONGO_*` do `.env`; se o volume já existia antes de definir as senhas, os usuários não foram criados: recriar o volume `mongo-db-sth-data` (**apaga o histórico**) |
| Comando não chega ao ESP32 | `docker exec fiware-mosquitto mosquitto_sub -h 127.0.0.1 -p 1883 -t '/N2SUP/env001/cmd' -v` |
| Orion aceita `alert` mas o IoT Agent não publica | `GET /v2/registrations` no Orion; conferir o comando no device (`GET :4041/iot/devices/env001`) |
| Mensagens com a apikey padrão são ignoradas | Esperado: `IOTA_DEFAULT_KEY` está desativada; use a apikey `N2SUP` |
| Alerta não desliga | Aguardar novas amostras normais na janela; ou enviar `normal` manualmente |
| DHT retorna erro | Conferir ligação GPIO15, alimentação e pull-up (DHT11 de 4 pinos) |
| IP mudou | Seção 7.7 |

> Não exclua entidades ou atributos do FIWARE sem identificar o problema, pois isso altera o estado da plataforma. Nunca exclua a entidade `urn:ngsi-ld:EnvMonitor:001`.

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

Não são versionados: `bin/`, `obj/`, `.vs/`, `.env`, `Dados/monitoramento.json`, chaves `.pem` e senhas.

---

## 16. Encapsulamento do device (bônus)

O grupo apresentou um **protótipo em caixa preta**, com aberturas para o **DHT11**, o **buzzer** e o **display OLED** na face frontal. Há também uma abertura lateral visível. A imagem documenta a existência da caixa, mas não comprova sozinha todos os requisitos de funcionamento do bônus.

<img src="docs/evidencias/prototipo-encapsulado.jpg" alt="Protótipo encapsulado com display OLED, DHT11 e buzzer expostos na face frontal" width="410">

- **Responsável pela montagem:** Manuela Lima de Oliveira (design do produto: Arnaldo José Costa Júnior).
- **Material e dimensões exatos:** ⚠️ **[PREENCHER: informar material, processo de fabricação e medidas reais]**.
- **Proteção do circuito:** caixa com componentes internos; confirmar a fixação e o isolamento das ligações antes da demonstração.
- **DHT11:** visível na face frontal. **LDR:** há componente lateral visível; confirmar posicionamento e exposição efetiva à luz.
- **LED:** confirmar visibilidade e padrão de piscadas com caixa fechada.
- **Buzzer:** abertura frontal visível; confirmar audição dos três tons durante o hands-on.
- **Fotos da evolução da montagem:** [antes](docs/evidencias/montagem-eletronica.jpg) · [depois](docs/evidencias/prototipo-encapsulado.jpg).

> O critério de bônus de até 2,0 pontos depende da demonstração prática e da avaliação do professor, não apenas das fotos.

---

## 17. Segurança

- Credenciais (Wi-Fi, MongoDB, `.pem`) **não** estão no repositório; o `.env.example` traz apenas valores fictícios.
- O MongoDB de contexto não tem porta publicada. O do histórico exige autenticação e, embora o Compose publique a porta 27017 no host, o acesso deve ser restringido com `STH_MONGO_BIND=127.0.0.1` e Security Group. **A saída de `docker compose ps` fornecida mostrou `0.0.0.0:27017`; confirmar e corrigir a exposição real antes da entrega.**
- O Mosquitto aceita conexões anônimas (`allow_anonymous true`): configuração de laboratório, não adequada para produção.
- A chave padrão do IoT Agent (`TEF`) está desativada; apenas a apikey `N2SUP` é aceita.
- O Security Group libera somente as portas necessárias; a 4041 apenas durante o provisionamento.
- Os endpoints de configuração e CRUD da API **não possuem autenticação**: uso restrito à rede controlada de laboratório. Para uso público seria necessário acrescentar autenticação.

---

## 18. Mapa de conformidade com a rubrica

| Critério | Onde está atendido |
|---|---|
| H1 Device e sensores | Seções 4, 6.3, 9 |
| H2 Plataforma FIWARE | Seções 7 e 8, `infra/` e `postman/` |
| H3 Dashboard em tempo real | Seção 10.3 |
| H4 Histórico (STH-Comet / MongoDB) | Seções 6.4, 8 (item 3) e 10.3 |
| H5 Triggers e alertas | Seções 5, 6.3 e 12 |
| H6 Arguição | Seções 3.2, 9.4 e 10.4 |
| D1 README | Este documento |
| D2 Diagrama de arquitetura | Seção 3.2, [`docs/diagrama-arquitetura.png`](docs/diagrama-arquitetura.png) e `docs/arquitetura.md` |
| D3 Código do device | `device/sketch.ino` (seção 9.4) |
| D4 Código do front-end | `SupervisaoAmbiental.Api/wwwroot/` e serviços (seção 10.4) |
| B Bônus encapsulamento | Seção 16 |


### Referência visual da rubrica

A imagem abaixo foi fornecida pela equipe para consulta dos critérios; **não substitui o diagrama de arquitetura** nem as instruções oficiais do professor.

![Recorte da rubrica de avaliação do professor Cabrini](docs/referencias/rubrica-cabrini.png)
