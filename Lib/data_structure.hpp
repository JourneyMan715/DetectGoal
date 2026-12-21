#ifndef DATA_STRUCTURE_HPP
#define DATA_STRUCTURE_HPP

#define BIN_SHIFT 4
#define RGB_SIZE 16*16*16
#define CHANNEL_SIZE 16

//modes
#define Bhattacharyya

#include<string.h>
using namespace std;
/*
string test_path="";
string video_path="";
string img_path="";

*/


struct GrayImage{
    int width=0;
    int height=0;
    int total_pixel=0;
    unsigned char* gray_data=nullptr;
};//灰度图的各种数据
/*
width 宽度
height 高度
gray_data 灰度数据数组
*/

struct ColorImage{
    int width=0;
    int height=0;
    int total_pixel=0;
    unsigned char* BGR_data=nullptr;
};//彩色图的数据

struct ResultData{
    bool found=false;//是否找到，默认为否
    int x=0,y=0;//目标框起始位置坐标
    int wth=1,hgth=1;//目标框大小
    double score_NCC=0;//NCC打分
    double score_STATIC=0;//直方图打分
    double average_score=0;//平均分
};//结果数据

//hbw
/*
数据接口
用结构体实现
*/

template <typename Image>
void print_Image_data(const Image& self){
    cout<<"w: "<<self.width<<endl<<
          "h: "<<self.height<<endl<<
          "total: "<<self.width<<"*"<<self.height<<" = "<<self.width*self.height<<endl;
}

double scales_arr[]={0.5,0.75,1.0,1.2,1.5,2.0};


#endif

