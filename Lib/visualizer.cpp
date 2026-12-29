#include "visualizer.hpp"

#include<algorithm>
#include<string>

cv::Mat GrayImageToMat(const GrayImage& img){
    if(img.gray_data==nullptr||img.width<=0||img.height<=0){
        return cv::Mat();
    }
    return cv::Mat(img.height,img.width,CV_8UC1,img.gray_data).clone();
}

cv::Mat ColorImageToMat(const ColorImage& img){
    if(img.BGR_data==nullptr||img.width<=0||img.height<=0){
        return cv::Mat();
    }
    return cv::Mat(img.height,img.width,CV_8UC3,img.BGR_data).clone();
}


void DrawBox(cv::Mat& img, int x, int y, int w, int h,
             const cv::Scalar& color, int thickness){
    if(img.empty() || w <= 0 || h <= 0) return;
    const int x1 = std::max(0, x);
    const int y1 = std::max(0, y);
    const int x2 = std::min(img.cols - 1, x + w - 1);
    const int y2 = std::min(img.rows - 1, y + h - 1);
    if(x2 <= x1 || y2 <= y1) return;
    cv::rectangle(img, cv::Point(x1, y1), cv::Point(x2, y2), color, thickness);
}// 画检测框（坐标会被裁到图像范围内）

void DrawResult(cv::Mat& img, const ResultData& result,
                const cv::Scalar& color, int thickness){
    if(img.empty() || !result.found) return;

    DrawBox(img, result.x, result.y, result.wth, result.hgth, color, thickness);

    const std::string label = cv::format("NCC %.3f  STAC %.3f",
                                         result.score_NCC, result.score_STATIC);
    int ty = result.y - 6;
    if(ty < 12) ty = result.y + 16;
    cv::putText(img, label, cv::Point(std::max(0, result.x), ty),
                cv::FONT_HERSHEY_SIMPLEX, 0.5, color, 1, cv::LINE_AA);
}// 按 ResultData 画框并标注分数,未找到目标时不画
