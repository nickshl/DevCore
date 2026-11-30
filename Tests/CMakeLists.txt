# ******************************************************************************
# DevCore PC tests
#
# Builds DevCore with the StdRtosWrapper (C++ standard library threads) and runs
# it on the PC, without hardware. See "Running the Tests" in README.md.
#
#   cmake -S Tests -B build
#   cmake --build build
#   cd build
#   ctest --output-on-failure
#
# Frames of TestDisplay are saved as PNG files in build/png/.
# ******************************************************************************
cmake_minimum_required(VERSION 3.16)
project(DevCoreTests CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)
enable_testing()

# DevCore root: the folder above this one
get_filename_component(DEVCORE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)

# DevCfgUsr.h and main.h of the tests. Copied into the build folder: in the
# DevCore folder they would be found by a firmware project that puts every
# folder on its include path.
configure_file(cfg/DevCfgUsr.h.in ${CMAKE_CURRENT_BINARY_DIR}/cfg/DevCfgUsr.h COPYONLY)
configure_file(cfg/main.h.in      ${CMAKE_CURRENT_BINARY_DIR}/cfg/main.h      COPYONLY)

# DevCore sources the tests use (drivers and libraries need an MCU)
file(GLOB DEVCORE_FONTS "${DEVCORE_DIR}/Display/Fonts/*.cpp")
file(GLOB DEVCORE_RTOS "${DEVCORE_DIR}/StdRtosWrapper/*.cpp")
set(DEVCORE_SOURCES
  ${DEVCORE_DIR}/Framework/AppTask.cpp
  ${DEVCORE_DIR}/Framework/WatchdogTask.cpp
  ${DEVCORE_DIR}/Display/DisplayDrv.cpp
  ${DEVCORE_DIR}/Display/VisObject.cpp
  ${DEVCORE_DIR}/Display/VisList.cpp
  ${DEVCORE_DIR}/Display/Primitives.cpp
  ${DEVCORE_DIR}/Display/Strng.cpp
  ${DEVCORE_DIR}/Display/StringAligned.cpp
  ${DEVCORE_DIR}/Display/MultiLineString.cpp
  ${DEVCORE_DIR}/Display/Image.cpp
  ${DEVCORE_DIR}/Display/TiledMap.cpp
  ${DEVCORE_DIR}/UiEngine/UiButton.cpp
  ${DEVCORE_DIR}/UiEngine/UiCheckbox.cpp
  ${DEVCORE_DIR}/UiEngine/UiScroll.cpp
  ${DEVCORE_FONTS}
  ${DEVCORE_RTOS}
)

# ******************************************************************************
# DevCore library for one configuration: name and its defines
# ******************************************************************************
function(devcore_library name)
  add_library(${name} STATIC ${DEVCORE_SOURCES} ${CMAKE_CURRENT_SOURCE_DIR}/VirtualDisplay.cpp)
  # cfg/ first: it has the DevCfgUsr.h and main.h of the tests
  target_include_directories(${name} PUBLIC ${CMAKE_CURRENT_BINARY_DIR}/cfg ${DEVCORE_DIR} ${CMAKE_CURRENT_SOURCE_DIR})
  target_compile_definitions(${name} PUBLIC DEVCORE_TESTS ${ARGN})
  target_link_libraries(${name} PUBLIC Threads::Threads)
endfunction()

devcore_library(devcore_24      COLOR_24BIT)
devcore_library(devcore_16      COLOR_16BIT)
devcore_library(devcore_16multi COLOR_16BIT MULTIPLE_UPDATE_AREAS=32)
devcore_library(devcore_16tb    COLOR_16BIT USE_UPDATE_TOP_BOTTOM)
devcore_library(devcore_16lr    COLOR_16BIT USE_UPDATE_LEFT_RIGHT)
devcore_library(devcore_tmr     COLOR_24BIT APPTASK_TIMER_STRICT)
devcore_library(devcore_wdt     COLOR_24BIT WATCHDOG_STRICT)
devcore_library(devcore_wdt_rlx COLOR_24BIT WATCHDOG_RELAXED)

