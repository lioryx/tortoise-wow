cmake_minimum_required(VERSION 3.16)
project(CampingPatchBuilder LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(STORM_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../TurtlePatcher/ThirdParty/Storm")

add_executable(camping_patch_builder
    main.cpp
)

target_include_directories(camping_patch_builder PRIVATE
    "${STORM_DIR}/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/../../modules/mod-camping/src"
)

target_compile_definitions(camping_patch_builder PRIVATE
    _CRT_SECURE_NO_WARNINGS
    STORMLIB_NO_AUTO_LINK
    _CONSOLE
    _WIN32_WINNT=0x0600
)

target_link_libraries(camping_patch_builder PRIVATE
    "$<$<CONFIG:Debug>:${STORM_DIR}/library/StormLibDAS.lib>"
    "$<$<NOT:$<CONFIG:Debug>>:${STORM_DIR}/library/StormLibRAS.lib>"
    wininet
)
