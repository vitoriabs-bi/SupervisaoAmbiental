# Infraestrutura FIWARE (EC2 / Docker Compose)

Plataforma baseada no repositorio **FIWARE Made Simple** do Prof. Fabio Cabrini
(<https://github.com/fabiocabrini/fiware-made-simple>): Orion, IoT Agent UltraLight,
STH-Comet, Mosquitto e dois MongoDB.

## Conteudo desta pasta

| Arquivo | Descricao |
|---|---|
| `docker-compose.yml` | Compose da plataforma, copiado da EC2 (sem segredos: todas as senhas vem do `.env`) |
| `.env.example` | Todas as variaveis `${...}` do Compose, com valores ficticios |
| `config/mosquitto/mosquitto.conf` | Configuracao do Mosquitto (listeners 1883 e 9001/WebSocket, `allow_anonymous true`) |
| `config/mongo-sth/init-users.js` | Script original da EC2 que cria os usuarios do MongoDB do historico no primeiro start, usando variaveis de ambiente |

## Como subir

```bash
cd infra
cp .env.example .env     # edite e troque TODAS as senhas
docker compose up -d --wait
docker compose ps
```

O Compose aborta com mensagem clara se o `.env` estiver ausente ou incompleto.

## Inicializacao dos usuarios de historico

O arquivo `config/mongo-sth/init-users.js` foi recuperado da instancia EC2 da equipe e esta incluido nesta pasta. O Compose o monta em `/docker-entrypoint-initdb.d/init-users.js:ro` no container `mongo-db-sth`.

O script cria os usuarios de leitura/escrita e somente leitura a partir de `STH_MONGO_USER`, `STH_MONGO_PASSWORD`, `STH_MONGO_READER_USER` e `STH_MONGO_READER_PASSWORD`, configurados no `.env`. **Nao contem senhas reais**.

**Importante:** os scripts em `docker-entrypoint-initdb.d` sao executados na inicializacao de um volume de dados vazio. Acrescentar esse arquivo a uma instancia que ja tem dados nao recria usuarios existentes nem exige apagar o volume. **Nao remova volumes da EC2 atual** para testar esse procedimento.

## Servicos e portas

| Servico | Imagem | Porta publicada no host |
|---|---|---|
| Orion | `fiware/orion:4.5.0` | 1026 |
| IoT Agent UL | `fiware/iotagent-ul:3.7.0` | 4041 (provisionamento), 7896 (HTTP, nao usada) |
| STH-Comet | `telefonicaiot/fiware-sth-comet:2.11.0` | 8666 |
| Mosquitto | `eclipse-mosquitto:2.0.22` | 1883 (MQTT), 9001 (WebSocket, nao usada) |
| MongoDB de contexto | `mongo:8.2` | nenhuma (rede interna) |
| MongoDB do historico | `mongo:8.2` | 27017 (use `STH_MONGO_BIND=127.0.0.1`) |

## Observacoes de seguranca

- Mosquitto com `allow_anonymous true`: configuracao de laboratorio.
- A porta 27017 **nao** deve ser liberada no Security Group. Na verificacao anterior, o `docker compose ps` da EC2 mostrou `0.0.0.0:27017`; confira o valor efetivo de `STH_MONGO_BIND` e restrinja a interface ou o acesso antes de publicar.
- Nao publique `.env`, chaves `.pem` nem senhas de Wi-Fi.
