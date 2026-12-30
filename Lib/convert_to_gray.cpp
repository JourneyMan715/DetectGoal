#include "convert_to_gray.hpp"

#include<algorithm>
#include<cmath>
#include<cstring>

GrayImage convert_to_gray(cv::Mat color_image){
    GrayImage result;
    if (color_image.empty() || color_image.type() != CV_8UC3) return result;
    result.height = color_image.rows;
    result.width = color_image.cols;
    result.total_pixel = result.width * result.height;
    result.gray_data = new unsigned char[static_cast<size_t>(result.total_pixel)];

    for (int y = 0; y < result.height; ++y){
        const unsigned char* row = color_image.ptr<unsigned char>(y);
        unsigned char* dst = result.gray_data + static_cast<size_t>(y) * result.width;
        for (int x = 0; x < result.width; ++x){
            const int i = x * 3;
            const double b = row[i];
            const double g = row[i + 1];
            const double r = row[i + 2];
            dst[x] = static_cast<unsigned char>(r * 0.299 + g * 0.587 + b * 0.114);
        }
    }
    return result;
}



ColorImage convert_to_color(cv::Mat color_image){
    ColorImage result;
    if (color_image.empty() || color_image.type() != CV_8UC3) return result;
    result.height = color_image.rows;
    result.width = color_image.cols;
    result.total_pixel = result.width * result.height;
    result.BGR_data = new unsigned char[static_cast<size_t>(result.total_pixel) * 3];

    const size_t rowBytes = static_cast<size_t>(result.width) * 3;
    if (color_image.isContinuous()){
        std::memcpy(result.BGR_data, color_image.data, rowBytes * static_cast<size_t>(result.height));
    } else {
        for (int y = 0; y < result.height; ++y){
            std::memcpy(result.BGR_data + static_cast<size_t>(y) * rowBytes,
                        color_image.ptr(y), rowBytes);
        }
    }
    return result;
}


/*
void GrayStatcFuc(const GrayImage& img/*传很大的图片像素，这时速度更快,而且不会成为野指针*//*,int* hist){
    for(int i=0;i<256;i++){
        hist[i]=0;
    }
    int total_pixels = img.height * img.width;
    for(int i=0;i<total_pixels;i++){
        int index=(int)img.gray_data[i];
        hist[index]++;
    }
}//利用灰度色统计

//作用不大

*/


GrayImage CropGrayTemplate(const GrayImage& src,int begin_x,int begin_y,int w,int h){
    GrayImage result;
    if (src.gray_data == nullptr || begin_x < 0 || begin_y < 0 || w <= 0 || h <= 0 ||
        begin_x + w > src.width || begin_y + h > src.height){
        return result;
    }
    result.height = h;
    result.width = w;
    result.total_pixel = h * w;
    result.gray_data = new unsigned char[static_cast<size_t>(result.total_pixel)];

    for (int y = 0; y < h; ++y){
        std::memcpy(result.gray_data + static_cast<size_t>(y) * w,
                    src.gray_data + static_cast<size_t>(begin_y + y) * src.width + begin_x,
                    static_cast<size_t>(w));
    }
    return result;
}


ColorImage CropColorTemplate(const ColorImage& src,int begin_x,int begin_y,int w,int h){
    ColorImage result;
    if (src.BGR_data == nullptr || begin_x < 0 || begin_y < 0 || w <= 0 || h <= 0 ||
        begin_x + w > src.width || begin_y + h > src.height){
        return result;
    }
    result.height = h;
    result.width = w;
    result.total_pixel = w * h;
    result.BGR_data = new unsigned char[static_cast<size_t>(result.total_pixel) * 3];

    for (int y = 0; y < h; ++y){
        std::memcpy(result.BGR_data + static_cast<size_t>(y) * w * 3,
                    src.BGR_data + (static_cast<size_t>(begin_y + y) * src.width + begin_x) * 3,
                    static_cast<size_t>(w) * 3);
    }
    return result;
}



