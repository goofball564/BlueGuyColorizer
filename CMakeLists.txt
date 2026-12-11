cmake_minimum_required(VERSION 3.16)
project(BlueGuyColorizer C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Pure C coloring module: no Emscripten deps, builds natively and for web.
add_library(colorize STATIC src/colorize.c)
target_include_directories(colorize PUBLIC src)
if(NOT MSVC)
  target_link_libraries(colorize PUBLIC m)
endif()

# Vendored libspng (v0.7.4), used by both the web and native builds.
add_library(spng STATIC third_party/libspng/spng.c)
target_include_directories(spng PUBLIC third_party/libspng)
target_compile_definitions(spng PUBLIC SPNG_STATIC PRIVATE SPNG_DISABLE_OPT=1)
if(EMSCRIPTEN)
  target_compile_options(spng PRIVATE -sUSE_ZLIB=1)
else()
  find_package(ZLIB REQUIRED)
  target_link_libraries(spng PUBLIC ZLIB::ZLIB)
endif()

if(EMSCRIPTEN)
  # ---- Web: blueguy.js + blueguy.wasm + index.html ----
  add_executable(blueguy src/main.c src/png_io.c)
  set_target_properties(blueguy PROPERTIES SUFFIX ".js")
  target_link_libraries(blueguy PRIVATE colorize spng)

  target_link_options(blueguy PRIVATE
    -sUSE_ZLIB=1
    -sENVIRONMENT=web
    -sALLOW_MEMORY_GROWTH=1
    -sMODULARIZE=1
    -sEXPORT_NAME=BlueGuy
    -sEXPORTED_RUNTIME_METHODS=HEAPU8
    --no-entry
    --embed-file ${CMAKE_SOURCE_DIR}/assets@/assets)

  set(WEB_FILES
    ${CMAKE_SOURCE_DIR}/web/index.html
    ${CMAKE_SOURCE_DIR}/web/style.css
    ${CMAKE_SOURCE_DIR}/web/app.js)
  set_property(TARGET blueguy APPEND PROPERTY LINK_DEPENDS
    ${CMAKE_SOURCE_DIR}/assets/BlueGuyGrayscale.png
    ${CMAKE_SOURCE_DIR}/assets/BlueGuyEyes.png)

  # Static files are copied on every build (cheap; catches edits to them).
  add_custom_target(web_files ALL
    COMMAND ${CMAKE_COMMAND} -E copy_if_different ${WEB_FILES} ${CMAKE_BINARY_DIR}
    DEPENDS ${WEB_FILES}
    COMMENT "Copying web files")
else()
  # ---- Native: reference test ----
  add_library(png_io STATIC src/png_io.c)
  target_include_directories(png_io PUBLIC src)
  target_link_libraries(png_io PUBLIC spng)

  add_executable(test_colorize tests/test_colorize.c)
  target_compile_options(test_colorize PRIVATE -Wall -Wextra)
  target_compile_definitions(test_colorize PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  target_link_libraries(test_colorize PRIVATE colorize png_io)

  enable_testing()
  add_test(NAME reference COMMAND test_colorize)

  # Hex parsing / HSV logic lives in web/app.js; tested with plain node.
  find_program(NODE node)
  if(NODE)
    add_test(NAME picker COMMAND ${NODE} ${CMAKE_SOURCE_DIR}/tests/test_picker.mjs)
  else()
    message(STATUS "node not found: skipping picker test")
  endif()
endif()
