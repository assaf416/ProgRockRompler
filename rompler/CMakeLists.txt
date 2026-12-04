cmake_minimum_required(VERSION 3.22)
project(ProgRompler VERSION 0.1.0 LANGUAGES C CXX)

# MSVC: use the static C runtime everywhere (sfizz is built that way, and a static
# runtime also means the app needs no Visual C++ redistributable on stage machines).
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ---- Options -------------------------------------------------------------
option(ROMPLER_WITH_SFIZZ   "Play SFZ instruments with sfizz (fetched and built from source; OFF = sine fallback)" ON)
option(ROMPLER_WITH_SETBFREE "Hammond + Leslie from setBfree (fetched and built from source; OFF = sine fallback)" ON)

# ---- JUCE ----------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(ProgRompler
    PRODUCT_NAME "ProgRompler"
    COMPANY_NAME "ProgRompler")

target_sources(ProgRompler PRIVATE
    Source/Main.cpp
    Source/MainComponent.cpp
    Source/Engine/AudioEngine.cpp
    Source/Engine/Part.cpp
    Source/Engine/SfzInstrument.cpp
    Source/Engine/OrganInstrument.cpp
    Source/Engine/ObxdInstrument.cpp
    Source/Engine/MellotronInstrument.cpp
    Source/Engine/InstrumentFactory.cpp
    Source/Engine/FarfisaInstrument.cpp
    Source/Midi/MidiRouter.cpp
    Source/Midi/MappingTable.cpp
    Source/Scenes/SceneManager.cpp
    Source/Scenes/SoundLibrary.cpp
    Source/UI/PartPanel.cpp
    Source/UI/Screens.cpp)

# Source/ for our headers, the project root so "third_party/obxd/..." resolves.
target_include_directories(ProgRompler PRIVATE Source ${CMAKE_CURRENT_SOURCE_DIR})

target_compile_definitions(ProgRompler PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    ROMPLER_HAS_SFIZZ=$<BOOL:${ROMPLER_WITH_SFIZZ}>
    ROMPLER_HAS_SETBFREE=$<BOOL:${ROMPLER_WITH_SETBFREE}>)

target_link_libraries(ProgRompler PRIVATE
    juce::juce_audio_utils
    juce::juce_audio_devices
    juce::juce_gui_basics
    PRIVATE
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)

if(MSVC)
    target_compile_options(ProgRompler PRIVATE /Zi)
    target_link_options(ProgRompler PRIVATE /DEBUG)   # PDB so crash backtraces have names
endif()

if(ROMPLER_WITH_SETBFREE)
    # setBfree has no CMake build, so fetch its sources and compile the synth core
    # (tonegen, preamp, reverb, Leslie) the same way its LV2 plugin does. GPL-2.0-or-later.
    FetchContent_Declare(setbfree
        GIT_REPOSITORY https://github.com/pantherb/setBfree.git
        GIT_TAG        39a2106444ed253912ccae10ee0e2ec1476f5863)
    FetchContent_MakeAvailable(setbfree)
    set(SB ${setbfree_SOURCE_DIR})

    add_library(setbfree_core STATIC
        ${SB}/src/midi.c ${SB}/src/cfgParser.c ${SB}/src/program.c ${SB}/src/vibrato.c
        ${SB}/src/state.c ${SB}/src/tonegen.c ${SB}/src/pgmParser.c ${SB}/src/memstream.c
        ${SB}/src/midnam.c
        ${SB}/b_whirl/eqcomp.c ${SB}/b_whirl/whirl.c
        ${SB}/b_overdrive/overdrive.c ${SB}/b_reverb/reverb.c
        Source/Engine/sb_glue.c)
    target_include_directories(setbfree_core PUBLIC
        ${SB}/src ${SB}/b_overdrive ${SB}/b_reverb ${SB}/b_whirl Source/Engine)
    target_compile_definitions(setbfree_core PRIVATE LV2SYNTH _GNU_SOURCE)
    set_target_properties(setbfree_core PROPERTIES C_STANDARD 99 POSITION_INDEPENDENT_CODE ON)
    if(MSVC)
        # setBfree is POSIX C; these tiny headers cover the few POSIX bits it touches.
        target_include_directories(setbfree_core PRIVATE compat/msvc)
        target_compile_definitions(setbfree_core PRIVATE _CRT_SECURE_NO_WARNINGS _CRT_NONSTDC_NO_WARNINGS _USE_MATH_DEFINES
            HAVE_MEMSTREAM)   # skip the BSD-only fmemopen emulation; pgmParser has a _WIN32 path
    elseif(NOT WIN32)
        target_link_libraries(setbfree_core PUBLIC m pthread)
        target_compile_definitions(setbfree_core PRIVATE HAVE_MEMSTREAM)  # glibc has open_memstream/fmemopen natively
    endif()
    target_link_libraries(ProgRompler PRIVATE setbfree_core)
