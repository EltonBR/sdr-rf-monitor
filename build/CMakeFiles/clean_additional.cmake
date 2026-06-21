# Additional clean files
cmake_minimum_required(VERSION 3.16)

if("${CONFIG}" STREQUAL "" OR "${CONFIG}" STREQUAL "")
  file(REMOVE_RECURSE
  "CMakeFiles/sdr-app_autogen.dir/AutogenUsed.txt"
  "CMakeFiles/sdr-app_autogen.dir/ParseCache.txt"
  "sdr-app_autogen"
  )
endif()
