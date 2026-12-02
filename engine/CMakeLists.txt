cmake_minimum_required(VERSION 3.20)
project(tessera_engine C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

option(TESSERA_SANITIZE "Build host tests with ASan/UBSan" OFF)

add_library(tessera_engine STATIC tessera_engine.c tessera_rle.c)
target_include_directories(tessera_engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_options(tessera_engine PRIVATE -Wall -Wextra -Werror -Wshadow -Wundef -Wconversion)

if(TESSERA_SANITIZE)
    target_compile_options(tessera_engine PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer -g)
    target_link_options(tessera_engine PUBLIC -fsanitize=address,undefined)
endif()

enable_testing()

add_executable(test_engine tests/test_engine.c)
target_link_libraries(test_engine PRIVATE tessera_engine)
target_compile_options(test_engine PRIVATE -Wall -Wextra -Werror)
add_test(NAME engine COMMAND test_engine)

add_executable(test_rle tests/test_rle.c)
target_link_libraries(test_rle PRIVATE tessera_engine)
target_compile_options(test_rle PRIVATE -Wall -Wextra -Werror)
add_test(NAME rle COMMAND test_rle)

add_executable(bench_engine bench/bench_engine.c)
target_link_libraries(bench_engine PRIVATE tessera_engine)
target_compile_options(bench_engine PRIVATE -Wall -Wextra -Werror -O2)
