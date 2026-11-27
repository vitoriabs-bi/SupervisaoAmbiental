# Como testar alertas automáticos

O monitoramento usa as médias do STH-Comet e os limites ativos retornados em `GET /api/configuracao`.

1. Inicie o FIWARE na VM, a API no Visual Studio 2022 e o ESP32 no Wokwi.
2. Abra `https://localhost:7000/`.
3. Em Configurações, confira automação habilitada, temperatura normal de 15 a 35 °C, janela 30 s, últimas 6 medições, mínimo 3.
4. Deixe o Wokwi enviando dados normais; não faça POST manual de alerta.
5. Ajuste DHT22 para 80 °C. Após suficientes publicações, a **média** passa do limite e a API envia `temperature` via Orion → IoT Agent → Mosquitto.
6. No monitor serial confirme `env001@alert|temperature` e `Novo modo: TEMPERATURA`. Buzzer e canal azul do RGB devem seguir o padrão.
7. Volte o DHT22 para 24 °C. Ao normalizar as médias, a API deve enviar `normal`.
8. Teste umidade 95% e luminosidade 5% separadamente, mantendo as demais medições dentro dos limites.
9. O front mostra **último comando encaminhado** e **condição avaliada** separadamente; não há confirmação física em `GET /api/Alertas/estado`.
10. Um comando manual tem prioridade por 60 s; aguarde esse tempo antes de testar a automação novamente.

**Sem dados suficientes, não é emitido um `normal` artificial.** Para outras verificações, siga [testes.md](testes.md).
