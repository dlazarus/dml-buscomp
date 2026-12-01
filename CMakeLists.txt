cmake_minimum_required(VERSION 3.16)
project(sslbuscompclap CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# --- Plugin CLAP (a partir de la fase 3: src/plugin.cpp + src/gui.cpp) ---
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/src/plugin.cpp)
  add_library(ssl-bus-comp SHARED
    src/plugin.cpp
    src/gui.cpp
  )
  target_include_directories(ssl-bus-comp PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/clap/include
  )
  set_target_properties(ssl-bus-comp PROPERTIES
    PREFIX ""
    SUFFIX ".clap"
    OUTPUT_NAME "dmdbuscomp"   # 2-dic: renombrado Apolo->DML (build/dmdbuscomp.clap)
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
  )
  target_compile_options(ssl-bus-comp PRIVATE -O2 -fPIC)
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(X11 REQUIRED x11)
  pkg_check_modules(CAIRO REQUIRED cairo)
  target_include_directories(ssl-bus-comp PRIVATE ${X11_INCLUDE_DIRS} ${CAIRO_INCLUDE_DIRS})
  target_link_libraries(ssl-bus-comp PRIVATE ${X11_LIBRARIES} ${CAIRO_LIBRARIES} m pthread dl)

  add_executable(clap_host_test test/host.cpp)
  target_include_directories(clap_host_test PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/third_party/clap/include
  )
  target_compile_features(clap_host_test PRIVATE cxx_std_17)
  target_link_libraries(clap_host_test PRIVATE dl m pthread)

  add_custom_target(install-clap
    COMMAND ${CMAKE_COMMAND} -E make_directory $ENV{HOME}/.clap
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:ssl-bus-comp> $ENV{HOME}/.clap/dmdbuscomp.clap
    DEPENDS ssl-bus-comp
  )
endif()

# --- Probes DSP (header-only, fase 2) ---
foreach(probe probe_curve probe_ar probe_thd probe_hpf probe_meter probe_dataset)
  if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/test/${probe}.cpp)
    add_executable(${probe} test/${probe}.cpp)
    target_include_directories(${probe} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_features(${probe} PRIVATE cxx_std_17)
    target_compile_options(${probe} PRIVATE -O2)
    target_link_libraries(${probe} PRIVATE m)
  endif()
endforeach()
