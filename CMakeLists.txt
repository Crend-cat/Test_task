cmake_minimum_required(VERSION 3.28)
project(Test_task C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_path(CRYPTOPRO_INCLUDE_DIR NAMES WinCryptEx.h HINTS
        "C:/Program Files (x86)/Crypto Pro/SDK/include/cpcsp"
        "C:/Program Files/Crypto Pro/SDK/include/cpcsp")

if(NOT CRYPTOPRO_INCLUDE_DIR)
    message(FATAL_ERROR "CryptoPro SDK not found. Specify CRYPTOPRO_INCLUDE_DIR.")
endif()

add_executable(Test_task main.c)
target_include_directories(Test_task PRIVATE "${CRYPTOPRO_INCLUDE_DIR}")
target_link_libraries(Test_task PRIVATE Advapi32 Crypt32)