# FalsoNDK: Android NDK (ANativeActivity / ALooper / AInput / ASensor ...) shim
# for Vita. Included from the top-level project with add_subdirectory().
# Headers are consumed as <falso_ndk/...> (top-level adds "lib" to the include
# path). Needs DATA_PATH etc. definitions from the parent scope.
add_library(FalsoNDK STATIC
  AConfiguration.cpp
  AFakeNative_Utils.cpp
  AInput.cpp
  ALooper.cpp
  ANativeActivity.cpp
  ANativeWindow.cpp
  ASensor.cpp
  PseudoEpoll.cpp
  fndk_io.cpp
  polling/pseudo_eventfd.cpp
  polling/pseudo_pipe.cpp
  utils/controls.cpp
  utils/sensors.cpp)

target_include_directories(FalsoNDK PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
# Headers use <falso_ndk/...> but some use bare "AInput.h" style includes
target_include_directories(FalsoNDK PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
