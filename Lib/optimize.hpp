#ifndef OPTIMIZE_HPP
#define OPTIMIZE_HPP

#include "data_structure.hpp"
#include <opencv2/opencv.hpp>

// 优化版图像转换 / 裁剪 / 直方图（说明见 doc/优化说明.md）

// cv::Mat(BGR) -> GrayImage：行指针 + 线性下标，替代逐像素 at<Vec3b>
GrayImage FastGrayFromMat(const cv::Mat& color_image);

// 只把 cv::Mat 的指定窗口转成灰度（ROI 窗口转灰度，避免整帧转换）
GrayImage FastGrayFromMatRegion(const cv::Mat& color_image, int x, int y, int w, int h);

// 灰度/彩色裁剪：按行 memcpy，替代逐像素循环
GrayImage FastCropGray(const GrayImage& src, int x, int y, int w, int h);
ColorImage FastCropColor(const ColorImage& src, int x, int y, int w, int h);

// 颜色直方图（16x16x16 = 4096 桶）与巴氏系数
void FastColorHist(const ColorImage& img, int* hist);
double FastCompareColorHist(const ColorImage& src_1, const ColorImage& src_2);

#endif
