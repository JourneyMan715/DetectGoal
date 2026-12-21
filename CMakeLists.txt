cmake_minimum_required(VERSION 3.16)

project(Project1_GoalDetect VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)


# Qt 的代码生成（Q_OBJECT / .ui / .qrc）必须在创建 target 之前打开。
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)


# 依赖路径不写在共享配置里。
# Qt6 的 CMAKE_PREFIX_PATH 和 OpenCV_DIR 由本机的 CMakeUserPresets.json
# （不提交）或命令行 -DCMAKE_PREFIX_PATH=... / -DOpenCV_DIR=... 提供。
find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
find_package(OpenCV REQUIRED COMPONENTS world)

message(STATUS "Qt6 found: ${Qt6_DIR}")
message(STATUS "OpenCV found: ${OpenCV_DIR} (${OpenCV_VERSION})")

# 当前阶段的测试入口。后续接入主程序和 Qt 界面时，
# 把对应 .cpp 加入下面的源文件列表；一个可执行目标只能有一个 main()。
add_executable(Project1_GoalDetect
    tests/test-Functions.cpp)

# 当前 target 是 OpenCV 测试目标，不使用 Qt，因此只链接 OpenCV。
# 后续接入 Qt 界面时，再给 Qt target 链接 Qt6::Widgets 并加 windeployqt 部署步骤。
target_link_libraries(Project1_GoalDetect PRIVATE
    ${OpenCV_LIBS}
)

target_include_directories(Project1_GoalDetect PRIVATE
    # tests/test-Functions.cpp 使用 #include "Lib/includes.hpp"，需要项目根目录
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/Lib
    ${OpenCV_INCLUDE_DIRS}
)

if(MSVC)
    target_compile_options(Project1_GoalDetect PRIVATE /utf-8)
endif()

# tests/test-Functions.cpp 用 ./case_test/jpg/... 相对路径读图，
# 用 Visual Studio 调试时工作目录设为项目根目录。
set_target_properties(Project1_GoalDetect PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
)
