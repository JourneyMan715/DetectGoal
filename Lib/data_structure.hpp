#ifndef DATA_STRUCTURE
#define DATA_STRUCTURE

struct GrayImage{
    int width;
    int height;
    int total_pixels=width*height;
    double* gray_data;
};

struct ResultData{
    bool found;
    int x,y;
    int wth,hgth;
    double score;
};

struct ColorStatistics{

};
//hbw
/*
数据接口
用结构体实现
*/
#endif

