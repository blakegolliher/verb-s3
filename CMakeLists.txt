# SPDX-License-Identifier: BSD-3-Clause
# Copyright (C) 2026 Blake Golliher (github.com/blakegolliher)
cmake_minimum_required(VERSION 3.20)
project(verb-s3 VERSION 0.4.1 LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS_RELEASE "-O3 -g1")
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # For scripts/lint.sh.

# For all code of this project. -Wnull-dereference is not here, because GCC 13 finds something in its own library.
set(WARNINGS -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wold-style-cast -Wcast-qual -Wshadow -Wformat=2
  -Wimplicit-fallthrough)

if(NOT EXISTS ${CMAKE_SOURCE_DIR}/libverb-s3/CMakeLists.txt)
  message(FATAL_ERROR "libverb-s3 is missing. Run: git submodule update --init")
endif()
if(STATIC_DEPS) # A directory with static builds of libcurl and OpenSSL, see packaging/.
  # The library takes these targets in place of those of installed packages.
  add_library(OpenSSL::Crypto STATIC IMPORTED)
  set_target_properties(OpenSSL::Crypto PROPERTIES IMPORTED_LOCATION ${STATIC_DEPS}/lib/libcrypto.a
                        INTERFACE_INCLUDE_DIRECTORIES ${STATIC_DEPS}/include)
  add_library(CURL::libcurl STATIC IMPORTED)
  set_target_properties(CURL::libcurl PROPERTIES IMPORTED_LOCATION ${STATIC_DEPS}/lib/libcurl.a
                        INTERFACE_INCLUDE_DIRECTORIES ${STATIC_DEPS}/include
                        INTERFACE_COMPILE_DEFINITIONS CURL_STATICLIB)
  target_link_libraries(CURL::libcurl INTERFACE ${STATIC_DEPS}/lib/libssl.a OpenSSL::Crypto -static-libstdc++
    -static-libgcc)
  # These replace functions at link time. A static libcurl uses some of them itself, and the old glibc of the container
  # that builds the release has other names for some. They run in every other build.
  set(LIBVERB_S3_BUILD_FAILURE_TESTS OFF)
endif()

enable_testing()

# The library has what moves the data. Its tests run with those of the program, because this is another build of it.
set(LIBVERB_S3_BUILD_TESTS ON)
add_subdirectory(libverb-s3)

# The commands, and what only they need.
add_library(core STATIC
  src/bench.cc
  src/bench_cleanup.cc
  src/bench_report.cc
  src/bench_source.cc
  src/check.cc
  src/check_object.cc
  src/check_report.cc
  src/counters.cc
  src/console_notes.cc
  src/cp.cc
  src/cpu_usage.cc
  src/download.cc
  src/file_upload.cc
  src/interrupt.cc
  src/latency_histogram.cc
  src/local_files.cc
  src/options.cc
  src/path_check.cc
  src/progress.cc
  src/scratch.cc
  src/sync.cc
  src/transfer.cc
  src/upload.cc)
target_compile_options(core PRIVATE ${WARNINGS})
target_include_directories(core PUBLIC ${CMAKE_SOURCE_DIR}/src)
target_link_libraries(core PUBLIC libverb-s3)

add_executable(verb-s3 src/main.cc)
target_compile_options(verb-s3 PRIVATE ${WARNINGS})
target_compile_definitions(verb-s3 PRIVATE VERB_S3_VERSION="${PROJECT_VERSION}")
target_link_libraries(verb-s3 PRIVATE core)
install(TARGETS verb-s3 RUNTIME DESTINATION bin)

# Every header must compile alone. The second list is what the command line is made of. It has to do without libcurl, so
# that it can be tested, and read, without the network.
file(GLOB HEADERS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.h)
set(HEADERS_WITHOUT_CURL bench check counters cp cpu_usage local_files options path_check sync)
foreach(name ${HEADERS_WITHOUT_CURL})
  if(NOT EXISTS ${CMAKE_SOURCE_DIR}/src/${name}.h)
    message(FATAL_ERROR "HEADERS_WITHOUT_CURL names ${name}, but there is no src/${name}.h.")
  endif()
endforeach()
set(HEADER_CHECKS)
foreach(header ${HEADERS})
  get_filename_component(name ${header} NAME_WE)
  set(check "#include \"${name}.h\"\n#include \"${name}.h\"  // must not matter\n")
  if(name IN_LIST HEADERS_WITHOUT_CURL)
    string(APPEND check "#ifdef LIBCURL_VERSION_NUM\n#error \"${name}.h includes libcurl\"\n#endif\n")
  endif()
  file(CONFIGURE OUTPUT header_checks/${name}.cc CONTENT "${check}" @ONLY)
  list(APPEND HEADER_CHECKS ${CMAKE_BINARY_DIR}/header_checks/${name}.cc)
