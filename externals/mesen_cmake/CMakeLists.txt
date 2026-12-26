# AzaharVR light guns: Mesen2 (externals/mesen2, GPLv3) as one object file that shows only
# mesen_core.h. Mesen has some 1400 global class names (Emulator, Timer, Serializer, blip_buf...);
# linked as they are, they would meet melonDS's, mGBA's and Azahar's. So its objects are joined with
# ld -r and every other symbol is made local. That is GNU ld and objcopy: on Windows the same is a
# library of its own, mesen_core.dll, which goes beside the program.
cmake_minimum_required(VERSION 3.20)

find_package(Git REQUIRED)
find_package(Threads REQUIRED)
if (WIN32)
    enable_language(RC)
    if (COMMAND alt_cores_compiler) # clang-cl, as for the DS and GBA cores
        alt_cores_compiler()
    endif()
else()
    enable_language(ASM)
endif()

# A patched copy in the build folder; the submodule stays untouched (as gbads_cmake does for mGBA).
set(MESEN_STOCK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../mesen2")
set(MESEN_DIR "${CMAKE_CURRENT_BINARY_DIR}/mesen-src")
set(MESEN_PATCH "${CMAKE_CURRENT_SOURCE_DIR}/patches/step-frame.patch")
if (NOT EXISTS "${MESEN_STOCK_DIR}/Core/pch.h")
    message(FATAL_ERROR "externals/mesen2 is empty (git submodule update --init externals/mesen2)")
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${MESEN_PATCH}")
file(SHA256 "${MESEN_PATCH}" _stamp)
file(SHA256 "${MESEN_STOCK_DIR}/Core/Shared/Emulator.cpp" _h)
string(APPEND _stamp " ${_h}")
set(_have "")
if (EXISTS "${MESEN_DIR}/azaharvr-patches.txt")
    file(READ "${MESEN_DIR}/azaharvr-patches.txt" _have)
endif()
if (NOT _have STREQUAL _stamp)
    file(REMOVE_RECURSE "${MESEN_DIR}")
    foreach(_d Core Utilities Lua SevenZip)
        file(COPY "${MESEN_STOCK_DIR}/${_d}" DESTINATION "${MESEN_DIR}")
    endforeach()
    file(COPY "${MESEN_STOCK_DIR}/UI/Dependencies/MesenNesDB.txt" DESTINATION "${MESEN_DIR}")
    # A repository of its own, so git apply takes the patch's paths from here
    execute_process(COMMAND "${GIT_EXECUTABLE}" init -q WORKING_DIRECTORY "${MESEN_DIR}")
    execute_process(COMMAND "${GIT_EXECUTABLE}" apply --ignore-whitespace "${MESEN_PATCH}"
        WORKING_DIRECTORY "${MESEN_DIR}" RESULT_VARIABLE _r ERROR_VARIABLE _e)
    if (NOT _r EQUAL 0)
        message(FATAL_ERROR "step-frame.patch does not apply to externals/mesen2: ${_e}")
    endif()
    file(WRITE "${MESEN_DIR}/azaharvr-patches.txt" "${_stamp}")
endif()

file(GLOB_RECURSE MESEN_SOURCES CONFIGURE_DEPENDS
    "${MESEN_DIR}/Core/*.cpp" "${MESEN_DIR}/Utilities/*.cpp" "${MESEN_DIR}/Utilities/*.c"
    "${MESEN_DIR}/Lua/*.c" "${MESEN_DIR}/SevenZip/*.c")

if (WIN32)
    list(FILTER MESEN_SOURCES EXCLUDE REGEX "/Lua/(unix[a-z]*|serial)\\.c$") # as in Mesen's own project
    set(MESEN_DB_RC "${CMAKE_CURRENT_BINARY_DIR}/mesen_nes_db.rc")
    file(CONFIGURE OUTPUT "${MESEN_DB_RC}" @ONLY CONTENT "1 10 \"@MESEN_DIR@/MesenNesDB.txt\"\n")
    add_library(mesen_core SHARED EXCLUDE_FROM_ALL ${MESEN_SOURCES} mesen_core.cpp mesen_core.h "${MESEN_DB_RC}")
    target_include_directories(mesen_core PRIVATE "${MESEN_DIR}" "${MESEN_DIR}/Core" "${MESEN_DIR}/Utilities")
    target_include_directories(mesen_core INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_include_directories(mesen_core PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_definitions(mesen_core PRIVATE MESEN_BUILD NOMINMAX
        _CRT_SECURE_NO_WARNINGS
        # As Mesen's pch.h has it everywhere but with MSVC: some of these functions are only declared
        # where they are called, which needs the whole program optimization its own project has on
        $<$<AND:$<BOOL:${MSVC}>,$<COMPILE_LANGUAGE:CXX>>:__forceinline=inline>)
    # not the project's: Mesen is C++17, and its files come without /utf-8's byte order mark
    target_compile_options(mesen_core PRIVATE
        $<$<AND:$<BOOL:${MSVC}>,$<COMPILE_LANGUAGE:C,CXX>>:/W0;/utf-8;/bigobj;/EHsc>
        $<$<AND:$<NOT:$<BOOL:${MSVC}>>,$<COMPILE_LANGUAGE:C,CXX>>:-w;-Wa,-mbig-obj>)
    if (MSVC) # as in Mesen's own project: it hands wide strings to GetComputerName and the like
        set_source_files_properties("${MESEN_DIR}/Utilities/UPnPPortMapper.cpp" PROPERTIES
            COMPILE_DEFINITIONS "UNICODE;_UNICODE")
    endif()
    set_target_properties(mesen_core PROPERTIES
        PREFIX "" OUTPUT_NAME mesen_core
        CXX_STANDARD 17 CXX_EXTENSIONS ON
        INTERPROCEDURAL_OPTIMIZATION OFF
        UNITY_BUILD OFF)
    target_link_libraries(mesen_core PRIVATE ws2_32 winmm)
    return()
endif()

# The game database: names the light gun games and the port each has its gun in
set(MESEN_DB_ASM "${CMAKE_CURRENT_BINARY_DIR}/mesen_nes_db.S")
file(CONFIGURE OUTPUT "${MESEN_DB_ASM}" @ONLY CONTENT [[
    .section .rodata
    .balign 16
    .globl mesen_nes_db
mesen_nes_db:
    .incbin "@MESEN_DIR@/MesenNesDB.txt"
1:
    .balign 8
    .globl mesen_nes_db_size
mesen_nes_db_size:
    .quad 1b - mesen_nes_db
    .section .note.GNU-stack,"",%progbits
]])

add_library(mesen_objects STATIC EXCLUDE_FROM_ALL ${MESEN_SOURCES} mesen_core.cpp "${MESEN_DB_ASM}")
target_include_directories(mesen_objects PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${MESEN_DIR}"
    "${MESEN_DIR}/Core" "${MESEN_DIR}/Utilities")
target_compile_options(mesen_objects PRIVATE -w -fno-lto
    $<$<COMPILE_LANG_AND_ID:CXX,GNU>:-fno-gnu-unique>)
set_target_properties(mesen_objects PROPERTIES
    CXX_STANDARD 17 CXX_EXTENSIONS ON
    POSITION_INDEPENDENT_CODE ON
    INTERPROCEDURAL_OPTIMIZATION OFF
    UNITY_BUILD OFF)

set(MESEN_OBJECT "${CMAKE_CURRENT_BINARY_DIR}/mesen_core.o")
# --force-group-allocation: inline functions keep their own copy here; as shared (COMDAT) ones the
# final link could drop them for another core's class of the same name
add_custom_command(OUTPUT "${MESEN_OBJECT}"
    COMMAND "${CMAKE_LINKER}" -r --force-group-allocation -o "${MESEN_OBJECT}.all"
        --whole-archive $<TARGET_FILE:mesen_objects>
    COMMAND "${CMAKE_OBJCOPY}" --wildcard --keep-global-symbol=mesen_*
        "${MESEN_OBJECT}.all" "${MESEN_OBJECT}"
    COMMAND "${CMAKE_COMMAND}" -E rm "${MESEN_OBJECT}.all"
    DEPENDS mesen_objects
    COMMENT "Joining Mesen2 into one object"
    VERBATIM)
set_source_files_properties("${MESEN_OBJECT}" PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
add_library(mesen_core STATIC EXCLUDE_FROM_ALL "${MESEN_OBJECT}")
set_target_properties(mesen_core PROPERTIES LINKER_LANGUAGE CXX)
target_include_directories(mesen_core INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(mesen_core INTERFACE Threads::Threads)
