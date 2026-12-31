cmake_minimum_required(VERSION 3.24)
project(GradeDefense LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(BAGEL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/bagel" CACHE PATH "Folder that contains bagel.h")
option(GRADE_BUILD_GAME "Build the SDL game window" ON)

# The rules and all systems except rendering. No SDL, so tests and training can run without graphics.
add_library(grade_core STATIC src/GradeDefense.cpp src/Systems.cpp src/Game.cpp src/Lecturer.cpp)
target_include_directories(grade_core PUBLIC src "${BAGEL_DIR}" ai_training) # The lecturer runs the network of ai_training.
if(MSVC)
    target_compile_options(grade_core PRIVATE /W4)
else()
    target_compile_options(grade_core PRIVATE -Wall -Wextra)
endif()

enable_testing()
add_executable(grade_tests tests/tests.cpp)
target_link_libraries(grade_tests PRIVATE grade_core)
target_compile_definitions(grade_tests PRIVATE LECTURER_FILE="${CMAKE_CURRENT_SOURCE_DIR}/res/lecturer.bin")
add_test(NAME grade_tests COMMAND grade_tests)

add_executable(grade_targeting_bench tests/targeting_bench.cpp)
target_link_libraries(grade_targeting_bench PRIVATE grade_core)

if(GRADE_BUILD_GAME)
    find_package(SDL3 CONFIG QUIET)
    find_package(SDL3_image CONFIG QUIET)
    if(NOT SDL3_FOUND OR NOT SDL3_image_FOUND)
        message(STATUS "SDL3 or SDL3_image is not installed: downloading and building both (first time only)")
        include(FetchContent)
        set(SDL_TEST_LIBRARY OFF CACHE BOOL "" FORCE)
        set(SDLIMAGE_VENDORED OFF CACHE BOOL "" FORCE)
        set(SDLIMAGE_SAMPLES OFF CACHE BOOL "" FORCE)
        foreach(format AVIF JXL TIF WEBP)
            set(SDLIMAGE_${format} OFF CACHE BOOL "" FORCE)
        endforeach()
        FetchContent_Declare(SDL3
            URL https://www.libsdl.org/release/SDL3-3.4.22.tar.gz
            URL_HASH SHA256=60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427)
        FetchContent_Declare(SDL3_image
            URL https://www.libsdl.org/projects/SDL_image/release/SDL3_image-3.4.10.tar.gz
            URL_HASH SHA256=081f583c499b34e0b573d84b7e13cdb6f74328eb35510e1a38504f22a20f7ebb)
        FetchContent_MakeAvailable(SDL3 SDL3_image)
    endif()

    add_executable(grade_defense src/main.cpp src/Rendering.cpp src/Sound.cpp)
    target_link_libraries(grade_defense PRIVATE grade_core SDL3_image::SDL3_image SDL3::SDL3)
    file(GLOB resources CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/res/*")
    set_property(TARGET grade_defense APPEND PROPERTY LINK_DEPENDS ${resources}) # Copies res/ again when a file in it changes.
    add_custom_command(TARGET grade_defense POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/res" "$<TARGET_FILE_DIR:grade_defense>/res"
        COMMENT "Copying res/")
    if(WIN32)
        add_custom_command(TARGET grade_defense POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy -t "$<TARGET_FILE_DIR:grade_defense>" $<TARGET_RUNTIME_DLLS:grade_defense>
            COMMAND_EXPAND_LISTS)
    endif()
endif()
