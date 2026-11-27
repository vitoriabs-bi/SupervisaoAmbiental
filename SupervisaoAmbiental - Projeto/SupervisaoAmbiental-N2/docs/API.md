# API — Supervisão Ambiental IoT

## 1. Visão geral

A API da aplicação foi desenvolvida em **ASP.NET Core 8** com **C#**. Ela funciona como a camada de aplicação entre o dashboard e a infraestrutura FIWARE.

A aplicação consulta:

- **Orion Context Broker** para os valores atuais e para operações sobre entidades;
- **STH-Comet** para histórico das medições.

Para envio de comandos ao ESP32, a API escreve o comando no contexto do Orion; o **IoT Agent UltraLight** realiza a adaptação para MQTT e o broker entrega a mensagem ao dispositivo.

O front-end não acessa diretamente o ESP32, MQTT, MongoDB ou os serviços FIWARE. As operações são realizadas pela API.

---

## 2. Execução local

O projeto da API está em:

```text
SupervisaoAmbiental.Api/
```

O projeto utiliza:

```text
.NET 8
ASP.NET Core
C#
Swashbuckle.AspNetCore 6.9.0
```

As URLs de execução definidas no projeto são:

```text
HTTP:  http://localhost:5000
HTTPS: https://localhost:7000
```

Em **ambiente de desenvolvimento**, o Swagger é disponibilizado em:

```text
https://localhost:7000/swagger
```

ou, utilizando o perfil HTTP:

```text
http://localhost:5000/swagger
```

A configuração do projeto habilita o Swagger somente quando o ambiente da aplicação é `Development`.

---

## 3. Endpoints

### 3.1 Medições

#### GET `/api/Medicoes/atuais`

Retorna as medições atuais de:

- temperatura;
- umidade;
- luminosidade.

A consulta é realizada no **Orion Context Broker**.

Exemplo:

```http
GET /api/Medicoes/atuais
```

---

#### GET `/api/Medicoes/historico/{sensor}`

Retorna o histórico de um sensor armazenado pelo **STH-Comet**.

Sensores aceitos:

```text
temperature
humidity
luminosity
```

Parâmetros opcionais:

| Parâmetro | Padrão | Limite | Descrição |
|---|---:|---:|---|
| `lastN` | 30 | 1–1000 | Quantidade de amostras mais recentes |
| `dateFrom` | — | ISO 8601 | Data/hora inicial |
| `dateTo` | — | ISO 8601 | Data/hora final |

Exemplo:

```http
GET /api/Medicoes/historico/temperature?lastN=30
```

Com intervalo de datas:

```http
GET /api/Medicoes/historico/humidity?lastN=50&dateFrom=2026-11-26T00:00:00Z&dateTo=2026-11-26T23:59:59Z
```

Se o sensor for inválido, a API retorna `400 Bad Request`.

---

## 4. Mensagens IoT

### GET `/api/Mensagens`

Retorna registros consolidados das medições de temperatura, umidade e luminosidade.

O serviço consulta o histórico no STH-Comet e correlaciona as leituras pelo timestamp.

Parâmetro:

| Parâmetro | Padrão | Limite |
|---|---:|---:|
| `limite` | 50 | 1–200 |

Exemplo:

```http
GET /api/Mensagens?limite=50
```

---

## 5. Ambientes

Os endpoints de ambientes permitem consultar e gerenciar entidades de monitoramento no Orion.

### GET `/api/Ambientes`

Lista as entidades disponíveis no Orion.

```http
GET /api/Ambientes
```

---

### GET `/api/Ambientes/{id}`

Consulta uma entidade específica.

Exemplo:

```http
GET /api/Ambientes/urn:ngsi-ld:EnvMonitor:001
```

A entidade principal utilizada pelo projeto é:

```text
urn:ngsi-ld:EnvMonitor:001
```

---

### POST `/api/Ambientes`

Cria uma nova entidade de ambiente no Orion.

