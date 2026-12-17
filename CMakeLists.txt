cmake_minimum_required(VERSION 3.21)
project(TrainingDiary VERSION 1.0.0 LANGUAGES CXX)

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets Sql Network)
qt_standard_project_setup()
set(CMAKE_AUTORCC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

qt_add_executable(TrainingDiary
    main.cpp console.cpp diary.cpp diary.h chart.h interval.h plan.h
    digitfilter.cpp digitfilter.h spinner.cpp spinner.h
    parser.cpp parser.h projectio.cpp projectio.h
    diarysql.cpp diarysql.h peer.cpp peer.h
)

# Explicit source registration remains in one optional list for lessons 13–18.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cmake/TrainingDiaryExtraSources.cmake")
  include(cmake/TrainingDiaryExtraSources.cmake)
endif()
target_link_libraries(TrainingDiary PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Sql Qt6::Network)

# All literals (including Cyrillic text) are UTF-8. Keep the console
# subsystem on Windows because this target also implements --console.
if(MSVC)
  target_compile_options(TrainingDiary PRIVATE /utf-8 /W4)
else()
  target_compile_options(TrainingDiary PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  set_target_properties(TrainingDiary PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
endif()

install(TARGETS TrainingDiary RUNTIME DESTINATION bin)
include(CTest)
if(BUILD_TESTING)
  add_test(NAME TrainingDiarySmoke
           COMMAND TrainingDiary --smoke "${CMAKE_CURRENT_BINARY_DIR}/TrainingDiary-smoke.png")
  set_tests_properties(TrainingDiarySmoke PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 20)
endif()
