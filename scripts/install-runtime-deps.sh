#!/bin/bash
set -e

echo "=== SDR RF Monitor: dependencias de runtime ==="

if [ "$(id -u)" -ne 0 ]; then
  echo "Erro: execute este script via sudo."
  echo "Exemplo: sudo ./scripts/install-runtime-deps.sh"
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

echo "Atualizando indices do apt..."
apt update

# Ubuntu 24.04 e Debian testing usam o sufixo t64; releases anteriores nao.
if apt-cache show libqt6widgets6t64 >/dev/null 2>&1; then
  QT_WIDGETS_PACKAGE=libqt6widgets6t64
else
  QT_WIDGETS_PACKAGE=libqt6widgets6
fi

PACKAGES=(
  "${QT_WIDGETS_PACKAGE}"
  qt6-qpa-plugins
  libsoapysdr0.8
  libfftw3-single3
  libportaudio2
  soapysdr-tools
  soapysdr-module-rtlsdr
  soapysdr-module-hackrf
  soapysdr-module-mirisdr
)

echo "Instalando bibliotecas e drivers de runtime..."
DEBIAN_FRONTEND=noninteractive apt install -y --no-install-recommends "${PACKAGES[@]}"

echo "=== SoapySDRUtil --info ==="
SoapySDRUtil --info || true

echo "=== SoapySDRUtil --find ==="
SoapySDRUtil --find || echo "Nenhum radio encontrado ou SoapySDRUtil retornou erro."

echo "Dependencias de runtime instaladas/verificadas com sucesso."