Para testes, o projeto indica a utilização de uma entidade diferente da principal, por exemplo:

```text
urn:ngsi-ld:EnvMonitor:002
```

Exemplo de estrutura:

```json
{
  "id": "urn:ngsi-ld:EnvMonitor:002",
  "type": "EnvMonitor"
}
```

> O formato final do corpo deve ser conferido no Swagger, pois a API utiliza `CriarAmbienteRequestDto`.

---

### PUT `/api/Ambientes/{id}`

Atualiza integralmente os atributos de uma entidade existente.

Exemplo:

```http
PUT /api/Ambientes/urn:ngsi-ld:EnvMonitor:002
```

---

### PATCH `/api/Ambientes/{id}`

Atualiza parcialmente os atributos de uma entidade existente.

Exemplo:

```http
PATCH /api/Ambientes/urn:ngsi-ld:EnvMonitor:002
```

---

### DELETE `/api/Ambientes/{id}`

Remove uma entidade do Orion.

Exemplo:

```http
DELETE /api/Ambientes/urn:ngsi-ld:EnvMonitor:002
```

---

## 6. Alertas

### POST `/api/Alertas`

Envia manualmente um modo de alerta para o ESP32.

Modos aceitos:

```text
normal
temperature
humidity
luminosity
```

Exemplo:

```http
POST /api/Alertas
Content-Type: application/json
```

```json
{
  "mode": "temperature"
}
```

Fluxo do comando:

```text
Dashboard
   ↓
ASP.NET Core
   ↓
Orion Context Broker
   ↓
IoT Agent UltraLight
   ↓
Mosquitto / MQTT
   ↓
ESP32
   ↓
LED + Buzzer
```

Resposta de sucesso:

```json
{
  "message": "Alerta enviado com sucesso.",
  "mode": "temperature"
}
```

### Modos

| Modo | Comportamento |
|---|---|
| `normal` | Desliga o alerta |
| `temperature` | Alerta de temperatura |
| `humidity` | Alerta de umidade |
| `luminosity` | Alerta de luminosidade |

Uma requisição com modo inválido retorna `400 Bad Request`.

---

### GET `/api/Alertas/estado`

Retorna o estado conhecido pelo coordenador de alertas.

A resposta inclui informações como:

- último modo enviado;
- origem do comando;
- horário do último envio;
- situação da avaliação automática;
- médias calculadas;
- modo avaliado;
- se o monitoramento automático está habilitado.

Exemplo:

```http
GET /api/Alertas/estado
```

> O campo `deliveryConfirmedByDevice` não representa uma confirmação física do ESP32. O código registra que o comando foi aceito/enviado pelo fluxo da aplicação; a confirmação MQTT `cmdexe` do dispositivo não é usada por esse endpoint como confirmação física.

---

## 7. Configuração do monitoramento

### GET `/api/configuracao`

Retorna a configuração ativa do monitoramento automático.

```http
GET /api/configuracao
```

---

### PUT `/api/configuracao`

Atualiza os limites e parâmetros utilizados pelo monitoramento automático.

A configuração inclui:

```text
Habilitado
IntervaloSegundos
JanelaSegundos
UltimasAmostras
MinimoAmostras
IdadeMaximaSegundos
PrioridadeManualSegundos
Temperatura
Umidade
Luminosidade
```

Os limites padrão presentes no projeto são:

| Grandeza | Mínimo | Máximo |
|---|---:|---:|
| Temperatura | 15 °C | 35 °C |
| Umidade | 30 % | 80 % |
| Luminosidade | 20 % | 90 % |

Exemplo de estrutura:

```json
{
  "habilitado": true,
  "intervaloSegundos": 5,
  "janelaSegundos": 30,
  "ultimasAmostras": 6,
  "minimoAmostras": 3,
  "idadeMaximaSegundos": 15,
  "prioridadeManualSegundos": 60,
  "temperatura": {
    "minimo": 15,
    "maximo": 35
  },
  "umidade": {
    "minimo": 30,
    "maximo": 80
  },
  "luminosidade": {
    "minimo": 20,
    "maximo": 90
  }
}
```

