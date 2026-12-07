cmake_minimum_required(VERSION 3.25)

project(ravel VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(RAVEL_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

# nlohmann/json, pinned to the v3.12.0 release archive and its published SHA-256.
# SYSTEM keeps the library's headers out of our warning flags. It is declared before
# add_compile_options so our flags do not apply to its targets.
include(FetchContent)
FetchContent_Declare(json
  URL https://github.com/nlohmann/json/releases/download/v3.12.0/json.tar.xz
  URL_HASH SHA256=42f6e95cad6ec532fd372391373363b62a14af6d771056dbfc86160e6dfff7aa
  SYSTEM)
FetchContent_MakeAvailable(json)

# Directory-wide options apply only to targets created after this point.
set(RAVEL_COMPILE_OPTIONS)
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  list(APPEND RAVEL_COMPILE_OPTIONS -Wall -Wextra -pedantic)
  if(RAVEL_SANITIZE)
    list(APPEND RAVEL_COMPILE_OPTIONS -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer)
    add_link_options(-fsanitize=address,undefined)
  endif()
elseif(RAVEL_SANITIZE)
  message(FATAL_ERROR "RAVEL_SANITIZE requires Clang, AppleClang or GCC")
endif()
add_compile_options(${RAVEL_COMPILE_OPTIONS})

# Build facts recorded in every run manifest.
string(TOUPPER "${CMAKE_BUILD_TYPE}" RAVEL_BUILD_TYPE_UPPER)
list(JOIN RAVEL_COMPILE_OPTIONS " " RAVEL_OPTIONS_STRING)
string(STRIP "-std=c++${CMAKE_CXX_STANDARD} ${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_${RAVEL_BUILD_TYPE_UPPER}} ${RAVEL_OPTIONS_STRING}" RAVEL_FLAGS_STRING)
configure_file(cmake/build_info.hpp.in generated/build_info.hpp @ONLY)

add_executable(ravel src/main.cpp)
add_executable(ravel-test tests/test.cpp)
add_executable(random-test tests/random_test.cpp)
add_executable(scheduler-test tests/scheduler_test.cpp)

add_library(ravel-scenario STATIC src/scenario.cpp)
target_link_libraries(ravel-scenario PRIVATE nlohmann_json::nlohmann_json)
add_executable(scenario-test tests/scenario_test.cpp)
target_link_libraries(scenario-test PRIVATE ravel-scenario nlohmann_json::nlohmann_json)

add_library(ravel-replay STATIC src/replay.cpp)
add_executable(replay-test tests/replay_test.cpp)
target_link_libraries(replay-test PRIVATE ravel-replay)

add_library(ravel-io STATIC src/input.cpp src/export.cpp)
target_link_libraries(ravel-io PRIVATE nlohmann_json::nlohmann_json)
add_executable(ravel-run src/run_main.cpp)
target_include_directories(ravel-run PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(ravel-run PRIVATE ravel-io ravel-replay ravel-scenario)
add_executable(canonical-test tests/canonical_test.cpp)
target_link_libraries(canonical-test PRIVATE ravel-io ravel-replay ravel-scenario)
add_executable(named-scenarios-test tests/named_scenarios_test.cpp)
target_link_libraries(named-scenarios-test PRIVATE ravel-io ravel-replay ravel-scenario)
add_executable(recovery-acceptance-test tests/recovery_acceptance_test.cpp)
target_link_libraries(recovery-acceptance-test PRIVATE ravel-io ravel-replay ravel-scenario)
add_library(ravel-itch STATIC src/itch.cpp)
add_executable(itch-test tests/itch_test.cpp)
target_link_libraries(itch-test PRIVATE ravel-itch)
add_executable(itch-fixture-test tests/itch_fixture_test.cpp)
target_link_libraries(itch-fixture-test PRIVATE ravel-itch ravel-io)
add_executable(itch-stream-test tests/itch_stream_test.cpp)
target_link_libraries(itch-stream-test PRIVATE ravel-itch ravel-io)
add_library(ravel-extract STATIC src/itch_extract.cpp)
target_link_libraries(ravel-extract PUBLIC ravel-itch PRIVATE nlohmann_json::nlohmann_json)
add_executable(ravel-itch-extract src/itch_extract_main.cpp)
target_link_libraries(ravel-itch-extract PRIVATE ravel-extract)
add_executable(itch-extract-test tests/itch_extract_test.cpp)
target_link_libraries(itch-extract-test PRIVATE ravel-extract ravel-io)
add_executable(event-tape-test tests/event_tape_test.cpp)
target_link_libraries(event-tape-test PRIVATE ravel-itch ravel-io)
add_executable(recorded-replay-test tests/recorded_replay_test.cpp)
target_link_libraries(recorded-replay-test PRIVATE ravel-io ravel-replay ravel-scenario)
add_executable(export-test tests/export_test.cpp)
target_link_libraries(export-test PRIVATE ravel-io ravel-replay nlohmann_json::nlohmann_json)
add_library(ravel-bench-lib STATIC src/bench.cpp)
target_link_libraries(ravel-bench-lib PUBLIC ravel-io)
add_executable(book-diff-test tests/book_diff_test.cpp)
add_executable(bench-test tests/bench_test.cpp)
target_link_libraries(bench-test PRIVATE ravel-bench-lib)
add_executable(ravel-bench src/bench_main.cpp)
target_include_directories(ravel-bench PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(ravel-bench PRIVATE ravel-bench-lib ravel-io ravel-replay ravel-scenario nlohmann_json::nlohmann_json)
add_library(ravel-viewer STATIC src/viewer_data.cpp)
target_link_libraries(ravel-viewer PUBLIC ravel-io ravel-replay ravel-scenario PRIVATE nlohmann_json::nlohmann_json)
add_executable(viewer-data-test tests/viewer_data_test.cpp)
target_link_libraries(viewer-data-test PRIVATE ravel-viewer nlohmann_json::nlohmann_json)
add_library(ravel-web STATIC src/sha256.cpp src/encoding.cpp)
add_executable(sha256-test tests/sha256_test.cpp)
target_link_libraries(sha256-test PRIVATE ravel-web)
add_executable(encoding-test tests/encoding_test.cpp)
target_link_libraries(encoding-test PRIVATE ravel-web)
add_library(ravel-page STATIC src/page.cpp)
target_link_libraries(ravel-page PUBLIC ravel-web PRIVATE nlohmann_json::nlohmann_json)
add_executable(page-test tests/page_test.cpp)
target_link_libraries(page-test PRIVATE ravel-page ravel-viewer nlohmann_json::nlohmann_json)
add_executable(trace-durations-test tests/trace_durations_test.cpp)
target_link_libraries(trace-durations-test PRIVATE ravel-io ravel-replay ravel-scenario)
add_executable(doc-links-test tests/doc_links_test.cpp)
target_link_libraries(doc-links-test PRIVATE ravel-io)
add_executable(ravel-viewer-page src/page_main.cpp)
target_link_libraries(ravel-viewer-page PRIVATE ravel-page ravel-io)

enable_testing()
add_test(NAME engine_tests COMMAND ravel-test)
add_test(NAME random_tests COMMAND random-test)
add_test(NAME scheduler_tests COMMAND scheduler-test)
add_test(NAME scenario_tests COMMAND scenario-test)
add_test(NAME replay_tests COMMAND replay-test)
add_test(NAME export_tests COMMAND export-test)
add_test(NAME itch_tests COMMAND itch-test)
add_test(NAME itch_fixture COMMAND itch-fixture-test ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME itch_stream COMMAND itch-stream-test ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME itch_extract COMMAND itch-extract-test ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME event_tape COMMAND event-tape-test ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME recorded_replay COMMAND recorded-replay-test ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME recorded_determinism COMMAND ${CMAKE_COMMAND} -DRUN=$<TARGET_FILE:ravel-run> -DSCENARIO=scenarios/itch_fixture_lost_add.json -DOUT=${CMAKE_CURRENT_BINARY_DIR}/recorded_determinism_run -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR} -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/run_twice.cmake)
add_test(NAME canonical_tests COMMAND canonical-test ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME named_scenarios COMMAND named-scenarios-test ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME recovery_acceptance COMMAND recovery-acceptance-test ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME bench_tests COMMAND bench-test)
add_test(NAME book_diff COMMAND book-diff-test)
add_test(NAME viewer_data COMMAND viewer-data-test ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME sha256 COMMAND sha256-test)
add_test(NAME encoding COMMAND encoding-test)
add_test(NAME page COMMAND page-test ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME doc_links COMMAND doc-links-test ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME trace_durations COMMAND trace-durations-test ${CMAKE_CURRENT_SOURCE_DIR})
add_test(NAME bench_smoke COMMAND ravel-bench scenarios/itch_fixture_lost_add.json 2 1 ${CMAKE_CURRENT_BINARY_DIR}/bench_smoke smoke WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

# The canonical run's outputs must stay byte-identical to the reviewed golden copies.
add_test(NAME canonical_golden_outputs
  COMMAND ${CMAKE_COMMAND}
    -DRUN=$<TARGET_FILE:ravel-run>
    -DSCENARIO=scenarios/canonical_lost_cancel.json
    -DNAME=canonical_lost_cancel
    -DOUT=${CMAKE_CURRENT_BINARY_DIR}/golden_run
    -DGOLDEN=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/golden/canonical_lost_cancel
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/compare_run.cmake)

# Running the same scenario twice must give byte-identical outputs, manifest included.
add_test(NAME canonical_determinism
  COMMAND ${CMAKE_COMMAND}
    -DRUN=$<TARGET_FILE:ravel-run>
    -DSCENARIO=scenarios/canonical_lost_cancel.json
    -DOUT=${CMAKE_CURRENT_BINARY_DIR}/determinism_run
    -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/run_twice.cmake)

# Committed runs of the named scenarios (docs/RESULTS.md) must stay byte-identical to a fresh run.
foreach(name harmless_duplicate self_healing_reorder lost_deep_update undetectable_final_loss)
  add_test(NAME results_${name}
    COMMAND ${CMAKE_COMMAND}
      -DRUN=$<TARGET_FILE:ravel-run>
      -DSCENARIO=scenarios/${name}.json
      -DNAME=${name}
      -DOUT=${CMAKE_CURRENT_BINARY_DIR}/results_run_${name}
      -DGOLDEN=${CMAKE_CURRENT_SOURCE_DIR}/results/runs/${name}
      -DWORKDIR=${CMAKE_CURRENT_SOURCE_DIR}
      -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/compare_run.cmake)
endforeach()

# The demo trace must stay byte-identical to the golden file.
add_test(NAME demo_golden_trace
  COMMAND ${CMAKE_COMMAND}
    -DPROGRAM=$<TARGET_FILE:ravel>
    -DINPUT=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/session.txt
    -DEXPECTED=${CMAKE_CURRENT_SOURCE_DIR}/fixtures/expected.csv
    -DACTUAL=${CMAKE_CURRENT_BINARY_DIR}/demo_timeline.csv
    -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/compare_output.cmake)

# The viewer's data command (docs/VIEWER.md), run on every scenario the viewer offers.
add_executable(ravel-viewer-data src/viewer_data_main.cpp)
target_include_directories(ravel-viewer-data PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_link_libraries(ravel-viewer-data PRIVATE ravel-viewer)
add_test(NAME viewer_data_smoke
  COMMAND ravel-viewer-data ${CMAKE_CURRENT_BINARY_DIR}/viewer_data_smoke.json smoke 1000000 20000000 1000000
    scenarios/canonical_lost_cancel.json scenarios/harmless_duplicate.json scenarios/self_healing_reorder.json
    scenarios/lost_deep_update.json scenarios/undetectable_final_loss.json scenarios/itch_fixture_lost_add.json
  WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
