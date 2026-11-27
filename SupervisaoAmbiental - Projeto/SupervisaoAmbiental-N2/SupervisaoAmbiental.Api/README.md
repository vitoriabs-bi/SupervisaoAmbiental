# API de Supervisão Ambiental

Consulte o [README principal](../README.md) e o [roteiro de testes](../docs/testes.md) para instruções completas de configuração, deploy, endpoints, frontend, CRUD e alertas automáticos.

A interface está em `wwwroot/` e é servida na rota `/`. O Swagger está em `/swagger` no ambiente Development.

As faixas normais e janelas de cálculo são editáveis em `GET/PUT /api/configuracao`. O servidor as persiste em `Dados/monitoramento.json`; o `appsettings.json` mantém os valores iniciais.

O `BackgroundService` executa a supervisão de médias enquanto a API está aberta. O monitor serial do ESP32 é necessário para demonstrar a execução do comando pelo dispositivo.