endforeach()
add_library(header_checks OBJECT ${HEADER_CHECKS})
target_compile_options(header_checks PRIVATE ${WARNINGS})
target_link_libraries(header_checks PRIVATE core)

add_library(hardware_tests STATIC EXCLUDE_FROM_ALL tests/hardware/buffers.cc tests/hardware/faults.cc
  tests/hardware/hardware_tests.cc tests/hardware/owned_objects.cc tests/hardware/revoked.cc tests/hardware/soak.cc)
target_compile_options(hardware_tests PRIVATE ${WARNINGS})
target_include_directories(hardware_tests PUBLIC ${CMAKE_SOURCE_DIR}/tests)
target_link_libraries(hardware_tests PUBLIC core)
foreach(t buffers revoked faults soak) # These need an object store and an RDMA NIC.
  add_executable(${t}_test EXCLUDE_FROM_ALL tests/hardware/${t}_main.cc)
  target_compile_options(${t}_test PRIVATE ${WARNINGS})
  target_link_libraries(${t}_test PRIVATE hardware_tests)
endforeach()

# Offline tests with a fake store and a fake NIC, which are those of the library.
set(TESTS
  bench_engine_test
  bench_test
  check_test
  console_notes_test
  counters_test
  cpu_usage_test
  file_failure_test
  file_upload_test
  hardware_model_test
  interrupt_test
  local_files_test
  options_test
  progress_test
  rdma_commands_test
  sync_failure_test)
# No test can be forgotten here, and none can get lost unnoticed.
file(GLOB TEST_FILES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/*_test.cc)
list(TRANSFORM TEST_FILES REPLACE "^.*/([^/]+)\\.cc$" "\\1")
if(NOT TESTS STREQUAL TEST_FILES)
  message(FATAL_ERROR "The list of tests isn't what is in tests/:\n  ${TESTS}\n  ${TEST_FILES}")
endif()
if(STATIC_DEPS) # See above.
  list(FILTER TESTS EXCLUDE REGEX "_failure_test")
endif()
foreach(t ${TESTS})
  add_executable(${t} tests/${t}.cc)
  target_compile_options(${t} PRIVATE ${WARNINGS})
  target_link_libraries(${t} PRIVATE hardware_tests libverb-s3-test-support)
  add_test(NAME ${t} COMMAND ${t})
  # 77 is kSkippedExitCode of libverb-s3/tests/support/testing.h.
  set_tests_properties(${t} PROPERTIES TIMEOUT 120 SKIP_RETURN_CODE 77)
endforeach()

# It measures short times.
set_tests_properties(rdma_commands_test PROPERTIES RUN_SERIAL ON)

# It has its own versions of some functions of the library, for example to open fake NICs. They come first and win.
target_link_options(rdma_commands_test PRIVATE LINKER:--allow-multiple-definition)

if(NOT STATIC_DEPS)
  target_link_libraries(sync_failure_test PRIVATE libverb-s3-failures)
  # Lets calls that have to do with files fail, see tests/support/file_failures.h.
  target_sources(file_failure_test PRIVATE tests/support/file_failures.cc)
  foreach(f openat fcntl fstat fallocate pread pwrite ftruncate fsync rename close closedir)
    target_link_options(file_failure_test PRIVATE LINKER:--wrap=${f})
  endforeach()

  # The real program against a fake store. One test for each file, so that they can run at the same time. The container
  # that builds the release has no Python.
  set(Python3_FIND_UNVERSIONED_NAMES FIRST) # The python3 for which the system installs botocore.
  find_package(Python3 REQUIRED COMPONENTS Interpreter)
  # run.py has the list of what has to be there, and checks it.
  file(GLOB CLI_TESTS CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/tests/cli/test_*.py)
  foreach(source ${CLI_TESTS})
    get_filename_component(t ${source} NAME_WE)
    add_test(NAME cli_${t} COMMAND Python3::Interpreter ${CMAKE_SOURCE_DIR}/tests/cli/run.py ${t})
    set_tests_properties(cli_${t} PROPERTIES TIMEOUT 300
                         ENVIRONMENT "VERB_S3=$<TARGET_FILE:verb-s3>;PYTHONDONTWRITEBYTECODE=1")
  endforeach()
endif()
