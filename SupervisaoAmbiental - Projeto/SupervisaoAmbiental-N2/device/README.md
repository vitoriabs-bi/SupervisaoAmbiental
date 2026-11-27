# Device ESP32 / Wokwi

Arquivos extraídos/adaptados do projeto de simulação da equipe. Reproduzem a montagem com **protoboard**, DHT22 simulado, LDR, OLED, buzzer e RGB de cátodo comum usando **apenas o canal azul GPIO33** para alertas.

- `diagram.json`: conexões fornecidas pela equipe na conversa, com valores normais iniciais no DHT22.
- `sketch.ino`: código do monitor ambiental original, adaptado para o RGB de cátodo comum e para o monitoramento automático realizado pela API.
- `libraries.txt`: bibliotecas do Wokwi.

Conferir o código compilando e simulando no Wokwi antes da apresentação, pois a montagem física ainda precisa ser validada. A API e o broker usam o IP informado no sketch; atualize caso o Elastic IP mude.

A versão deste repositório vem com `#define SIMULACAO_WOKWI 0` para o DHT11 físico; preencha SSID/senha da rede 2,4 GHz **apenas na cópia local**. No Wokwi, altere essa definição para `1` (DHT22 simulado). Nunca publicar senhas reais no GitHub.

*Obs.:* O DHT11 físico difere do DHT22 simulado; o seletor da biblioteca `DHTesp` foi mantido para essa troca. Se o LED azul não aparecer no simulador, comprove o recebimento pelo monitor serial e buzzer e confira eletricamente o GPIO33 na montagem real.

## Luminosidade

A montagem física apresentou leitura invertida com a configuração anterior: cobrir o LDR aumentava a porcentagem. Agora o código usa **`INVERTER_LDR = false` no ESP32 físico** e **`true` no Wokwi**. No Monitor Serial, confira os valores `LDR ADC` e `Luz` cobrindo e iluminando o sensor; `Luz` deve diminuir ao cobrir. Essa porcentagem é uma escala relativa de 0 a 100, não uma medição calibrada em lux.
