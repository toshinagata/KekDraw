set(CMAKE_SYSTEM_NAME "Windows")
set(CMAKE_SYSTEM_PROCESSOR "x86_64")
if(CMAKE_HOST_APPLE)
   find_program(BREW_BIN brew HINTS /opt/homebrew/bin /usr/local/bin /usr/local/homebrew/bin)
   execute_process(
      COMMAND "${BREW_BIN}" --prefix
      OUTPUT_VARIABLE HOMEBREW_PREFIX
      OUTPUT_STRIP_TRAILING_WHITESPACE
   )
   set(ROOT_PATH
      "${HOMEBREW_PREFIX}/opt/mingw-w64/toolchain-x86_64/x86_64-w64-mingw32")
else()
   set(ROOT_PATH "/usr/x86_64-w64-mingw32")
endif()
set(CMAKE_C_COMPILER "x86_64-w64-mingw32-gcc")
set(CMAKE_CXX_COMPILER "x86_64-w64-mingw32-g++")
set(CMAKE_RC_COMPILER "x86_64-w64-mingw32-windres")
set(CMAKE_FIND_ROOT_PATH "${ROOT_PATH}")
if(DEFINED CMAKE_PREFIX_PATH AND NOT "${CMAKE_PREFIX_PATH}" STREQUAL "")
   list(APPEND CMAKE_FIND_ROOT_PATH ${CMAKE_PREFIX_PATH})
endif()
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)
