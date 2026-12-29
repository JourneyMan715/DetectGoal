#ifndef VISUALIZE_HPP
#define VISUALIZE_HPP

#include"data_structure.hpp"
#include<opencv2/opencv.hpp>

cv::Mat GrayImageToMat(const GrayImage& img);
cv::Mat ColorImageToMat(const ColorImage& img);

// 画检测框（坐标会被裁到图像范围内）
void DrawBox(cv::Mat& img, int x, int y, int w, int h,
             const cv::Scalar& color = cv::Scalar(0, 255, 0),
             int thickness = 2);

// 按 ResultData 画框并标注分数；未找到目标时不画
void DrawResult(cv::Mat& img, const ResultData& result,
                const cv::Scalar& color = cv::Scalar(0, 255, 0),
                int thickness = 2);

#endif
