cmake_minimum_required(VERSION 3.16)

project(Project1_GoalDetect VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)


# Qt 的代码生成（Q_OBJECT / .ui / .qrc）必须在创建 target 之前打开。
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)


# Qt 6（msvc2022_64）安装前缀。
# 优先使用 CMakePresets 或 -DCMAKE_PREFIX_PATH=... 传入的值，这里只做默认回退。
if(NOT CMAKE_PREFIX_PATH)
    set(CMAKE_PREFIX_PATH "D:/QT/6.13.0/msvc2022_64")
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)

add_executable(Project1_GoalDetect
    qt_test.cpp)

# Qt6::Widgets 已传递 Qt6::Gui / Qt6::Core 的头文件目录和链接依赖，
# 无需再手写 Qt include 路径。
target_link_libraries(Project1_GoalDetect PRIVATE
    Qt6::Widgets
    Qt6::Core
    Qt6::Gui
    ${OpenCV_LIBS}
)

target_include_directories(Project1_GoalDetect PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Lib
    ${OpenCV_INCLUDE_DIRS}
)

# 构建完成后把 Qt DLL 和平台插件复制到可执行文件旁边，
# 这样在 VS Code 中直接运行/调试时，不必手工把 Qt 的 bin 目录加入 PATH。
if(WIN32 AND TARGET Qt6::windeployqt)
    add_custom_command(TARGET Project1_GoalDetect POST_BUILD
        COMMAND "$<TARGET_FILE:Qt6::windeployqt>"
                "$<IF:$<CONFIG:Debug>,--debug,--release>"
                --no-translations
                --no-compiler-runtime
                "$<TARGET_FILE:Project1_GoalDetect>"
        COMMENT "Deploying Qt runtime"
        VERBATIM
    )
endif()
