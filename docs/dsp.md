# DSP

Este documento descreve o DSP implementado atualmente. Ele prioriza MVP funcional e responsividade, nao precisao laboratorial.

## IQ

O backend SoapySDR entrega amostras em `SOAPY_SDR_CF32`, mapeadas para `std::complex<float>`.

O sinal entra no DSP como blocos IQ. Em rates altos o bloco DSP pode ser maior que a FFT; a FFT usa o inicio do bloco, enquanto demoduladores processam o bloco completo.

## FFT

Arquivo: `src/dsp/FFTProcessor.cpp`.

- Biblioteca: FFTW3 float (`fftwf_*`).
- Janela: Hann.
- Tamanhos suportados pela UI: `1024`, `2048`, `4096`, `8192`.
- Saida: vetor em dBFS aproximado.
- O espectro e deslocado para centro DC visual: bins negativos ficam a esquerda e positivos a direita.

Formula pratica:

- magnitude normalizada por `size`;
- piso minimo `1.0e-9`;
- `20 * log10(magnitude)`.

## Notch Espectral No Centro

No loop DSP interno do `MonitorEngine`, depois da FFT, o codigo calcula o noise floor por mediana e substitui alguns bins centrais pelo noise floor.

Objetivo:

- reduzir falso sinal no centro causado por DC spike de alguns SDRs;
- afetar apenas FFT, waterfall e detector;
- nao alterar IQ usado na demodulacao.

Motivo: um DC block agressivo no IQ ja foi testado e piorou a deteccao.

## Detector De Sinais

Arquivo: `src/dsp/SignalDetector.cpp`.

O detector tem duas camadas:

- deteccao bruta por frame de FFT;
- tracking temporal para promover apenas sinais persistentes para a UI, autosintonia e demoduladores.

A deteccao bruta ainda pode ver spikes rapidos de ruido, bordas de filtro, perdas de amostras, imagens do SDR ou pequenos picos acima do threshold. Esses eventos agora precisam casar com a mesma regiao de frequencia por alguns frames antes de aparecerem como sinal estavel.

Etapas:

1. Copia o espectro.
2. Calcula mediana como noise floor.
3. Define gate: `noiseFloor + thresholdDb`.
4. Procura sequencias de bins acima do gate.
5. Agrupa bins vizinhos em um sinal.
6. Calcula:
   - bin inicial;
   - bin final;
   - potencia de pico em dB;
   - SNR como pico menos noise floor;
   - frequencia por media ponderada dos bins;
   - largura estimada em Hz.
7. Ordena sinais por SNR decrescente.

Consequencias da deteccao bruta:

- qualquer grupo de bins acima de `noiseFloor + thresholdDb` vira um sinal naquele frame;
- nao ha largura minima ou maxima no detector base;
- nao ha validacao por energia de audio;
- o noise floor por mediana funciona bem para rejeitar fundo amplo, mas nao rejeita impulsos estreitos;
- em sample rates altos, um unico bin representa muitos Hz, entao ruido impulsivo pode parecer um canal largo;
- se o SDR reportar `samples lost`, artefatos podem cruzar o gate e virar falsos sinais.

### Tracking De Sinais Estaveis

Arquivo: `src/dsp/SignalDetector.cpp`, metodo `updateStable()`.

O tracking mantem uma lista de trilhas por frequencia:

- cada deteccao bruta tenta casar com uma trilha existente;
- a janela de casamento e `max(12000 Hz, bandwidth * 2)`;
- frequencia, largura, SNR e potencia sao suavizados por media exponencial;
- uma trilha precisa de `3` hits para virar sinal estavel;
- uma trilha pode falhar por ate `2` frames e continuar visivel;
- trilhas com mais de `10` frames sem casamento sao removidas;
- mudanca de frequencia central ou sample rate limpa as trilhas.

A lista de sinais na UI, a selecao de autosintonia e a criacao/estado dos demoduladores usam os sinais estaveis, nao as deteccoes brutas.

A criacao de demoduladores ainda e mais restritiva:

- sinal precisa estar acima do squelch global;
- sinal precisa atender o threshold de deteccao;
- sinal precisa estar fora da deadzone de outro demodulador.

Melhorias futuras adicionais para reduzir falsos sinais:

- exigir largura minima/maxima por modo;
- aplicar media temporal ou peak hold com decaimento controlado;
- calcular ocupacao por canal em vez de apenas pico de FFT;
- separar a lista em `raw detections` e `stable signals`;
- rejeitar picos de 1 bin quando o modo esperado e NFM/WFM.

## Autosintonia

Arquivo: `src/dsp/SignalDetector.cpp`, metodo `selectStable()`.

Comportamento:

- Seleciona o melhor sinal por SNR.
- Se ja existe lock recente, tenta manter o sinal perto da frequencia travada.
- Suaviza a frequencia para evitar pulos bruscos.
- Limita passo por frame a `800 Hz`.
- Mantem lock por `20` frames.

O valor final alimenta `tunedHz_`. No fluxo multi-demod atual, esse estado nao e usado para mover o canal em listen nem para retunar a frequencia central do SDR; portanto, o controle `Auto Tune` ainda nao tem efeito pratico sobre a demodulacao. A sintonia efetiva dos canais vem de `DemodConfig::frequencyHz`, atualizada pelo detector ou manualmente pela tabela/clique no espectro.

