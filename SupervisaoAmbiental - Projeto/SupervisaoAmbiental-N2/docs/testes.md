# Roteiro de validação final — N2 Supervisão Ambiental

## Ambiente

1. Iniciar os containers FIWARE na VM e confirmar `docker ps`.
2. No Visual Studio 2022, abrir a solução, escolher `SupervisaoAmbiental.Api` e compilar.
3. Conferir `Fiware:OrionBaseUrl` e `Fiware:SthCometBaseUrl` em `appsettings.json` e `appsettings.Development.json`.
4. Executar a API e acessar `https://localhost:7000/` e `https://localhost:7000/swagger`.
5. Abrir o Wokwi com o mesmo IP e tópicos MQTT configurados.

## API via PowerShell 5.1

```powershell
# Leituras atuais (Orion)
Invoke-RestMethod 'https://localhost:7000/api/Medicoes/atuais'

# Histórico (STH-Comet)
Invoke-RestMethod 'https://localhost:7000/api/Medicoes/historico/temperature?lastN=10'

# Mensagens IoT (usadas no frontend via fetch/AJAX)
Invoke-RestMethod 'https://localhost:7000/api/Mensagens?limite=10'

# Configuração REAL em execução
Invoke-RestMethod 'https://localhost:7000/api/configuracao'

# Estado de alerta (último comando ENVIADO, não confirmação física)
Invoke-RestMethod 'https://localhost:7000/api/Alertas/estado'

# Comando MANUAL de temperatura
Invoke-RestMethod 'https://localhost:7000/api/Alertas' -Method Post -ContentType 'application/json' -Body '{"mode":"temperature"}'

# Desligar manualmente
Invoke-RestMethod 'https://localhost:7000/api/Alertas' -Method Post -ContentType 'application/json' -Body '{"mode":"normal"}'
```

No Swagger, confira se `POST /api/Alertas` retorna 200. No **Wokwi**, confira `[MQTT] <- ...@alert|temperature` e `[ALERTA] Novo modo: TEMPERATURA` para comprovar que a mensagem chegou ao código do ESP32.

## CRUD pela interface

1. Clique em **Novo ambiente** e cadastre `urn:ngsi-ld:EnvMonitor:002` (22.4 °C, 48% e 65%).
2. Clique em **Consultar**; confira os valores retornados por `GET`.
3. Clique em **Editar** e escolha PATCH; informe **apenas** luminosidade = 15. Confira que os outros dois valores foram preservados.
4. Clique novamente em Editar e selecione PUT; forneça os três novos valores (30.5, 70, 85). Confira a atualização integral.
5. Clique em **Excluir** e confirme. A lista deve voltar a mostrar somente `:001`.
6. Confira que os botões Editar/Excluir da entidade principal (`:001`) estão desabilitados.

## Alerta automático: sem intervenção manual

1. Na configuração, confirme **Habilitado**, janela = 30 s, amostras = 6, mínimo = 3, idade máxima = 15 s, verificar = 5 s, temperatura máxima = 35 °C.
2. **Não** use os botões manuais nesse ensaio (eles têm prioridade por 60 s).
3. Inicie a API e o Wokwi. Deixe temperatura 24 °C, umidade 50%, luz 45% por algum tempo até ter histórico suficiente.
4. Ajuste a temperatura do DHT22 do Wokwi para 80 °C. Espere pelo menos **três leituras novas**; leituras antigas dentro da janela também entram na média. O comando `temperature` é enviado assim que a **média** ultrapassa 35 °C.
5. Confira no Wokwi o modo, o buzzer e o canal azul do RGB; no painel compare **Condição calculada** e **Último comando**.
6. Volte para 24 °C e aguarde novas amostras substituírem as críticas dentro da janela. Deve surgir `normal` e o buzzer desligar.
7. Faça um teste de `humidity` (ex. 95%) e outro de `luminosity` (ex. 5%); mantenha as outras grandezas normais para isolar cada alerta.
8. Altere a temperatura máxima no painel para 40 °C, salve, recarregue a página e confira o novo limite em **Configurações**; a avaliação automática deve usar o valor atualizado sem reiniciar a API.

Se os dados históricos forem insuficientes ou antigos, o sistema **preserva o comando anterior**, em vez de desativar o alerta sem justificativa. Se `Habilitado=false`, a automação para; use modo manual `normal` para desligar eventual alerta ativo.

## Inspeção de testes

Abra **Teste > Gerenciador de Testes > Executar Todos** ou utilize o terminal da solução:

```powershell
dotnet restore
dotnet build --no-restore
dotnet test --no-build
```

Os testes unitários existentes cobrem CRUD, serviços FIWARE, tratamento de datas, médias, prioridades e conflitos entre comandos manuais/automáticos. Testes adicionais cobrem a configuração persistida e a descrição de estado.

## Instruções de entrega

- Adicionar README com integrantes, link GitHub, link Wokwi, pinagem, limites, prioridades, médias, tabela visual/sonora e diagrama.
- Copiar a configuração **real** da VM (compose, Mosquitto, `.env.example` sem segredos) ao repositório.
- Incluir arquivos comentados do device Wokwi/físico e explicação de mudança de DHT22 para DHT11.
- Comprovar que a API e os gráficos exibem dados persistidos pelo STH-Comet, não arrays fixos.
- Treinar montagem do ambiente Learner Lab no dia da prova, sem depender de uma VM previamente salva.
