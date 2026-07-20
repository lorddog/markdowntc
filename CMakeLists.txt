# MarkdownTC — Total Commander WLX plugin for rendering Markdown files.
#
# Copyright (c) 2026 LordDog
# Open source — feel free to use, modify, and distribute.
# Credits are appreciated but not required.

cmake_minimum_required(VERSION 3.25)
project(MarkdownTC VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8 AND NOT CMAKE_SIZEOF_VOID_P EQUAL 4)
  message(FATAL_ERROR "Nur x64 und x86 werden unterstützt.")
endif()

# ── md4c ─────────────────────────────────────────────────────────────────────
include(FetchContent)
FetchContent_Declare(
  md4c
  URL      "https://github.com/mity/md4c/archive/refs/tags/release-0.5.2.zip"
  DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(md4c)

# ── DLL ──────────────────────────────────────────────────────────────────────
add_library(MarkdownTC SHARED
  src/plugin.cpp
  src/MdView.cpp
  src/Parser.cpp
  src/RtfBuilder.cpp
  src/SyntaxHighlighter.cpp
)

target_include_directories(MarkdownTC PRIVATE
  include
  src
  "${md4c_SOURCE_DIR}/src"
)

target_link_libraries(MarkdownTC PRIVATE
  md4c          # aus FetchContent
  gdi32
  user32
  comctl32
  shlwapi
  shell32
)

target_compile_definitions(MarkdownTC PRIVATE
  WIN32_LEAN_AND_MEAN
  NOMINMAX
  UNICODE
  _UNICODE
)

target_compile_options(MarkdownTC PRIVATE /W4 /WX- /MP /utf-8)

if(CMAKE_SIZEOF_VOID_P EQUAL 8)
  set(WLX_SUFFIX ".wlx64")
else()
  set(WLX_SUFFIX ".wlx")
endif()

set_target_properties(MarkdownTC PROPERTIES
  OUTPUT_NAME "markdowntc"
  SUFFIX      "${WLX_SUFFIX}"
  PREFIX      ""
  RUNTIME_OUTPUT_DIRECTORY         "${CMAKE_SOURCE_DIR}/dist"
  RUNTIME_OUTPUT_DIRECTORY_RELEASE "${CMAKE_SOURCE_DIR}/dist"
  RUNTIME_OUTPUT_DIRECTORY_DEBUG   "${CMAKE_SOURCE_DIR}/dist"
)

install(TARGETS MarkdownTC DESTINATION .)
