#include "ncc.h"
#include <cmath>
#include <vector>

// 原始打分系统
double nccScore(const GrayImage& frame, const GrayImage& tmpl, int x, int y) {
    double S_I = 0.0, S_II = 0.0, S_IT = 0.0, S_T = 0.0, S_TT = 0.0;
    for (int j = 0; j < tmpl.height; j++) {
        for (int i = 0; i < tmpl.width; i++) {
            double a = frame.gray_data[(y + j) * frame.width + (x + i)];//转至1维的帧第y+j行，x+i列的信息
            double b = tmpl.gray_data[j * tmpl.width + i];//模板第j行，第i列
            S_I  += a;//窗口像素和
            S_II += a * a;//窗口像素平方和
            S_IT += a * b;//对应像素乘积和
            S_T  += b;//模板像素和
            S_TT += b * b;//模板像素平方和
        }
    }
    double n = (double)(tmpl.width * tmpl.height);//将int强制转换为double并相乘
    double numer = S_IT - S_I * S_T / n;//分子
    double denom = sqrt((S_II - S_I * S_I / n) * (S_TT - S_T * S_T / n));//分母
    if (denom < 1e-9) {
        return 0.0;
    }
    return numer / denom;
}

//1.标准

ResultData nccMatchOri(const GrayImage& frame, const GrayImage& tmpl, double tau) {
    ResultData best;
    best.found = false;
    best.x = 0;
    best.y = 0;
    best.wth = tmpl.width;
    best.hgth = tmpl.height;
    best.score_NCC = -2.0;
    best.score_STATIC = 0.0;//颜色匹配，先不管了。
    best.average_score = 0.0;

    if (tmpl.width > frame.width || tmpl.height > frame.height) {
        return best;
    }

    for (int y = 0; y <= frame.height - tmpl.height; y++) {
        for (int x = 0; x <= frame.width - tmpl.width; x++) {
            double r = nccScore(frame, tmpl, x, y);
            if (r > best.score_NCC) {
                best.score_NCC = r;
                best.x = x;
                best.y = y;
            }
        }
    }

    if (best.score_NCC >= tau) {
        best.found = true;
        best.average_score = best.score_NCC;
    }
    return best;
}

//2.积分(*)

// 建积分表
static std::vector<std::vector<double>> buildSAT(const GrayImage& img) {
    int W = img.width, H = img.height;
    std::vector<std::vector<double>> SAT(H + 1, std::vector<double>(W + 1,0.0));
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++)
            SAT[y + 1][x + 1] = img.gray_data[y * W + x] + SAT[y][x + 1] + SAT[y + 1][x] - SAT[y][x];
    return SAT;
}

//查表求和
static double windowSum(const std::vector<std::vector<double>>& SAT, int x, int y, int w, int h) {
    return SAT[y + h][x + w] - SAT[y][x + w] - SAT[y + h][x] + SAT[y][x];
}

