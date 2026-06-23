# Desenvolvimento

## Stack

- C++17.
- CMake 3.22+.
- Ninja.
- Qt6 Widgets.
- SoapySDR.
- FFTW3 float.
- PortAudio.
- WAV simples implementado no projeto.

## Build

Script padrao:

```bash
./scripts/build.sh
```

Conteudo esperado:

```bash
#!/bin/bash
set -e

mkdir -p build
cd build

cmake .. -G Ninja -DCMAKE_BUILD_TYPE=Release
ninja
```

## Run

```bash
./scripts/run.sh
```

O script executa:

```bash
./build/sdr-app
```

## Dependencias

Instalar com:

```bash
sudo ./scripts/install-deps.sh
```

Para uma maquina que apenas executara um binario ja compilado:

```bash
sudo ./scripts/install-runtime-deps.sh
```

Esse instalador omite toolchain e headers, mas inclui Qt6 e seus plugins de
plataforma, SoapySDR, FFTW3, PortAudio, ferramentas de diagnostico e modulos
para RTL-SDR, HackRF e MiriSDR.

O script deve:

- usar `set -e`;
- exigir root/sudo;
- detectar Ubuntu ou Debian;
- executar `apt update`;
- instalar dependencias de build, Qt, SoapySDR, FFTW3, PortAudio/ALSA, USB, HackRF, RTL-SDR, GDB, Valgrind, Clang e Clangd;
- exibir `SoapySDRUtil --info`;
- exibir `SoapySDRUtil --find`;
- listar devices detectados apos instalacao.

## CMake

Targets:

- `sdr-monitor-core`: biblioteca sem Qt com SDR, DSP, audio, gravacao e orquestracao.
- `sdr-app`: executavel Qt Widgets que liga `sdr-monitor-core`.

Para compilar apenas o core, sem procurar Qt:

```bash
cmake -S . -B build-core -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDR_BUILD_GUI=OFF
cmake --build build-core
```

Pacotes:

- `Qt6::Widgets`.
- `SoapySDR` via pkg-config.
- `fftw3f` via pkg-config.
- `portaudio-2.0` via pkg-config.

O build atual e dinamico. Consulte [static-build.md](static-build.md) para a
verificacao das bibliotecas estaticas e alternativas de distribuicao.

## Convencoes

- Manter C++17.
- Preferir alteracoes pequenas e testaveis.
- Evitar bloquear a thread Qt.
- Nao introduzir dependencias grandes sem necessidade.
- Usar `std::atomic` para parametros simples lidos no DSP.
- Usar mutex para estruturas compostas compartilhadas.
- Evitar processamento pesado dentro do callback PortAudio.
- Evitar escrita em disco direta na thread DSP.
- Manter regras operacionais em `core::MonitorEngine`; a `MainWindow` deve conter apenas apresentacao, eventos de widgets e persistencia Qt.

## Pontos Sensíveis

### MiriSDR

Nao fazer probe automatico pesado ao selecionar device. Use presets locais.

### DC Spike

O centro do espectro pode ter spike falso. O estado atual usa notch espectral apenas na FFT/deteccao. Nao aplicar DC block agressivo no IQ sem teste real.

### Filtro NFM

O isolamento usa `ChannelFilter`: mixer, decimacao FIR em estagios e FIR final na taxa reduzida. Nao mova o FIR final para a taxa completa do SDR sem medir CPU e qualidade.

Ao alterar taps, cutoff, taxas intermediarias ou discriminador, execute:

```bash
ctest --test-dir build --output-on-failure
```

### Sample Rates Altos

Em 8 MS/s, o gargalo pode estar em:

- USB/driver;
- SoapySDR;
- CPU;
- wakeups excessivos do DSP;
- demodulacao de canais desnecessarios.

Ja foram aplicadas mitigacoes:

- ring buffer IQ maior;
- bloco DSP maior que FFT em sample rates altos;
- demodulacao AM/NFM/WFM so quando o canal esta com squelch aberto e precisa tocar ou gravar.

## Verificacao Antes De Entregar

Sempre rode:

```bash
./scripts/build.sh
```

Quando mexer em SDR, testar tambem:

```bash
SoapySDRUtil --find
SoapySDRUtil --probe
```

Quando mexer em UI, abrir:

```bash
./scripts/run.sh
```
