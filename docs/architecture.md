# Arquitetura

O SDR RF Monitor e um aplicativo C++17 com um core independente de Qt e uma interface desktop Qt6.

## Camadas

- `core::MonitorEngine`: API de aplicacao reutilizavel. Possui captura SDR, DSP, demoduladores, audio, gravacao e estado concorrente.
- `sdr`, `dsp` e `audio`: componentes especializados usados pelo core.
- `ui::MainWindow`: adaptador Qt Widgets. Cria widgets, persiste preferencias com `QSettings` e traduz eventos para chamadas do `MonitorEngine`.

O target `sdr-monitor-core` nao depende de Qt. Uma futura CLI deve ligar esse target e usar `MonitorEngine`, sem reutilizar `MainWindow`.

## Fluxo De Dados

1. `DeviceSource` abre o SDR via SoapySDR.
2. A thread SDR chama `readStream()` e recebe amostras `SOAPY_SDR_CF32`.
3. As amostras IQ entram em `common::RingBuffer<std::complex<float>>`.
4. A thread DSP consome blocos IQ do ring buffer.
5. O DSP calcula FFT, deteccao, selecao de autosintonia, demodulacao, squelch e gravacao.
6. O core publica um `MonitorSnapshot` thread-safe com espectro, sinais, status, frequencias e estado de gravacao.
7. A thread Qt principal consulta esse snapshot por timer e gera as linhas do waterfall.

## Threads

### Thread UI

Responsavel por:

- Criar e atualizar widgets Qt.
- Receber eventos de controles.
- Enviar configuracoes e comandos ao `MonitorEngine`.
- Renderizar FFT/waterfall.
- Atualizar lista de sinais e tabela de demoduladores.
- Persistir preferencias da GUI com `QSettings`.

A UI nao deve fazer leitura SDR, FFT, demodulacao ou escrita de arquivo.

### Thread SDR

Implementada em `sdr::DeviceSource::captureLoop()`.

- Buffer local de leitura: `8192` amostras complexas.
- Chamada principal: `device_->readStream(...)`.
- Saida: `iqBuffer_.push(...)`.
- Erros negativos do SoapySDR sao logados em `lastError_`.

### Thread DSP

Implementada internamente em `core::MonitorEngine`.

Responsavel por:

- Ler IQ do ring buffer.
- Reconfigurar FFT quando `fftSize_` muda.
- Calcular FFT.
- Aplicar notch espectral no centro apenas para visualizacao/deteccao.
- Detectar sinais.
- Sincronizar configuracoes de demoduladores com sinais detectados.
- Atualizar o estado interno de autosintonia (`tunedHz_`); atualmente esse valor nao move um demodulador nem retune o SDR.
- Disparar jobs de demodulacao AM/NFM/WFM para os workers dos demoduladores ativos.
- Aplicar squelch.
- Enviar audio para PortAudio.
- Iniciar/parar gravacoes.

Para sample rates altos, o loop DSP nao usa mais o tamanho da FFT como tamanho unico do bloco. Ele calcula um bloco alvo proporcional ao sample rate:

- minimo de `4096` amostras;
- maximo de `32768` amostras;
- aproximadamente `sampleRate / 400`.

Isso reduz a quantidade de acordadas por segundo em 6-10 MS/s.

### Threads De Demodulacao

Cada `RuntimeDemod` mantem uma worker thread persistente enquanto o canal existe.

- A thread DSP continua sendo a dona da deteccao, squelch, status, audio de monitoramento e gravacao.
- Quando um canal esta com squelch aberto e precisa de audio, a thread DSP envia um job para o worker do demodulador.
- O job carrega um `shared_ptr` para o bloco IQ atual, evitando copias completas por canal.
- Cada worker mistura seu canal para baseband, reduz a taxa em estagios e aplica FIR seletivo antes da demodulacao.
- A thread DSP dispara todos os jobs do frame e depois coleta os resultados, permitindo que canais AM/NFM/WFM rodem em paralelo em varios nucleos.
- Se o canal nao precisa tocar nem gravar, ele nao recebe job de demodulacao naquele frame.

### Threads De Gravacao

Cada `audio::WavRecorder` tem uma worker thread propria enquanto esta gravando. Isso evita que escrita de disco bloqueie o DSP.

## Buffers E Mutexes

- O `MonitorEngine` possui o ring buffer thread-safe entre SDR e DSP, com capacidade de `8 * 1024 * 1024` amostras complexas.
- Um mutex protege configuracoes dos demoduladores.
- Um mutex protege o snapshot publicado para GUI ou CLI.
- Um mutex protege informacoes auxiliares como o label do device atual.
- `AudioOutput` tem fila propria protegida por mutex.
- `WavRecorder` tem fila propria protegida por mutex e condition variable.

## Estado Atomico

Parametros editaveis em tempo real ficam em atomics privados do `MonitorEngine` para leitura barata no DSP:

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
- estado de gravacao habilitada e ativa
- `selectedDemodId_`

## Contratos Importantes

- `DeviceSource::updateConfig()` deve aplicar frequencia, sample rate, bandwidth e ganho em tempo real.
- Depois de mudar configuracao RF, o ring buffer e limpo para evitar audio/FFT misturados.
- O detector e a UI trabalham com frequencias absolutas em Hz.
- A tabela de demoduladores edita frequencia em MHz, mas o estado interno usa Hz.
- A gravacao por demodulador deve continuar mesmo se o canal nao estiver selecionado para ouvir.
- Nenhum tipo Qt deve entrar em `src/core`, `src/sdr`, `src/dsp` ou `src/audio`.
