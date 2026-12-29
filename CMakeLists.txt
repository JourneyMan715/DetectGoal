cmake_minimum_required(VERSION 3.16)

project(Project1_GoalDetect VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# OpenCV������ʹ�ñ��� preset / �����д���� OpenCV_DIR��
# ��û��ʱ�Զ����Ҳֿ��︽���� opencv/build��
if(NOT OpenCV_DIR AND NOT DEFINED ENV{OpenCV_DIR})
    set(_GoalDetectOpenCVConfigCandidates
        "${CMAKE_CURRENT_SOURCE_DIR}/opencv/build/x64/vc16/lib/OpenCVConfig.cmake"
        "${CMAKE_CURRENT_SOURCE_DIR}/../opencv/build/x64/vc16/lib/OpenCVConfig.cmake"
        "${CMAKE_CURRENT_SOURCE_DIR}/opencv/build/OpenCVConfig.cmake"
        "${CMAKE_CURRENT_SOURCE_DIR}/../opencv/build/OpenCVConfig.cmake"
    )
    foreach(_candidate IN LISTS _GoalDetectOpenCVConfigCandidates)
        if(EXISTS "${_candidate}")
            get_filename_component(OpenCV_DIR "${_candidate}" DIRECTORY)
            set(OpenCV_DIR "${OpenCV_DIR}" CACHE PATH "Directory containing OpenCVConfig.cmake" FORCE)
            message(STATUS "OpenCV_DIR auto-detected: ${OpenCV_DIR}")
            break()
        endif()
    endforeach()
    unset(_candidate)
    unset(_GoalDetectOpenCVConfigCandidates)
endif()
find_package(OpenCV REQUIRED)
message(STATUS "OpenCV found: ${OpenCV_DIR} (${OpenCV_VERSION})")

# ��Ҫ Qt ʱ�ڱ��� preset ������ GOAL_DETECT_ENABLE_QT=ON��qt_test.cpp ��Ҫ������
option(GOAL_DETECT_ENABLE_QT "Build Qt targets (requires Qt6)" OFF)
if(GOAL_DETECT_ENABLE_QT)
    find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets)
    set(CMAKE_AUTOMOC ON)
    set(CMAKE_AUTOUIC ON)
    set(CMAKE_AUTORCC ON)
endif()

# Ҫ����/�����ĸ� .cpp��ֻ������ add_executable ���Դ�ļ����ɣ�
# Ȼ�����Ǹ��ļ��ﰴ F5���������е��� main.cpp��
add_executable(Project1_GoalDetect
    main.cpp
)

target_link_libraries(Project1_GoalDetect PRIVATE
    ${OpenCV_LIBS}
)
if(GOAL_DETECT_ENABLE_QT)
    target_link_libraries(Project1_GoalDetect PRIVATE
        Qt6::Widgets
        Qt6::Gui
        Qt6::Core
    )
endif()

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