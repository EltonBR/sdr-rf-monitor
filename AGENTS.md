# AGENTS.md

Este arquivo e o ponto de entrada para outra IA continuar o projeto SDR RF Monitor com contexto suficiente.

Leia estes documentos antes de alterar codigo:

- `README.md`: uso do projeto, status e comandos basicos.
- `docs/architecture.md`: arquitetura geral, threads, buffers e fluxo de dados.
- `docs/dsp.md`: detalhes de FFT, detector, demoduladores, squelch e autosintonia.
- `docs/ui-and-settings.md`: UI, presets RF, persistencia e comportamento dos controles.
- `docs/audio-recording.md`: audio em tempo real, gravacao WAV e metadata JSON.
- `docs/development.md`: build, scripts, dependencias e convencoes de implementacao.
- `docs/operations.md`: diagnostico em campo, MiriSDR, RTL-SDR, HackRF e problemas comuns.

## Regras Para Futuras Alteracoes

- Nao bloquear a UI. Captura, DSP e gravacao devem continuar fora da thread Qt principal.
- Nao fazer probe SoapySDR pesado ao trocar device na UI. MiriSDR ja travou nesse fluxo; por isso a UI usa presets locais.
- Controles de sample rate e bandwidth devem continuar como `QComboBox`, nao input livre.
- Ganho deve continuar como slider/spin com step coerente ao preset do SDR.
- Todos os numeros decimais na UI devem usar ponto, nao virgula.
- O squelch e a referencia principal para abrir audio e gravacao.
- Gravacao deve ser independente do canal em listen.
- Listen deve ser manual em todos os modos; novos demoduladores nao devem roubar automaticamente a selecao, exceto quando nao existe nenhum selecionado.
- Preserve a canalizacao NFM em estagios de `ChannelFilter`; nao mova o FIR final para a taxa completa do SDR e sempre rode o teste de canais adjacentes.
- Evite DC block direto no IQ sem cuidado. Uma tentativa agressiva inutilizou a deteccao. O estado atual usa notch espectral apenas na FFT/deteccao.
- Em sample rates altos, reduza carga primeiro: blocos DSP maiores, menos demodulacao desnecessaria, buffers maiores.

## Mapa Rapido Do Codigo

- `src/main.cpp`: inicializacao Qt, locale numerico C e janela principal.
- `src/core/MonitorEngine.hpp/.cpp`: API sem Qt, controle do SDR, thread DSP, demoduladores, audio, gravacao e snapshots.
- `src/ui/MainWindow.hpp/.cpp`: UI Qt, tabela de demoduladores, settings e widget FFT/waterfall.
- `src/sdr/DeviceSource.hpp/.cpp`: enumeracao SoapySDR, abertura/configuracao do device e thread de captura IQ.
- `src/common/RingBuffer.hpp`: buffer circular thread-safe usado entre captura SDR e DSP.
- `src/dsp/FFTProcessor.*`: FFTW3, janela Hann e saida em dBFS.
- `src/dsp/SignalDetector.*`: noise floor por mediana, deteccao de sinais e autosintonia suavizada.
- `src/dsp/ChannelFilter.*`: mixer, decimacao FIR em estagios e filtro seletivo por canal.
- `src/dsp/DemodFM.*`: NFM/WFM sobre canal IQ filtrado, limitador, discriminador e resampling para 24 kHz.
- `src/dsp/DemodAM.*`: AM sobre canal IQ filtrado, magnitude, remocao DC e resampling.
- `src/dsp/Squelch.*`: abertura/fechamento por threshold e hang time em frames.
- `src/audio/AudioOutput.*`: PortAudio stereo, recebe mono e duplica L/R.
- `src/audio/WavRecorder.*`: gravador WAV mono 16-bit com worker thread e JSON de metadata.
- `scripts/install-deps.sh`: instala dependencias Ubuntu/Debian.
- `scripts/build.sh`: configura e compila com CMake + Ninja.
- `scripts/run.sh`: executa `./build/sdr-app`.

## Verificacao Basica

Depois de alterar codigo:

```bash
./scripts/build.sh
```

Para testar hardware:

```bash
SoapySDRUtil --find
SoapySDRUtil --probe
./scripts/run.sh
```

Se o app estiver rodando e for necessario reiniciar, pare a instancia antiga primeiro para liberar o SDR.
