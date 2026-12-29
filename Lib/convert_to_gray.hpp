#ifndef CONVERT_TO_GRAY_HPP
#define CONVERT_TO_GRAY_HPP//防止重复编译头文件

#include<data_structure.hpp>
#include<opencv2/opencv.hpp>

GrayImage convert_to_gray(cv::Mat color_image);
ColorImage convert_to_color(cv::Mat color_image);
GrayImage CropGrayTemplate(const GrayImage& src,int begin_x,int begin_y,int w,int h);
ColorImage CropColorTemplate(const ColorImage& src,int begin_x,int begin_y,int w,int h);
GrayImage ResizeGrayImage(const GrayImage& src,double scale);
void ColorStac(const ColorImage& src,long int* hist);
double CompareColorStac(const ColorImage& src_1,const ColorImage& src_2);
ColorImage ResizeColorImage(const ColorImage& src,double scale);
static void ReleaseGray(GrayImage& img);
static void ReleaseColor(GrayImage& img);
#endif
