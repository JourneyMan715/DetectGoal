#ifndef CONVERT_TO_GRAY
#define CONVERT_TO_GRAY//防止重复编译头文件

#include<data_structure.hpp>
#include<opencv2/opencv.hpp>

GrayImage convert_to_gray(cv::Mat color_image){
    GrayImage result;
    result.height=color_image.rows;
    result.width=color_image.cols;     //确定result图片大小
    result.gray_data=new unsigned char[result.height*result.width];//为result图片分配内存


    for(int y=0;y<result.height;y++){
        for(int x=0;x<result.width;x++){
            cv::Vec3b pixel=color_image.at<cv::Vec3b>(y,x);//获取BGR三个通道值
            double blue=pixel[0];
            double green=pixel[1];
            double red=pixel[2];
            result.gray_data[y*result.width+x]=static_cast<unsigned char>(red*0.299+green*0.587+blue*0.114);//计算灰度
        }
    }

    return result;
}

void GrayColorStatcFuc(const GrayImage& img/*传很大的图片像素，这时速度更快,而且不会成为野指针*/,int* hist){
    for(int i=0;i<256;i++){
        hist[i]=0;
    }
    int total_pixels = img.height * img.width;
    for(int i=0;i<total_pixels;i++){
        int index=(int)img.gray_data[i];
        hist[index]++;
    }
}

GrayImage CropTemplate(const GrayImage& src,int begin_x,int begin_y,int w,int h){
    GrayImage result;
    result.height=h;
    result.width=w;
    result.total_pixel=h*w;
    result.gray_data = new unsigned char[result.total_pixel];//初始化对象result

    for(int y=0;y<h;y++){
        for(int x=0;x<w;x++){
            if(begin_y+y<src.height&&begin_x+x<src.width){
                int src_idx=(begin_y+y)*src.width+begin_x+x;
                int destination_idx=y*w+x;
                result.gray_data[destination_idx]=src.gray_data[src_idx];
            }
        }
    }
    return result;
}//切割模板

//缩放大小

GrayImage ResizeImage(const GrayImage& src,double scale){
    GrayImage result;
    result.width=static_cast<int>(src.width*scale+0.5);
    result.height=static_cast<int>(src.height*scale+0.5);
    result.total_pixel=result.width*result.height;
    result.gray_data=new unsigned char[result.total_pixel];

    for(int y=0;y<result.height;y++){
        for(int x=0;x<result.width;x++){
            double sx=(x+0.5)/scale-0.5;
            double sy=(y+0.5)/scale-0.5;

            //越界判定
            if(sx<0)sx=0;
            if(sy<0)sy=0;
            if(sy>src.height-1)sy=src.height-1;
            if(sx>src.width-1)sx=src.width-1;


           int x0=static_cast<int>(sx);
           int y0=static_cast<int>(sy); 
           int x1=x0<src.width-1?x0+1:x0;
           int y1=y0<src.height-1?y0+1:y0;

           double dx=sx-x0;
           double dy=sy-y0;

           double v00=src.gray_data[y0*src.width+x0];
           double v10=src.gray_data[y0*src.width+x1];
           double v01=src.gray_data[y1*src.width+x0];
           double v11=src.gray_data[y1*src.width+x1];

           double val=v00*(1-dx)*(1-dy)+
                      v01*(1-dx)*dy+
                      v10*dx*(1-dy)+
                      v11*dx*dy;
           // int gray_val=static_cast<int>(val+0.5);
            //if(gray_val<0)gray_val=0;
            //if(gray_val>255)gray_val=255;

            result.gray_data[y*result.width+x]=static_cast<unsigned char>(val);
        }
    }

    return result;
}//缩放图片

double CompareColorStac(const GrayImage& img1,const GrayImage& img2){
    if(img1.gray_data==nullptr||img2.gray_data==nullptr)return 0.0;
    if(img1.total_pixel<=0||img2.total_pixel<=0)return 0.0;
    double score=0;
    int hist1[256],hist2[256];
    GrayColorStatcFuc(img1,hist1);
    GrayColorStatcFuc(img2,hist2);
    for(int i=0;i<256;i++){
        double p1=hist1[i]/static_cast<double>(img1.total_pixel);
        double p2=hist2[i]/static_cast<double>(img2.total_pixel);

        score+=p1>p2?p2:p1;
    }
    //if(score>1)score=1;
    return score;


}

//hbw
/*
灰度计算。
灰度下的颜色直方统计。
*/

#endif

