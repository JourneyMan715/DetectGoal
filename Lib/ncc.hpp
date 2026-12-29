#pragma once
#include "data_structure.hpp"
#include <vector>

double nccScore(const GrayImage& frame, const GrayImage& tmpl, int x, int y);
// 标准
ResultData nccMatchOri(const GrayImage& frame, const GrayImage& tmpl, double tau);
// 积分 + 预建 SAT（同一帧用多个模板时只建一次）
struct NccPreparedFrame {
    const GrayImage* frame = nullptr;
    int width = 0;
    int height = 0;
    std::vector<std::vector<double>> sat1;
    std::vector<std::vector<double>> sat2;
};
void PrepareNccFrame(const GrayImage& frame, NccPreparedFrame& prepared);
ResultData nccMatchPrepared(const NccPreparedFrame& prepared, const GrayImage& tmpl,
                            double tau, int stride = 1);
// 积分
// stride = 1 时遍历所有位置；stride > 1 时跳点搜索（模式 5 粗搜用）
ResultData nccMatchImp(const GrayImage& frame, const GrayImage& tmpl, double tau, int stride = 1);
// 金字塔
ResultData nccMatchPyr(const GrayImage& frame, const GrayImage& tmpl, double tau);
