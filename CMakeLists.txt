cmake_minimum_required(VERSION 3.22)

project(sdr-rf-monitor LANGUAGES CXX)

include(CTest)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PkgConfig REQUIRED)

pkg_check_modules(SOAPYSDR REQUIRED SoapySDR)
pkg_check_modules(FFTW3 REQUIRED fftw3f)
pkg_check_modules(PORTAUDIO REQUIRED portaudio-2.0)

add_library(sdr-monitor-core
  src/core/MonitorEngine.cpp
  src/sdr/DeviceSource.cpp
  src/dsp/FFTProcessor.cpp
  src/dsp/SignalDetector.cpp
  src/dsp/ChannelFilter.cpp
  src/dsp/DemodAM.cpp
  src/dsp/DemodFM.cpp
  src/dsp/Squelch.cpp
  src/audio/AudioOutput.cpp
  src/audio/WavRecorder.cpp
)

target_include_directories(sdr-monitor-core PUBLIC
  src
)

target_include_directories(sdr-monitor-core PUBLIC
  ${SOAPYSDR_INCLUDE_DIRS}
)

target_include_directories(sdr-monitor-core PRIVATE
  ${FFTW3_INCLUDE_DIRS}
  ${PORTAUDIO_INCLUDE_DIRS}
)

target_link_directories(sdr-monitor-core PRIVATE
  ${SOAPYSDR_LIBRARY_DIRS}
  ${FFTW3_LIBRARY_DIRS}
  ${PORTAUDIO_LIBRARY_DIRS}
)

target_link_libraries(sdr-monitor-core PUBLIC
  ${SOAPYSDR_LIBRARIES}
  ${FFTW3_LIBRARIES}
  ${PORTAUDIO_LIBRARIES}
)

target_compile_options(sdr-monitor-core PRIVATE
  ${SOAPYSDR_CFLAGS_OTHER}
  ${FFTW3_CFLAGS_OTHER}
  ${PORTAUDIO_CFLAGS_OTHER}
)

option(SDR_BUILD_GUI "Build the Qt Widgets application" ON)

if(SDR_BUILD_GUI)
  find_package(Qt6 REQUIRED COMPONENTS Widgets)

  add_executable(sdr-app
    src/main.cpp
    src/ui/MainWindow.cpp
  )

  set_target_properties(sdr-app PROPERTIES AUTOMOC ON)

  target_include_directories(sdr-app PRIVATE
    src
  )

  target_link_libraries(sdr-app PRIVATE
    sdr-monitor-core
    Qt6::Widgets
  )
endif()

if(BUILD_TESTING)
  add_executable(dsp-channel-isolation-test
    tests/dsp_channel_isolation.cpp
  )
  target_link_libraries(dsp-channel-isolation-test PRIVATE sdr-monitor-core)
  add_test(NAME dsp-channel-isolation COMMAND dsp-channel-isolation-test)
endif()
