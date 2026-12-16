cmake_minimum_required(VERSION 3.20)
project(genesis_pro_host_tests LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
enable_testing()

add_executable(library_menu_test
    library_menu_test.c
    ../src/menu/library_menu.c)
target_include_directories(library_menu_test PRIVATE ../src ../src/menu)
add_test(NAME library_menu_test COMMAND library_menu_test)

add_executable(rom_scanner_test
    rom_scanner_test.c
    ../src/library/rom_scanner.c
    ../src/menu/library_menu.c)
target_include_directories(rom_scanner_test PRIVATE ../src ../src/menu)
add_test(NAME rom_scanner_test COMMAND rom_scanner_test)

add_executable(core_options_test
    core_options_test.c
    ../src/core/core_options.c)
target_include_directories(core_options_test PRIVATE ../src)
add_test(NAME core_options_test COMMAND core_options_test)
