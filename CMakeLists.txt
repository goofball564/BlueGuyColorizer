cmake_minimum_required(VERSION 3.16)
project(BlueGuyColorizer C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Pure C modules: no Emscripten/Clay deps, build natively and for web.
add_library(colorize STATIC src/colorize.c src/picker.c)
target_include_directories(colorize PUBLIC src)
if(NOT MSVC)
  target_link_libraries(colorize PUBLIC m)
endif()

if(EMSCRIPTEN)
  # ---- Web: blueguy.js + blueguy.wasm + index.html ----
  add_library(spng STATIC third_party/libspng/spng.c)
  target_include_directories(spng PUBLIC third_party/libspng)
  target_compile_options(spng PRIVATE -sUSE_ZLIB=1)
  target_compile_definitions(spng PUBLIC SPNG_STATIC PRIVATE SPNG_DISABLE_OPT=1)

  add_executable(blueguy src/main.c src/ui.c src/png_io.c)
  set_target_properties(blueguy PROPERTIES SUFFIX ".js")
  target_include_directories(blueguy PRIVATE third_party/clay)
  target_link_libraries(blueguy PRIVATE colorize spng)

  set(GLUE ${CMAKE_SOURCE_DIR}/web/glue.js)
  target_link_options(blueguy PRIVATE
    -sUSE_ZLIB=1
    -sENVIRONMENT=web
    -sALLOW_MEMORY_GROWTH=1
    --js-library ${GLUE}
    --embed-file ${CMAKE_SOURCE_DIR}/assets@/assets)
  set_property(TARGET blueguy APPEND PROPERTY LINK_DEPENDS
    ${GLUE}
    ${CMAKE_SOURCE_DIR}/web/index.html
    ${CMAKE_SOURCE_DIR}/assets/BlueGuyGrayscale.png
    ${CMAKE_SOURCE_DIR}/assets/BlueGuyEyes.png)

  add_custom_command(TARGET blueguy POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
            ${CMAKE_SOURCE_DIR}/web/index.html $<TARGET_FILE_DIR:blueguy>/index.html)
else()
  # ---- Native: reference test ----
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(SPNG REQUIRED IMPORTED_TARGET spng)

  add_library(png_io STATIC src/png_io.c)
  target_include_directories(png_io PUBLIC src)
  target_link_libraries(png_io PUBLIC PkgConfig::SPNG)

  add_executable(test_colorize tests/test_colorize.c)
  target_compile_options(test_colorize PRIVATE -Wall -Wextra)
  target_compile_definitions(test_colorize PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  target_link_libraries(test_colorize PRIVATE colorize png_io)

  add_executable(test_picker tests/test_picker.c)
  target_compile_options(test_picker PRIVATE -Wall -Wextra)
  target_link_libraries(test_picker PRIVATE colorize)

  enable_testing()
  add_test(NAME reference COMMAND test_colorize)
  add_test(NAME picker COMMAND test_picker)
endif()
