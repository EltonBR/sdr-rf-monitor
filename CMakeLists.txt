cmake_minimum_required(VERSION 3.22)

project(sdr-rf-monitor LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)

find_package(Qt6 REQUIRED COMPONENTS Widgets)
find_package(PkgConfig REQUIRED)

pkg_check_modules(SOAPYSDR REQUIRED SoapySDR)
pkg_check_modules(FFTW3 REQUIRED fftw3f)
pkg_check_modules(PORTAUDIO REQUIRED portaudio-2.0)

add_executable(sdr-app
  src/main.cpp
  src/sdr/DeviceSource.cpp
  src/dsp/FFTProcessor.cpp
  src/dsp/SignalDetector.cpp
  src/dsp/DemodAM.cpp
  src/dsp/DemodFM.cpp
  src/dsp/Squelch.cpp
  src/audio/AudioOutput.cpp
  src/audio/WavRecorder.cpp
  src/ui/MainWindow.cpp
)

target_include_directories(sdr-app PRIVATE
  src
  ${SOAPYSDR_INCLUDE_DIRS}
  ${FFTW3_INCLUDE_DIRS}
  ${PORTAUDIO_INCLUDE_DIRS}
)

target_link_directories(sdr-app PRIVATE
  ${SOAPYSDR_LIBRARY_DIRS}
  ${FFTW3_LIBRARY_DIRS}
  ${PORTAUDIO_LIBRARY_DIRS}
)

target_link_libraries(sdr-app PRIVATE
  Qt6::Widgets
  ${SOAPYSDR_LIBRARIES}
  ${FFTW3_LIBRARIES}
  ${PORTAUDIO_LIBRARIES}
)

target_compile_options(sdr-app PRIVATE
  ${SOAPYSDR_CFLAGS_OTHER}
  ${FFTW3_CFLAGS_OTHER}
  ${PORTAUDIO_CFLAGS_OTHER}
)
