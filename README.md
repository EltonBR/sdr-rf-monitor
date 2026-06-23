# SDR RF Monitor

Aplicativo desktop SDR para Linux, em C++17, com Qt6, SoapySDR, FFTW3 e PortAudio.

O objetivo atual do projeto e monitorar SDRs via SoapySDR, mostrar FFT/waterfall, detectar sinais dentro do bandwidth recebido, demodular AM/NFM/WFM, aplicar squelch, tocar audio em tempo real e gravar WAV automaticamente por canal quando o squelch abre.

## Status

Funcionalidades implementadas:

- Janela Qt6 com controles de device, frequencia central, sample rate, bandwidth, ganho, FFT size, modo, Auto Tune, threshold, squelch e bandwidth dos demoduladores.
- Listagem de devices via SoapySDR.
- Presets rigidos para RTL-SDR, HackRF One, devices identificados como MiriSDR/Mirics e modo custom.
- Captura IQ em thread separada para ring buffer thread-safe.
- DSP em thread separada para FFT, detector, autosintonia, demodulacao, squelch, audio e gravacao.
- Core operacional independente de Qt no target `sdr-monitor-core`, reutilizavel por uma futura CLI.
- UI nao bloqueante com timer de atualizacao.
- FFT em dBFS com eixo de frequencia e potencia.
- Waterfall clicavel para sintonia manual.
- Detector por mediana de noise floor, picos acima de threshold e agrupamento de bins.
- Ate oito demoduladores AM/NFM/WFM para sinais detectados, com deadzone entre canais; em `Auto`, o modo e escolhido pela largura estimada do sinal.
- Canalizacao independente por demodulador com mixer, decimacao em estagios e FIR seletivo para separar canais NFM adjacentes.
- Listen manual para escolher um canal para ouvir, independentemente do modo de demodulacao.
- Gravacao independente do listen, com um WAV/JSON por demodulador aberto.
- Persistencia de configuracoes via `QSettings`.
- Locale numerico forcado para ponto decimal.

Limitacoes conhecidas:

- O isolamento de canais adjacentes tem teste DSP sintetico, mas ainda depende de validacao com hardware real, front-end do SDR e transmissores proximos.
- Em sample rates altos, especialmente MiriSDR em 8 MS/s ou mais, a qualidade depende muito de USB, driver e CPU. Se aparecer `samples lost`, reduza sample rate/bandwidth.
- A FFT usa o primeiro trecho do bloco DSP atual; ela e adequada para visualizacao, nao para analise metrologica.
- O controle `Auto Tune` calcula e suaviza uma frequencia interna, mas o fluxo multi-demod atual ainda nao aplica esse valor a um demodulador nem retune a frequencia central do SDR.

## Hardware Alvo

- RTL-SDR
- HackRF One
- MiriSDR / Mirics; SDRplay e outros devices compativeis via SoapySDR podem funcionar pelo preset custom quando nao forem identificados como `miri`
- Outros SDRs compativeis com SoapySDR podem funcionar pelo preset custom

## Dependencias Ubuntu/Debian

Use o instalador do projeto:

```bash
sudo ./scripts/install-deps.sh
```

Comando minimo equivalente mencionado no requisito original:

```bash
sudo apt install build-essential cmake pkg-config libsoapysdr-dev soapysdr-tools libfftw3-dev libasound2-dev qt6-base-dev
```

O script completo instala tambem Ninja, Qt tools, PortAudio, libusb, HackRF, RTL-SDR, GDB, Valgrind, Clang e Clangd.

Para instalar apenas as bibliotecas de runtime e os modulos SoapySDR dos
hardwares suportados, sem compiladores ou headers:

```bash
sudo ./scripts/install-runtime-deps.sh
```

## Build

```bash
./scripts/build.sh
```

Build manual:

```bash
mkdir -p build && cd build && cmake .. -G Ninja -DCMAKE_BUILD_TYPE=Release && ninja
```

## Run

```bash
./scripts/run.sh
```

O executavel gerado e:

```bash
./build/sdr-app
```

## Testes SDR

Antes de abrir o aplicativo, valide se o SoapySDR enxerga o hardware:

```bash
SoapySDRUtil --find
SoapySDRUtil --probe
```

Para ver informacoes do ambiente SoapySDR:

```bash
SoapySDRUtil --info
```

## Operacao Recomendada

1. Abra o app com `./scripts/run.sh`.
2. Selecione o SDR.
3. Ajuste frequencia central, sample rate, bandwidth e ganho.
4. Clique em `Iniciar SDR`.
5. Use `NFM`, `AM`, `WFM` ou `Auto`.
6. Ajuste `Threshold` para controlar deteccao de picos.
7. Ajuste `Squelch` para controlar abertura de audio/gravacao.
8. Use a tabela de demoduladores para escolher qual canal ouvir.
9. Use `Iniciar gravacao` para habilitar gravacao automatica quando o squelch abrir.

As gravacoes sao salvas em `recordings/` como WAV mono, com JSON de metadata ao lado.

## Presets RF

Sample rates usados pela UI:

- RTL-SDR: `1.024`, `1.8`, `2.048`, `2.4`, `2.56`, `2.88`, `3.2` MS/s.
- HackRF One: `2.0`, `2.5`, `4.0`, `5.0`, `8.0`, `10.0`, `12.5`, `16.0`, `20.0` MS/s.
- MiriSDR: `2.048`, `2.4`, `3.2`, `4.0`, `6.0`, `8.0`, `10.0` MS/s.
- Custom: lista combinada de presets comuns entre `0.25` e `20.0` MS/s.

O controle de bandwidth usa a mesma lista de presets do sample rate para evitar valores arbitrarios que muitos drivers rejeitam.

## Documentacao Interna

Para manutencao e continuacao por outra IA ou desenvolvedor:

- [AGENTS.md](AGENTS.md): indice operacional e regras para agentes.
- [docs/architecture.md](docs/architecture.md): arquitetura de threads, buffers e fluxo de dados.
- [docs/dsp.md](docs/dsp.md): FFT, detector, autosintonia, demodulacao e squelch.
- [docs/ui-and-settings.md](docs/ui-and-settings.md): UI, controles, presets e persistencia.
- [docs/audio-recording.md](docs/audio-recording.md): saida de audio e gravacao WAV/JSON.
- [docs/development.md](docs/development.md): build, scripts, dependencias e pontos de manutencao.
- [docs/operations.md](docs/operations.md): notas praticas de operacao e diagnostico de SDR.
- [docs/static-build.md](docs/static-build.md): viabilidade e limitacoes de build estatico.
