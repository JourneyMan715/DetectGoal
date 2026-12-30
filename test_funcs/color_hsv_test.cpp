#include "Lib/includes.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

static ColorImage MakeSolid(unsigned char b, unsigned char g, unsigned char r, int w = 64, int h = 64){
    ColorImage img;
    img.width = w;
    img.height = h;
    img.total_pixel = w * h;
    img.BGR_data = new unsigned char[static_cast<size_t>(img.total_pixel) * 3];
    for (int i = 0; i < img.total_pixel; ++i){
        img.BGR_data[i * 3 + 0] = b;
        img.BGR_data[i * 3 + 1] = g;
        img.BGR_data[i * 3 + 2] = r;
    }
    return img;
}

static ColorImage ScaleColor(const ColorImage& src, double factor){
    ColorImage img;
    img.width = src.width;
    img.height = src.height;
    img.total_pixel = src.total_pixel;
    img.BGR_data = new unsigned char[static_cast<size_t>(img.total_pixel) * 3];
    for (int i = 0; i < img.total_pixel * 3; ++i){
        const double v = src.BGR_data[i] * factor;
        img.BGR_data[i] = static_cast<unsigned char>(std::max(0.0, std::min(255.0, v)));
    }
    return img;
}

static void BgrHist(const ColorImage& img, long int* hist){
    for (int i = 0; i < RGB_SIZE; ++i) hist[i] = 0;
    if (img.BGR_data == nullptr || img.total_pixel <= 0) return;
    const unsigned char* p = img.BGR_data;
    for (int i = 0; i < img.total_pixel; ++i){
        const int b = p[0] >> BIN_SHIFT;
        const int g = p[1] >> BIN_SHIFT;
        const int r = p[2] >> BIN_SHIFT;
        ++hist[(b * CHANNEL_SIZE + g) * CHANNEL_SIZE + r];
        p += 3;
    }
}

static double CompareBgr(const ColorImage& a, const ColorImage& b){
    if (a.BGR_data == nullptr || b.BGR_data == nullptr) return 0.0;
    long int ha[RGB_SIZE], hb[RGB_SIZE];
    BgrHist(a, ha);
    BgrHist(b, hb);
    double score = 0.0;
    for (int i = 0; i < RGB_SIZE; ++i){
        const double pa = ha[i] / static_cast<double>(a.total_pixel);
        const double pb = hb[i] / static_cast<double>(b.total_pixel);
        score += std::sqrt(pa * pb);
    }
    return score;
}

static void PrintPair(const char* name, const ColorImage& a, const ColorImage& b){
    std::printf("%-28s  BGR=%.6f  HSV(H/S)=%.6f\n", name, CompareBgr(a, b), CompareColorStac(a, b));
}

int main(){
    int h = -1, s = -1, v = -1;
    BgrToHsv(0, 0, 255, h, s, v);
    std::printf("BgrToHsv red  : H=%d S=%d V=%d\n", h, s, v);
    BgrToHsv(0, 255, 0, h, s, v);
    std::printf("BgrToHsv green: H=%d S=%d V=%d\n", h, s, v);
    BgrToHsv(255, 0, 0, h, s, v);
    std::printf("BgrToHsv blue : H=%d S=%d V=%d\n", h, s, v);
    BgrToHsv(255, 255, 255, h, s, v);
    std::printf("BgrToHsv white: H=%d S=%d V=%d\n", h, s, v);

    const ColorImage red = MakeSolid(0, 0, 255);
    const ColorImage green = MakeSolid(0, 255, 0);
    const ColorImage gray = MakeSolid(128, 128, 128);
    const ColorImage black = MakeSolid(0, 0, 0);
    const ColorImage white = MakeSolid(255, 255, 255);
    const ColorImage redDark = ScaleColor(red, 0.5);
    const ColorImage grayDark = ScaleColor(gray, 0.5);

    PrintPair("identical red", red, red);
    PrintPair("red vs green", red, green);
    PrintPair("red vs red brightness 0.5", red, redDark);
    PrintPair("gray vs gray brightness 0.5", gray, grayDark);
    PrintPair("black vs white", black, white);
    PrintPair("red vs black", red, black);

    cv::Mat redMat = cv::imread("cases/img/redcar_reference_01_02.png");
    cv::Mat whiteMat = cv::imread("cases/img/white_ref_01_02.png");
    if (!redMat.empty()){
        ColorImage img = convert_to_color(redMat);
        ColorImage dark = ScaleColor(img, 0.5);
        PrintPair("redcar image vs dark", img, dark);
        ReleaseColor(img);
        ReleaseColor(dark);
    }
    if (!whiteMat.empty()){
        ColorImage img = convert_to_color(whiteMat);
        ColorImage dark = ScaleColor(img, 0.5);
        PrintPair("white image vs dark", img, dark);
        ReleaseColor(img);
        ReleaseColor(dark);
    }

    ReleaseColor(const_cast<ColorImage&>(red));
    ReleaseColor(const_cast<ColorImage&>(green));
    ReleaseColor(const_cast<ColorImage&>(gray));
    ReleaseColor(const_cast<ColorImage&>(black));
    ReleaseColor(const_cast<ColorImage&>(white));
    ReleaseColor(const_cast<ColorImage&>(redDark));
    ReleaseColor(const_cast<ColorImage&>(grayDark));
    return 0;
}
