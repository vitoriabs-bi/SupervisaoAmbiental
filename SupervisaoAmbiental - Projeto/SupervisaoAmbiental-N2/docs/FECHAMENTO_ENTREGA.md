# Fechamento da entrega - Supervisao Ambiental N2

Documento de trabalho. **Nao marca como feito aquilo que ainda nao foi comprovado.** Base: arquivos do ZIP atual e consultas da EC2 compartilhadas pela equipe em 26/11/2026.

## O que ja esta no repositorio

- Solucao .NET 8, API, frontend (dashboard, tres graficos, mensagens AJAX e CRUD) e testes unitarios.
- `device/sketch.ino`, diagrama Wokwi e bibliotecas.
- `infra/docker-compose.yml` real, `infra/.env.example`, configuracao Mosquitto.
- Colecao Postman especifica da Supervisao Ambiental e registro de provisionamento validado.

## Script de inicializacao do MongoDB de historico

- [x] **`infra/config/mongo-sth/init-users.js` incorporado da EC2.** O Compose faz bind mount desse arquivo para criar os usuarios do historico em um volume vazio.
- [x] **Script revisado:** usa variaveis de ambiente e nao contem senhas hardcoded.
- [ ] Em uma *VM de testes nova*, validar `docker compose config` e `docker compose up -d --wait`, sem apagar volumes da VM atual.

O script ja esta versionavel no repositorio, nao sendo necessario baixa-lo novamente. Na VM atual, nao apague volumes de dados: o script somente executa na primeira inicializacao com volume vazio.

## Device e demo

- [ ] Inserir SSID e senha **somente na copia local** do sketch (nunca no GitHub).
- [ ] Gravar o ESP32 com `SIMULACAO_WOKWI = 0` (DHT11). No Wokwi usar `1` (DHT22).
- [ ] Conferir fiação do DHT11 e GPIO15; ler temperatura e umidade reais sem TIMEOUT.
- [ ] Cobrir/iluminar o LDR e verificar `Luz` diminuindo/aumentando no Monitor Serial.
- [ ] Testar os modos `temperature`, `humidity`, `luminosity` e `normal` com buzzer e LED azul no hardware.
- [ ] Confirmar **novas leituras** no Orion e histórico via STH-Comet; as últimas comprovadas no material anterior eram de 20/11/2026.
- [ ] Gravar evidências com data, sem expor SSID, credenciais nem dados pessoais.

## Infraestrutura e seguranca

- [ ] Confirmar regiao, AMI, tipo de instância, disco, nome do key pair, Elastic IP atual e regras de Security Group no console AWS.
- [ ] **Checar porta 27017:** a EC2 mostrou `0.0.0.0:27017` no `docker compose ps`. Nao afirmar que ela esta restrita a `127.0.0.1` sem verificar. Evite permitir acesso publico.
- [ ] Cronometrar o procedimento de subir a plataforma numa sessao Learner Lab.
- [ ] Registrar comandos reais de instalacao do Docker se a equipe souber; nao declarar um comando hipotetico como fato.

## Codigo, documentacao e entrega

- [ ] Executar `dotnet restore`, `dotnet build` e `dotnet test` no Windows e registrar os resultados reais.
- [ ] Substituir campos `PREENCHER` no `README.md` por informacoes confirmadas; para algo nao feito, declarar explicitamente em vez de inventar.
- [x] Responsabilidades principais dos cinco integrantes confirmadas e preenchidas no README.
- [ ] Confirmar turma, numero/nome do grupo, URL do GitHub e equipamento fisico (tipo do DHT11, LED, buzzer, resistores, encapsulamento).
- [x] Diagrama de arquitetura em PNG e SVG incluído em `docs/`, com fonte DOT; Mermaid preservado no README.
- [x] Duas fotos reais e captura da rubrica incluídas em `docs/evidencias/` e `docs/referencias/`.
- [x] Perfis GitHub de Bianca, Arnaldo, Renan e Vitória adicionados ao README (Manuela não informou perfil).
- [ ] Confirmar **URL do repositório do projeto**, diferente dos perfis individuais.
- [ ] Conferir antes do push: `git status`, `git diff --check` e `git ls-files` (sem `.env`, `.ppk`, `.pem`, senhas, credenciais).
- [ ] Fazer clone limpo para testar os caminhos relativos, o Markdown, os arquivos reais e a execucao.
- [ ] Gravar o video do professor Rosalem mostrando CRUD, mensagens AJAX e graficos; enviar codigo/link conforme orientacoes do Moodle.
- [ ] Enviar o Forms do professor Cabrini e preparar o hands-on presencial (sem video obrigatorio para ele).

**Importante:** a avaliacao automatica ocorre no `BackgroundService` da API. O frontend calcula medias visuais e exibe o ultimo comando; diferencie isso na arguição. O roteiro do professor cita calculo no app/front-end, então a equipe deve explicar por que a decisao foi centralizada no servidor.
