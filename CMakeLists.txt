cmake_minimum_required(VERSION 3.16)

project(Project1_GoalDetect VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 依赖路径不写在共享配置里。
# Qt6 的 CMAKE_PREFIX_PATH 和 OpenCV_DIR 由本机的 CMakeUserPresets.json
# （不提交）或命令行 -DCMAKE_PREFIX_PATH=... / -DOpenCV_DIR=... 提供。
#
# 默认只用 OpenCV：队友不需要安装 Qt。
# 需要 Qt 测试/界面的机器在本机 preset 中设置 GOAL_DETECT_ENABLE_QT=ON。
option(GOAL_DETECT_ENABLE_QT "Build Qt targets (requires Qt6)" OFF)

find_package(OpenCV REQUIRED COMPONENTS world)
message(STATUS "OpenCV found: ${OpenCV_DIR} (${OpenCV_VERSION})")

if(GOAL_DETECT_ENABLE_QT)
    find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
    message(STATUS "Qt6 found: ${Qt6_DIR}")

    # Qt 的代码生成（Q_OBJECT / .ui / .qrc）必须在创建 target 之前打开。
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTOUIC ON)
    set(CMAKE_AUTORCC ON)

    # Qt 测试目标：qt_test.cpp 使用 QApplication / QLabel，必须链接 Qt。
    add_executable(Project1_GoalDetect
        qt_test.cpp)

    target_link_libraries(Project1_GoalDetect PRIVATE
        Qt6::Widgets
        Qt6::Core
        Qt6::Gui
        ${OpenCV_LIBS}
    )

    target_include_directories(Project1_GoalDetect PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/Lib
        ${OpenCV_INCLUDE_DIRS}
    )

    if(MSVC)
        target_compile_options(Project1_GoalDetect PRIVATE /utf-8)
    endif()

    set_target_properties(Project1_GoalDetect PROPERTIES
        VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    )

    # 构建完成后把 Qt DLL 和平台插件复制到可执行文件旁边，
    # 这样直接运行/调试时不必手工把 Qt 的 bin 目录加入 PATH。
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
else()
    message(STATUS "Qt disabled (GOAL_DETECT_ENABLE_QT=OFF); building OpenCV targets only")
endif()

# OpenCV 测试目标：test-Functions.cpp 自带 main()，必须与 Qt 测试分开。
# 源文件在根目录或 tests/ 下都可能出现；找到哪个就用哪个。
set(TEST_FUNCTIONS_SOURCE "")
foreach(candidate IN ITEMS
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/test-Functions.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/test-Functions.cpp")
    if(EXISTS "${candidate}")
        set(TEST_FUNCTIONS_SOURCE "${candidate}")
        break()
    endif()
endforeach()

if(TEST_FUNCTIONS_SOURCE)
    add_executable(testFunctions
        ${TEST_FUNCTIONS_SOURCE})

    target_link_libraries(testFunctions PRIVATE
        ${OpenCV_LIBS}
    )

    target_include_directories(testFunctions PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}
        ${CMAKE_CURRENT_SOURCE_DIR}/Lib
        ${OpenCV_INCLUDE_DIRS}
    )

    if(MSVC)
        target_compile_options(testFunctions PRIVATE /utf-8)
    endif()

    set_target_properties(testFunctions PROPERTIES
        AUTOMOC OFF
        AUTOUIC OFF
        AUTORCC OFF
        VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    )
else()
    message(STATUS "test-Functions.cpp not found; testFunctions target skipped")
endif()