## Filtro E Canalizacao Por Demodulador

Arquivo: `src/dsp/ChannelFilter.cpp`.

Cada demodulador possui um `ChannelFilter` com estado persistente:

1. mistura o canal desejado para baseband com oscilador complexo;
2. reduz a taxa por estagios de fator 2 com FIR Blackman;
3. para NFM/AM, mantem taxa intermediaria de pelo menos `96 kHz`;
4. para WFM, mantem taxa intermediaria de pelo menos `480 kHz`;
5. aplica FIR final de `129` taps com cutoff em metade do bandwidth configurado.

O FIR seletivo roda depois da reducao de taxa, evitando aplicar um filtro grande diretamente em 2-10 MS/s. A simetria dos taps reduz o numero de multiplicacoes.

Para NFM de `12.5 kHz`, um canal separado por `25 kHz` fica na banda de rejeicao do filtro final. Cada demodulador recebe seu proprio IQ filtrado antes do discriminador FM.

## Demodulacao NFM/WFM

Arquivo: `src/dsp/DemodFM.cpp`.

O mesmo demodulador atende NFM e WFM:

1. Recebe IQ baseband filtrado pelo `ChannelFilter`.
2. Limitador por normalizacao de magnitude.
3. Discriminador FM por `atan2(limited * conj(prev))`.
4. Low-pass de audio.
5. Deemphasis simples.
6. Resampling para `24000 Hz`.

Parametros:

- NFM default: canal `12500 Hz`, desvio `5000 Hz`.
- WFM default: canal `180000 Hz`, desvio `75000 Hz`.
- Bandwidth AM/NFM/WFM e ajustavel na UI em kHz.

## Demodulacao AM

Arquivo: `src/dsp/DemodAM.cpp`.

Etapas:

1. Recebe IQ baseband filtrado pelo `ChannelFilter`.
2. Magnitude do IQ.
3. Remocao DC com constante de tempo independente do sample rate do SDR.
4. Low-pass simples.
5. Resampling com fase persistente para `24000 Hz`, igual ao PortAudio e ao gravador WAV.

## Squelch

Arquivo: `src/dsp/Squelch.cpp`.

O squelch usa a potencia de pico em dBFS do sinal estavel associado ao canal. O argumento de energia de audio existe em `Squelch::update()`, mas nao participa da decisao atual; o SNR e usado para criacao/status dos canais e metadata de gravacao.

No modo multi-demod:

- cada demodulador tem seu proprio `dsp::Squelch`;
- o threshold inicial do canal vem do squelch global no momento em que o canal e criado;
- a tabela permite editar squelch por demodulador;
- canal fechado nao deve gerar audio nem gravacao;
- canal aberto pode gravar mesmo sem estar selecionado para listen.

Parametros atuais usados no DSP:

- attack: `2` frames;
- release: `8` frames;
- hang time: `80` frames.

## Multi-Demod AM/NFM/WFM

O app usa multiplos demoduladores por canal detectado. O modo global manda no tipo de demodulacao de todos os canais:

- modo `AM`: todos os canais usam `DemodAM`;
- modo `NFM`: todos os canais usam `DemodFM` estreito;
- modo `WFM`: todos os canais usam `DemodFM` largo;
- modo `Auto`: canais com largura estimada acima de `120 kHz` usam WFM; os demais usam NFM.

Criacao de demodulador:

- sinal precisa estar acima do squelch global;
- sinal precisa atender o threshold de deteccao;
- deve estar fora da deadzone de outro demodulador.

Constantes:

- maximo de demoduladores: `8`;
- deadzone entre demoduladores: `10000 Hz`;
- remocao apos `50` frames sem sinal.

Execucao:

- cada canal tem um `RuntimeDemod` persistente com estado proprio de AM, FM, squelch e gravador;
- cada `RuntimeDemod` mantem uma worker thread para demodulacao;
- a thread DSP envia jobs em paralelo para os canais com squelch aberto que precisam tocar ou gravar;
- o bloco IQ do frame e compartilhado por `shared_ptr`, evitando copiar o mesmo IQ para cada canal;
- a thread DSP coleta os audios demodulados e continua dona do monitoramento, gravacao e status da UI.

O listen e manual. Um novo demodulador nao deve roubar a selecao se ja existe um selecionado.

Sintonia manual:

- clique no FFT/waterfall desliga autosintonia;
- se ja existe um demodulador selecionado, ele e movido para a frequencia clicada;
- se nao existe selecionado, um demodulador manual e criado e selecionado;
- demoduladores manuais nao sao removidos automaticamente por falta de deteccao.

## Teste De Canais Adjacentes

Arquivo: `tests/dsp_channel_isolation.cpp`.

O teste gera dois sinais FM separados por `25 kHz`, com tons de audio diferentes e um transmissor quatro vezes mais forte. Ele exige:

- duas deteccoes estaveis e distintas na FFT/tracking;
- rejeicao RF do canal adjacente de pelo menos `35 dB`;
- isolamento entre os tons demodulados de pelo menos `20 dB` em cada receptor.

Executar com:

```bash
ctest --test-dir build --output-on-failure
```

Esse teste valida o DSP digital. Validacao final com Talkabouts reais ainda deve considerar saturacao do front-end, ganho do SDR, imagens e perdas de amostras.
