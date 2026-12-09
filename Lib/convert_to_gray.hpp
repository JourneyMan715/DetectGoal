#ifndef CONVERT_TO_GRAY
#define CONVERT_TO_GRAY

#include<data_structure.hpp>
#include<opencv2/opencv.hpp>

GrayImage convert_to_gray(cv::Mat color_image){
    GrayImage result;
    result.height=color_image.rows;
    result.width=color_image.cols;     //确定result图片大小
    result.gray_data=new double[result.height*result.width];//为result图片分配内存

    for(int y=0;y<result.height;y++){
        for(int x=0;x<result.width;x++){
            cv::Vec3b pixel=color_image.at<cv::Vec3b>(y,x);//获取三个通道值
            double blue=pixel[0];
            double green=pixel[1];
            double red=pixel[2];
            result.gray_data[y*result.width+x]=red*0.299+green*0.587+blue*0.114;//计算灰度
        }
    }
    return result;
}

void GrayColorStatcFuc(const GrayImage& img/*传很大的图片像素，这时速度更快*/,int* hist){
    for(int i=0;i<256;i++){
        hist[i]=0;
    }
    int total_pixels = img.height * img.width;
    for(int i=0;i<total_pixels;i++){
        int index=(int)img.gray_data[i];
        hist[index]++;
    }
}

//viod CropTemplate(){}




//hbw
/*
灰度计算。
灰度下的颜色直方统计。
*/

#endif

