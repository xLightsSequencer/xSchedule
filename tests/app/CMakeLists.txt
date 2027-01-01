# Tests of the whole program (Catch2, Linux): every source of xSchedule.cbp is linked with the tests, which run the
# real xScheduleFrame on a temporary show folder. It is never shown, but it needs a display:
#
#   cmake -S tests/app -B build-app-tests -G Ninja && cmake --build build-app-tests
#   xvfb-run -a ctest --test-dir build-app-tests --output-on-failure -j 4
#
# What can be tested without a window belongs in tests/unit: it is faster, and runs on Windows too.
cmake_minimum_required(VERSION 3.20)
project(xSchedule-app-tests CXX C)

get_filename_component(XS_REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../.." ABSOLUTE)
set(XS_SRC "${XS_REPO_ROOT}/xSchedule")
set(XL_ROOT "${XS_REPO_ROOT}/xlights")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)

include(CTest)

find_package(Catch2 3 QUIET)
if(NOT Catch2_FOUND)
    include(FetchContent)
    FetchContent_Declare(Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.8.1)
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
endif()

# The application's own list of sources, so a new file needs no entry here
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${XS_SRC}/xSchedule.cbp)
file(READ ${XS_SRC}/xSchedule.cbp CBP)
string(REGEX MATCHALL "Unit filename=\"[^\"]+\\.(cpp|c)\"" UNITS "${CBP}")
foreach(u ${UNITS})
    string(REGEX REPLACE "Unit filename=\"([^\"]+)\"" "\\1" f "${u}")
    get_filename_component(f "${XS_SRC}/${f}" ABSOLUTE)
    list(APPEND SRC ${f})
endforeach()
# support/main.cpp has the main() of the tests
set_property(SOURCE ${XS_SRC}/xScheduleApp.cpp APPEND PROPERTY COMPILE_DEFINITIONS main=xScheduleRealMain)

# The same flags and libraries as in xSchedule.cbp
function(flags_of var)
    execute_process(COMMAND ${ARGN} OUTPUT_VARIABLE o OUTPUT_STRIP_TRAILING_WHITESPACE COMMAND_ERROR_IS_FATAL ANY)
    separate_arguments(o UNIX_COMMAND "${o}")
    set(${var} ${${var}} ${o} PARENT_SCOPE)
endfunction()
set(PACKAGES libavformat libavcodec libavutil libavfilter libswresample libswscale gstreamer-1.0 gstreamer-video-1.0)
flags_of(FLAGS wx-config --cxxflags)
flags_of(FLAGS sdl2-config --cflags)
flags_of(FLAGS pkg-config --cflags ${PACKAGES})
flags_of(LIBS wx-config --libs std,media,gl,aui,propgrid)
flags_of(LIBS sdl2-config --libs)
flags_of(LIBS pkg-config --libs ${PACKAGES})

file(GLOB TESTS CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/test_*.cpp)
add_executable(xschedule_app_tests ${SRC} ${TESTS} ${CMAKE_CURRENT_LIST_DIR}/support/main.cpp)
target_include_directories(xschedule_app_tests PRIVATE
    ${XS_SRC}
    ${XL_ROOT}/include
    ${XL_ROOT}/src-core
    ${XL_ROOT}/src-core/utils
    ${XL_ROOT}/src-ui-wx
    ${XL_ROOT}/dependencies
    ${XS_REPO_ROOT}/dependencies
    ${XS_REPO_ROOT}/dependencies/pugixml/src
    ${XS_REPO_ROOT}/dependencies/spdlog/include
    ${CMAKE_CURRENT_LIST_DIR}                 # support/
    ${XL_ROOT}/tests/unit)                    # xLights' support/TempDir.h
target_compile_options(xschedule_app_tests PRIVATE ${FLAGS} -w -fno-strict-aliasing)  # -w: the application's build shows its warnings
target_compile_definitions(xschedule_app_tests PRIVATE LINUX NDEBUG EXCLUDENETWORKUI DISCOVERYONLY "__cdecl=")
target_link_libraries(xschedule_app_tests PRIVATE Catch2::Catch2 GL GLU glut dl X11 z zstd curl ltc expat porttime portmidi ${LIBS})

# Every test in a process of its own
include(Catch)
catch_discover_tests(xschedule_app_tests TEST_SPEC "~[port]" PROPERTIES TIMEOUT 300)
# These use the same fixed network ports: one at a time
catch_discover_tests(xschedule_app_tests TEST_SPEC "[port]" PROPERTIES RESOURCE_LOCK fixed_port TIMEOUT 300)
