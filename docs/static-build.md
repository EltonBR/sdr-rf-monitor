# Build Estatico

## Resultado Da Verificacao

Um build totalmente estatico nao e suportado pelo ambiente Ubuntu/Debian atual do
projeto.

O executavel `build/sdr-app` usa vinculacao dinamica com Qt6 Widgets, SoapySDR,
FFTW3 single-precision e PortAudio. No Ubuntu 24.04 verificado:

- FFTW3 fornece `libfftw3f.a`;
- PortAudio fornece `libportaudio.a`;
- os pacotes de desenvolvimento Qt6 nao fornecem `libQt6Widgets.a`;
- o pacote de desenvolvimento SoapySDR nao fornece `libSoapySDR.a`;
- os drivers RTL-SDR, HackRF e MiriSDR sao modulos SoapySDR carregados
  dinamicamente.

Portanto, adicionar apenas `-static` ao CMake nao funciona. Mesmo uma vinculacao
parcial de FFTW3 e PortAudio manteria as dependencias mais relevantes em runtime
e aumentaria a complexidade sem produzir um executavel portavel independente.

## Caminhos Possiveis

Para obter um artefato distribuivel, prefira empacotar o executavel e suas
bibliotecas com AppImage, Flatpak ou pacote Debian. Os modulos SoapySDR e as
regras de acesso USB do hardware ainda precisam ser incluidos ou instalados no
sistema alvo.

Um build realmente estatico exigiria compilar Qt6 e SoapySDR a partir do codigo
fonte com bibliotecas estaticas, resolver estaticamente todas as dependencias
transitivas de GUI, audio e USB e registrar os plugins Qt/SoapySDR no binario.
Esse fluxo nao e coberto pelos pacotes oficiais usados pelo projeto e deve ser
tratado como uma cadeia de distribuicao separada, nao como uma opcao simples do
build atual.
