cmake_minimum_required(VERSION 3.20)
set(VCPKG_TARGET_TRIPLET "x64-windows-static" CACHE STRING "" FORCE)
project(ForHonorInSkyrim VERSION 2.0.1)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# CommonLibSSE-NG pulls Catch2 in when testing is on; force it off before the
# library is added or the build fails on the test target's options.
option(CommonLibSSE_POSH_GENERATION "Generate .posh.d.ts type definition file" OFF)
option(CommonLibSSE_TESTING "Build tests" OFF)
set(CommonLibSSE_TESTING OFF CACHE BOOL "" FORCE)
set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)

find_package(fmt CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)

# CommonLibSSE-NG: the developer's machine names a shared prebuilt install in cmake/Local.cmake (not published);
# everywhere else cmake/CommonLibSSE.cmake fetches the same pinned commit and builds it from source.
include("${CMAKE_SOURCE_DIR}/cmake/Local.cmake" OPTIONAL)
if(FHIS_COMMONLIB_ENTRY AND EXISTS "${FHIS_COMMONLIB_ENTRY}")
    include("${FHIS_COMMONLIB_ENTRY}")
else()
    include("${CMAKE_SOURCE_DIR}/cmake/CommonLibSSE.cmake")
endif()

find_path(SIMPLEINI_INCLUDE_DIRS "ConvertUTF.c")

add_library(${PROJECT_NAME} MODULE
    src/main.cpp
    src/Forms.cpp
    src/Settings.cpp
    src/Events.cpp
    src/ParrySystem.cpp
    src/HitResponses.cpp
    src/FollowUpLock.cpp
    src/DodgeSystem.cpp
    src/HitStop.cpp
    src/StrikeSound.cpp
    src/Macros.cpp
    src/Menu.cpp
    src/AddonMacros.cpp
    src/BladeAndBlunt.cpp
)

target_precompile_headers(${PROJECT_NAME} PRIVATE src/PCH.h)
target_include_directories(${PROJECT_NAME} PRIVATE src ${SIMPLEINI_INCLUDE_DIRS})
target_link_libraries(${PROJECT_NAME} PRIVATE CommonLibSSE::CommonLibSSE)
target_compile_options(${PROJECT_NAME} PRIVATE /utf-8 /W4)

set_target_properties(${PROJECT_NAME} PROPERTIES OUTPUT_NAME "ForHonorInSkyrim" PREFIX "" SUFFIX ".dll")

# ---- deploy ---------------------------------------------------------------
# Opt-in: -D FHIS_DEPLOY_DIR=<mod folder>/SKSE/Plugins. The DLL is synced; the INI is only
# written when it is not there, so a rebuild never reverts a setting edited by hand.
set(FHIS_DEPLOY_DIR "" CACHE PATH "Optional SKSE/Plugins deployment directory")
if(FHIS_DEPLOY_DIR)
    add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${FHIS_DEPLOY_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
                "$<TARGET_FILE:${PROJECT_NAME}>" "${FHIS_DEPLOY_DIR}/$<TARGET_FILE_NAME:${PROJECT_NAME}>"
        COMMAND ${CMAKE_COMMAND}
                -D "SRC=${CMAKE_CURRENT_SOURCE_DIR}/dist/SKSE/Plugins/${PROJECT_NAME}.ini"
                -D "DST=${FHIS_DEPLOY_DIR}/${PROJECT_NAME}.ini"
                -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/deploy_ini.cmake"
        COMMENT "Deploying ForHonorInSkyrim.dll to ${FHIS_DEPLOY_DIR}")
endif()
