#pragma once
#include "data_structure.hpp"

double nccScore(const GrayImage& frame, const GrayImage& tmpl, int x, int y);
// 标准
ResultData nccMatchOri(const GrayImage& frame, const GrayImage& tmpl, double tau);
// 积分
ResultData nccMatchImp(const GrayImage& frame, const GrayImage& tmpl, double tau);
// 金字塔
ResultData nccMatchPyr(const GrayImage& frame, const GrayImage& tmpl, double tau);
