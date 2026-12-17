#ifndef VISUALIZE_HPP
#define VISUALIZE_HPP

#include"data_structure.hpp"
#include<cmath>
#include<opencv2/opencv.hpp>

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

#endif
