#include "Lib/includes.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>

// ============ 造图小工具 ============
// 空白灰度图制造
GrayImage makeImage(int w, int h, double fill) {
    GrayImage img;
    img.width = w;
    img.height = h;
    img.gray_data = new unsigned char[w * h];
    for (int k = 0; k < w * h; k++) img.gray_data[k] = static_cast<unsigned char>(fill);
    return img;
}
// 造图后释放
void freeImage(GrayImage& img) { delete[] img.gray_data; }
// 填充渐变灰度
void fillPattern(GrayImage& img, int x, int y, int w, int h, double base, double di, double dj) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            img.gray_data[(y + j) * img.width + (x + i)] = static_cast<unsigned char>(base + di * i + dj * j);
}
// 制造完整渐变图
GrayImage makeTemplate(int w, int h, double base, double di, double dj) {
    GrayImage t = makeImage(w, h, 0.0);
    fillPattern(t, 0, 0, w, h, base, di, dj);
    return t;
}

int g_pass = 0, g_fail = 0;
// 算法通过率计算
void CHECK(const char* name, const ResultData& got, bool expect_found, int ex, int ey, double min_score) {
    bool ok = (got.found == expect_found)
           && (got.x == ex) && (got.y == ey)
           && (got.score_NCC >= min_score - 1e-6);
    printf("[%s] %s  得到=(%d,%d) 期望=(%d,%d) 分数=%.4f found=%d\n",
           ok ? "PASS" : "FAIL", name,
           got.x, got.y, ex, ey, got.score_NCC, (int)got.found);
    if (ok) g_pass++; else g_fail++;
}

