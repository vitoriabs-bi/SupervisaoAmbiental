# Provisionamento FIWARE confirmado na VM (26/11/2026)

Este registro documenta o resultado de consultas **somente leitura** à EC2 da equipe. Ele não representa um novo provisionamento realizado nesta data.

## Serviço e device

| Campo | Valor confirmado |
|---|---|
| FIWARE Service | `environment` |
| FIWARE ServicePath | `/` |
| API key UltraLight | `N2SUP` |
| Device ID | `env001` |
| Tipo | `EnvMonitor` |
| Entidade NGSI-v2 | `urn:ngsi-ld:EnvMonitor:001` |
| Transporte | `MQTT` |
| Protocolo | `PDI-IoTA-UltraLight` |
| Recurso do service group | `/iot/d` |
| Auto provisionamento | `false` |

### Atributos publicados pelo device

- `t` → `temperature`, Number (°C)
- `h` → `humidity`, Number (%)
- `l` → `luminosity`, Number (escala 0–100)
- Comando `alert` (`object_id: alert`, `type: command`)

**Fluxo de telemetria:** ESP32 → `/ul/N2SUP/env001/attrs` (MQTT) → Mosquitto → IoT Agent UltraLight → Orion → STH-Comet → MongoDB histórico.

**Fluxo de comandos:** API → Orion → IoT Agent → Mosquitto (`/N2SUP/env001/cmd`) → ESP32 → resposta opcional em `/ul/N2SUP/env001/cmdexe`.

## Assinatura ativa do Orion

A consulta em `GET /v2/subscriptions` retornou uma assinatura `active` da entidade `urn:ngsi-ld:EnvMonitor:001`, observando os três atributos, com envio para `http://sth-comet:8666/notify`.

**Importante:** a assinatura utiliza `notification.httpCustom` e `attrsFormat: normalized`. **Não** usar `attrsFormat: legacy` neste ambiente: exemplos antigos que usam esse formato nao funcionam com Orion 4.x.

O último envio de notificação observado foi `2026-11-20T23:21:53Z`, com `lastSuccessCode: 200`. Portanto, isso demonstra sucesso histórico, **não valida medições em tempo real em 26/11**.

O endpoint `/v2/entities?type=EnvMonitor` mostrava `temperature: 33.6`, `humidity: 40` e `luminosity: 76`, também com timestamp de 20/11/2026. Os registros `alert_status: OK` e `alert_info: ok` referem-se a comandos passados, não são confirmação de comando atual.

## Requisições de validação (somente leitura)

Execute dentro da EC2:

```bash
curl -sS -H 'Fiware-Service: environment' -H 'Fiware-ServicePath: /' \
  http://localhost:4041/iot/devices/env001 | jq

curl -sS -H 'Fiware-Service: environment' -H 'Fiware-ServicePath: /' \
  http://localhost:4041/iot/services | jq

curl -sS -H 'Fiware-Service: environment' -H 'Fiware-ServicePath: /' \
  http://localhost:1026/v2/subscriptions | jq

curl -sS -H 'Fiware-Service: environment' -H 'Fiware-ServicePath: /' \
  'http://localhost:1026/v2/entities?type=EnvMonitor' | jq
```

## Coleção Postman

Importe `postman/SupervisaoAmbiental.postman_collection.json`. Ela inclui verificações, leituras históricas, comandos, CRUD de teste e passos para recriar o provisionamento.

- Ajuste `{{host}}` para o IPv4 público **atual** da EC2, ou `localhost` ao executar dentro da VM.
- Ajuste `{{api_base_url}}` para a URL usada pela API ASP.NET Core.
- Reprovisione o grupo, o dispositivo ou a assinatura **somente em VM nova**. Na instância atual, esses registros já existem.
- O CRUD de demonstração utiliza exclusivamente a entidade `urn:ngsi-ld:EnvMonitor:002`; **não exclua a entidade 001**.
- Uma requisição HTTP 200/204 ao Orion não comprova, sozinha, a execução física do comando; confirme no monitor serial do ESP32 e no tópico MQTT.

## Observacao

O Compose real esta em `infra/docker-compose.yml` e as variaveis em `infra/.env.example`. Os registros acima foram obtidos por consultas somente leitura; os corpos JSON para recriar tudo em uma VM nova estao na pasta **06 - REPROVISIONAMENTO** da colecao Postman e na secao 8 do README.
