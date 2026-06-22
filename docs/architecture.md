# Arquitetura

O SDR RF Monitor e um aplicativo desktop Qt6 em C++17. A arquitetura separa captura, DSP e UI para evitar travamentos da interface.

## Fluxo De Dados

1. `DeviceSource` abre o SDR via SoapySDR.
2. A thread SDR chama `readStream()` e recebe amostras `SOAPY_SDR_CF32`.
3. As amostras IQ entram em `common::RingBuffer<std::complex<float>>`.
4. A thread DSP consome blocos IQ do ring buffer.
5. O DSP calcula FFT, deteccao, selecao de autosintonia, demodulacao, squelch e gravacao.
6. Dados leves de UI sao copiados para `latestSpectrum_`, `latestSignals_` e `latestDemodStatuses_`.
7. A thread Qt principal atualiza a tela por timer e gera as linhas do waterfall a partir do espectro recebido.

## Threads

### Thread UI

Responsavel por:

- Criar e atualizar widgets Qt.
- Receber eventos de controles.
- Aplicar configuracao ao SDR por `applyLiveConfig()`.
- Renderizar FFT/waterfall.
- Atualizar lista de sinais e tabela de demoduladores.

A UI nao deve fazer leitura SDR, FFT, demodulacao ou escrita de arquivo.

### Thread SDR

Implementada em `sdr::DeviceSource::captureLoop()`.

- Buffer local de leitura: `8192` amostras complexas.
- Chamada principal: `device_->readStream(...)`.
- Saida: `iqBuffer_.push(...)`.
- Erros negativos do SoapySDR sao logados em `lastError_`.

### Thread DSP

Implementada em `MainWindow::dspLoop()`.

Responsavel por:

- Ler IQ do ring buffer.
- Reconfigurar FFT quando `fftSize_` muda.
- Calcular FFT.
- Aplicar notch espectral no centro apenas para visualizacao/deteccao.
- Detectar sinais.
- Sincronizar configuracoes de demoduladores com sinais detectados.
- Atualizar o estado interno de autosintonia (`tunedHz_`); atualmente esse valor nao move um demodulador nem retune o SDR.
- Demodular AM/NFM/WFM.
- Aplicar squelch.
- Enviar audio para PortAudio.
- Iniciar/parar gravacoes.

Para sample rates altos, o loop DSP nao usa mais o tamanho da FFT como tamanho unico do bloco. Ele calcula um bloco alvo proporcional ao sample rate:

- minimo de `4096` amostras;
- maximo de `32768` amostras;
- aproximadamente `sampleRate / 400`.

Isso reduz a quantidade de acordadas por segundo em 6-10 MS/s.

### Threads De Gravacao

Cada `audio::WavRecorder` tem uma worker thread propria enquanto esta gravando. Isso evita que escrita de disco bloqueie o DSP.

## Buffers E Mutexes

- `iqBuffer_`: ring buffer thread-safe entre SDR e DSP, capacidade atual `8 * 1024 * 1024` amostras complexas.
- `uiMutex_`: protege dados lidos pela UI e escritos pelo DSP.
- `demodConfigMutex_`: protege configuracoes dos demoduladores multicanal.
- `configMutex_`: protege informacoes auxiliares como label do device atual.
- `AudioOutput` tem fila propria protegida por mutex.
- `WavRecorder` tem fila propria protegida por mutex e condition variable.

## Estado Atomico

Parametros editaveis em tempo real ficam em atomics para leitura barata no DSP:

- `centerHz_`
- `sampleRate_`
- `tunedHz_`
- `detectorThresholdDb_`
- `squelchLevelDb_`
- `amBandwidthHz_`
- `nfmBandwidthHz_`
- `wfmBandwidthHz_`
- `fftSize_`
- `mode_`
- `autoTune_`
- `recActive_`
- `recordingEnabled_`
- `selectedDemodId_`

## Contratos Importantes

- `DeviceSource::updateConfig()` deve aplicar frequencia, sample rate, bandwidth e ganho em tempo real.
- Depois de mudar configuracao RF, o ring buffer e limpo para evitar audio/FFT misturados.
- O detector e a UI trabalham com frequencias absolutas em Hz.
- A tabela de demoduladores edita frequencia em MHz, mas o estado interno usa Hz.
- A gravacao por demodulador deve continuar mesmo se o canal nao estiver selecionado para ouvir.
