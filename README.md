# SDR RF Monitor

Desktop SDR monitor for Linux using C++17, Qt6, SoapySDR, FFTW3 and PortAudio.

## Dependencies on Ubuntu/Debian

Run the project installer:

```bash
sudo ./scripts/install-deps.sh
```

Equivalent minimal command:

```bash
sudo apt install build-essential cmake pkg-config libsoapysdr-dev soapysdr-tools libfftw3-dev libasound2-dev qt6-base-dev
```

## Build

```bash
./scripts/build.sh
```

Manual build:

```bash
mkdir -p build && cd build && cmake .. && make -j$(nproc)
```

## Run

```bash
./scripts/run.sh
```

## SDR tests

```bash
SoapySDRUtil --find
SoapySDRUtil --probe
```

The app lists SoapySDR devices, captures IQ, displays FFT and waterfall, detects peaks, demodulates AM/NFM/WFM, applies squelch and records 48 kHz mono WAV files in `recordings/`.
