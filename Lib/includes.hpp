#ifndef LIB_OF_DETECT
#define LIB_OF_FETECT

// 运行时支持要先于 data_structure.hpp（后者有 using namespace std）。
#include"runtime_support.hpp"
#include"runtime_support.cpp"
#include"cli_ui.hpp"
#include"cli_ui.cpp"

#include<iostream>
#include"test.hpp"
#include<string.h>
#include<opencv2/opencv.hpp>
#include<cmath>

#include"data_structure.hpp"
#include"convert_to_gray.hpp"
#include"convert_to_gray.cpp"

#include"Karman_filter.hpp"
#include"kalman_filter.hpp"
#include"kalman_filter.cpp"

#include"visualizer.hpp"
#include"visualizer.cpp"

#include"ncc.hpp"
#include"ncc.cpp"

#include"detector_utils.hpp"
#include"detector_utils.cpp"
#include"mode_runners.hpp"
#include"mode_runners.cpp"
#endif
