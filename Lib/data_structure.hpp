#ifndef DATA_STRUCTURE
#define DATA_STRUCTURE

struct GrayImage{
    int width;
    int height;
    double* gray_data;
};//灰度图的各种数据

struct ResultData{
    bool found=false;//是否找到，默认为否
    int x,y;//目标框起始位置坐标
    int wth,hgth;//目标框大小
    double score_NCC;//NCC打分
    double score_STATIC;//直方图打分
    double average_score;//平均分
};
//hbw
/*
数据接口
用结构体实现
*/
#endif