// 积分
ResultData nccMatchImp(const GrayImage& frame, const GrayImage& tmpl, double tau) {
    ResultData best;
    best.found = false;
    best.x = 0;
    best.y = 0;
    best.wth = tmpl.width;
    best.hgth = tmpl.height;
    best.score_NCC = -2.0;
    best.score_STATIC = 0.0;
    best.average_score = 0.0;

    if (tmpl.width > frame.width || tmpl.height > frame.height) {
        return best;
    }

    int W = frame.width, H = frame.height;
    int w = tmpl.width, h = tmpl.height;

    double n = (double)(w * h);
    double S_T = 0.0, S_TT = 0.0;
    for (int k = 0; k < w * h; k++) {
        double b = tmpl.gray_data[k];
        S_T  += b;
        S_TT += b * b;
    }

    std::vector<std::vector<double>> SAT1 = buildSAT(frame);//像素和表
    GrayImage sq;
    sq.width = W;
    sq.height = H;
    sq.gray_data = new double[W * H];
    for (int k = 0; k < W * H; k++) {
        sq.gray_data[k] = frame.gray_data[k] * frame.gray_data[k];//像素平方和表
    }
    std::vector<std::vector<double>> SAT2 = buildSAT(sq);
    delete[] sq.gray_data;

    //遍历所有位置
    for (int y = 0; y <= H - h; y++) {
        for (int x = 0; x <= W - w; x++) {
            double S_I  = windowSum(SAT1, x, y, w, h);
            double S_II = windowSum(SAT2, x, y, w, h);

            double S_IT = 0.0;
            for (int j = 0; j < h; j++) {
                for (int i = 0; i < w; i++) {
                    S_IT += frame.gray_data[(y + j) * W + (x + i)] * tmpl.gray_data[j * w + i];
                }
            }
            double numer = S_IT - S_I * S_T / n;
            double denom = std::sqrt((S_II - S_I * S_I / n) * (S_TT - S_T * S_T / n));
            double r = (denom < 1e-9) ? 0.0 : numer / denom;

            if (r > best.score_NCC) {
                best.score_NCC = r;
                best.x = x;
                best.y = y;
            }
        }
    }

    if (best.score_NCC >= tau) {
        best.found = true;
        best.average_score = best.score_NCC;
    }
    return best;
}
//3.金字塔(**)

// 模糊函数
static GrayImage halfImage(const GrayImage& src) {
    GrayImage out;
    out.width = src.width / 2;
    out.height = src.height / 2;
    out.gray_data = new double[out.width * out.height];
    for (int y = 0; y < out.height; y++)
        for (int x = 0; x < out.width; x++) {
            double s = src.gray_data[(2 * y) * src.width + (2 * x)]
                     + src.gray_data[(2 * y) * src.width + (2 * x + 1)]
                     + src.gray_data[(2 * y + 1) * src.width + (2 * x)]
                     + src.gray_data[(2 * y + 1) * src.width + (2 * x + 1)];
            out.gray_data[y * out.width + x] = s / 4.0;
        }
    return out;
}

ResultData nccMatchPyr(const GrayImage& frame, const GrayImage& tmpl, double tau) {
    ResultData best;
    best.found = false;
    best.x = 0;
    best.y = 0;
    best.wth = tmpl.width;
    best.hgth = tmpl.height;
    best.score_NCC = -2.0;
    best.score_STATIC = 0.0;
    best.average_score = 0.0;

    // 缩小
    if (tmpl.width < 8 || tmpl.height < 8 || frame.width < 2 || frame.height < 2) {
        return nccMatchImp(frame, tmpl, tau);//防止图片过小
    }

    GrayImage halfF = halfImage(frame);
    GrayImage halfT = halfImage(tmpl);

    //粗搜
    ResultData small = nccMatchImp(halfF, halfT, -2.0);
    int cx = small.x;int cy = small.y;
    delete[] halfF.gray_data;delete[] halfT.gray_data;

    int x1, x2, y1, y2;
    (0 < 2 * cx - 4) ? (x1 = 2 * cx - 4) : (x1 = 0);
    (frame.width - tmpl.width < 2 * cx + 4) ? (x2 = frame.width - tmpl.width) : (x2 = 2 * cx + 4);
    (0 < 2 * cy - 4) ? (y1 = 2 * cy - 4) : (y1 = 0);
    (frame.height - tmpl.height < 2 * cy + 4) ? (y2 = frame.height - tmpl.height) : (y2 = 2 * cy + 4);
    //聚焦
    for (int i = x1;i <= x2;i++){
        for (int j = y1;j <= y2;j++) {
            double r = nccScore(frame, tmpl, i, j);
            if (r > best.score_NCC) {
                best.score_NCC = r;
                best.x = i;
                best.y = j;
            }
        }
    }
    if (best.score_NCC >= tau) {
        best.found = true;
        best.average_score = best.score_NCC;
    }
    return best;
}