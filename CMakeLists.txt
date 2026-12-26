cmake_minimum_required(VERSION 3.20)

project(word_search VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

option(WORD_SEARCH_WERROR "Treat compiler warnings as errors" OFF)
option(WORD_SEARCH_SANITIZE "Build with AddressSanitizer and UBSan" OFF)

function(enable_project_warnings target)
  if(CMAKE_CXX_COMPILER_ID MATCHES "AppleClang|Clang|GNU")
    target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic -Wshadow)
    if(WORD_SEARCH_WERROR)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()

if(WORD_SEARCH_SANITIZE)
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

# --- Targets ----------------------------------------------------------------

add_library(word_search_core STATIC src/wordsearch.cpp)
target_include_directories(word_search_core PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/src)
enable_project_warnings(word_search_core)

add_executable(wordsearch src/main.cpp)
target_link_libraries(wordsearch PRIVATE word_search_core)
enable_project_warnings(wordsearch)

# ncurses and ApplicationServices are used by the interactive front end only,
# so they stay out of the core library and its tests.
find_package(Curses REQUIRED)
target_include_directories(wordsearch PRIVATE ${CURSES_INCLUDE_DIRS})
target_link_libraries(wordsearch PRIVATE ${CURSES_LIBRARIES})

if(APPLE)
  find_library(APPLICATION_SERVICES_FRAMEWORK ApplicationServices REQUIRED)
  target_link_libraries(wordsearch PRIVATE
    ${APPLICATION_SERVICES_FRAMEWORK})
endif()

include(GNUInstallDirs)
install(TARGETS wordsearch RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})

# --- Tests ------------------------------------------------------------------

include(CTest)
if(BUILD_TESTING)
  find_package(Catch2 3 QUIET)
  if(NOT Catch2_FOUND)
    include(FetchContent)
    FetchContent_Declare(Catch2
      GIT_REPOSITORY https://github.com/catchorg/Catch2.git
      GIT_TAG v3.8.1)
    FetchContent_MakeAvailable(Catch2)
  endif()

  add_executable(word_search_tests tests/test_wordsearch.cpp)
  target_link_libraries(word_search_tests PRIVATE
    word_search_core Catch2::Catch2WithMain)
  enable_project_warnings(word_search_tests)

  include(Catch)
  catch_discover_tests(word_search_tests)

  set(SMOKE_WORDS ${CMAKE_CURRENT_BINARY_DIR}/smoke-words.txt)
  file(WRITE ${SMOKE_WORDS} "abcde\nfghij\nklmno\npqrst\nuvwxy\n")

  add_test(NAME cli_help COMMAND wordsearch --help)
  set_tests_properties(cli_help PROPERTIES
    PASS_REGULAR_EXPRESSION "Usage: .*<words-file>")

  add_test(NAME cli_unknown_option COMMAND wordsearch --no-such-flag)
  set_tests_properties(cli_unknown_option PROPERTIES WILL_FAIL TRUE)

  add_test(NAME cli_missing_words_file COMMAND wordsearch)
  set_tests_properties(cli_missing_words_file PROPERTIES WILL_FAIL TRUE)

  add_test(NAME cli_unreadable_words_file
    COMMAND wordsearch ${CMAKE_CURRENT_BINARY_DIR}/no-such-words.txt)
  set_tests_properties(cli_unreadable_words_file PROPERTIES WILL_FAIL TRUE)

  add_test(NAME cli_smoke
    COMMAND wordsearch ${SMOKE_WORDS}
      ${CMAKE_CURRENT_BINARY_DIR}/smoke-results.txt)
  set_tests_properties(cli_smoke PROPERTIES
    PASS_REGULAR_EXPRESSION "Solutions identified: 1")
endif()

# --- Tooling ----------------------------------------------------------------

set(FORMAT_SOURCES
  ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/wordsearch.cpp
  ${CMAKE_CURRENT_SOURCE_DIR}/src/wordsearch.hpp
  ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_wordsearch.cpp)

find_program(CLANG_FORMAT_EXE NAMES clang-format
  HINTS /opt/homebrew/opt/llvm/bin)
if(CLANG_FORMAT_EXE)
  add_custom_target(format
    COMMAND ${CLANG_FORMAT_EXE} -i ${FORMAT_SOURCES}
    COMMENT "Formatting C++ sources")
  add_custom_target(format-check
    COMMAND ${CLANG_FORMAT_EXE} --dry-run --Werror ${FORMAT_SOURCES}
    COMMENT "Checking C++ formatting")
endif()

find_program(CLANG_TIDY_EXE NAMES clang-tidy
  HINTS /opt/homebrew/opt/llvm/bin)
if(CLANG_TIDY_EXE)
  add_custom_target(tidy
    COMMAND ${CLANG_TIDY_EXE} -p ${CMAKE_BINARY_DIR} --quiet
      ${CMAKE_CURRENT_SOURCE_DIR}/src/wordsearch.cpp
      ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
    COMMENT "Running clang-tidy"
    USES_TERMINAL)
endif()