endif()

if(ROMPLER_WITH_SFIZZ)
    # Build the sfizz library (BSD-2) from source with only the core library enabled.
    set(SFIZZ_JACK OFF CACHE BOOL "" FORCE)
    set(SFIZZ_RENDER OFF CACHE BOOL "" FORCE)
    set(SFIZZ_LV2 OFF CACHE BOOL "" FORCE)
    set(SFIZZ_LV2_UI OFF CACHE BOOL "" FORCE)
    set(SFIZZ_VST OFF CACHE BOOL "" FORCE)
    set(SFIZZ_AU OFF CACHE BOOL "" FORCE)
    set(SFIZZ_PUREDATA OFF CACHE BOOL "" FORCE)
    set(SFIZZ_TESTS OFF CACHE BOOL "" FORCE)
    set(SFIZZ_DEVTOOLS OFF CACHE BOOL "" FORCE)
    set(SFIZZ_BENCHMARKS OFF CACHE BOOL "" FORCE)
    set(SFIZZ_SHARED OFF CACHE BOOL "" FORCE)
    FetchContent_Declare(sfizz
        GIT_REPOSITORY https://github.com/sfztools/sfizz.git
        GIT_TAG        1.2.3
        GIT_SUBMODULES_RECURSE TRUE)
    FetchContent_MakeAvailable(sfizz)
    target_link_libraries(ProgRompler PRIVATE sfizz::sfizz)
endif()

# Offline render test (no audio device needed): cmake --build build --target RomplerTest
juce_add_console_app(RomplerTest PRODUCT_NAME "RomplerTest")
target_sources(RomplerTest PRIVATE
    tests/RenderTest.cpp
    Source/Engine/OrganInstrument.cpp
    Source/Engine/ObxdInstrument.cpp
    Source/Engine/MellotronInstrument.cpp
    Source/Engine/SfzInstrument.cpp
    Source/Engine/FarfisaInstrument.cpp
    Source/Midi/MappingTable.cpp)
target_include_directories(RomplerTest PRIVATE Source ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(RomplerTest PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
    ROMPLER_HAS_SFIZZ=$<BOOL:${ROMPLER_WITH_SFIZZ}> ROMPLER_HAS_SETBFREE=$<BOOL:${ROMPLER_WITH_SETBFREE}>)
if(ROMPLER_WITH_SFIZZ)
    target_link_libraries(RomplerTest PRIVATE sfizz::sfizz)
endif()
target_link_libraries(RomplerTest PRIVATE juce::juce_audio_basics juce::juce_core
    juce::juce_recommended_config_flags)
if(ROMPLER_WITH_SETBFREE)
    target_link_libraries(RomplerTest PRIVATE setbfree_core)
endif()

# Copy the data folder (mappings, scenes) next to the executable for development.
add_custom_command(TARGET ProgRompler POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_CURRENT_SOURCE_DIR}/data $<TARGET_FILE_DIR:ProgRompler>/data)
