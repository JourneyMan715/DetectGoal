#ifdef _WIN32
// windows.h 要在 Lib/includes.hpp 之前包含：
// includes.hpp 里的 data_structure.hpp 有 using namespace std，之后再解析 windows 头文件会
// 与 std::byte 冲突（C2872）。NOMINMAX 用于避免 min/max 宏破坏 std::min/std::max。
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#ifdef _MSC_VER
#pragma comment(lib, "comdlg32.lib")   // GetOpenFileNameW 需要
#endif
#endif

#include "Lib/includes.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

static double ElapsedMs(const std::chrono::steady_clock::time_point& t0){
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

// ============================================================================
//  文件选择：Windows 原生「打开文件」对话框
// ============================================================================
#ifdef _WIN32
static const wchar_t kImageFilterW[] =
    L"图片文件 (*.png;*.jpg;*.jpeg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0所有文件 (*.*)\0*.*\0";
static const wchar_t kVideoFilterW[] =
    L"视频文件 (*.mp4;*.avi;*.mov;*.mkv)\0*.mp4;*.avi;*.mov;*.mkv\0所有文件 (*.*)\0*.*\0";

// UTF-8 -> 宽字符
static std::wstring Utf8ToWide(const std::string& s){
    if (s.empty()) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 1) return std::wstring();
    std::wstring w(static_cast<size_t>(n - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], n);
    return w;
}