# ******************************************************************************
# Test program: name, source, library
# ******************************************************************************
function(devcore_test name source library)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE ${library})
endfunction()

# Drawing of every visual object, both color depths
devcore_test(TestDraw24 TestDraw.cpp devcore_24)
devcore_test(TestDraw16 TestDraw.cpp devcore_16)
add_test(NAME Draw24 COMMAND TestDraw24)
add_test(NAME Draw16 COMMAND TestDraw16)

# Update mode options: the build with both modes writes the reference
devcore_test(TestModesBoth TestModes.cpp devcore_16)
devcore_test(TestModesTB   TestModes.cpp devcore_16tb)
devcore_test(TestModesLR   TestModes.cpp devcore_16lr)
add_test(NAME ModesBoth COMMAND TestModesBoth write ${CMAKE_CURRENT_BINARY_DIR}/modes.txt)
add_test(NAME ModesTB   COMMAND TestModesTB compare ${CMAKE_CURRENT_BINARY_DIR}/modes.txt)
add_test(NAME ModesLR   COMMAND TestModesLR compare ${CMAKE_CURRENT_BINARY_DIR}/modes.txt)
set_tests_properties(ModesBoth PROPERTIES FIXTURES_SETUP modes)
set_tests_properties(ModesTB ModesLR PROPERTIES FIXTURES_REQUIRED modes)

# DisplayDrv with its task: both modes, multiple update areas, single modes
devcore_test(TestDisplayBoth  TestDisplay.cpp devcore_16)
devcore_test(TestDisplayMulti TestDisplay.cpp devcore_16multi)
devcore_test(TestDisplayTB    TestDisplay.cpp devcore_16tb)
devcore_test(TestDisplayLR    TestDisplay.cpp devcore_16lr)
add_test(NAME DisplayBoth  COMMAND TestDisplayBoth  ${CMAKE_CURRENT_BINARY_DIR}/png/both)
add_test(NAME DisplayMulti COMMAND TestDisplayMulti ${CMAKE_CURRENT_BINARY_DIR}/png/multi)
add_test(NAME DisplayTB    COMMAND TestDisplayTB    ${CMAKE_CURRENT_BINARY_DIR}/png/tb)
add_test(NAME DisplayLR    COMMAND TestDisplayLR    ${CMAKE_CURRENT_BINARY_DIR}/png/lr)

# AppTask timer: ticks during a long operation don't fill the control queue
devcore_test(TestAppTask TestAppTask.cpp devcore_24)
add_test(NAME AppTask COMMAND TestAppTask)
# Strict timer: a skipped tick has to call Break() from AppTask.cpp
devcore_test(TestAppTaskStrict TestAppTask.cpp devcore_tmr)
add_test(NAME AppTaskStrict COMMAND TestAppTaskStrict)
set_tests_properties(AppTaskStrict PROPERTIES PASS_REGULAR_EXPRESSION "Break\\(\\) at [^\n]*AppTask\\.cpp")

# WatchdogTask: strict (also with a blocked and with a silent task) and relaxed
devcore_test(TestWatchdog        TestWatchdog.cpp devcore_wdt)
devcore_test(TestWatchdogRelaxed TestWatchdog.cpp devcore_wdt_rlx)
add_test(NAME Watchdog        COMMAND TestWatchdog)
add_test(NAME WatchdogSlow    COMMAND TestWatchdog slow)
add_test(NAME WatchdogLoop    COMMAND TestWatchdog loop)
add_test(NAME WatchdogRelaxed COMMAND TestWatchdogRelaxed)

# A test that hangs fails
set_tests_properties(Draw24 Draw16 PROPERTIES TIMEOUT 600)
set_tests_properties(ModesBoth ModesTB ModesLR DisplayBoth DisplayMulti DisplayTB DisplayLR AppTask Watchdog WatchdogSlow WatchdogLoop WatchdogRelaxed PROPERTIES TIMEOUT 120)
