#ifndef DATA_STRUCTURE_HPP
#define DATA_STRUCTURE_HPP

#define BIN_SHIFT 4
#define RGB_SIZE 16*16*16
#define CHANNEL_SIZE 16

// HSV 颜色直方图：H 32 桶、S 16 桶；V 不参与 BC，用于降低光照/曝光敏感性。
#define HSV_HUE_SIZE 32
#define HSV_SAT_SIZE 16
#define HSV_SIZE (HSV_HUE_SIZE * HSV_SAT_SIZE)

//modes
#define Bhattacharyya

#include<string.h>
#include<vector>
#include<string>
#include<opencv2/opencv.hpp>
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

struct NccPreparedFrame {
    const GrayImage* frame = nullptr;
    int width = 0;
    int height = 0;
    std::vector<std::vector<double>> sat1;
    std::vector<std::vector<double>> sat2;
};

struct ResultData{
    bool found=false;//是否找到，默认为否
    int x=0,y=0;//目标框起始位置坐标
    int wth=1,hgth=1;//目标框大小
    double score_NCC=0;//NCC打分
    double score_STATIC=0;//直方图打分
    double average_score=0;//平均分
};//结果数据

// 单目标视频状态机的状态。
enum class TrackingState {
    SEARCH,
    TRACK
};

// 模式 2/5 后台粗搜任务与结果。
struct BgJob {
    cv::Mat frame;
    int frameIndex = -1;
};

struct BgResult {
    bool found = false;
    ResultData cand;
    int frameIndex = -1;
    double ms = 0.0;
};

// 单模板多峰搜索的局部峰值。
struct NccPeak {
    double score = 0.0;
    int x = 0;
    int y = 0;
};

// 模式 6 多目标候选、目标状态和参考组。
struct MultiTargetCand {
    ResultData box;
    double scale = 0.0;
    int ref = -1;
    int group = 0;          // 所属目标组（每个目标组有自己的参考图集合）
};

struct MultiTargetState {
    ResultData box;
    double vx = 0.0, vy = 0.0;
    double lastCx = 0.0, lastCy = 0.0;
    int ref = -1;           // 组内参考 id
    int group = 0;          // 目标组 id
    double scale = 0.0;
    int miss = 0;
    bool haveVelocity = false;
    int lastDetectFrame = 0;
    bool seenThisFrame = false;
};

struct RefGroup {
    std::vector<std::string> paths;
    std::vector<cv::Size> sizes;
    std::vector<GrayImage> scales, halfScales, searchScales;
    std::vector<double> scaleValues, halfScaleValues, searchScaleValues;
    std::vector<int> refIds, halfRefIds, searchRefIds;
    std::vector<ColorImage> colors;
};

// 模式 6 后台全图发现任务与结果。
struct MultiBgJob {
    bool has = false;
    int frameIndex = -1;
    cv::Mat frame;
};

struct MultiBgResult {
    bool has = false;
    int frameIndex = -1;
    double ms = 0.0;
    std::vector<MultiTargetCand> cands;
};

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

