# Operacao E Diagnostico

## Checklist Inicial

1. Conectar o SDR diretamente em USB confiavel.
2. Rodar `SoapySDRUtil --find`.
3. Rodar `SoapySDRUtil --probe`.
4. Abrir app com `./scripts/run.sh`.
5. Selecionar device.
6. Comecar com sample rate moderado.
7. Ajustar ganho antes de aumentar bandwidth.

## RTL-SDR

Recomendacoes:

- Comecar em `2.4 MS/s`.
- Usar bandwidth igual ao sample rate.
- Ganho inicial perto de `35 dB`.
- Se saturar, reduzir ganho.
- Se perder amostras, reduzir para `2.048 MS/s` ou `1.8 MS/s`.

## HackRF One

Recomendacoes:

- Comecar em `8` ou `10 MS/s`.
- Ganho inicial perto de `32 dB`.
- Evitar ganho excessivo perto de transmissores fortes.
- HackRF pode lidar com bandas maiores, mas CPU e USB ainda importam.

## MiriSDR / Mirics

Recomendacoes:

- Comecar em `2.4` ou `3.2 MS/s`.
- Subir para `6` ou `8 MS/s` apenas se nao houver `samples lost`.
- Se em `8 MS/s` o sinal degrada mesmo forte, isso costuma indicar perda de amostra/overflow, nao falta de sinal.
- Se aparecer `samples lost` no console, reduzir sample rate ou fechar processos pesados.

## Diagnostico De Audio Ruim

Sintomas e causas provaveis:

- Audio robotico ou baixo: frequencia do demodulador fora do centro do canal, bandwidth NFM estreito demais ou ganho inadequado.
- Audio com tec tec: perda de amostras, CPU alta, fila de audio subindo/descendo.
- Interferencia de canal proximo: filtro NFM simples demais ou bandwidth do demodulador largo demais.
- Squelch abrindo falso: threshold/squelch baixo ou DC spike no centro.

## Ajustes Praticos

Para NFM tipo HT/Baofeng:

- NFM bandwidth: testar `10`, `12.5`, `15`, `20` kHz.
- Squelch: ajustar olhando a potencia `PWR` na tabela.
- Threshold: aumentar se cria demoduladores falsos.
- Ganho: reduzir se todos os sinais parecem largos ou distorcidos.

Para MiriSDR em banda larga:

- FFT size `1024` para reduzir custo.
- Sample rate `6 MS/s` antes de `8 MS/s`.
- Evitar muitos demoduladores simultaneos.
- Fechar SDRangel ou outros apps usando CPU/USB ao testar este app.

## Interpretando FFT

- Eixo X: frequencia absoluta em MHz.
- Eixo Y: potencia aproximada em dBFS.
- Piso de ruido depende do ganho e do sample rate.
- Sinais reais devem aparecer acima do noise floor.
- O spike central pode ser artefato DC; o app tenta amenizar na FFT/deteccao.

## Gravacao

- Ative `Iniciar gravacao`.
- A gravacao so cria arquivo quando o squelch abre.
- Arquivos muito curtos sao removidos automaticamente.
- Cada demodulador AM/NFM/WFM pode gerar seu proprio WAV.
- O canal em listen nao interfere na gravacao.