//缩放大小
GrayImage ResizeGrayImage(const GrayImage& src,double scale){
    GrayImage result;

    if(result.width<1)result.width=1;
    if(result.height<1)result.height=1;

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



// BGR(0..255) -> HSV：H=0..359，S=0..255，V=0..255。
void BgrToHsv(unsigned char b,unsigned char g,unsigned char r,int& h,int& s,int& v){
    const double bf = static_cast<double>(b) / 255.0;
    const double gf = static_cast<double>(g) / 255.0;
    const double rf = static_cast<double>(r) / 255.0;
    const double maxv = std::max(bf, std::max(gf, rf));
    const double minv = std::min(bf, std::min(gf, rf));
    const double delta = maxv - minv;

    v = static_cast<int>(std::lround(maxv * 255.0));
    s = (maxv <= 1e-12) ? 0 : static_cast<int>(std::lround(delta / maxv * 255.0));

    double hue = 0.0;
    if (delta > 1e-12){
        if (maxv == rf){
            hue = 60.0 * ((gf - bf) / delta);
        } else if (maxv == gf){
            hue = 60.0 * ((bf - rf) / delta + 2.0);
        } else {
            hue = 60.0 * ((rf - gf) / delta + 4.0);
        }
    }
    if (hue < 0.0) hue += 360.0;
    if (hue >= 360.0) hue -= 360.0;
    h = static_cast<int>(std::lround(hue));
    if (h < 0) h = 0;
    if (h >= 360) h = 359;
}

// HSV 的 H/S 二维直方图；V 不参与，避免亮度/曝光变化迁移直方图。
void ColorStac(const ColorImage& src,long int* hist){
    for (int i = 0; i < HSV_SIZE; ++i) hist[i] = 0;
    if (src.BGR_data == nullptr || src.total_pixel <= 0) return;

    const unsigned char* p = src.BGR_data;
    const long int n = src.total_pixel;
    for (long int i = 0; i < n; ++i){
        int h = 0, s = 0, v = 0;
        BgrToHsv(p[0], p[1], p[2], h, s, v);
        (void)v;
        const int hb = std::min(HSV_HUE_SIZE - 1, (h * HSV_HUE_SIZE) / 360);
        const int sb = std::min(HSV_SAT_SIZE - 1, (s * HSV_SAT_SIZE) / 256);
        ++hist[hb * HSV_SAT_SIZE + sb];
        p += 3;
    }
}

double CompareColorStac(const ColorImage& src_1,const ColorImage& src_2){
    if(src_1.BGR_data==nullptr||src_2.BGR_data==nullptr)return 0.0;
    if(src_1.total_pixel<=0||src_2.total_pixel<=0)return 0.0;
    long int hist1[HSV_SIZE],hist2[HSV_SIZE];
    ColorStac(src_1, hist1);
    ColorStac(src_2, hist2);
    double score = 0.0;
    for (int i = 0; i < HSV_SIZE; ++i){
        const double p1 = hist1[i] / static_cast<double>(src_1.total_pixel);
        const double p2 = hist2[i] / static_cast<double>(src_2.total_pixel);
        score += std::sqrt(p1 * p2);
    }
    if (score < 0.0) score = 0.0;
    if (score > 1.0) score = 1.0;
    return score;
}

ColorImage ResizeColorImage(const ColorImage& src,double scale){
    ColorImage result;
    result.width=static_cast<int>(src.width*scale+0.5);
    result.height=static_cast<int>(src.height*scale+0.5);
    
    if(result.width<1)result.width=1;
    if(result.height<1)result.height=1;

    result.total_pixel=result.width*result.height;
    result.BGR_data=new unsigned char[result.total_pixel*3];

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
            int i00=(y0*src.width+x0)*3;
            int i01=(y1*src.width+x0)*3;
            int i10=(y0*src.width+x1)*3;
            int i11=(y1*src.width+x1)*3;

            int dst=(y*result.width+x)*3;
            for(int i=0;i<3;i++){ 
                double v00=src.BGR_data[i00+i];
                double v10=src.BGR_data[i10+i];
                double v01=src.BGR_data[i01+i];
                double v11=src.BGR_data[i11+i];

                double val=v00*(1-dx)*(1-dy)+
                      v01*(1-dx)*dy+
                      v10*dx*(1-dy)+
                      v11*dx*dy;
                int v=static_cast<int>(val);
                if(v<0)v=0;
                if(v>255)v=255;
                result.BGR_data[dst+i]=static_cast<unsigned char>(val);
        }

          
           
           // int gray_val=static_cast<int>(val+0.5);
            //if(gray_val<0)gray_val=0;
            //if(gray_val>255)gray_val=255;

            
        }
    }

    return result;
}//缩放图片

// 释放 GrayImage / ColorImage 的裸指针内存
static void ReleaseGray(GrayImage& img){
    delete[] img.gray_data;
    img.gray_data = nullptr;
    img.width = img.height = img.total_pixel = 0;
}

static void ReleaseColor(ColorImage& img){
    delete[] img.BGR_data;
    img.BGR_data = nullptr;
    img.width = img.height = img.total_pixel = 0;
}



//hbw
/*
灰度计算。
灰度下的颜色直方统计。
*/