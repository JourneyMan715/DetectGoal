#include "optimize.hpp"

#include <cmath>
#include <cstring>

GrayImage FastGrayFromMat(const cv::Mat& color_image){
    GrayImage result;
    if (color_image.empty() || color_image.type() != CV_8UC3) return result;

    result.height = color_image.rows;
    result.width = color_image.cols;
    result.total_pixel = result.width * result.height;
    result.gray_data = new unsigned char[result.total_pixel];

    for (int y = 0; y < result.height; ++y){
        const unsigned char* row = color_image.ptr<unsigned char>(y);
        unsigned char* dst = result.gray_data + y * result.width;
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

GrayImage FastGrayFromMatRegion(const cv::Mat& color_image, int x, int y, int w, int h){
    GrayImage result;
    if (color_image.empty() || color_image.type() != CV_8UC3) return result;
    if (x < 0 || y < 0 || w <= 0 || h <= 0 ||
        x + w > color_image.cols || y + h > color_image.rows) return result;

    result.width = w;
    result.height = h;
    result.total_pixel = w * h;
    result.gray_data = new unsigned char[result.total_pixel];

    for (int j = 0; j < h; ++j){
        const unsigned char* row = color_image.ptr<unsigned char>(y + j) + x * 3;
        unsigned char* dst = result.gray_data + j * w;
        for (int i = 0; i < w; ++i){
            const int k = i * 3;
            const double b = row[k];
            const double g = row[k + 1];
            const double r = row[k + 2];
            dst[i] = static_cast<unsigned char>(r * 0.299 + g * 0.587 + b * 0.114);
        }
    }
    return result;
}

GrayImage FastCropGray(const GrayImage& src, int x, int y, int w, int h){
    GrayImage result;
    if (src.gray_data == nullptr || x < 0 || y < 0 || w <= 0 || h <= 0 ||
        x + w > src.width || y + h > src.height) return result;

    result.width = w;
    result.height = h;
    result.total_pixel = w * h;
    result.gray_data = new unsigned char[result.total_pixel];

    for (int j = 0; j < h; ++j){
        std::memcpy(result.gray_data + j * w,
                    src.gray_data + (y + j) * src.width + x,
                    static_cast<size_t>(w));
    }
    return result;
}

ColorImage FastCropColor(const ColorImage& src, int x, int y, int w, int h){
    ColorImage result;
    if (src.BGR_data == nullptr || x < 0 || y < 0 || w <= 0 || h <= 0 ||
        x + w > src.width || y + h > src.height) return result;

    result.width = w;
    result.height = h;
    result.total_pixel = w * h;
    result.BGR_data = new unsigned char[result.total_pixel * 3];

    for (int j = 0; j < h; ++j){
        std::memcpy(result.BGR_data + j * w * 3,
                    src.BGR_data + ((y + j) * src.width + x) * 3,
                    static_cast<size_t>(w) * 3);
    }
    return result;
}

void FastColorHist(const ColorImage& img, int* hist){
    std::memset(hist, 0, sizeof(int) * RGB_SIZE);
    if (img.BGR_data == nullptr || img.total_pixel <= 0) return;

    const unsigned char* p = img.BGR_data;
    const int n = img.total_pixel;
    for (int i = 0; i < n; ++i){
        const int b = p[0] >> BIN_SHIFT;
        const int g = p[1] >> BIN_SHIFT;
        const int r = p[2] >> BIN_SHIFT;
        ++hist[(b * CHANNEL_SIZE + g) * CHANNEL_SIZE + r];
        p += 3;
    }
}

double FastCompareColorHist(const ColorImage& src_1, const ColorImage& src_2){
    if (src_1.BGR_data == nullptr || src_2.BGR_data == nullptr) return 0.0;
    if (src_1.total_pixel <= 0 || src_2.total_pixel <= 0) return 0.0;

    int hist1[RGB_SIZE], hist2[RGB_SIZE];
    FastColorHist(src_1, hist1);
    FastColorHist(src_2, hist2);

    const double inv1 = 1.0 / static_cast<double>(src_1.total_pixel);
    const double inv2 = 1.0 / static_cast<double>(src_2.total_pixel);
    double score = 0.0;
    for (int i = 0; i < RGB_SIZE; ++i){
        const double p1 = hist1[i] * inv1;
        const double p2 = hist2[i] * inv2;
        score += std::sqrt(p1 * p2);
    }
    return score;
}