A API valida a configuração antes de aplicá-la.

---

## 8. Monitoramento automático

O monitoramento automático é executado por um `BackgroundService` da API.

O processo:

1. consulta o histórico de temperatura;
2. consulta o histórico de umidade;
3. consulta o histórico de luminosidade;
4. seleciona as amostras recentes;
5. calcula as médias;
6. compara as médias com os limites;
7. determina o modo de alerta;
8. envia um novo comando somente quando necessário.

### Parâmetros padrão

```text
Intervalo: 5 segundos
Janela: 30 segundos
Últimas amostras: 6
Mínimo de amostras: 3
Idade máxima da amostra mais recente: 15 segundos
Prioridade manual: 60 segundos
```

### Prioridade dos alertas

Quando mais de uma grandeza está fora dos limites, a prioridade é:

```text
1. temperature
2. humidity
3. luminosity
```

Se todas as três médias estiverem disponíveis e dentro dos limites:

```text
normal
```

Se não houver dados confiáveis suficientes para alguma grandeza, a avaliação automática não força `normal` e preserva o comando anterior.

---

## 9. Códigos HTTP utilizados

Os principais códigos utilizados pela API são:

| Código | Significado |
|---:|---|
| `200` | Operação realizada com sucesso |
| `201` | Entidade criada |
| `204` | Entidade excluída com sucesso, sem conteúdo na resposta |
| `400` | Requisição ou parâmetro inválido |
| `404` | Entidade não encontrada |
| `409` | Conflito, como entidade já existente |
| `502` | Falha na comunicação com um serviço FIWARE |
| `503` | Coordenador de alertas indisponível |

---

## 10. Integração com FIWARE

A aplicação utiliza:

```text
Orion Context Broker
    ↓
Estado atual das entidades

STH-Comet
    ↓
Histórico das medições
```

A configuração do projeto define:

```text
EntityType:
EnvMonitor

MainEntityId:
urn:ngsi-ld:EnvMonitor:001

Service:
environment

ServicePath:
/ 
```

As URLs reais da infraestrutura não devem ser documentadas com credenciais ou segredos. Para o repositório público, utilize a configuração de ambiente correspondente à EC2 utilizada pela equipe.

---

## 11. Swagger

A API possui documentação interativa por meio do Swagger/OpenAPI.

Com a aplicação em execução:

```text
https://localhost:7000/swagger
```

O Swagger permite:

- visualizar os endpoints;
- consultar parâmetros;
- enviar requisições;
- testar os códigos de resposta;
- executar testes manuais de alertas;
- consultar e alterar configurações.

---

## 12. Organização do código

```text
SupervisaoAmbiental.Api/
│
├── Configuration/
├── Controllers/
├── Dados/
├── DTOs/
├── Interfaces/
├── Middleware/
├── Models/
├── Services/
├── wwwroot/
│
├── Program.cs
├── appsettings.json
└── SupervisaoAmbiental.Api.csproj
```

Os principais componentes são:

| Componente | Responsabilidade |
|---|---|
| `Controllers` | Receber requisições HTTP |
| `DTOs` | Representar dados de entrada e saída |
| `Services` | Regras e integrações com FIWARE |
| `Interfaces` | Contratos dos serviços |
| `Configuration` | Configurações do monitoramento |
| `Middleware` | Tratamento global de exceções |
| `wwwroot` | Dashboard web |
| `BackgroundService` | Monitoramento automático |

---

## 13. Testes

O projeto possui um projeto separado:

```text
SupervisaoAmbiental.Tests/
```

Para executar:

```bash
dotnet test
```

Os testes cobrem controllers e serviços relacionados ao:

- gerenciamento de ambientes;
- alertas;
- avaliação automática;
- configuração;
- controle de alertas;
- Orion;
- STH-Comet.