int main() {
    // 用例1:干净图,纹理方块在 (10,8)
    {
        GrayImage img = makeImage(20, 20, 0.0);
        fillPattern(img, 10, 8, 6, 4, 100.0, 20.0, 10.0);
        GrayImage t = makeTemplate(6, 4, 100.0, 20.0, 10.0);
        CHECK("用例1 干净图", nccMatchOri(img, t, 0.8), true, 10, 8, 0.999);
        freeImage(img); freeImage(t);
    }
    // 用例2:加噪声,仍应找到 (10,8)
    {
        srand(42);
        GrayImage img = makeImage(20, 20, 0.0);
        fillPattern(img, 10, 8, 6, 4, 100.0, 20.0, 10.0);
        for (int k = 0; k < 20 * 20; k++) img.gray_data[k] += (rand() % 11) - 5;
        GrayImage t = makeTemplate(6, 4, 100.0, 20.0, 10.0);
        CHECK("用例2 带噪声", nccMatchOri(img, t, 0.8), true, 10, 8, 0.9);
        freeImage(img); freeImage(t);
    }
    // 用例3:整图变亮 +50,分数仍是 1.0
    {
        GrayImage img = makeImage(20, 20, 50.0);
        fillPattern(img, 10, 8, 6, 4, 100.0, 20.0, 10.0);
        GrayImage t = makeTemplate(6, 4, 100.0, 20.0, 10.0);
        CHECK("用例3 光照变亮", nccMatchOri(img, t, 0.8), true, 10, 8, 0.999);
        freeImage(img); freeImage(t);
    }
    // 用例4:纯色图 → 判"未找到",不崩
    {
        GrayImage img = makeImage(20, 20, 50.0);
        GrayImage t = makeImage(6, 4, 50.0);
        CHECK("用例4 纯色图", nccMatchOri(img, t, 0.8), false, 0, 0, -2.0);
        freeImage(img); freeImage(t);
    }
    // 用例5:边界——纹理方块贴在右下角 (15,16)
    {
        GrayImage img = makeImage(20, 20, 0.0);
        fillPattern(img, 15, 16, 5, 4, 80.0, 15.0, 8.0);
        GrayImage t = makeTemplate(5, 4, 80.0, 15.0, 8.0);
        CHECK("用例5 右下角边界", nccMatchOri(img, t, 0.8), true, 15, 16, 0.999);
        freeImage(img); freeImage(t);
    }
    // 用例6:模板比帧还大 → "未找到",不崩
    {
        GrayImage img = makeImage(20, 20, 0.0);
        GrayImage t = makeTemplate(30, 30, 1.0, 0.0, 0.0);
        CHECK("用例6 模板过大", nccMatchOri(img, t, 0.8), false, 0, 0, -2.0);
        freeImage(img); freeImage(t);
    }
    // 用例7:积分图版与朴素版同图同模板,结果必须一致(且分数必须在 [-1,1])
    {
        GrayImage img = makeImage(20, 20, 0.0);
        fillPattern(img, 10, 8, 6, 4, 100.0, 20.0, 10.0);
        GrayImage t = makeTemplate(6, 4, 100.0, 20.0, 10.0);
        ResultData r = nccMatchImp(img, t, 0.8);
        bool score_ok = r.score_NCC >= 0.999 && r.score_NCC <= 1.001;   // 分数必须落在合法范围
        printf("[%s] 用例7 积分图版  得到=(%d,%d) 期望=(10,8) 分数=%.4f found=%d\n",
               (r.found && r.x == 10 && r.y == 8 && score_ok) ? "PASS" : "FAIL",
               r.x, r.y, r.score_NCC, (int)r.found);
        if (r.found && r.x == 10 && r.y == 8 && score_ok) g_pass++; else g_fail++;
        freeImage(img); freeImage(t);
    }
    // 用例8:结构化随机对拍——噪声背景 + 随机位置贴目标块,三个版本必须都命中
    {
        srand(2026);
        bool ok = true;
        for (int trial = 0; trial < 20; trial++) {
            GrayImage img = makeImage(30, 30, 0.0);
            for (int k = 0; k < 30 * 30; k++) img.gray_data[k] = (unsigned char)(rand() % 51);  // 噪声背景 0~50
            int px = rand() % (30 - 10);   // 随机目标位置
            int py = rand() % (30 - 8);
            fillPattern(img, px, py, 10, 8, 100.0, 20.0, 10.0);          // 贴目标块
            GrayImage t = makeTemplate(10, 8, 100.0, 20.0, 10.0);

            ResultData a = nccMatchOri(img, t, 0.6);
            ResultData b = nccMatchImp(img, t, 0.6);
            ResultData c = nccMatchPyr(img, t, 0.6);
            bool good = true;
            ResultData* rr[3] = { &a, &b, &c };
            for (int v = 0; v < 3; v++)
                if (!(rr[v]->found && rr[v]->x == px && rr[v]->y == py &&
                      std::fabs(rr[v]->score_NCC - 1.0) < 1e-3))
                    good = false;
            if (!good) {
                ok = false;
                printf("    第 %d 组: 目标=(%d,%d) Ori(%d,%d,%.4f) Imp(%d,%d,%.4f) Pyr(%d,%d,%.4f)\n",
                       trial, px, py,
                       a.x, a.y, a.score_NCC, b.x, b.y, b.score_NCC, c.x, c.y, c.score_NCC);
            }
            freeImage(img); freeImage(t);
        }
        printf("[%s] 用例8 结构化随机对拍(20组, 三版本一致)\n", ok ? "PASS" : "FAIL");
        if (ok) g_pass++; else g_fail++;
    }
    // 用例9:金字塔版(大模板,走真正的粗搜+精搜路径)
    {
        GrayImage img = makeImage(24, 24, 0.0);
        fillPattern(img, 8, 6, 12, 10, 100.0, 20.0, 10.0);
        GrayImage t = makeTemplate(12, 10, 100.0, 20.0, 10.0);
        ResultData r = nccMatchPyr(img, t, 0.8);
        bool score_ok = r.score_NCC >= 0.999 && r.score_NCC <= 1.001;
        printf("[%s] 用例9 金字塔版  得到=(%d,%d) 期望=(8,6) 分数=%.4f found=%d\n",
               (r.found && r.x == 8 && r.y == 6 && score_ok) ? "PASS" : "FAIL",
               r.x, r.y, r.score_NCC, (int)r.found);
        if (r.found && r.x == 8 && r.y == 6 && score_ok) g_pass++; else g_fail++;
        freeImage(img); freeImage(t);
    }


    printf("\n总计: %d 通过, %d 失败\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}