// 宽字符路径 -> 系统 ANSI 编码（OpenCV 的 imread / VideoCapture 用窄字符路径，按 ANSI 解释）
static std::string WideToAcp(const std::wstring& w){
    if (w.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return std::string();
    std::string s(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_ACP, 0, w.c_str(), -1, &s[0], n, nullptr, nullptr);
    return s;
}

// 弹出 Windows 原生「打开」对话框，返回所选文件路径；取消返回空串
static std::string PickFile(const wchar_t* title, const wchar_t* filter,
                            const std::string& initialDir,
                            const std::string& initialFile){
    std::vector<wchar_t> fileName(MAX_PATH, L'\0');
    if (!initialFile.empty()){
        const std::wstring wInit = Utf8ToWide(initialFile);
        const size_t n = (std::min)(wInit.size(), static_cast<size_t>(MAX_PATH - 1));
        for (size_t i = 0; i < n; ++i) fileName[i] = wInit[i];
    }

    // 初始目录转成绝对路径（相对路径在对话框里可能定位不到）
    std::wstring wDir = Utf8ToWide(initialDir);
    if (!wDir.empty() && !(wDir.size() >= 2 && wDir[1] == L':')){
        wchar_t cwd[MAX_PATH] = {0};
        if (GetCurrentDirectoryW(MAX_PATH, cwd) > 0){
            std::wstring abs(cwd);
            if (!abs.empty() && abs.back() != L'\\') abs += L'\\';
            abs += wDir;
            wDir = abs;
        }
    }
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = fileName.data();
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrInitialDir = wDir.empty() ? nullptr : wDir.c_str();
    ofn.lpstrTitle = title;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;

    if (!GetOpenFileNameW(&ofn)) return std::string();
    return WideToAcp(std::wstring(fileName.data()));
}

// 弹出 Windows 原生「打开」对话框（可多选），返回所选文件列表；取消返回空列表
static std::vector<std::string> PickFiles(const wchar_t* title, const wchar_t* filter,
                                          const std::string& initialDir,
                                          const std::string& initialFile){
    std::vector<wchar_t> fileName(32 * 1024, L'\0');   // 多选需要较大的缓冲区
    if (!initialFile.empty()){
        const std::wstring wInit = Utf8ToWide(initialFile);
        const size_t n = (std::min)(wInit.size(), fileName.size() - 1);
        for (size_t i = 0; i < n; ++i) fileName[i] = wInit[i];
    }
    std::wstring wDir = Utf8ToWide(initialDir);
    if (!wDir.empty() && !(wDir.size() >= 2 && wDir[1] == L':')){
        wchar_t cwd[MAX_PATH] = {0};
        if (GetCurrentDirectoryW(MAX_PATH, cwd) > 0){
            std::wstring abs(cwd);
            if (!abs.empty() && abs.back() != L'\\') abs += L'\\';
            abs += wDir;
            wDir = abs;
        }
    }

    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr;
    ofn.lpstrFilter = filter;
    ofn.lpstrFile = fileName.data();
    ofn.nMaxFile = static_cast<DWORD>(fileName.size());
    ofn.lpstrInitialDir = wDir.empty() ? nullptr : wDir.c_str();
    ofn.lpstrTitle = title;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
                OFN_ALLOWMULTISELECT | OFN_EXPLORER;

    if (!GetOpenFileNameW(&ofn)) return std::vector<std::string>();

    std::vector<std::string> picked;
    const wchar_t* p = fileName.data();
    const std::wstring first = p;
    p += first.size() + 1;
    if (*p == L'\0'){
        picked.push_back(WideToAcp(first));         // 只选了一个文件：buffer 是完整路径
        return picked;
    }
    std::wstring dir = first;                       // 多选：第一段是目录
    if (!dir.empty() && dir.back() != L'\\' && dir.back() != L'/'){
        dir += L'\\';
    }
    while (*p != L'\0'){
        const std::wstring name = p;
        picked.push_back(WideToAcp(dir + name));
        p += name.size() + 1;
    }
    return picked;
}
#else
static std::string PickFile(const wchar_t*, const wchar_t*,
                            const std::string&,
                            const std::string& initialFile){
    return initialFile;
}
static std::vector<std::string> PickFiles(const wchar_t*, const wchar_t*,
                                          const std::string&,
                                          const std::string& initialFile){
    std::vector<std::string> v;
    if (!initialFile.empty()) v.push_back(initialFile);
    return v;
}
#endif

// ============================================================================
//  主程序：模式选择 + 各模式入口
//  1. 图片找目标（NCC + BC）
//  2. 视频 NCC（原版转换，仅 NCC）
//  3. 视频 NCC + 卡尔曼滤波（预留）
//  4. 视频 NCC（fast 转换，仅 NCC）
//  5. 视频 NCC + BC（原版转换）
//  6. 视频 NCC + BC（fast 转换）
//  7. 视频 NCC（原版转换）+ 后台校验线程
//  8. 视频 NCC（fast 转换）+ 后台校验线程
//  9. 视频多目标追踪（原版转换，NCC；每个目标单独一组参考）
//  10. 视频多目标追踪（fast 转换，NCC；每个目标单独一组参考）
//  11. 综合：多目标（每组参考）+ BC + 后台校验（fast）
// ============================================================================


// ----------------------------------------------------------------------------
// 模式 1：单张图片找目标
// 读原图 + 模板图 -> 转灰度 -> NCC 全图搜索 -> 候选框彩色直方图验证 -> 画框显示
// ----------------------------------------------------------------------------
static int RunImageMode(const std::string& imagePath, const std::string& tmplPath){
    cv::Mat srcMat = cv::imread(imagePath);
    cv::Mat tmplMat = cv::imread(tmplPath);
    if (srcMat.empty()){
        std::cerr << "无法读取原图: " << imagePath << std::endl;
        return 1;
    }
    if (tmplMat.empty()){
        std::cerr << "无法读取模板图: " << tmplPath << std::endl;
        return 1;
    }

    GrayImage frameGray = convert_to_gray(srcMat);
    GrayImage tmplGray = convert_to_gray(tmplMat);
    ColorImage frameColor = convert_to_color(srcMat);
    ColorImage tmplColor = convert_to_color(tmplMat);

    const double kNccTau = 0.9;    // NCC 阈值
    const double kHistTau = 0.5;   // 颜色直方图 BC 阈值

    ResultData result = nccMatchOri(frameGray, tmplGray, kNccTau);

    double histScore = 0.0;
    if (result.found){
        // 在候选框位置从原彩图中裁剪，与彩色模板比较
        ColorImage candidate = FastCropColor(
            frameColor, result.x, result.y, result.wth, result.hgth);
        histScore = FastCompareColorHist(candidate, tmplColor);
        ReleaseColor(candidate);

        result.score_STATIC = histScore;
        if (histScore < kHistTau) result.found = false;
    }

    std::cout << "---- 模式 1: 图片找目标 ----" << std::endl;
    std::cout << "原图: " << imagePath << " (" << srcMat.cols << "x" << srcMat.rows << ")" << std::endl;
    std::cout << "模板: " << tmplPath << " (" << tmplMat.cols << "x" << tmplMat.rows << ")" << std::endl;
    std::cout << "NCC 分数: " << result.score_NCC
              << "  直方图 BC: " << histScore
              << "  位置: (" << result.x << "," << result.y << ")"
              << "  大小: " << result.wth << "x" << result.hgth
              << "  结果: " << (result.found ? "找到" : "未找到") << std::endl;

    cv::Mat vis = srcMat.clone();
    DrawResult(vis, result);
    cv::imshow("Mode 1 - image match", vis);
    cv::waitKey(5000);
    cv::destroyAllWindows();

    ReleaseGray(frameGray);
    ReleaseGray(tmplGray);
    ReleaseColor(frameColor);
    ReleaseColor(tmplColor);
    return 0;
}

// ----------------------------------------------------------------------------
// 公共工具：多尺度 NCC 搜索、颜色直方图验证
// ----------------------------------------------------------------------------

// 对所有模板并行做 NCC，返回每个模板的结果（坐标未加偏移；模板比图大时 score=-2）
static std::vector<ResultData> SearchAllTemplates(const GrayImage& gray,
                                                  const std::vector<GrayImage>& tmpls,
                                                  double tau){
    const size_t n = tmpls.size();
    std::vector<ResultData> results(n);
    std::vector<std::thread> workers;
    workers.reserve(n);
    for (size_t i = 0; i < n; ++i){
        const GrayImage& t = tmpls[i];
        if (t.width > gray.width || t.height > gray.height){
            results[i].score_NCC = -2.0;
            continue;
        }
        workers.emplace_back([&gray, &tmpls, &results, i, tau]{
            results[i] = nccMatchImp(gray, tmpls[i], tau);
        });
    }
    for (size_t i = 0; i < workers.size(); ++i) workers[i].join();
    return results;
}

// 取所有模板中得分最高者（坐标换算到整帧），并给出尺度与参考 id
static ResultData PickBest(const std::vector<ResultData>& results,
                           const std::vector<double>& scales,
                           const std::vector<int>& refIds,
                           int offX, int offY,
                           double& bestScale, int& bestRef){
    ResultData best;
    best.score_NCC = -2.0;
    bestScale = 0.0;
    bestRef = -1;
    for (size_t i = 0; i < results.size(); ++i){
        if (results[i].score_NCC > best.score_NCC){
            best = results[i];
            bestScale = scales[i];
            bestRef = refIds[i];
        }
    }
    best.x += offX;
    best.y += offY;
    return best;
}

// 某个参考在本帧所有模板中的最高分（模板迟滞比较用）
static double RefBestScore(const std::vector<ResultData>& results,
                           const std::vector<int>& refIds, int refId){
    double best = -2.0;
    for (size_t i = 0; i < results.size(); ++i){
        if (refIds[i] == refId && results[i].score_NCC > best) best = results[i].score_NCC;
    }
    return best;
}

// [方案 D] 模板迟滞：全局最优若不是当前参考，需比当前参考分数高出 switchMargin 才允许切换，
// 否则退回当前参考内的最优结果；currentRef < 0 时不做限制。
static ResultData ApplyTemplateHysteresis(const std::vector<ResultData>& results,
                                          const std::vector<double>& scales,
                                          const std::vector<int>& refIds,
                                          int offX, int offY,
                                          int currentRef, double switchMargin,
                                          double& usedScale, int& usedRef){
    ResultData g;
    g.score_NCC = -2.0;
    usedScale = 0.0;
    usedRef = -1;
    for (size_t i = 0; i < results.size(); ++i){
        if (results[i].score_NCC > g.score_NCC){
            g = results[i];
            usedScale = scales[i];
            usedRef = refIds[i];
        }
    }
    if (currentRef >= 0 && usedRef != currentRef){
        const double curBest = RefBestScore(results, refIds, currentRef);
        if (g.score_NCC < curBest + switchMargin){
            ResultData cb;
            cb.score_NCC = -2.0;
            double cbScale = 0.0;
            for (size_t i = 0; i < results.size(); ++i){
                if (refIds[i] == currentRef && results[i].score_NCC > cb.score_NCC){
                    cb = results[i];
                    cbScale = scales[i];
                }
            }
            usedRef = currentRef;
            usedScale = cbScale;
            cb.x += offX;
            cb.y += offY;
            return cb;
        }
    }
    g.x += offX;
    g.y += offY;
    return g;
}

// 候选框的颜色直方图巴氏系数（BC）：从彩色帧裁剪候选框，与彩色模板比较
static double ComputeHistBC(const cv::Mat& frame, const ColorImage& tmplColor,
                            const ResultData& r){
    if (!r.found) return 0.0;
    const int x = (std::max)(0, r.x);
    const int y = (std::max)(0, r.y);
    const int w = (std::min)(r.wth, frame.cols - x);
    const int h = (std::min)(r.hgth, frame.rows - y);
    if (w <= 0 || h <= 0) return 0.0;
    const cv::Mat sub = frame(cv::Rect(x, y, w, h));
    ColorImage cand = convert_to_color(sub);
    const double bc = FastCompareColorHist(cand, tmplColor);
    ReleaseColor(cand);
    return bc;
}

// ----------------------------------------------------------------------------
// 视频逐帧多尺度 NCC（模式 2 / 4 / 5 / 6 共用）
//   useFast = false：原版 convert_to_gray / CropGrayTemplate（模式 2 / 5）
//   useFast = true ：optimize.cpp 的 Fast* 函数（模式 4 / 6）
//   useHist = false：只用 NCC 判定（模式 2 / 4）
//   useHist = true ：NCC + 颜色直方图 BC 验证（模式 5 / 6）
//
// 针对“目标丢失 / 重新捕获 / 阈值难设”的改进：
//   1. 状态机：SEARCH（丢失重捕） / TRACK（跟踪）
//   2. 每帧最多一次搜索：ROI 扩大跨帧进行，避免单帧卡顿
//   3. SEARCH 低频全图粗搜（降采样 0.5）→ 原分辨率 ROI 精搜确认
//   4. TRACK 用低阈值 + 颜色直方图验证；SEARCH 用高阈值 + 连续确认
//   5. [实验 A] SEARCH 搜索间隔退避：3 → 6 → 12（有候选后重置）
//   6. [实验 B] 粗搜与精搜拆到两帧：本帧粗搜候选，下一帧原分辨率精搜
//   7. [实验 C] 中心速度外推 + 自适应 margin（基础 80→40）
//   8. [多参考] 同一目标可输入 N 张参考（尺寸/视角可不同）；方案 D：模板迟滞 + 时序一致性
// ----------------------------------------------------------------------------
static int RunVideoTrack(const std::string& videoPath,
                         const std::vector<std::string>& tmplPaths,
                         bool useFast, bool useHist, bool useBg){
    cv::VideoCapture cap(videoPath);
    if (!cap.isOpened()){
        std::cerr << "无法打开视频: " << videoPath << std::endl;
        return 1;
    }
    if (tmplPaths.empty()){
        std::cerr << "没有参考模板" << std::endl;
        return 1;
    }
    // 读取全部参考模板（数量 = 输入图片数量；尺寸/视角可以不一致）
    std::vector<cv::Mat> tmplMats;
    for (size_t r = 0; r < tmplPaths.size(); ++r){
        cv::Mat m = cv::imread(tmplPaths[r]);
        if (m.empty()){
            std::cerr << "无法读取模板图: " << tmplPaths[r] << std::endl;
            return 1;
        }
        tmplMats.push_back(m);
    }

    // ---- 状态机 / 阈值参数 ----
    const double kNccTauTrack   = 0.6;   // 跟踪态 NCC 阈值（ROI 小，放松一点不易丢）
    const double kNccTauAcquire = 0.80;   // 重捕确认阈值（高，防误锁）
    const double kHistTau       = 0.60;   // 颜色直方图 BC 阈值
    const int    kConfirmFrames = 2;      // SEARCH 需要连续确认的搜索次数
    const int    kMaxMissFrames = 5;      // TRACK 连续丢失帧数 → 进入 SEARCH
    const int    kRoiMargin     = 40;     // ROI 基础外扩像素（[实验 C] 速度预测后从 80 收紧）
    const double kMarginPerSpeed = 2.0;   // [实验 C] 每 1 px/帧 的速度，margin 增加 2 px
    const double kVelocityAlpha  = 0.5;   // [实验 C] 速度平滑系数（0~1，越大越跟手）
    const int    kRoiMarginMax  = 640;    // ROI 外扩上限
    const int    kSearchEvery   = 3;      // SEARCH 初始搜索间隔（帧）
    const int    kSearchEveryMax = 12;    // [实验 A] 退避上限：连续没候选时间隔翻倍，最大 12 帧
    const double kCoarseScale   = 0.5;    // SEARCH 全图粗搜缩放
    const double kCoarseTau     = 0.45;   // 粗搜候选阈值
    const double kSwitchMargin  = 0.08;   // [方案 D] 切换参考模板需比当前参考高出的分数
    const int    kBgEvery      = 50;     // [后台校验] TRACK 时每几帧投递一次全图粗搜
    const double kBgStrongTau  = 0.70;   // [后台校验] 强候选阈值（粗搜分数）
    const int    kBgMaxAge     = 60;     // [后台校验] 结果太旧（帧差）则丢弃

    // ---- 多参考模板：每个参考各自一套正常尺度 + 粗搜尺度（尺寸/视角可以不一致） ----
    std::vector<GrayImage> tmplScales;        // 展平：N 参考 × 尺度
    std::vector<double> scaleValues;
    std::vector<int> refIds;
    std::vector<GrayImage> tmplCoarseScales;
    std::vector<double> coarseScaleValues;
    std::vector<int> coarseRefIds;
    std::vector<ColorImage> tmplColors;
    const int kScaleCount = static_cast<int>(sizeof(scales_arr) / sizeof(scales_arr[0]));
    for (size_t r = 0; r < tmplMats.size(); ++r){
        GrayImage tg = convert_to_gray(tmplMats[r]);
        tmplColors.push_back(convert_to_color(tmplMats[r]));
        for (int i = 0; i < kScaleCount; ++i){
            GrayImage t = ResizeGrayImage(tg, scales_arr[i]);
            if (t.width >= 2 && t.height >= 2){
                tmplScales.push_back(t);
                scaleValues.push_back(scales_arr[i]);
                refIds.push_back(static_cast<int>(r));
            } else {
                ReleaseGray(t);
            }
            GrayImage c = ResizeGrayImage(tg, scales_arr[i] * kCoarseScale);
            if (c.width >= 2 && c.height >= 2){
                tmplCoarseScales.push_back(c);
                coarseScaleValues.push_back(scales_arr[i]);
                coarseRefIds.push_back(static_cast<int>(r));
            } else {
                ReleaseGray(c);
            }
        }
        ReleaseGray(tg);
    }

    std::string modeTitle;
    std::string winTitle;
    if (useBg){
        modeTitle = useFast ? "模式 8: 视频逐帧多尺度 NCC（fast，仅 NCC）+ 后台校验线程"
                            : "模式 7: 视频逐帧多尺度 NCC（原版，仅 NCC）+ 后台校验线程";
        winTitle  = useFast ? "Mode 8 - video multi-scale NCC (fast) + bg verify"
                            : "Mode 7 - video multi-scale NCC (original) + bg verify";
    } else if (!useFast && !useHist){
        modeTitle = "模式 2: 视频逐帧多尺度 NCC（原版，仅 NCC）";
        winTitle  = "Mode 2 - video multi-scale NCC (original)";
    } else if (useFast && !useHist){
        modeTitle = "模式 4: 视频逐帧多尺度 NCC（fast，仅 NCC）";
        winTitle  = "Mode 4 - video multi-scale NCC (fast)";
    } else if (!useFast && useHist){
        modeTitle = "模式 5: 视频逐帧多尺度 NCC + BC（原版）";
        winTitle  = "Mode 5 - video multi-scale NCC + BC (original)";
    } else {
        modeTitle = "模式 6: 视频逐帧多尺度 NCC + BC（fast）";
        winTitle  = "Mode 6 - video multi-scale NCC + BC (fast)";
    }
    std::cout << "---- " << modeTitle << " ----" << std::endl;
    std::cout << "视频: " << videoPath << std::endl;
    std::cout << "参考模板: " << tmplPaths.size() << " 张" << std::endl;
    for (size_t r = 0; r < tmplPaths.size(); ++r){
        std::cout << "  [" << r << "] " << tmplPaths[r]
                  << " (" << tmplMats[r].cols << "x" << tmplMats[r].rows << ")" << std::endl;
    }

    enum class State { SEARCH, TRACK };
    State state = State::SEARCH;
    ResultData prevResult;   // 最近一次确认的目标
    int currentRef = -1;     // [方案 D] 当前使用的参考 id（模板迟滞）
    int bgMismatch = 0;      // [后台校验] TRACK 下后台强候选与当前框不一致的连续次数
    // [实验 C] 速度预测：上一次确认框中心 + 速度（像素/帧）
    double lastCx = 0.0, lastCy = 0.0;
    double velX = 0.0, velY = 0.0;
    bool haveVelocity = false;
    int margin = kRoiMargin; // TRACK 下当前 ROI 外扩
    int lostCount = 0;       // TRACK 下连续丢失帧数
    int confirmCount = 0;    // SEARCH 下连续确认次数
    // [实验 A] SEARCH 搜索间隔退避：3 → 6 → 12（有候选后重置）
    int searchInterval = kSearchEvery;
    int nextSearchFrame = 0;
    // [实验 B] 粗搜 / 精搜拆到两帧：本帧粗搜得到候选，下一帧再做原分辨率精搜
    ResultData pendingCand;
    int pendingMargin = kRoiMargin;
    bool hasPending = false;

    // ---- [后台校验] 全图粗搜线程：只确认 / 加速重捕，不直接改主框 ----
    std::mutex bgMutex;
    std::condition_variable bgCv;
    std::atomic<bool> bgStop{false};
    struct BgJob { bool has = false; int frameIndex = -1; cv::Mat frame; };
    struct BgResult { bool has = false; int frameIndex = -1; ResultData res; double scale = 0.0; int ref = -1; };
    BgJob bgJob;
    BgResult bgResult;
    bool bgResultNew = false;
    std::thread bgThread;
    {
        bgThread = std::thread([&]{
            for (;;){
                BgJob job;
                {
                    std::unique_lock<std::mutex> lk(bgMutex);
                    bgCv.wait(lk, [&]{ return bgStop.load() || bgJob.has; });
                    if (bgStop.load() && !bgJob.has) break;
                    job = std::move(bgJob);
                    bgJob = BgJob();
                }
                // 整帧灰度 → 0.5 缩放 → 全部参考的全部粗搜尺度
                GrayImage frameGray = useFast ? FastGrayFromMat(job.frame) : convert_to_gray(job.frame);
                GrayImage coarseFrame = ResizeGrayImage(frameGray, kCoarseScale);
                ReleaseGray(frameGray);
                std::vector<ResultData> all = SearchAllTemplates(coarseFrame, tmplCoarseScales, kCoarseTau);
                ReleaseGray(coarseFrame);
                double bs = 0.0;
                int br = -1;
                ResultData best = PickBest(all, coarseScaleValues, coarseRefIds, 0, 0, bs, br);
                {
                    std::lock_guard<std::mutex> lk(bgMutex);
                    bgResult.has = true;
                    bgResult.frameIndex = job.frameIndex;
                    bgResult.res = best;
                    bgResult.scale = bs;
                    bgResult.ref = br;
                    bgResultNew = true;
                }
            }
        });
    }

    cv::Mat frame;
    int frameIndex = 0;
    while (cap.read(frame)){
        ResultData out;
        out.score_NCC = -2.0;
        bool didVerify = false;   // out 来自一次原分辨率验证搜索（TRACK ROI / SEARCH 精搜）
        bool didCoarse = false;   // 本帧做了 SEARCH 全图粗搜
        bool usedRoi = false;
        int usedMargin = 0;
        double bestScale = 0.0;
        int usedRef = -1;         // 本帧结果来自哪个参考（方案 D）
        double histScore = 0.0;
        ResultData coarseOut;

        // [后台校验] 非阻塞取回后台结果
        bool bgGot = false;
        ResultData bgRes;
        double bgScale = 0.0;
        int bgRef = -1;
        int bgFrame = -1;
        {
            std::lock_guard<std::mutex> lk(bgMutex);
            if (bgResultNew){
                bgResultNew = false;
                if (frameIndex - bgResult.frameIndex <= kBgMaxAge){
                    bgGot = true;
                    bgRes = bgResult.res;
                    bgScale = bgResult.scale;
                    bgRef = bgResult.ref;
                    bgFrame = bgResult.frameIndex;
                }
            }
        }

        if (state == State::TRACK){
            // ---- TRACK：单次 ROI 搜索（扩大留到下一帧） ----
            // [实验 C] 用「上一帧中心 + 速度」预测本帧中心，ROI 围绕预测中心
            ResultData predicted = prevResult;
            predicted.x = static_cast<int>(lastCx + velX - prevResult.wth * 0.5);
            predicted.y = static_cast<int>(lastCy + velY - prevResult.hgth * 0.5);
            int rx, ry, rw, rh;
            if (MakeRoiRect(predicted, frame.cols, frame.rows, margin, rx, ry, rw, rh)){
                GrayImage roiGray;
                GrayImage frameGray;
                if (useFast){
                    roiGray = FastGrayFromMatRegion(frame, rx, ry, rw, rh);
                } else {
                    frameGray = convert_to_gray(frame);
                    roiGray = CropGrayTemplate(frameGray, rx, ry, rw, rh);
                }
                std::vector<ResultData> rAll = SearchAllTemplates(roiGray, tmplScales, kNccTauTrack);
                out = ApplyTemplateHysteresis(rAll, scaleValues, refIds, rx, ry,
                                              currentRef, kSwitchMargin, bestScale, usedRef);
                ReleaseGray(roiGray);
                if (!useFast) ReleaseGray(frameGray);
                usedRoi = true;
                usedMargin = margin;
                didVerify = true;
            }
        } else if (hasPending){
            // ---- 上一帧候选：本帧做原分辨率精搜 ----
            hasPending = false;
            int rx, ry, rw, rh;
            if (MakeRoiRect(pendingCand, frame.cols, frame.rows, pendingMargin, rx, ry, rw, rh)){
                GrayImage roiGray;
                GrayImage frameGray;
                if (useFast){
                    roiGray = FastGrayFromMatRegion(frame, rx, ry, rw, rh);
                } else {
                    frameGray = convert_to_gray(frame);
                    roiGray = CropGrayTemplate(frameGray, rx, ry, rw, rh);
                }
                std::vector<ResultData> rAll = SearchAllTemplates(roiGray, tmplScales, kNccTauAcquire);
                out = ApplyTemplateHysteresis(rAll, scaleValues, refIds, rx, ry,
                                              currentRef, kSwitchMargin, bestScale, usedRef);
                ReleaseGray(roiGray);
                if (!useFast) ReleaseGray(frameGray);
                usedRoi = true;
                usedMargin = pendingMargin;
                didVerify = true;
            }
        } else if (frameIndex == 0){
            // ---- SEARCH：仅首帧做一次同步全图粗搜；之后全图搜索交给后台线程（避免单帧卡顿） ----
            GrayImage frameGray = useFast ? FastGrayFromMat(frame) : convert_to_gray(frame);
            GrayImage coarseFrame = ResizeGrayImage(frameGray, kCoarseScale);
            std::vector<ResultData> cAll = SearchAllTemplates(coarseFrame, tmplCoarseScales, kCoarseTau);
            int coarseRef = -1;
            coarseOut = PickBest(cAll, coarseScaleValues, coarseRefIds, 0, 0, bestScale, coarseRef);
            ReleaseGray(coarseFrame);
            ReleaseGray(frameGray);
            didCoarse = true;

            if (coarseOut.found){
                pendingCand.x = static_cast<int>(coarseOut.x / kCoarseScale);
                pendingCand.y = static_cast<int>(coarseOut.y / kCoarseScale);
                pendingCand.wth = static_cast<int>(coarseOut.wth / kCoarseScale);
                pendingCand.hgth = static_cast<int>(coarseOut.hgth / kCoarseScale);
                pendingCand.score_NCC = coarseOut.score_NCC;
                pendingMargin = kRoiMargin;
                hasPending = true;
                // [修正] 有候选先不改间隔：等下一帧精搜验证通过再重置
            } else {
                searchInterval *= 2;                // 没候选：退避 3→6→12
                if (searchInterval > kSearchEveryMax) searchInterval = kSearchEveryMax;
            }
            nextSearchFrame = frameIndex + searchInterval;
        }

        // ---- 颜色直方图二次验证（[测试] 暂时关闭，仅 NCC） + 状态迁移 ----
        if (useHist && didVerify && usedRef >= 0){
            histScore = ComputeHistBC(frame, tmplColors[static_cast<size_t>(usedRef)], out);
            out.score_STATIC = histScore;
            if (histScore < kHistTau) out.found = false;
        }

        if (state == State::TRACK){
            if (out.found){
                // [实验 C] 更新中心 / 速度（EMA 平滑），按速度自适应 margin
                const double cx = out.x + out.wth * 0.5;
                const double cy = out.y + out.hgth * 0.5;
                if (haveVelocity){
                    velX = kVelocityAlpha * (cx - lastCx) + (1.0 - kVelocityAlpha) * velX;
                    velY = kVelocityAlpha * (cy - lastCy) + (1.0 - kVelocityAlpha) * velY;
                } else {
                    velX = 0.0;
                    velY = 0.0;
                }
                lastCx = cx;
                lastCy = cy;
                haveVelocity = true;
                prevResult = out;
                currentRef = usedRef;      // [方案 D] 跟踪成功则更新当前参考
                lostCount = 0;
                const double speed = std::sqrt(velX * velX + velY * velY);
                margin = kRoiMargin + static_cast<int>(speed * kMarginPerSpeed);
                if (margin > kRoiMarginMax) margin = kRoiMarginMax;
            } else if (didVerify){
                ++lostCount;
                margin *= 2;
                if (margin > kRoiMarginMax || lostCount >= kMaxMissFrames){
                    state = State::SEARCH;
                    margin = kRoiMargin;
                    lostCount = 0;
                    confirmCount = 0;
                    hasPending = false;
                    haveVelocity = false;
                    velX = 0.0;
                    velY = 0.0;
                    searchInterval = kSearchEvery;
                    nextSearchFrame = frameIndex + searchInterval;
                }
            } else {
                // TRACK 下没做成 ROI 搜索（极端几何情况）→ 回到 SEARCH
                state = State::SEARCH;
                margin = kRoiMargin;
                lostCount = 0;
                confirmCount = 0;
                haveVelocity = false;
                velX = 0.0;
                velY = 0.0;
                searchInterval = kSearchEvery;
                nextSearchFrame = frameIndex + searchInterval;
            }
        } else if (didVerify){
            if (out.found){
                ++confirmCount;
                searchInterval = kSearchEvery;          // [修正] 精搜验证通过才重置退避
                if (confirmCount >= kConfirmFrames){
                    state = State::TRACK;
                    prevResult = out;
                    currentRef = usedRef;      // [方案 D] 重捕确认后更新当前参考
                    lastCx = out.x + out.wth * 0.5;
                    lastCy = out.y + out.hgth * 0.5;
                    velX = 0.0;
                    velY = 0.0;
                    haveVelocity = true;
                    margin = kRoiMargin;
                    lostCount = 0;
                    confirmCount = 0;
                    searchInterval = kSearchEvery;
                } else {
                    // 第一次确认通过后，下一帧用同一框做一次局部复核（不必再做全图搜索）
                    pendingCand = out;
                    pendingMargin = kRoiMargin;
                    hasPending = true;
                }
            } else {
                confirmCount = 0;
                searchInterval *= 2;                    // [修正] 精搜失败也退避 3→6→12
                if (searchInterval > kSearchEveryMax) searchInterval = kSearchEveryMax;
                nextSearchFrame = frameIndex + searchInterval;
            }
        }

        // ---- [后台校验] 对照主状态：SEARCH 时提供候选；TRACK 时做一致性校验 ----
        if (bgGot){
            // 后台结果是旧帧：按当前目标的运动速度外推到当前帧（迟到补偿）
            const int bgAge = frameIndex - bgFrame;
            ResultData cand = bgRes;
            cand.x = static_cast<int>(bgRes.x / kCoarseScale + velX * bgAge);
            cand.y = static_cast<int>(bgRes.y / kCoarseScale + velY * bgAge);
            cand.wth = static_cast<int>(bgRes.wth / kCoarseScale);
            cand.hgth = static_cast<int>(bgRes.hgth / kCoarseScale);
            const char* bgTag = "";
            if (state == State::TRACK){
                const double c1x = prevResult.x + prevResult.wth * 0.5;
                const double c1y = prevResult.y + prevResult.hgth * 0.5;
                const double c2x = cand.x + cand.wth * 0.5;
                const double c2y = cand.y + cand.hgth * 0.5;
                const double tol = 0.5 * (std::max)(prevResult.wth, prevResult.hgth);
                const bool agree = bgRes.found &&
                                   std::fabs(c1x - c2x) <= tol && std::fabs(c1y - c2y) <= tol;
                if (agree){
                    bgMismatch = 0;
                    bgTag = "确认";
                } else if (bgRes.found && bgRes.score_NCC >= kBgStrongTau){
                    ++bgMismatch;
                    bgTag = "不一致";
                    if (bgMismatch >= 2 && !hasPending){
                        // 转为 SEARCH，让主线程下一帧对后台候选做精搜（仍走原有确认流程）
                        state = State::SEARCH;
                        pendingCand = cand;
                        pendingMargin = kRoiMargin;
                        hasPending = true;
                        margin = kRoiMargin;
                        lostCount = 0;
                        confirmCount = 0;
                        haveVelocity = false;
                        velX = 0.0;
                        velY = 0.0;
                        searchInterval = kSearchEvery;
                        nextSearchFrame = frameIndex + searchInterval;
                        bgMismatch = 0;
                        bgTag = "不一致→重捕";
                    }
                } else {
                    bgTag = "弱候选";
                }
            } else {
                bgMismatch = 0;
                if (!hasPending && bgRes.found){
                    pendingCand = cand;
                    pendingMargin = kRoiMargin + (bgAge > 0 ? bgAge * 4 : 0);
                    if (pendingMargin > kRoiMarginMax) pendingMargin = kRoiMarginMax;
                    hasPending = true;
                    bgTag = "候选→精搜";
                } else {
                    bgTag = "未采用";
                }
            }
            std::cout << "    [后台] 帧=" << bgFrame << " age=" << (frameIndex - bgFrame)
                      << " NCC=" << bgRes.score_NCC;
            if (bgRes.found){
                std::cout << "  参考=" << bgRef
                          << "  位置=(" << cand.x << "," << cand.y << ")"
                          << "  大小=" << cand.wth << "x" << cand.hgth;
            }
            std::cout << "  " << bgTag << std::endl;
        }

        // [后台校验] 投递当前帧：SEARCH 时每帧投递；TRACK 时每 kBgEvery 帧投递一次
        if (state == State::SEARCH || (useBg && (frameIndex % kBgEvery) == 0)){
            std::lock_guard<std::mutex> lk(bgMutex);
            bgJob.frame = frame.clone();
            bgJob.frameIndex = frameIndex;
            bgJob.has = true;
            bgCv.notify_one();
        }

        // ---- 输出 ----
        std::cout << "帧 " << frameIndex << ": ";
        if (didVerify){
            std::cout << "NCC=" << out.score_NCC;
            if (out.found){
                std::cout << "  参考=" << usedRef
                          << "  尺度=" << bestScale
                          << "  位置=(" << out.x << "," << out.y << ")"
                          << "  大小=" << out.wth << "x" << out.hgth;
                if (useHist) std::cout << "  BC=" << histScore;
                std::cout << "  找到";
            } else {
                if (useHist) std::cout << "  BC=" << histScore;
                std::cout << "  未找到";
            }
            if (usedRoi){
                std::cout << "  [ROI m=" << usedMargin << "]";
            }
            if (state == State::TRACK && out.found && haveVelocity){
                std::cout << "  v=(" << std::lround(velX) << "," << std::lround(velY) << ")";
            }
        } else if (didCoarse){
            std::cout << "[粗搜] NCC=" << coarseOut.score_NCC;
            if (coarseOut.found){
                std::cout << "  候选=(" << pendingCand.x << "," << pendingCand.y << ")"
                          << "  大小=" << pendingCand.wth << "x" << pendingCand.hgth
                          << "  下一帧精搜";
            } else {
                std::cout << "  无候选";
            }
        } else {
            std::cout << "[搜索中：本帧跳过搜索]";
        }
        std::cout << "  {" << (state == State::TRACK ? "TRACK" : "SEARCH") << "}" << std::endl;

        cv::Mat vis = frame.clone();
        DrawResult(vis, out);
        cv::imshow(winTitle, vis);
        const int key = cv::waitKey(1);
        if (key == 27 || key == 'q' || key == 'Q') break;

        ++frameIndex;
    }

    {
        {
            std::lock_guard<std::mutex> lk(bgMutex);
            bgStop.store(true);
        }
        bgCv.notify_all();
        if (bgThread.joinable()) bgThread.join();
    }

    for (size_t i = 0; i < tmplScales.size(); ++i) ReleaseGray(tmplScales[i]);
    for (size_t i = 0; i < tmplCoarseScales.size(); ++i) ReleaseGray(tmplCoarseScales[i]);
    for (size_t i = 0; i < tmplColors.size(); ++i) ReleaseColor(tmplColors[i]);
    cv::destroyAllWindows();
    return 0;
}

// ----------------------------------------------------------------------------
// 多目标：NCC 多峰检测辅助（在 main.cpp 内实现，避免修改 Lib/ncc.*）
// ----------------------------------------------------------------------------

// 单模板多峰：在灰度图上找 score >= tau 的局部极大（5x5 邻域），按分数降序并做 NMS
static std::vector<ResultData> NccPeaks(const GrayImage& frame, const GrayImage& tmpl,
                                        double tau, int maxPeaks, double nmsIoU){
    std::vector<ResultData> out;
    if (maxPeaks <= 0) return out;
    if (tmpl.width > frame.width || tmpl.height > frame.height) return out;

    const int W = frame.width, H = frame.height;
    const int w = tmpl.width, h = tmpl.height;
    const int MW = W - w + 1, MH = H - h + 1;

    const double n = static_cast<double>(w) * h;
    double S_T = 0.0, S_TT = 0.0;
    for (int k = 0; k < w * h; ++k){
        const double b = tmpl.gray_data[k];
        S_T += b;
        S_TT += b * b;
    }
    // 积分图（SAT1 像素和、SAT2 像素平方和）
    std::vector<std::vector<double>> SAT1(H + 1, std::vector<double>(W + 1, 0.0));
    std::vector<std::vector<double>> SAT2(H + 1, std::vector<double>(W + 1, 0.0));
    for (int y = 0; y < H; ++y){
        for (int x = 0; x < W; ++x){
            const double v = frame.gray_data[y * W + x];
            SAT1[y + 1][x + 1] = v + SAT1[y][x + 1] + SAT1[y + 1][x] - SAT1[y][x];
            SAT2[y + 1][x + 1] = v * v + SAT2[y][x + 1] + SAT2[y + 1][x] - SAT2[y][x];
        }
    }
    auto win = [](const std::vector<std::vector<double>>& S, int x, int y, int ww, int hh) -> double {
        return S[y + hh][x + ww] - S[y][x + ww] - S[y + hh][x] + S[y][x];
    };

    std::vector<float> map(static_cast<size_t>(MW) * MH, 0.0f);
    for (int y = 0; y < MH; ++y){
        for (int x = 0; x < MW; ++x){
            const double S_I = win(SAT1, x, y, w, h);
            const double S_II = win(SAT2, x, y, w, h);
            double S_IT = 0.0;
            for (int j = 0; j < h; ++j){
                const unsigned char* frow = frame.gray_data + (y + j) * W + x;
                const unsigned char* trow = tmpl.gray_data + j * w;
                for (int i = 0; i < w; ++i) S_IT += static_cast<double>(frow[i]) * trow[i];
            }
            const double numer = S_IT - S_I * S_T / n;
            const double denom = std::sqrt((S_II - S_I * S_I / n) * (S_TT - S_T * S_T / n));
            map[static_cast<size_t>(y) * MW + x] = static_cast<float>(denom < 1e-9 ? 0.0 : numer / denom);
        }
    }

    struct Peak { double score; int x; int y; };
    std::vector<Peak> peaks;
    const int R = 2;
    for (int y = 0; y < MH; ++y){
        for (int x = 0; x < MW; ++x){
            const float v = map[static_cast<size_t>(y) * MW + x];
            if (v < tau) continue;
            bool isMax = true;
            for (int dy = -R; dy <= R && isMax; ++dy){
                const int yy = y + dy;
                if (yy < 0 || yy >= MH) continue;
                for (int dx = -R; dx <= R; ++dx){
                    const int xx = x + dx;
                    if (xx < 0 || xx >= MW) continue;
                    if (dx == 0 && dy == 0) continue;
                    if (map[static_cast<size_t>(yy) * MW + xx] > v){ isMax = false; break; }
                }
            }
            if (isMax) peaks.push_back({ v, x, y });
        }
    }
    std::sort(peaks.begin(), peaks.end(), [](const Peak& a, const Peak& b){ return a.score > b.score; });

    for (size_t i = 0; i < peaks.size() && static_cast<int>(out.size()) < maxPeaks; ++i){
        bool ok = true;
        for (size_t j = 0; j < out.size(); ++j){
            const int ax = peaks[i].x, ay = peaks[i].y;
            const int bx = out[j].x, by = out[j].y;
            const int ix1 = (std::max)(ax, bx), iy1 = (std::max)(ay, by);
            const int ix2 = (std::min)(ax + w, bx + w), iy2 = (std::min)(ay + h, by + h);
            const double inter = (ix2 > ix1 && iy2 > iy1) ? static_cast<double>(ix2 - ix1) * (iy2 - iy1) : 0.0;
            const double uni = 2.0 * w * h - inter;
            const double iou = uni > 0 ? inter / uni : 0.0;
            if (iou > nmsIoU){ ok = false; break; }
        }
        if (!ok) continue;
        ResultData r;
        r.found = true;
        r.x = peaks[i].x;
        r.y = peaks[i].y;
        r.wth = w;
        r.hgth = h;
        r.score_NCC = peaks[i].score;
        r.average_score = peaks[i].score;
        out.push_back(r);
    }
    return out;
}

static double BoxIoU(const ResultData& a, const ResultData& b){
    const double ix1 = (std::max)(a.x, b.x);
    const double iy1 = (std::max)(a.y, b.y);
    const double ix2 = (std::min)(a.x + a.wth, b.x + b.wth);
    const double iy2 = (std::min)(a.y + a.hgth, b.y + b.hgth);
    const double inter = (ix2 > ix1 && iy2 > iy1) ? (ix2 - ix1) * (iy2 - iy1) : 0.0;
    const double uni = static_cast<double>(a.wth) * a.hgth + static_cast<double>(b.wth) * b.hgth - inter;
    return uni > 0 ? inter / uni : 0.0;
}

struct MultiTargetCand {
    ResultData box;
    double scale = 0.0;
    int ref = -1;
    int group = 0;          // 所属目标组（每个目标组有自己的参考图集合）
};

// 所有模板并行找多峰 → 合并 → 按分数排序并在模板间 NMS
static std::vector<MultiTargetCand> FindMultiPeaks(const GrayImage& gray,
                                                   const std::vector<GrayImage>& tmpls,
                                                   const std::vector<double>& scales,
                                                   const std::vector<int>& refIds,
                                                   double tau, int peaksPerTemplate,
                                                   double nmsIoU,
                                                   int offX, int offY, double coordScale){
    const size_t n = tmpls.size();
    std::vector<std::vector<ResultData>> per(n);
    std::vector<std::thread> workers;
    workers.reserve(n);
    for (size_t i = 0; i < n; ++i){
        const GrayImage& t = tmpls[i];
        if (t.width > gray.width || t.height > gray.height) continue;
        workers.emplace_back([&, i]{
            per[i] = NccPeaks(gray, tmpls[i], tau, peaksPerTemplate, nmsIoU);
        });
    }
    for (size_t i = 0; i < workers.size(); ++i) workers[i].join();

    std::vector<MultiTargetCand> all;
    for (size_t i = 0; i < n; ++i){
        for (size_t k = 0; k < per[i].size(); ++k){
            MultiTargetCand c;
            c.box = per[i][k];
            c.scale = scales[i];
            c.ref = refIds[i];
            c.box.x = static_cast<int>(per[i][k].x * coordScale) + offX;
            c.box.y = static_cast<int>(per[i][k].y * coordScale) + offY;
            c.box.wth = static_cast<int>(per[i][k].wth * coordScale);
            c.box.hgth = static_cast<int>(per[i][k].hgth * coordScale);
            all.push_back(c);
        }
    }
    std::sort(all.begin(), all.end(), [](const MultiTargetCand& a, const MultiTargetCand& b){
        return a.box.score_NCC > b.box.score_NCC;
    });
    std::vector<MultiTargetCand> picked;
    for (size_t i = 0; i < all.size(); ++i){
        bool ok = true;
        for (size_t j = 0; j < picked.size(); ++j){
            if (BoxIoU(all[i].box, picked[j].box) > nmsIoU){ ok = false; break; }
        }
        if (ok) picked.push_back(all[i]);
    }
    return picked;
}

struct MultiTargetState {
    ResultData box;
    double vx = 0.0, vy = 0.0;
    double lastCx = 0.0, lastCy = 0.0;
    int ref = -1;           // 组内参考 id
    int group = 0;          // 目标组 id
    double scale = 0.0;
    int miss = 0;
    bool haveVelocity = false;
};

// ----------------------------------------------------------------------------
// 模式 9 / 10 / 11：视频多目标追踪（每个目标单独一组参考，可多张；多峰 NCC + NMS + 每目标 ROI 跟踪）
//   模式 9 ：原版转换，NCC-only
//   模式 10：fast 转换，NCC-only
//   模式 11：综合（fast + NCC/BC 验证 + 后台全图多峰发现线程）
//   refGroups[g] = 第 g 个目标的参考图片列表（数量 = 为这个目标输入的图片数）
// ----------------------------------------------------------------------------
static int RunVideoMultiTarget(const std::string& videoPath,
                               const std::vector<std::vector<std::string>>& refGroups,
                               bool useFast, bool useHist, bool useBg){
    cv::VideoCapture cap(videoPath);
    if (!cap.isOpened()){
        std::cerr << "无法打开视频: " << videoPath << std::endl;
        return 1;
    }
    if (refGroups.empty()){
        std::cerr << "没有参考模板" << std::endl;
        return 1;
    }

    // ---- 参数 ----
    const int    kMaxTargets    = 4;      // 最多同时跟踪多少个目标
    const double kNccTauTrack   = 0.45;
    const double kNccTauAcquire = 0.70;
    const double kHistTau       = 0.50;
    const int    kMaxMissFrames = 3;
    const int    kRoiMargin     = 40;
    const double kMarginPerSpeed = 2.0;
    const double kVelocityAlpha = 0.5;
    const int    kRoiMarginMax  = 640;
    const double kCoarseScale   = 0.5;
    const double kCoarseTau     = 0.45;
    const double kSwitchMargin  = 0.08;
    const int    kDetectEvery   = 30;     // 保留参数（当前发现统一由首帧同步 + 后台线程负责）
    const int    kPeaksPerTmpl  = 3;      // 每个模板保留的峰数
    const double kNmsIoU        = 0.4;
    const double kMergeIoU      = 0.4;
    const int    kBgPublishEvery = 20;    // [后台] 每几帧投递一帧
    const int    kBgMaxAge      = 80;     // [后台] 结果过旧的帧差上限
    const double kBgRefineSpeed = 4.0;    // [后台] 候选迟到时按此 pixel/帧 扩大精搜 ROI

    // ---- 每个目标组各自的模板：正常 + 粗搜 + 彩色（组内参考可多张、尺寸/视角可不同） ----
    struct RefGroup {
        std::vector<std::string> paths;
        std::vector<cv::Size> sizes;
        std::vector<GrayImage> scales, coarse;
        std::vector<double> scaleValues, coarseScaleValues;
        std::vector<int> refIds, coarseRefIds;
        std::vector<ColorImage> colors;
    };
    const auto tBuild0 = std::chrono::steady_clock::now();
    const int kScaleCount = static_cast<int>(sizeof(scales_arr) / sizeof(scales_arr[0]));
    std::vector<RefGroup> groups(refGroups.size());
    for (size_t g = 0; g < refGroups.size(); ++g){
        if (refGroups[g].empty()){
            std::cerr << "目标组 " << (g + 1) << " 没有参考图片" << std::endl;
            return 1;
        }
        for (size_t r = 0; r < refGroups[g].size(); ++r){
            const std::string& path = refGroups[g][r];
            cv::Mat m = cv::imread(path);
            if (m.empty()){
                std::cerr << "无法读取模板图: " << path << std::endl;
                return 1;
            }
            groups[g].paths.push_back(path);
            groups[g].sizes.push_back(cv::Size(m.cols, m.rows));
            GrayImage tg = convert_to_gray(m);
            groups[g].colors.push_back(convert_to_color(m));
            for (int i = 0; i < kScaleCount; ++i){
                GrayImage t = ResizeGrayImage(tg, scales_arr[i]);
                if (t.width >= 2 && t.height >= 2){
                    groups[g].scales.push_back(t);
                    groups[g].scaleValues.push_back(scales_arr[i]);
                    groups[g].refIds.push_back(static_cast<int>(r));
                } else ReleaseGray(t);
                GrayImage c = ResizeGrayImage(tg, scales_arr[i] * kCoarseScale);
                if (c.width >= 2 && c.height >= 2){
                    groups[g].coarse.push_back(c);
                    groups[g].coarseScaleValues.push_back(scales_arr[i]);
                    groups[g].coarseRefIds.push_back(static_cast<int>(r));
                } else ReleaseGray(c);
            }
            ReleaseGray(tg);
        }
    }
    size_t totalT = 0, totalC = 0;
    for (size_t g = 0; g < groups.size(); ++g){
        totalT += groups[g].scales.size();
        totalC += groups[g].coarse.size();
    }
    std::cout << "    [模板准备] 耗时=" << ElapsedMs(tBuild0) << "ms 目标组=" << groups.size()
              << " 模板=" << totalT << "+" << totalC << std::endl;

    std::string modeTitle;
    if (useBg){
        modeTitle = "模式 11: 综合（多目标 + 多参考 + BC + 后台校验，fast）";
    } else if (useFast){
        modeTitle = "模式 10: 视频多目标追踪（fast，NCC）";
    } else {
        modeTitle = "模式 9: 视频多目标追踪（原版，NCC）";
    }
    const char* winTitle = useBg ? "Mode 11 - combined (multi-target + multi-ref + BC + bg)"
                                 : (useFast ? "Mode 10 - multi-target tracking (fast)"
                                            : "Mode 9 - multi-target tracking");
    std::cout << "---- " << modeTitle << " ----" << std::endl;
    std::cout << "视频: " << videoPath << std::endl;
    std::cout << "目标组数: " << groups.size() << std::endl;
    for (size_t g = 0; g < groups.size(); ++g){
        std::cout << "  目标组 [" << g << "]: " << groups[g].paths.size() << " 张参考" << std::endl;
        for (size_t r = 0; r < groups[g].paths.size(); ++r){
            std::cout << "    [" << g << ":" << r << "] " << groups[g].paths[r]
                      << " (" << groups[g].sizes[r].width << "x" << groups[g].sizes[r].height << ")"
                      << std::endl;
        }
    }
    if (groups.size() > static_cast<size_t>(kMaxTargets)){
        std::cout << "提示: 目标组数 " << groups.size() << " 超过最多同时跟踪数 " << kMaxTargets
                  << "，总数上限仍为 " << kMaxTargets << std::endl;
    }

    std::vector<MultiTargetState> targets;
    std::vector<MultiTargetCand> pendingCands;
    int pendingAge = 0;
    cv::Mat frame;

    // 对全图多峰候选逐个做原分辨率精搜 +（可选）BC 验证，通过后加入目标
    auto tryAddTargets = [&](const std::vector<MultiTargetCand>& cands, int age){
        for (size_t ci = 0; ci < cands.size() &&
                            static_cast<int>(targets.size()) < kMaxTargets; ++ci){
            const MultiTargetCand& mc = cands[ci];
            if (mc.group < 0 || mc.group >= static_cast<int>(groups.size())) continue;
            const RefGroup& grp = groups[static_cast<size_t>(mc.group)];
            const ResultData& cand = mc.box;
            bool overlap = false;
            for (const MultiTargetState& t : targets){
                if (BoxIoU(t.box, cand) > kMergeIoU){ overlap = true; break; }
            }
            if (overlap) continue;
            int margin = kRoiMargin + (age > 0 ? static_cast<int>(age * kBgRefineSpeed) : 0);
            if (margin > kRoiMarginMax) margin = kRoiMarginMax;
            int rx, ry, rw, rh;
            if (!MakeRoiRect(cand, frame.cols, frame.rows, margin, rx, ry, rw, rh)) continue;
            GrayImage roiGray;
            GrayImage frameGray;
            if (useFast) roiGray = FastGrayFromMatRegion(frame, rx, ry, rw, rh);
            else {
                frameGray = convert_to_gray(frame);
                roiGray = CropGrayTemplate(frameGray, rx, ry, rw, rh);
            }
            std::vector<ResultData> rAll = SearchAllTemplates(roiGray, grp.scales, kNccTauAcquire);
            double usedScale = 0.0;
            int usedRef = -1;
            ResultData out = ApplyTemplateHysteresis(rAll, grp.scaleValues, grp.refIds, rx, ry,
                                                     -1, kSwitchMargin, usedScale, usedRef);
            ReleaseGray(roiGray);
            if (!useFast) ReleaseGray(frameGray);
            if (!out.found) continue;
            if (useHist && usedRef >= 0){
                const double bc = ComputeHistBC(frame, grp.colors[static_cast<size_t>(usedRef)], out);
                if (bc < kHistTau) continue;
            }
            MultiTargetState nt;
            nt.box = out;
            nt.group = mc.group;
            nt.lastCx = out.x + out.wth * 0.5;
            nt.lastCy = out.y + out.hgth * 0.5;
            nt.ref = usedRef;
            nt.scale = usedScale;
            nt.miss = 0;
            targets.push_back(nt);
        }
    };

    // ---- [后台] 全图多峰发现线程：按目标组分别做全图多峰发现 ----
    std::mutex bgMutex;
    std::condition_variable bgCv;
    std::atomic<bool> bgStop{false};
    struct BgJob { bool has = false; int frameIndex = -1; cv::Mat frame; };
    struct BgResult { bool has = false; int frameIndex = -1; double ms = 0.0; std::vector<MultiTargetCand> cands; };
    BgJob bgJob;
    BgResult bgResult;
    bool bgResultNew = false;
    std::thread bgThread;
    {
        bgThread = std::thread([&]{
            for (;;){
                BgJob job;
                {
                    std::unique_lock<std::mutex> lk(bgMutex);
                    bgCv.wait(lk, [&]{ return bgStop.load() || bgJob.has; });
                    if (bgStop.load() && !bgJob.has) break;
                    job = std::move(bgJob);
                    bgJob = BgJob();
                }
                GrayImage frameGray = useFast ? FastGrayFromMat(job.frame) : convert_to_gray(job.frame);
                GrayImage coarseFrame = ResizeGrayImage(frameGray, kCoarseScale);
                ReleaseGray(frameGray);
                const auto tBg0 = std::chrono::steady_clock::now();
                std::vector<MultiTargetCand> cands;
                for (size_t g = 0; g < groups.size(); ++g){
                    std::vector<MultiTargetCand> cg = FindMultiPeaks(coarseFrame, groups[g].coarse,
                                                                     groups[g].coarseScaleValues,
                                                                     groups[g].coarseRefIds,
                                                                     kCoarseTau, kPeaksPerTmpl, kNmsIoU,
                                                                     0, 0, 1.0 / kCoarseScale);
                    for (size_t k = 0; k < cg.size(); ++k){
                        cg[k].group = static_cast<int>(g);
                        cands.push_back(cg[k]);
                    }
                }
                std::sort(cands.begin(), cands.end(), [](const MultiTargetCand& a, const MultiTargetCand& b){
                    return a.box.score_NCC > b.box.score_NCC;
                });
                ReleaseGray(coarseFrame);
                {
                    std::lock_guard<std::mutex> lk(bgMutex);
                    bgResult.has = true;
                    bgResult.frameIndex = job.frameIndex;
                    bgResult.ms = ElapsedMs(tBg0);
                    bgResult.cands = std::move(cands);
                    bgResultNew = true;
                }
            }
        });
    }

    int frameIndex = 0;
    while (cap.read(frame)){
        // ---- 1) 跟踪已有目标（每个目标用自己组内的参考模板） ----
        for (size_t ti = 0; ti < targets.size(); ){
            MultiTargetState& t = targets[ti];
            const double predCx = t.lastCx + t.vx;
            const double predCy = t.lastCy + t.vy;
            ResultData predicted = t.box;
            predicted.x = static_cast<int>(predCx - predicted.wth * 0.5);
            predicted.y = static_cast<int>(predCy - predicted.hgth * 0.5);
            const double speed = std::sqrt(t.vx * t.vx + t.vy * t.vy);
            int margin = kRoiMargin + static_cast<int>(speed * kMarginPerSpeed);
            if (margin > kRoiMarginMax) margin = kRoiMarginMax;
            int rx, ry, rw, rh;
            bool verified = false;
            ResultData out;
            out.score_NCC = -2.0;
            double usedScale = 0.0;
            int usedRef = -1;
            if (t.group >= 0 && t.group < static_cast<int>(groups.size()) &&
                MakeRoiRect(predicted, frame.cols, frame.rows, margin, rx, ry, rw, rh)){
                const RefGroup& grp = groups[static_cast<size_t>(t.group)];
                GrayImage roiGray;
                GrayImage frameGray;
                if (useFast) roiGray = FastGrayFromMatRegion(frame, rx, ry, rw, rh);
                else {
                    frameGray = convert_to_gray(frame);
                    roiGray = CropGrayTemplate(frameGray, rx, ry, rw, rh);
                }
                std::vector<ResultData> rAll = SearchAllTemplates(roiGray, grp.scales, kNccTauTrack);
                out = ApplyTemplateHysteresis(rAll, grp.scaleValues, grp.refIds, rx, ry,
                                              t.ref, kSwitchMargin, usedScale, usedRef);
                ReleaseGray(roiGray);
                if (!useFast) ReleaseGray(frameGray);
                verified = true;
            }
            if (verified && out.found && useHist && usedRef >= 0){
                const RefGroup& grp = groups[static_cast<size_t>(t.group)];
                const double bc = ComputeHistBC(frame, grp.colors[static_cast<size_t>(usedRef)], out);
                if (bc < kHistTau) out.found = false;
            }
            if (verified && out.found){
                const double cx = out.x + out.wth * 0.5;
                const double cy = out.y + out.hgth * 0.5;
                if (t.haveVelocity){
                    t.vx = kVelocityAlpha * (cx - t.lastCx) + (1.0 - kVelocityAlpha) * t.vx;
                    t.vy = kVelocityAlpha * (cy - t.lastCy) + (1.0 - kVelocityAlpha) * t.vy;
                } else {
                    t.vx = 0.0;
                    t.vy = 0.0;
                }
                t.lastCx = cx;
                t.lastCy = cy;
                t.haveVelocity = true;
                t.box = out;
                t.ref = usedRef;
                t.scale = usedScale;
                t.miss = 0;
                ++ti;
            } else {
                ++t.miss;
                if (t.miss >= kMaxMissFrames) targets.erase(targets.begin() + static_cast<long long>(ti));
                else ++ti;
            }
        }

        // ---- 2a) 后台候选：一次只处理 1 个候选（把精搜分摊到多帧，避免单帧卡顿） ----
        {
            std::lock_guard<std::mutex> lk(bgMutex);
            if (bgResultNew){
                bgResultNew = false;
                const int age = frameIndex - bgResult.frameIndex;
                std::cout << "    [后台] 帧=" << bgResult.frameIndex << " age=" << age
                          << " 耗时=" << bgResult.ms << "ms 候选数=" << bgResult.cands.size()
                          << " 目标数=" << targets.size() << std::endl;
                if (age <= kBgMaxAge){
                    pendingCands = bgResult.cands;
                    pendingAge = age;
                }
            }
        }
        if (static_cast<int>(targets.size()) < kMaxTargets && !pendingCands.empty()){
            std::vector<MultiTargetCand> one(1, pendingCands.front());
            pendingCands.erase(pendingCands.begin());
            tryAddTargets(one, pendingAge);
        }
        ++pendingAge;

        // ---- 2b) 首帧同步全图多峰发现（保证起步就有目标；之后由后台线程负责） ----
        if (frameIndex == 0 && static_cast<int>(targets.size()) < kMaxTargets){
            const auto tSync0 = std::chrono::steady_clock::now();
            GrayImage frameGray = useFast ? FastGrayFromMat(frame) : convert_to_gray(frame);
            GrayImage coarseFrame = ResizeGrayImage(frameGray, kCoarseScale);
            ReleaseGray(frameGray);
            const auto tFind0 = std::chrono::steady_clock::now();
            std::vector<MultiTargetCand> cands;
            for (size_t g = 0; g < groups.size(); ++g){
                std::vector<MultiTargetCand> cg = FindMultiPeaks(coarseFrame, groups[g].coarse,
                                                                 groups[g].coarseScaleValues,
                                                                 groups[g].coarseRefIds,
                                                                 kCoarseTau, kPeaksPerTmpl, kNmsIoU,
                                                                 0, 0, 1.0 / kCoarseScale);
                for (size_t k = 0; k < cg.size(); ++k){
                    cg[k].group = static_cast<int>(g);
                    cands.push_back(cg[k]);
                }
            }
            std::sort(cands.begin(), cands.end(), [](const MultiTargetCand& a, const MultiTargetCand& b){
                return a.box.score_NCC > b.box.score_NCC;
            });
            const double findMs = ElapsedMs(tFind0);
            ReleaseGray(coarseFrame);
            tryAddTargets(cands, 0);
            std::cout << "    [首帧发现] 全图多峰=" << findMs << "ms 总=" << ElapsedMs(tSync0)
                      << "ms 候选数=" << cands.size() << " 目标数=" << targets.size() << std::endl;
        }

        // 投递后台帧（所有多目标模式都用后台线程做全图发现，避免主循环阻塞）
        if ((frameIndex % kBgPublishEvery) == 0){
            std::lock_guard<std::mutex> lk(bgMutex);
            bgJob.frame = frame.clone();
            bgJob.frameIndex = frameIndex;
            bgJob.has = true;
            bgCv.notify_one();
        }

        // ---- 3) 目标去重：重叠框只保留分数更高的 ----
        for (size_t i = 0; i < targets.size(); ++i){
            for (size_t j = i + 1; j < targets.size(); ){
                if (BoxIoU(targets[i].box, targets[j].box) > kMergeIoU){
                    if (targets[j].box.score_NCC > targets[i].box.score_NCC) targets[i] = targets[j];
                    targets.erase(targets.begin() + static_cast<long long>(j));
                } else ++j;
            }
        }

        // ---- 4) 输出 + 画框 ----
        std::cout << "帧 " << frameIndex << ": 目标数=" << targets.size();
        for (size_t ti = 0; ti < targets.size(); ++ti){
            const MultiTargetState& t = targets[ti];
            std::cout << "  [" << ti << "] NCC=" << t.box.score_NCC
                      << " 组=" << t.group
                      << " 参考=" << t.ref
                      << " 尺度=" << t.scale
                      << " 位置=(" << t.box.x << "," << t.box.y << ")"
                      << " 大小=" << t.box.wth << "x" << t.box.hgth;
        }
        std::cout << std::endl;

        cv::Mat vis = frame.clone();
        for (size_t ti = 0; ti < targets.size(); ++ti){
            DrawResult(vis, targets[ti].box);
        }
        cv::imshow(winTitle, vis);
        const int key = cv::waitKey(1);
        if (key == 27 || key == 'q' || key == 'Q') break;
        ++frameIndex;
    }

    {
        {
            std::lock_guard<std::mutex> lk(bgMutex);
            bgStop.store(true);
        }
        bgCv.notify_all();
        if (bgThread.joinable()) bgThread.join();
    }

    for (size_t g = 0; g < groups.size(); ++g){
        for (size_t i = 0; i < groups[g].scales.size(); ++i) ReleaseGray(groups[g].scales[i]);
        for (size_t i = 0; i < groups[g].coarse.size(); ++i) ReleaseGray(groups[g].coarse[i]);
        for (size_t i = 0; i < groups[g].colors.size(); ++i) ReleaseColor(groups[g].colors[i]);
    }
    cv::destroyAllWindows();
    return 0;
}
// [多目标] 模式 9 / 10 / 11 的薄封装（refGroups：每个目标一组参考图片）
static int RunVideoMultiTargetOriginal(const std::string& videoPath,
                                       const std::vector<std::vector<std::string>>& refGroups){
    return RunVideoMultiTarget(videoPath, refGroups, false, false, false);
}

static int RunVideoMultiTargetFast(const std::string& videoPath,
                                   const std::vector<std::vector<std::string>>& refGroups){
    return RunVideoMultiTarget(videoPath, refGroups, true, false, false);
}

// [综合] 模式 11：多目标 + 多参考 + BC + 后台校验
static int RunVideoMultiTargetCombined(const std::string& videoPath,
                                       const std::vector<std::vector<std::string>>& refGroups){
    return RunVideoMultiTarget(videoPath, refGroups, true, true, true);
}
// ----------------------------------------------------------------------------
// 模式 2 / 4 / 5 / 6：视频逐帧多尺度 NCC 的四种测试组合（控制变量：转换方式 × BC 验证）
//   模式 2：原版转换 + 仅 NCC       useFast=false, useHist=false
//   模式 4：Fast 转换 + 仅 NCC      useFast=true,  useHist=false
//   模式 5：原版转换 + NCC + BC     useFast=false, useHist=true
//   模式 6：Fast 转换 + NCC + BC    useFast=true,  useHist=true
// ----------------------------------------------------------------------------
static int RunVideoFullSearch(const std::string& videoPath,
                              const std::vector<std::string>& tmplPaths){
    return RunVideoTrack(videoPath, tmplPaths, false, false, false);
}

static int RunVideoFastTest(const std::string& videoPath,
                            const std::vector<std::string>& tmplPaths){
    return RunVideoTrack(videoPath, tmplPaths, true, false, false);
}

static int RunVideoFullSearchBc(const std::string& videoPath,
                                const std::vector<std::string>& tmplPaths){
    return RunVideoTrack(videoPath, tmplPaths, false, true, false);
}

static int RunVideoFastTestBc(const std::string& videoPath,
                              const std::vector<std::string>& tmplPaths){
    return RunVideoTrack(videoPath, tmplPaths, true, true, false);
}

// [后台校验] 模式 7 / 8：在模式 2 / 4 基础上加后台全图粗搜线程
static int RunVideoFullSearchBg(const std::string& videoPath,
                                const std::vector<std::string>& tmplPaths){
    return RunVideoTrack(videoPath, tmplPaths, false, false, true);
}

static int RunVideoFastTestBg(const std::string& videoPath,
                              const std::vector<std::string>& tmplPaths){
    return RunVideoTrack(videoPath, tmplPaths, true, false, true);
}

// ----------------------------------------------------------------------------
// 模式 3：视频 NCC + 卡尔曼滤波（预留，后续实现）
// ----------------------------------------------------------------------------
static int RunVideoKalmanSearch(const std::string& videoPath,
                                const std::vector<std::string>& tmplPaths){
    (void)videoPath;
    (void)tmplPaths;
    std::cout << "模式 3（视频 NCC + 卡尔曼滤波）尚未实现" << std::endl;
    return 0;
}

static void PrintMenu(){
    std::cout << "========== GoalDetect ==========\n"
              << " 1. 图片找目标（NCC + BC）\n"
              << " 2. 视频 NCC（原版转换，仅 NCC）\n"
              << " 3. 视频 NCC + 卡尔曼滤波（预留）\n"
              << " 4. 视频 NCC（fast 转换，仅 NCC）\n"
              << " 5. 视频 NCC + BC（原版转换）\n"
              << " 6. 视频 NCC + BC（fast 转换）\n"
              << " 7. 视频 NCC（原版转换）+ 后台校验线程\n"
              << " 8. 视频 NCC（fast 转换）+ 后台校验线程\n"
              << " 9. 视频多目标追踪（原版转换，NCC；每个目标单独一组参考）\n"
              << " 10. 视频多目标追踪（fast 转换，NCC；每个目标单独一组参考）\n"
              << " 11. 综合：多目标（每组参考）+ BC + 后台校验（fast）\n"
              << " 0. 退出\n"
              << "请选择模式: " << std::flush;
}

int main(int argc, char** argv){
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);   // 让终端正确显示UTF-8输出
#endif
    int mode = -1;
    if (argc > 1){
        mode = std::atoi(argv[1]);
    } else {
        PrintMenu();
        if (!(std::cin >> mode)) return 1;
    }

    // [测试] 文件选择：命令行给出「目标文件 检测/追踪文件」时直接用；
    // 否则弹出 Windows 原生「打开文件」对话框，默认定位到示例素材并预填文件名。
    switch (mode){
        case 1: {
            std::string tmpl, target;
            if (argc > 3){
                tmpl = argv[2];
                target = argv[3];
            } else {
                tmpl = PickFile(L"选择目标（模板）图片", kImageFilterW,
                                "case_test/jpg", "reference_car.png");
                if (tmpl.empty()){
                    std::cout << "未选择目标文件，已取消" << std::endl;
                    return 1;
                }
                target = PickFile(L"选择待检测图片", kImageFilterW,
                                  "case_test/jpg", "cars.jpg");
                if (target.empty()){
                    std::cout << "未选择检测文件，已取消" << std::endl;
                    return 1;
                }
            }
            return RunImageMode(target, tmpl);
        }
        case 2:
        case 3:
        case 4:
        case 5:
        case 6:
        case 7:
        case 8:
        case 9:
        case 10:
        case 11: {
            // 命令行：
            //   单目标模式 2-8：main.exe <模式> <参考1> [参考2 ...] <视频>
            //   多目标模式 9-11：main.exe <模式> <目标1参考...> [-- <目标2参考...> ...] <视频>
            // 对话框：
            //   单目标模式：一次多选参考图片；
            //   多目标模式：按目标逐组选择参考（每组可多选，选完询问是否继续添加下一组）。
            const bool multiGroup = (mode >= 9);
            std::vector<std::string> refs;
            std::vector<std::vector<std::string>> refGroups;
            std::string video;
            if (argc > 3){
                if (multiGroup){
                    std::vector<std::string> cur;
                    for (int i = 2; i < argc - 1; ++i){
                        if (std::string(argv[i]) == "--"){
                            if (!cur.empty()){ refGroups.push_back(cur); cur.clear(); }
                        } else cur.push_back(argv[i]);
                    }
                    if (!cur.empty()) refGroups.push_back(cur);
                    video = argv[argc - 1];
                    if (refGroups.empty()){
                        std::cout << "多目标模式需要每组至少一张参考图，格式: main.exe <模式> <目标1参考...> [-- <目标2参考...> ...] <视频>" << std::endl;
                        return 1;
                    }
                } else {
                    for (int i = 2; i < argc - 1; ++i) refs.push_back(argv[i]);
                    video = argv[argc - 1];
                }
            } else {
                if (multiGroup){
                    for (;;){
                        std::wstring tit = L"选择目标 " + std::to_wstring(refGroups.size() + 1) +
                                           L" 的参考图片（可多选）";
                        std::vector<std::string> picked = PickFiles(tit.c_str(), kImageFilterW,
                                                                    "cases/img", "redcar_reference_01_02.png");
                        if (picked.empty()){
                            if (refGroups.empty()){
                                std::cout << "未选择目标文件，已取消" << std::endl;
                                return 1;
                            }
                            break;
                        }
                        refGroups.push_back(picked);
                        std::cout << "目标 " << refGroups.size() << " 已选择 " << picked.size()
                                  << " 张参考图；继续添加下一个目标？(y/n): " << std::flush;
                        std::string ans;
                        if (!(std::cin >> ans) || ans.empty() || (ans[0] != 'y' && ans[0] != 'Y')) break;
                    }
                } else {
                    refs = PickFiles(L"选择目标（模板）图片（可多选）", kImageFilterW,
                                     "cases/img", "redcar_reference_01_02.png");
                    if (refs.empty()){
                        std::cout << "未选择目标文件，已取消" << std::endl;
                        return 1;
                    }
                }
                video = PickFile(L"选择待检测/追踪视频", kVideoFilterW,
                                 "cases/video", "huanqiu_video01.mp4");
                if (video.empty()){
                    std::cout << "未选择视频文件，已取消" << std::endl;
                    return 1;
                }
            }
            if (mode == 2) return RunVideoFullSearch(video, refs);
            if (mode == 3) return RunVideoKalmanSearch(video, refs);
            if (mode == 4) return RunVideoFastTest(video, refs);
            if (mode == 5) return RunVideoFullSearchBc(video, refs);
            if (mode == 6) return RunVideoFastTestBc(video, refs);
            if (mode == 7) return RunVideoFullSearchBg(video, refs);
            if (mode == 8) return RunVideoFastTestBg(video, refs);
            if (mode == 9) return RunVideoMultiTargetOriginal(video, refGroups);
            if (mode == 10) return RunVideoMultiTargetFast(video, refGroups);
            return RunVideoMultiTargetCombined(video, refGroups);
        }
        case 0: return 0;
        default:
            std::cout << "无效模式: " << mode << std::endl;
            return 1;
    }
}
