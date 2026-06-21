#!/bin/bash
set -e

echo "=== SDR RF Monitor: instalador de dependencias ==="

if [ "$(id -u)" -ne 0 ]; then
  echo "Erro: execute este script via sudo."
  echo "Exemplo: sudo ./scripts/install-deps.sh"
  exit 1
fi

if [ ! -r /etc/os-release ]; then
  echo "Erro: nao foi possivel detectar a distribuicao Linux."
  exit 1
fi

. /etc/os-release

case "${ID}" in
  ubuntu|debian)
    echo "Distribuicao detectada: ${PRETTY_NAME}"
    ;;
  *)
    if echo "${ID_LIKE:-}" | grep -Eq '(^| )(debian|ubuntu)( |$)'; then
      echo "Distribuicao compativel detectada: ${PRETTY_NAME}"
    else
      echo "Erro: este instalador suporta Ubuntu ou Debian."
      exit 1
    fi
    ;;
esac

PACKAGES=(
  build-essential
  cmake
  ninja-build
  pkg-config
  git
  qt6-base-dev
  qt6-base-dev-tools
  qt6-tools-dev
  qt6-tools-dev-tools
  libsoapysdr-dev
  soapysdr-tools
  libfftw3-dev
  libasound2-dev
  portaudio19-dev
  libusb-1.0-0-dev
  hackrf
  libhackrf-dev
  rtl-sdr
  librtlsdr-dev
  g++
  gcc
  make
  gdb
  valgrind
  clang
  clangd
)

echo "Atualizando indices do apt..."
apt update

echo "Instalando dependencias do projeto..."
DEBIAN_FRONTEND=noninteractive apt install -y "${PACKAGES[@]}"

echo "Verificando ferramentas instaladas..."
cmake --version | head -n 1
ninja --version
g++ --version | head -n 1

echo "=== SoapySDRUtil --info ==="
SoapySDRUtil --info || true

echo "=== SoapySDRUtil --find ==="
SoapySDRUtil --find || true

echo "=== SDR DEVICES DETECTADOS ==="
SoapySDRUtil --find || echo "Nenhum radio encontrado ou SoapySDRUtil retornou erro."

echo "Dependencias instaladas/verificadas com sucesso."
