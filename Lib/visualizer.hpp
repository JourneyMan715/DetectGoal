#ifndef VISUALIZE
#define VISUALIZE

#include"data_structure.hpp"
#include<cmath>
#include<opencv2/opencv.hpp>

cv::Mat GrayImageToMat(const GrayImage& img){
    if(img.gray_data==nullptr||img.width<=0||img.height<=0){
        return cv::Mat();
    }
    return cv::Mat(img.height,img.width,CV_8UC1,img.gray_data).clone();
}

#endif
