#include "mode_runners.hpp"
#include "runtime_support.hpp"
#include "detector_utils.hpp"
#include "convert_to_gray.hpp"
#include "Karman_filter.hpp"
#include "kalman_filter.hpp"
#include "visualizer.hpp"
#include "ncc.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

int RunImageMode(const std::string& imagePath, const std::string& tmplPath){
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

    const double kNccTau = 0.6;    // NCC 阈值
    const double kHistTau = 0.2;   // 颜色直方图 BC 阈值

    const auto tNcc0 = std::chrono::steady_clock::now();
    ResultData result = nccMatchOri(frameGray, tmplGray, kNccTau);
    const double msNcc = ElapsedMs(tNcc0);

    double histScore = 0.0;
    double msBc = 0.0;
    if (result.found){
        const auto tBc0 = std::chrono::steady_clock::now();
        // 在候选框位置从原彩图中裁剪，与彩色模板比较颜色直方图
        ColorImage candidate = CropColorTemplate(
            frameColor, result.x, result.y, result.wth, result.hgth);
        histScore = CompareColorStac(candidate, tmplColor);
        ReleaseColor(candidate);
        msBc = ElapsedMs(tBc0);

        result.score_STATIC = histScore;
        if (histScore < kHistTau) result.found = false;
    }

    std::cout << "---- 模式 1: 图片找参考（NCC + BC） ----" << std::endl;
    std::cout << "原图: " << imagePath << " (" << srcMat.cols << "x" << srcMat.rows << ")" << std::endl;
    std::cout << "模板: " << tmplPath << " (" << tmplMat.cols << "x" << tmplMat.rows << ")" << std::endl;
    std::cout << "NCC 分数: " << result.score_NCC
              << "  直方图 BC: " << histScore
              << "  位置: (" << result.x << "," << result.y << ")"
              << "  大小: " << result.wth << "x" << result.hgth
              << "  结果: " << (result.found ? "找到" : "未找到") << std::endl;
    std::cout << "    [耗时] 图片: NCC=" << msNcc << " ms, BC=" << msBc << " ms" << std::endl;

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

int RunVideoSingleRef(const std::string& videoPath, const std::string& tmplPath, bool saveVideo){
    cv::VideoCapture cap(videoPath);
    if (!cap.isOpened()){
        std::cerr << "无法打开视频: " << videoPath << std::endl;
        return 1;
    }
    cv::Mat tmplMat = cv::imread(tmplPath);
    if (tmplMat.empty()){
        std::cerr << "无法读取模板图: " << tmplPath << std::endl;
        return 1;
    }

    // ---- 参数 ----
    const double kNccTauTrack   = 0.45;    // 跟踪时 NCC 阈值
    const double kNccTauAcquire = 0.3;    // 重捕/确认时 NCC 阈值
    const int    kConfirmFrames = 2;       // SEARCH 需要连续确认次数
    const int    kMaxMissFrames = 10;       // TRACK 连续丢失帧数 -> SEARCH
    const int    kRoiMargin     = 40;      // ROI 基础外扩像素
    const double kMarginPerSpeed = 2.0;    // 每 1 px/帧速度增加的 margin
    const double kVelocityAlpha = 0.5;     // 速度平滑系数
    const int    kRoiMarginMax  = 640;     // ROI margin 上限
    const int    kSearchEvery   = 3;       // SEARCH 初始全图粗搜间隔（帧）
    const int    kSearchEveryMax = 12;     // 连续找不到时最大搜索间隔（帧）
    const double kCoarseScale   = 0.5;     // 全图粗搜缩放
    const double kCoarseTau     = 0.45;    // 全图粗搜候选阈值

    // ---- 单参考模板：按 scales_arr 生成正常尺度 + 粗搜尺度 ----
    const auto tTpl0 = std::chrono::steady_clock::now();
    GrayImage tmplGray = convert_to_gray(tmplMat);
    std::vector<GrayImage> tmplScales, tmplCoarseScales;
    std::vector<double> scaleValues, coarseScaleValues;
    const int kScaleCount = static_cast<int>(sizeof(scales_arr) / sizeof(scales_arr[0]));
    for (int i = 0; i < kScaleCount; ++i){
        GrayImage t = ResizeGrayImage(tmplGray, scales_arr[i]);
        if (t.width >= 2 && t.height >= 2){
            tmplScales.push_back(t);
            scaleValues.push_back(scales_arr[i]);
        } else {
            ReleaseGray(t);
        }
        GrayImage c = ResizeGrayImage(tmplGray, scales_arr[i] * kCoarseScale);
        if (c.width >= 2 && c.height >= 2){
            tmplCoarseScales.push_back(c);
            coarseScaleValues.push_back(scales_arr[i]);
        } else {
            ReleaseGray(c);
        }
    }
    ReleaseGray(tmplGray);

    const double tplMs = ElapsedMs(tTpl0);
    std::cout << "---- 模式 2: 视频找单参考（NCC + ROI + 速度预测） ----" << std::endl;
    std::cout << "视频: " << videoPath << std::endl;
    std::cout << "参考模板: " << tmplPath << " (" << tmplMat.cols << "x" << tmplMat.rows << ")" << std::endl;
    std::cout << "    [耗时] 模板准备=" << tplMs << " ms（" << tmplScales.size()
              << " 个正常模板 + " << tmplCoarseScales.size() << " 个粗搜模板）" << std::endl;

    const double srcFpsRaw = cap.get(cv::CAP_PROP_FPS);
    const double srcFps = (srcFpsRaw > 1.0) ? srcFpsRaw : 30.0;
    OptionalVideoWriter videoOut;
    videoOut.open(videoPath, 2, saveVideo, srcFps, cv::Size(static_cast<int>(cap.get(cv::CAP_PROP_FRAME_WIDTH)),
                                                            static_cast<int>(cap.get(cv::CAP_PROP_FRAME_HEIGHT))));

    TrackingState state = TrackingState::SEARCH;

    ResultData prevResult;        // 最近一次确认的目标
    double lastCx = 0.0, lastCy = 0.0;  // 上次确认框中心
    double velX = 0.0, velY = 0.0;      // 速度（像素/帧）
    bool haveVelocity = false;
    int margin = kRoiMargin;      // 当前 ROI 外扩
    int lostCount = 0;            // TRACK 连续丢失帧数
    int confirmCount = 0;         // SEARCH 连续确认次数
    int searchInterval = kSearchEvery;
    int nextSearchFrame = 0;
    ResultData pendingCand;       // 粗搜得到、等待下一帧精搜的候选
    bool hasPending = false;

    cv::Mat frame;
    int frameIndex = 0;
    while (cap.read(frame)){
        ResultData out;
        out.score_NCC = -2.0;
        bool didVerify = false;
        bool didCoarse = false;
        bool usedRoi = false;
        int usedMargin = 0;
        double bestScale = 0.0;
        ResultData coarseOut;

        // ---- 1) 本帧要做的搜索 ----
        if (state == TrackingState::TRACK){
            // 速度预测：上一帧中心 + 速度 = 本帧预期中心
            ResultData predicted = prevResult;
            predicted.x = static_cast<int>(lastCx + velX - prevResult.wth * 0.5);
            predicted.y = static_cast<int>(lastCy + velY - prevResult.hgth * 0.5);
            int rx, ry, rw, rh;
            if (MakeRoiRect(predicted, frame.cols, frame.rows, margin, rx, ry, rw, rh)){
                const auto tSearch0 = std::chrono::steady_clock::now();
                GrayImage frameGray = convert_to_gray(frame);
                GrayImage roiGray = CropGrayTemplate(frameGray, rx, ry, rw, rh);
                out = SearchTemplates(roiGray, tmplScales, scaleValues, kNccTauTrack, bestScale);
                ReleaseGray(roiGray);
                ReleaseGray(frameGray);
                out.x += rx;
                out.y += ry;
                usedRoi = true;
                usedMargin = margin;
                didVerify = true;
                std::cout << "    [耗时] ROI跟踪=" << ElapsedMs(tSearch0) << " ms" << std::endl;
            }
        } else if (hasPending){
            // 上一帧粗搜得到候选：本帧在原分辨率 ROI 里精搜
            hasPending = false;
            int rx, ry, rw, rh;
            if (MakeRoiRect(pendingCand, frame.cols, frame.rows, kRoiMargin, rx, ry, rw, rh)){
                const auto tSearch0 = std::chrono::steady_clock::now();
                GrayImage frameGray = convert_to_gray(frame);
                GrayImage roiGray = CropGrayTemplate(frameGray, rx, ry, rw, rh);
                out = SearchTemplates(roiGray, tmplScales, scaleValues, kNccTauAcquire, bestScale);
                ReleaseGray(roiGray);
                ReleaseGray(frameGray);
                out.x += rx;
                out.y += ry;
                usedRoi = true;
                usedMargin = kRoiMargin;
                didVerify = true;
                std::cout << "    [耗时] ROI精搜=" << ElapsedMs(tSearch0) << " ms" << std::endl;
            }
        } else if (frameIndex >= nextSearchFrame){
            // SEARCH：全图粗搜（0.5× 缩放）找候选
            const auto tSearch0 = std::chrono::steady_clock::now();
            GrayImage frameGray = convert_to_gray(frame);
            GrayImage coarseFrame = ResizeGrayImage(frameGray, kCoarseScale);
            double coarseScale = 0.0;
            coarseOut = SearchTemplates(coarseFrame, tmplCoarseScales, coarseScaleValues, kCoarseTau, coarseScale);
            ReleaseGray(coarseFrame);
            ReleaseGray(frameGray);
            didCoarse = true;
            if (coarseOut.found){
                pendingCand.x = static_cast<int>(coarseOut.x / kCoarseScale);
                pendingCand.y = static_cast<int>(coarseOut.y / kCoarseScale);
                pendingCand.wth = static_cast<int>(coarseOut.wth / kCoarseScale);
                pendingCand.hgth = static_cast<int>(coarseOut.hgth / kCoarseScale);
                pendingCand.score_NCC = coarseOut.score_NCC;
                hasPending = true;
            } else {
                searchInterval *= 2;
                if (searchInterval > kSearchEveryMax) searchInterval = kSearchEveryMax;
            }
            nextSearchFrame = frameIndex + searchInterval;
            std::cout << "    [耗时] 全图粗搜=" << ElapsedMs(tSearch0) << " ms" << std::endl;
        }

        // ---- 2) 状态迁移 ----
        if (state == TrackingState::TRACK){
            if (out.found){
                // 找到：更新位置与速度（EMA 平滑）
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
                lostCount = 0;
                const double speed = std::sqrt(velX * velX + velY * velY);
                margin = kRoiMargin + static_cast<int>(speed * kMarginPerSpeed);
                if (margin > kRoiMarginMax) margin = kRoiMarginMax;
            } else if (didVerify){
                // 没找到：ROI 扩大，丢得够多就回到 SEARCH
                ++lostCount;
                margin *= 2;
                if (margin > kRoiMarginMax || lostCount >= kMaxMissFrames){
                    state = TrackingState::SEARCH;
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
                // 极端情况：连 ROI 都裁不出来，直接回 SEARCH
                state = TrackingState::SEARCH;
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
                searchInterval = kSearchEvery;
                if (confirmCount >= kConfirmFrames){
                    // 连续确认成功 -> 进入跟踪
                    state = TrackingState::TRACK;
                    prevResult = out;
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
                    nextSearchFrame = frameIndex + searchInterval;
                }
            } else {
                confirmCount = 0;
                searchInterval *= 2;
                if (searchInterval > kSearchEveryMax) searchInterval = kSearchEveryMax;
                nextSearchFrame = frameIndex + searchInterval;
            }
        }

        // ---- 3) 输出 + 显示 ----
        std::cout << "帧 " << frameIndex << ": ";
        if (didVerify){
            std::cout << "NCC=" << out.score_NCC;
            if (out.found){
                std::cout << "  尺度=" << bestScale
                          << "  位置=(" << out.x << "," << out.y << ")"
                          << "  大小=" << out.wth << "x" << out.hgth
                          << "  找到";
            } else {
                std::cout << "  未找到";
            }
            if (usedRoi){
                std::cout << "  [ROI m=" << usedMargin << "]";
            }
            if (state == TrackingState::TRACK && out.found && haveVelocity){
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
        std::cout << "  {" << (state == TrackingState::TRACK ? "TRACK" : "SEARCH") << "}" << std::endl;

        cv::Mat vis = frame.clone();
        DrawResult(vis, out);
        videoOut.write(vis);
        cv::imshow("Mode 2 - single ref (NCC + ROI + velocity)", vis);
        const int key = cv::waitKey(1);
        if (key == 27 || key == 'q' || key == 'Q') break;
        ++frameIndex;
    }

    videoOut.close();
    for (size_t i = 0; i < tmplScales.size(); ++i) ReleaseGray(tmplScales[i]);
    for (size_t i = 0; i < tmplCoarseScales.size(); ++i) ReleaseGray(tmplCoarseScales[i]);
    cv::destroyAllWindows();
    return 0;
}

int RunVideoSingleRefTest(const std::string& videoPath, const std::vector<std::string>& tmplPaths,
                                 bool useBcConfirm, bool saveVideo, bool useKalman){
    cv::VideoCapture cap(videoPath);
    if (!cap.isOpened()){
        std::cerr << "无法打开视频: " << videoPath << std::endl;
        return 1;
    }
    if (tmplPaths.empty()){
        std::cerr << "模式 5 至少需要选择一张参考图" << std::endl;
        return 1;
    }

    // ---- 模式 5 参数（实验值，可对比模式 2 调）----
    const double kNccTauTrack   = 0.55;    // TRACK 时 NCC 阈值
    const double kNccTauAcquire = 0.58;    // SEARCH 精搜确认阈值
    const double kHistAdmitTau  = 0.30;    // 颜色准入阈值（进 TRACK）
    const double kHistExitTau   = 0.65;    // 颜色退出阈值（留在 TRACK）
    const double kNccHighBcTau  = 0.69;    // TRACK 中 NCC 达到该值时，BC 改用准入门槛
    const int    kConfirmFrames = 2;       // SEARCH 连续确认次数
    const int    kMaxMissFrames = 3;       // TRACK 连续检测失败次数 -> SEARCH
    const double kSearchScale   = 0.25;    // 后台全图粗搜降采样倍数
    const double kSearchTau     = 0.35;    // 后台粗搜候选阈值
    const int    kSearchStride  = 2;       // 粗搜跳点步长（2 = 隔点搜索）
    const double kRoiHalfScale  = 0.5;     // TRACK ROI 先在半分辨率粗找
    const double kRoiHalfTau    = 0.20;    // 半分辨率 ROI 粗找阈值
    const int    kTrackScaleCount = 3;     // TRACK 只搜当前尺度附近的几个尺度
    const int    kSearchThreads = 4;       // 固定线程池线程数
    const int    kBgMaxAge      = 30;      // 后台结果最多落后多少帧
    const int    kRoiMargin     = 40;      // ROI 基础外扩像素
    const double kMarginPerSpeed = 2.0;    // 每 1 px/帧速度增加的 margin
    const double kVelocityAlpha = 0.5;     // 速度平滑系数
    const int    kRoiMarginMax  = 640;     // ROI margin 上限
    const int    kSearchEvery   = 3;       // 后台粗搜初始间隔（帧）
    const int    kSearchEveryMax = 12;     // 后台粗搜最大间隔（帧）
    const int    kDetectEvery   = 2;       // TRACK 每几帧做一次 NCC 检测
    const double kPaceMaxFps    = 30.0;    // 帧率封顶

    // ---- 模板：每张参考图 6 个正常尺度 + 6 个半分辨尺度 + 6 个后台粗搜尺度（0.25×）----
    const auto tTpl0 = std::chrono::steady_clock::now();
    std::vector<GrayImage> tmplScales, tmplHalfScales, tmplSearchScales;
    std::vector<double> scaleValues, halfScaleValues, searchScaleValues;
    std::vector<int> normalRefIds, halfRefIds, searchRefIds;
    std::vector<ColorImage> tmplColors;
    std::vector<cv::Size> refSizes;
    const int kScaleCount = static_cast<int>(sizeof(scales_arr) / sizeof(scales_arr[0]));
    for (size_t ref = 0; ref < tmplPaths.size(); ++ref){
        cv::Mat tmplMat = cv::imread(tmplPaths[ref]);
        if (tmplMat.empty()){
            std::cerr << "无法读取模板图: " << tmplPaths[ref] << std::endl;
            return 1;
        }
        refSizes.push_back(cv::Size(tmplMat.cols, tmplMat.rows));
        GrayImage tmplGray = convert_to_gray(tmplMat);
        for (int i = 0; i < kScaleCount; ++i){
            GrayImage t = ResizeGrayImage(tmplGray, scales_arr[i]);
            if (t.width >= 2 && t.height >= 2){
                tmplScales.push_back(t);
                scaleValues.push_back(scales_arr[i]);
                normalRefIds.push_back(static_cast<int>(ref));
            } else {
                ReleaseGray(t);
            }
            GrayImage h = ResizeGrayImage(tmplGray, scales_arr[i] * kRoiHalfScale);
            if (h.width >= 2 && h.height >= 2){
                tmplHalfScales.push_back(h);
                halfScaleValues.push_back(scales_arr[i]);
                halfRefIds.push_back(static_cast<int>(ref));
            } else {
                ReleaseGray(h);
            }
            GrayImage s = ResizeGrayImage(tmplGray, scales_arr[i] * kSearchScale);
            if (s.width >= 2 && s.height >= 2){
                tmplSearchScales.push_back(s);
                searchScaleValues.push_back(scales_arr[i]);
                searchRefIds.push_back(static_cast<int>(ref));
            } else {
                ReleaseGray(s);
            }
        }
        ReleaseGray(tmplGray);
        if (useBcConfirm) tmplColors.push_back(convert_to_color(tmplMat));
    }
    const double tplMs = ElapsedMs(tTpl0);

    const double srcFps = cap.get(cv::CAP_PROP_FPS);
    const double paceFps = (srcFps > 1.0) ? std::min(srcFps, kPaceMaxFps) : kPaceMaxFps;
    const double paceMs = 1000.0 / paceFps;

    const std::string modeTag = useKalman ? "模式4" : "模式5";
    OptionalVideoWriter videoOut;
    videoOut.open(videoPath, useKalman ? 4 : 5, saveVideo, paceFps,
                  cv::Size(static_cast<int>(cap.get(cv::CAP_PROP_FRAME_WIDTH)),
                           static_cast<int>(cap.get(cv::CAP_PROP_FRAME_HEIGHT))));

    std::cout << "---- " << (useKalman
        ? "模式 4: 模式 5 + 高阶卡尔曼滤波（实验版）"
        : "模式 5: 模式 2 的测试版（多参考 + 后台粗搜等，实验版）") << "----" << std::endl;
    if (useKalman){
        std::cout << "说明：模式 4 在模式 5 的多参考/BC/线程池/ROI 基础上加入四阶卡尔曼滤波，"
                  << "状态为 [位置, 速度, 加速度, 加加速度]。" << std::endl;
    } else {
        std::cout << "说明：模式 5 是模式 2 的测试版；模式 2 保持不变，用于对照实验。" << std::endl;
    }
    std::cout << "特性：" << (useKalman ? "四阶卡尔曼滤波 + " : "")
              << "多参考 + 颜色确认开关 + 后台粗搜(0.25×、固定线程池、跳点) + TRACK 只搜当前参考/尺度 + ROI 先 0.5× 粗找再原图精找 + 隔帧检测/预测 + 帧率封顶(<=30 fps)" << std::endl;
    std::cout << "视频: " << videoPath << std::endl;
    std::cout << "参考模板: " << tmplPaths.size() << " 张（同一目标）" << std::endl;
    for (size_t ref = 0; ref < tmplPaths.size(); ++ref){
        std::cout << "  [" << (ref + 1) << "] " << tmplPaths[ref]
                  << " (" << refSizes[ref].width << "x" << refSizes[ref].height << ")" << std::endl;
    }
    std::cout << "    [耗时] 模板准备=" << tplMs << " ms（" << tmplScales.size()
              << " 个正常模板 + " << tmplHalfScales.size() << " 个半分辨模板 + "
              << tmplSearchScales.size() << " 个后台粗搜模板，来自 " << tmplPaths.size()
              << " 张参考）" << std::endl;
    std::cout << "    [" << modeTag << "] BC 颜色确认: " << (useBcConfirm ? "开" : "关") << std::endl;
    if (useBcConfirm){
        std::cout << "    [" << modeTag << "] NCC: 跟踪=" << kNccTauTrack << " 精搜确认=" << kNccTauAcquire
                  << "；颜色 BC: 准入=" << kHistAdmitTau << " 退出=" << kHistExitTau
                  << "（多参考取最高 BC）" << std::endl;
        std::cout << "    [" << modeTag << "] TRACK 颜色规则: NCC≥" << kNccHighBcTau
                  << " 时要求 BC≥" << kHistAdmitTau << "；否则 BC≥" << kHistExitTau << std::endl;
    } else {
        std::cout << "    [" << modeTag << "] NCC: 跟踪=" << kNccTauTrack << " 精搜确认=" << kNccTauAcquire
                  << "；颜色 BC 只作为开关关闭，本次不计算 BC" << std::endl;
    }
    std::cout << "    [" << modeTag << "] 后台粗搜: " << kSearchScale << "x，粗搜阈值=" << kSearchTau
              << "，跳点步长=" << kSearchStride << "，固定线程池并行"
              << "；结果年龄上限=" << kBgMaxAge << " 帧；检测间隔=" << kDetectEvery << " 帧" << std::endl;
    std::cout << "    [" << modeTag << "] TRACK: 只用上次命中的参考 + 最近 " << kTrackScaleCount
              << " 个尺度；ROI 先 " << kRoiHalfScale << "x 粗找再回原图精找；固定线程池="
              << kSearchThreads << " 线程" << std::endl;
    std::cout << "    [" << modeTag << "] 帧率目标=" << paceFps << " fps（源=" << srcFps
              << "，封顶=" << kPaceMaxFps << "）" << std::endl;

    TrackingState state = TrackingState::SEARCH;

    ResultData prevResult;
    double lastCx = 0.0, lastCy = 0.0;
    double velX = 0.0, velY = 0.0;
    bool haveVelocity = false;
    HighOrderKalman2D kalman;
    bool kalmanReady = false;
    int margin = kRoiMargin;
    int lostCount = 0;
    int confirmCount = 0;
    int searchInterval = kSearchEvery;
    int nextSearchFrame = 0;
    int nextDetectFrame = 0;
    int lastDetectFrame = 0;
    int activeRef = -1;          // TRACK 时只使用上次命中的参考图；SEARCH 时重新全搜
    double activeScale = 1.0;    // TRACK 时只搜这个尺度附近的几个尺度

#ifdef _WIN32
    HighResolutionTimer timerGuard;
#endif

    ThreadPool searchPool(kSearchThreads);
    const std::vector<int> allNormalIndices = AllTemplateIndices(tmplScales.size());
    const std::vector<int> allSearchIndices = AllTemplateIndices(tmplSearchScales.size());

    // ---- 后台粗搜线程：一帧任务 -> 一个候选结果（只保留最新任务）----
    std::mutex bgMutex;
    std::condition_variable bgCv;
    BgJob bgJob;
    BgResult bgResult;
    bool bgHasJob = false;
    bool bgStop = false;
    bool bgBusy = false;
    bool bgResultFresh = false;

    std::thread bgWorker([&](){
        for (;;){
            BgJob job;
            {
                std::unique_lock<std::mutex> lock(bgMutex);
                bgCv.wait(lock, [&]{ return bgStop || bgHasJob; });
                if (bgStop && !bgHasJob) break;
                job.frame = bgJob.frame;
                job.frameIndex = bgJob.frameIndex;
                bgHasJob = false;
            }

            const auto t0 = std::chrono::steady_clock::now();
            GrayImage frameGray = convert_to_gray(job.frame);
            GrayImage coarseFrame = ResizeGrayImage(frameGray, kSearchScale);
            double searchScale = 0.0;
            int searchTemplateIndex = -1;
            ResultData found = SearchTemplatesPool(
                searchPool, coarseFrame, tmplSearchScales, searchScaleValues,
                allSearchIndices, kSearchTau, kSearchStride, searchScale, searchTemplateIndex);
            ReleaseGray(coarseFrame);
            ReleaseGray(frameGray);

            BgResult res;
            res.found = found.found;
            res.cand = found;
            res.frameIndex = job.frameIndex;
            res.ms = ElapsedMs(t0);
            {
                std::lock_guard<std::mutex> lock(bgMutex);
                bgResult = res;
                bgResultFresh = true;
                bgBusy = false;
            }
        }
    });

    auto RefreshBgResult = [&](BgResult& res) -> bool {
        std::lock_guard<std::mutex> lock(bgMutex);
        if (!bgResultFresh) return false;
        res = bgResult;
        bgResultFresh = false;
        return true;
    };

    auto PublishBgSearch = [&](const cv::Mat& frame, int frameIndex) -> bool {
        {
            std::lock_guard<std::mutex> lock(bgMutex);
            if (bgBusy || bgHasJob) return false;
            bgJob.frame = frame.clone();
            bgJob.frameIndex = frameIndex;
            bgHasJob = true;
            bgBusy = true;
        }
        bgCv.notify_one();
        return true;
    };

    cv::Mat frame;
    int frameIndex = 0;
    while (true){
        const auto tFrame0 = std::chrono::steady_clock::now();
        if (!cap.read(frame)) break;

        ResultData out;
        out.score_NCC = -2.0;
        ResultData predicted;
        bool didDetect = false;
        bool didPredict = false;
        bool didPublish = false;
        bool hasBc = false;
        bool usedRoi = false;
        int usedMargin = 0;
        double bestScale = 0.0;

        BgResult bgRes;
        const bool haveBg = RefreshBgResult(bgRes);
        if (useKalman && state == TrackingState::TRACK && kalmanReady){
            kalman.Predict(1.0);
        }

        if (state == TrackingState::SEARCH){
            if (haveBg){
                const int age = frameIndex - bgRes.frameIndex;
                bool refinedThisFrame = false;
                if (bgRes.found && age <= kBgMaxAge){
                    ResultData cand;
                    cand.x = static_cast<int>(std::lround(bgRes.cand.x / kSearchScale));
                    cand.y = static_cast<int>(std::lround(bgRes.cand.y / kSearchScale));
                    cand.wth = static_cast<int>(std::lround(bgRes.cand.wth / kSearchScale));
                    cand.hgth = static_cast<int>(std::lround(bgRes.cand.hgth / kSearchScale));
                    cand.score_NCC = bgRes.cand.score_NCC;

                    // 结果可能已经落后几帧，ROI 稍微放大；再用当前帧原图精搜
                    const int refineMargin = kRoiMargin + std::min(age * 4, 200);
                    int rx, ry, rw, rh;
                    if (MakeRoiRect(cand, frame.cols, frame.rows, refineMargin, rx, ry, rw, rh)){
                        const auto tSearch0 = std::chrono::steady_clock::now();
                        GrayImage roiGray = convert_to_gray(frame(cv::Rect(rx, ry, rw, rh)));
                        int bestTemplateIndex = -1;
                        out = SearchTemplatesPool(searchPool, roiGray, tmplScales, scaleValues,
                                                  allNormalIndices, kNccTauAcquire, 1,
                                                  bestScale, bestTemplateIndex);
                        ReleaseGray(roiGray);
                        out.x += rx;
                        out.y += ry;
                        didDetect = true;
                        refinedThisFrame = true;
                        usedRoi = true;
                        usedMargin = refineMargin;
                        if (out.found){
                            if (useBcConfirm){
                                const double bc = HistBcForBox(frame, out, tmplColors);
                                out.score_STATIC = bc;
                                hasBc = true;
                                if (bc < kHistAdmitTau){
                                    out.found = false;
                                }
                            }
                            if (out.found && bestTemplateIndex >= 0 &&
                                bestTemplateIndex < static_cast<int>(normalRefIds.size())){
                                // SEARCH 成功后记住命中的参考和尺度，TRACK 只搜它们附近
                                activeRef = normalRefIds[bestTemplateIndex];
                                activeScale = scaleValues[bestTemplateIndex];
                            }
                        }
                        std::cout << "    [耗时] ROI精搜=" << ElapsedMs(tSearch0) << " ms" << std::endl;
                    }
                }

                bool accepted = refinedThisFrame && out.found;
                if (accepted){
                    ++confirmCount;
                    searchInterval = kSearchEvery;
                    if (confirmCount >= kConfirmFrames){
                        // 连续确认成功 -> 进入 TRACK
                        state = TrackingState::TRACK;
                        prevResult = out;
                        lastCx = out.x + out.wth * 0.5;
                        lastCy = out.y + out.hgth * 0.5;
                        velX = 0.0;
                        velY = 0.0;
                        haveVelocity = false;
                        margin = kRoiMargin;
                        lostCount = 0;
                        confirmCount = 0;
                        searchInterval = kSearchEvery;
                        nextDetectFrame = frameIndex + kDetectEvery;
                        lastDetectFrame = frameIndex;
                        if (useKalman){
                            kalman.Init(lastCx, lastCy);
                            kalmanReady = true;
                        }
                    } else {
                        nextSearchFrame = frameIndex + searchInterval;
                    }
                } else {
                    confirmCount = 0;
                    searchInterval = std::min(searchInterval * 2, kSearchEveryMax);
                    nextSearchFrame = frameIndex + searchInterval;
                }

                std::cout << "    [后台粗搜] 来源帧=" << bgRes.frameIndex
                          << "  年龄=" << age << " 帧  粗搜=" << bgRes.ms << " ms"
                          << "  NCC=" << bgRes.cand.score_NCC
                          << (bgRes.found ? "  有候选" : "  无候选") << std::endl;
            }

            // 没有待精搜结果时，继续投递下一帧给后台（收到结果后先精搜）
            if (state == TrackingState::SEARCH && !haveBg && frameIndex >= nextSearchFrame){
                if (PublishBgSearch(frame, frameIndex)){
                    didPublish = true;
                    nextSearchFrame = frameIndex + searchInterval;
                }
            }
        } else {
            // ---- TRACK：隔帧检测 + 预测帧 ----
            if (frameIndex >= nextDetectFrame){
                didDetect = true;
                nextDetectFrame = frameIndex + kDetectEvery;

                const int elapsedSinceDetect = std::max(1, frameIndex - lastDetectFrame);
                ResultData predictedCenter = prevResult;
                if (useKalman && kalmanReady){
                    predictedCenter.x = static_cast<int>(std::lround(
                        kalman.PositionX() - prevResult.wth * 0.5));
                    predictedCenter.y = static_cast<int>(std::lround(
                        kalman.PositionY() - prevResult.hgth * 0.5));
                } else {
                    predictedCenter.x = static_cast<int>(std::lround(
                        lastCx + velX * elapsedSinceDetect - prevResult.wth * 0.5));
                    predictedCenter.y = static_cast<int>(std::lround(
                        lastCy + velY * elapsedSinceDetect - prevResult.hgth * 0.5));
                }

                int rx, ry, rw, rh;
                bool tried = false;
                if (MakeRoiRect(predictedCenter, frame.cols, frame.rows, margin, rx, ry, rw, rh)){
                    const auto tSearch0 = std::chrono::steady_clock::now();
                    GrayImage roiGray = convert_to_gray(frame(cv::Rect(rx, ry, rw, rh)));
                    GrayImage halfRoi = ResizeGrayImage(roiGray, kRoiHalfScale);

                    // 1) 半分辨率粗找：只用上次命中的参考 + 当前尺度附近 2~3 个尺度
                    const std::vector<int> halfIndices = SelectNearbyIndices(
                        activeRef, activeScale, halfRefIds, halfScaleValues, kTrackScaleCount);
                    double halfScale = 0.0;
                    int halfIndex = -1;
                    ResultData halfOut = SearchTemplatesPool(
                        searchPool, halfRoi, tmplHalfScales, halfScaleValues,
                        halfIndices, kRoiHalfTau, 1, halfScale, halfIndex);
                    ReleaseGray(halfRoi);
                    const double halfMs = ElapsedMs(tSearch0);

                    // 2) 回原图、在候选附近精找：仍只用当前参考附近尺度
                    if (halfOut.found){
                        ResultData cand;
                        cand.x = halfOut.x * 2 + rx;
                        cand.y = halfOut.y * 2 + ry;
                        cand.wth = halfOut.wth * 2;
                        cand.hgth = halfOut.hgth * 2;
                        cand.score_NCC = halfOut.score_NCC;
                        int frx, fry, frw, frh;
                        if (MakeRoiRect(cand, frame.cols, frame.rows, kRoiMargin, frx, fry, frw, frh)){
                            GrayImage refineRoi = convert_to_gray(frame(cv::Rect(frx, fry, frw, frh)));
                            const std::vector<int> fullIndices = SelectNearbyIndices(
                                activeRef, halfScale, normalRefIds, scaleValues, kTrackScaleCount);
                            int bestTemplateIndex = -1;
                            out = SearchTemplatesPool(
                                searchPool, refineRoi, tmplScales, scaleValues,
                                fullIndices, kNccTauTrack, 1, bestScale, bestTemplateIndex);
                            ReleaseGray(refineRoi);
                            out.x += frx;
                            out.y += fry;
                            if (out.found){
                                if (useBcConfirm){
                                    const double bc = HistBcForBox(frame, out, tmplColors);
                                    out.score_STATIC = bc;
                                    hasBc = true;
                                    // TRACK：正常用退出阈值 0.55；NCC 很高（>=0.70）时改用准入门槛 0.60，
                                    // 避免高 NCC 的背景误锁。低 NCC 仍允许颜色退出迟滞。
                                    const double histGate =
                                        (out.score_NCC >= kNccHighBcTau) ? kHistAdmitTau : kHistExitTau;
                                    if (bc < histGate){
                                        out.found = false;
                                    }
                                }
                                if (out.found && bestTemplateIndex >= 0 &&
                                    bestTemplateIndex < static_cast<int>(normalRefIds.size())){
                                    activeRef = normalRefIds[bestTemplateIndex];
                                    activeScale = scaleValues[bestTemplateIndex];
                                }
                            }
                        }
                    }
                    ReleaseGray(roiGray);
                    tried = true;
                    usedRoi = true;
                    usedMargin = margin;
                    std::cout << "    [耗时] ROI半分辨=" << halfMs << " ms" << std::endl;
                    std::cout << "    [耗时] ROI跟踪=" << ElapsedMs(tSearch0) << " ms" << std::endl;
                }

                if (tried && out.found){
                    const double cx = out.x + out.wth * 0.5;
                    const double cy = out.y + out.hgth * 0.5;
                    const int detectGap = std::max(1, frameIndex - lastDetectFrame);
                    if (useKalman && kalmanReady){
                        kalman.Update(cx, cy);
                        velX = kalman.VelocityX();
                        velY = kalman.VelocityY();
                        haveVelocity = true;
                    } else if (haveVelocity){
                        const double measuredVx = (cx - lastCx) / detectGap;
                        const double measuredVy = (cy - lastCy) / detectGap;
                        velX = kVelocityAlpha * measuredVx + (1.0 - kVelocityAlpha) * velX;
                        velY = kVelocityAlpha * measuredVy + (1.0 - kVelocityAlpha) * velY;
                    } else {
                        velX = (cx - lastCx) / detectGap;
                        velY = (cy - lastCy) / detectGap;
                        haveVelocity = true;
                    }
                    lastCx = cx;
                    lastCy = cy;
                    prevResult = out;
                    lastDetectFrame = frameIndex;
                    lostCount = 0;
                    const double speed = std::sqrt(velX * velX + velY * velY);
                    margin = kRoiMargin + static_cast<int>(speed * kMarginPerSpeed);
                    if (margin > kRoiMarginMax) margin = kRoiMarginMax;
                } else {
                    // 检测失败：不清位置，只清速度；预测帧停在最后位置，避免越飘越远
                    ++lostCount;
                    margin *= 2;
                    velX = 0.0;
                    velY = 0.0;
                    haveVelocity = false;
                    if (margin > kRoiMarginMax || lostCount >= kMaxMissFrames){
                        state = TrackingState::SEARCH;
                        margin = kRoiMargin;
                        lostCount = 0;
                        confirmCount = 0;
                        velX = 0.0;
                        velY = 0.0;
                        haveVelocity = false;
                        kalmanReady = false;
                        activeRef = -1;
                        activeScale = 1.0;
                        searchInterval = kSearchEvery;
                        nextSearchFrame = frameIndex;
                    }
                }
            } else {
                didPredict = true;
                // PRED 的分数/尺度沿用上一次最近的 NCC，位置使用运动预测：
                // 模式 4 用卡尔曼位置，模式 5 用速度 EMA 外推，避免黄色框与下一帧绿色框视觉跳变。
                predicted = prevResult;
                if (useKalman && kalmanReady){
                    predicted.x = static_cast<int>(std::lround(
                        kalman.PositionX() - prevResult.wth * 0.5));
                    predicted.y = static_cast<int>(std::lround(
                        kalman.PositionY() - prevResult.hgth * 0.5));
                } else {
                    const int elapsedSinceDetect = std::max(1, frameIndex - lastDetectFrame);
                    predicted.x = static_cast<int>(std::lround(
                        lastCx + velX * elapsedSinceDetect - prevResult.wth * 0.5));
                    predicted.y = static_cast<int>(std::lround(
                        lastCy + velY * elapsedSinceDetect - prevResult.hgth * 0.5));
                }
            }
        }

        // ---- 日志 ----
        std::cout << "帧 " << frameIndex << ": ";
        if (didDetect){
            std::cout << "NCC=" << out.score_NCC;
            if (hasBc) std::cout << "  BC=" << out.score_STATIC;
            if (out.found){
                std::cout << "  尺度=" << bestScale
                          << "  位置=(" << out.x << "," << out.y << ")"
                          << "  大小=" << out.wth << "x" << out.hgth
                          << "  找到";
            } else {
                std::cout << "  未找到";
            }
            if (usedRoi) std::cout << "  [ROI m=" << usedMargin << "]";
            if (state == TrackingState::TRACK && out.found && haveVelocity){
                std::cout << "  v=(" << std::lround(velX) << "," << std::lround(velY) << ")";
            }
        } else if (didPredict){
            std::cout << "[预测] 位置=(" << predicted.x << "," << predicted.y << ")"
                      << "  大小=" << predicted.wth << "x" << predicted.hgth
                      << "  NCC=" << predicted.score_NCC;
            if (useBcConfirm) std::cout << "  BC=" << predicted.score_STATIC;
        } else if (didPublish){
            std::cout << "[后台粗搜已投递]";
        } else {
            std::cout << "[搜索中：等待后台结果]";
        }
        std::cout << "  {" << (state == TrackingState::TRACK ? "TRACK" : "SEARCH") << "}" << std::endl;

        // ---- 显示 ----
        cv::Mat vis = frame.clone();
        if (didPredict){
            DrawBox(vis, predicted.x, predicted.y, predicted.wth, predicted.hgth,
                    cv::Scalar(0, 165, 255), 2);
            cv::putText(vis, "PRED",
                        cv::Point(std::max(0, predicted.x), std::max(15, predicted.y - 6)),
                        cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 165, 255), 2);
        } else {
            DrawResult(vis, out);
        }
        videoOut.write(vis);
        cv::imshow("Mode 5 - mode2 test (color + async + interleave)", vis);

        // ---- 帧率封顶：处理得比目标快时，等到下一帧时间 ----
        const double usedMs = ElapsedMs(tFrame0);
        int waitMs = static_cast<int>(paceMs - usedMs);
        if (waitMs < 1) waitMs = 1;
        const int key = cv::waitKey(waitMs);
        if (key == 27 || key == 'q' || key == 'Q') break;
        ++frameIndex;
    }

    {
        std::lock_guard<std::mutex> lock(bgMutex);
        bgStop = true;
    }
    bgCv.notify_all();
    bgWorker.join();

    videoOut.close();
    for (size_t i = 0; i < tmplScales.size(); ++i) ReleaseGray(tmplScales[i]);
    for (size_t i = 0; i < tmplHalfScales.size(); ++i) ReleaseGray(tmplHalfScales[i]);
    for (size_t i = 0; i < tmplSearchScales.size(); ++i) ReleaseGray(tmplSearchScales[i]);
    for (size_t i = 0; i < tmplColors.size(); ++i) ReleaseColor(tmplColors[i]);
    cv::destroyAllWindows();
    return 0;
}

int RunVideoMultiTargetTest(const std::string& videoPath,
                                   const std::vector<std::vector<std::string>>& refGroups,
                                   bool useBcConfirm, bool saveVideo){
    cv::VideoCapture cap(videoPath);
    if (!cap.isOpened()){
        std::cerr << "无法打开视频: " << videoPath << std::endl;
        return 1;
    }
    if (refGroups.empty()){
        std::cerr << "模式 6 至少需要一个目标组（每组至少一张参考图）" << std::endl;
        return 1;
    }

    // ---- 模式 6 参数（跟踪/确认/后台发现沿用模式 5；多峰阈值沿用旧多目标引擎）----
    const int    kMaxTargets     = 4;      // 最多同时跟踪 4 个目标
    const int    kMaxRefsPerGroup = 6;     // 每个目标最多 6 张参考
    const double kNccTauTrack    = 0.55;
    const double kNccTauAcquire  = 0.45;
    const double kHistAdmitTau   = 0.60;
    const double kHistExitTau    = 0.55;
    const double kNccHighBcTau   = 0.70;
    const int    kMaxMissFrames  = 3;
    const double kSearchScale    = 0.25;   // 后台全图发现降采样
    const double kSearchTau      = 0.35;   // 全图发现候选阈值
    const int    kSearchStride   = 2;      // 全图发现跳点步长
    const double kRoiHalfScale   = 0.5;    // TRACK ROI 先半分辨粗找
    const double kRoiHalfTau     = 0.30;
    const int    kTrackScaleCount = 3;
    const int    kSearchThreads  = 4;
    const int    kBgMaxAge       = 30;
    const int    kRoiMargin      = 40;
    const double kMarginPerSpeed = 2.0;
    const double kVelocityAlpha  = 0.5;
    const int    kRoiMarginMax   = 640;
    const int    kDetectEvery    = 2;
    const double kPaceMaxFps     = 30.0;
    const int    kPeaksPerTmpl   = 3;
    const double kNmsIoU         = 0.4;
    const double kMergeIoU       = 0.4;
    const int    kBgPublishEvery = 20;
    const double kBgRefineSpeed  = 4.0;

    // ---- 每组模板：正常 6 尺度 + 半分辨 6 尺度 + 后台发现 6 尺度（0.25×）----
    const int groupCount = static_cast<int>(std::min<size_t>(refGroups.size(), kMaxTargets));
    std::vector<RefGroup> groups(static_cast<size_t>(groupCount));
    const auto tBuild0 = std::chrono::steady_clock::now();
    const int kScaleCount = static_cast<int>(sizeof(scales_arr) / sizeof(scales_arr[0]));
    for (int g = 0; g < groupCount; ++g){
        const std::vector<std::string>& paths = refGroups[static_cast<size_t>(g)];
        if (paths.empty()){
            std::cerr << "目标组 " << (g + 1) << " 没有参考图片" << std::endl;
            return 1;
        }
        RefGroup& grp = groups[static_cast<size_t>(g)];
        const int refCount = static_cast<int>(std::min<size_t>(paths.size(), kMaxRefsPerGroup));
        for (int r = 0; r < refCount; ++r){
            const std::string& path = paths[static_cast<size_t>(r)];
            cv::Mat m = cv::imread(path);
            if (m.empty()){
                std::cerr << "无法读取模板图: " << path << std::endl;
                return 1;
            }
            grp.paths.push_back(path);
            grp.sizes.push_back(cv::Size(m.cols, m.rows));
            GrayImage tg = convert_to_gray(m);
            if (useBcConfirm) grp.colors.push_back(convert_to_color(m));
            for (int i = 0; i < kScaleCount; ++i){
                GrayImage t = ResizeGrayImage(tg, scales_arr[i]);
                if (t.width >= 2 && t.height >= 2){
                    grp.scales.push_back(t);
                    grp.scaleValues.push_back(scales_arr[i]);
                    grp.refIds.push_back(r);
                } else ReleaseGray(t);
                GrayImage h = ResizeGrayImage(tg, scales_arr[i] * kRoiHalfScale);
                if (h.width >= 2 && h.height >= 2){
                    grp.halfScales.push_back(h);
                    grp.halfScaleValues.push_back(scales_arr[i]);
                    grp.halfRefIds.push_back(r);
                } else ReleaseGray(h);
                GrayImage s = ResizeGrayImage(tg, scales_arr[i] * kSearchScale);
                if (s.width >= 2 && s.height >= 2){
                    grp.searchScales.push_back(s);
                    grp.searchScaleValues.push_back(scales_arr[i]);
                    grp.searchRefIds.push_back(r);
                } else ReleaseGray(s);
            }
            ReleaseGray(tg);
        }
    }
    size_t totalNormal = 0, totalHalf = 0, totalSearch = 0;
    for (int g = 0; g < groupCount; ++g){
        totalNormal += groups[static_cast<size_t>(g)].scales.size();
        totalHalf += groups[static_cast<size_t>(g)].halfScales.size();
        totalSearch += groups[static_cast<size_t>(g)].searchScales.size();
    }

    const double srcFps = cap.get(cv::CAP_PROP_FPS);
    const double paceFps = (srcFps > 1.0) ? std::min(srcFps, kPaceMaxFps) : kPaceMaxFps;
    const double paceMs = 1000.0 / paceFps;

    OptionalVideoWriter videoOut;
    videoOut.open(videoPath, 6, saveVideo, paceFps,
                  cv::Size(static_cast<int>(cap.get(cv::CAP_PROP_FRAME_WIDTH)),
                           static_cast<int>(cap.get(cv::CAP_PROP_FRAME_HEIGHT))));

    std::cout << "---- 模式 6: 模式 5 + 多线程多目标（多目标实验版）----" << std::endl;
    std::cout << "说明：模式 6 是实验版；多峰/多目标核心移植自旧多目标引擎，"
              << "并接入模式 5 的线程池、后台粗搜、半分辨 ROI、activeRef 与颜色确认。" << std::endl;
    std::cout << "特性：多目标(最多 " << kMaxTargets << " 个，每组最多 " << kMaxRefsPerGroup
              << " 张参考) + 多峰/NMS + 后台全图发现(0.25×/跳点/固定线程池) + "
              << "半分辨 ROI 粗找 + activeRef 附近尺度 + 隔帧检测/预测 + 帧率封顶(<=30 fps)"
              << (useBcConfirm ? " + BC 颜色确认" : "（BC 已关闭）") << std::endl;
    std::cout << "视频: " << videoPath << std::endl;
    std::cout << "目标组数: " << groupCount;
    if (static_cast<int>(refGroups.size()) > groupCount){
        std::cout << "（输入 " << refGroups.size() << " 组，只使用前 " << groupCount << " 组）";
    }
    std::cout << std::endl;
    for (int g = 0; g < groupCount; ++g){
        const RefGroup& grp = groups[static_cast<size_t>(g)];
        std::cout << "  目标组 [" << g << "]: " << grp.paths.size() << " 张参考" << std::endl;
        for (size_t r = 0; r < grp.paths.size(); ++r){
            std::cout << "    [" << g << ":" << r << "] " << grp.paths[r]
                      << " (" << grp.sizes[r].width << "x" << grp.sizes[r].height << ")"
                      << std::endl;
        }
        if (refGroups[static_cast<size_t>(g)].size() > grp.paths.size()){
            std::cout << "    提示：该组超过 " << kMaxRefsPerGroup
                      << " 张参考，只使用前 " << grp.paths.size() << " 张" << std::endl;
        }
    }
    std::cout << "    [耗时] 模板准备=" << ElapsedMs(tBuild0) << " ms（正常=" << totalNormal
              << " + 半分辨=" << totalHalf << " + 后台发现=" << totalSearch << "）" << std::endl;
    std::cout << "    [模式6] BC 颜色确认: " << (useBcConfirm ? "开" : "关")
              << "（" << (useBcConfirm ? "SEARCH 准入/TRACK 迟滞" : "跳过颜色判断") << "）" << std::endl;
    std::cout << "    [模式6] NCC: 跟踪=" << kNccTauTrack << " 精搜确认=" << kNccTauAcquire;
    if (useBcConfirm){
        std::cout << "；颜色 BC: 准入=" << kHistAdmitTau << " 退出=" << kHistExitTau;
    }
    std::cout << std::endl;
    std::cout << "    [模式6] 后台全图发现: " << kSearchScale << "x 阈值=" << kSearchTau
              << " 跳点=" << kSearchStride << " 每模板峰数=" << kPeaksPerTmpl
              << " NMS IoU=" << kNmsIoU << " 线程池=" << kSearchThreads
              << "；结果年龄上限=" << kBgMaxAge << " 帧；投递间隔=" << kBgPublishEvery << " 帧" << std::endl;
    std::cout << "    [模式6] 检测间隔=" << kDetectEvery
              << " 帧；帧率目标=" << paceFps << " fps（源=" << srcFps
              << "，封顶=" << kPaceMaxFps << "）" << std::endl;

    ThreadPool searchPool(kSearchThreads);
    std::vector<MultiTargetState> targets;
    std::vector<MultiTargetCand> pendingCands;
    int pendingAge = 0;
    cv::Mat frame;
    ColorImage frameColor;
    int frameIndex = 0;
    int nextDetectFrame = 0;
    int nextBgPublishFrame = kBgPublishEvery;

    // 全图多峰发现：整帧 → 0.25× → 每组多峰 → 合并排序
    auto DiscoverFullFrame = [&](const cv::Mat& img) -> std::vector<MultiTargetCand> {
        std::vector<MultiTargetCand> cands;
        GrayImage frameGray = convert_to_gray(img);
        GrayImage coarseFrame = ResizeGrayImage(frameGray, kSearchScale);
        ReleaseGray(frameGray);
        if (coarseFrame.gray_data != nullptr){
            for (int g = 0; g < groupCount; ++g){
                RefGroup& grp = groups[static_cast<size_t>(g)];
                std::vector<MultiTargetCand> cg = FindMultiPeaksPool(
                    searchPool, coarseFrame, grp.searchScales, grp.searchScaleValues,
                    grp.searchRefIds, kSearchTau, kPeaksPerTmpl, kNmsIoU, kSearchStride,
                    0, 0, 1.0 / kSearchScale);
                for (size_t k = 0; k < cg.size(); ++k){
                    cg[k].group = g;
                    cands.push_back(cg[k]);
                }
            }
        }
        ReleaseGray(coarseFrame);
        std::sort(cands.begin(), cands.end(), [](const MultiTargetCand& a, const MultiTargetCand& b){
            return a.box.score_NCC > b.box.score_NCC;
        });
        return cands;
    };

    // 候选 ROI 精搜确认（可多张参考、可选 BC），通过后加入目标
    auto tryAddTargets = [&](const std::vector<MultiTargetCand>& cands, int age){
        for (size_t ci = 0; ci < cands.size() &&
                            static_cast<int>(targets.size()) < kMaxTargets; ++ci){
            const MultiTargetCand& mc = cands[ci];
            if (mc.group < 0 || mc.group >= groupCount) continue;
            RefGroup& grp = groups[static_cast<size_t>(mc.group)];
            if (frame.empty() || grp.scales.empty()) continue;
            // 每个目标组只保留一个最优目标实例；同组已有目标时不再新增。
            bool sameGroup = false;
            for (const MultiTargetState& t : targets){
                if (t.group == mc.group){ sameGroup = true; break; }
            }
            if (sameGroup) continue;
            bool overlap = false;
            for (const MultiTargetState& t : targets){
                if (BoxIoU(t.box, mc.box) > kMergeIoU){ overlap = true; break; }
            }
            if (overlap) continue;

            int margin = kRoiMargin + (age > 0 ? static_cast<int>(age * kBgRefineSpeed) : 0);
            if (margin > kRoiMarginMax) margin = kRoiMarginMax;
            int rx, ry, rw, rh;
            if (!MakeRoiRect(mc.box, frame.cols, frame.rows, margin, rx, ry, rw, rh)) continue;
            GrayImage roiGray = convert_to_gray(frame(cv::Rect(rx, ry, rw, rh)));
            if (roiGray.gray_data == nullptr) continue;
            const std::vector<int> allNormal = AllTemplateIndices(grp.scales.size());
            double usedScale = 0.0;
            int usedIndex = -1;
            ResultData out = SearchTemplatesPool(
                searchPool, roiGray, grp.scales, grp.scaleValues, allNormal,
                kNccTauAcquire, 1, usedScale, usedIndex);
            ReleaseGray(roiGray);
            if (!out.found) continue;
            out.x += rx;
            out.y += ry;
            if (useBcConfirm){
                const double bc = HistBcForBoxFromColor(frameColor, out, grp.colors);
                out.score_STATIC = bc;
                if (bc < kHistAdmitTau) continue;
            }
            bool overlapAfter = false;
            for (const MultiTargetState& t : targets){
                if (BoxIoU(t.box, out) > kMergeIoU){ overlapAfter = true; break; }
            }
            if (overlapAfter) continue;

            MultiTargetState nt;
            nt.box = out;
            nt.group = mc.group;
            nt.lastCx = out.x + out.wth * 0.5;
            nt.lastCy = out.y + out.hgth * 0.5;
            nt.ref = (usedIndex >= 0 && usedIndex < static_cast<int>(grp.refIds.size()))
                         ? grp.refIds[static_cast<size_t>(usedIndex)] : -1;
            nt.scale = usedScale;
            nt.miss = 0;
            nt.lastDetectFrame = frameIndex;
            nt.seenThisFrame = true;
            targets.push_back(nt);
        }
    };

    // ---- 后台全图发现线程：主线程投递整帧，后台做多峰发现（模板搜索仍走固定线程池）----
    std::mutex bgMutex;
    std::condition_variable bgCv;
    MultiBgJob bgJob;
    MultiBgResult bgResult;
    bool bgHasJob = false;
    bool bgBusy = false;
    bool bgFresh = false;
    bool bgStop = false;
    std::thread bgWorker([&]{
        for (;;){
            MultiBgJob job;
            {
                std::unique_lock<std::mutex> lock(bgMutex);
                bgCv.wait(lock, [&]{ return bgStop || bgHasJob; });
                if (bgStop && !bgHasJob) break;
                job = bgJob;
                bgJob = MultiBgJob();
                bgHasJob = false;
            }
            const auto tBg0 = std::chrono::steady_clock::now();
            std::vector<MultiTargetCand> cands = DiscoverFullFrame(job.frame);
            {
                std::lock_guard<std::mutex> lock(bgMutex);
                bgResult.has = true;
                bgResult.frameIndex = job.frameIndex;
                bgResult.ms = ElapsedMs(tBg0);
                bgResult.cands = std::move(cands);
                bgFresh = true;
                bgBusy = false;
            }
        }
    });

    auto RefreshMultiBgResult = [&](MultiBgResult& res) -> bool {
        std::lock_guard<std::mutex> lock(bgMutex);
        if (!bgFresh) return false;
        res = bgResult;
        bgFresh = false;
        return true;
    };
    auto PublishBgSearch = [&](const cv::Mat& img, int index) -> bool {
        {
            std::lock_guard<std::mutex> lock(bgMutex);
            if (bgBusy || bgHasJob) return false;
            bgJob.frame = img.clone();
            bgJob.frameIndex = index;
            bgJob.has = true;
            bgHasJob = true;
            bgBusy = true;
        }
        bgCv.notify_one();
        return true;
    };

#ifdef _WIN32
    HighResolutionTimer timerGuard;
#endif

    while (true){
        const auto tFrame0 = std::chrono::steady_clock::now();
        if (!cap.read(frame)) break;

        frameColor = ColorImage();
        if (useBcConfirm) frameColor = convert_to_color(frame);

        const bool doDetect = (frameIndex >= nextDetectFrame);
        if (doDetect) nextDetectFrame = frameIndex + kDetectEvery;
        bool lostAny = false;
        for (size_t ti = 0; ti < targets.size(); ++ti) targets[ti].seenThisFrame = false;

        // ---- 1) 跟踪已有目标：半分辨 ROI 粗找 → 原图 ROI 精找（activeRef 附近尺度）----
        if (doDetect){
            for (size_t ti = 0; ti < targets.size(); ){
                MultiTargetState& t = targets[ti];
                if (t.group < 0 || t.group >= groupCount){
                    targets.erase(targets.begin() + static_cast<long long>(ti));
                    lostAny = true;
                    continue;
                }
                RefGroup& grp = groups[static_cast<size_t>(t.group)];
                const int detectGap = std::max(1, frameIndex - t.lastDetectFrame);
                ResultData predicted = t.box;
                predicted.x = static_cast<int>(std::lround(
                    t.lastCx + t.vx * detectGap - t.box.wth * 0.5));
                predicted.y = static_cast<int>(std::lround(
                    t.lastCy + t.vy * detectGap - t.box.hgth * 0.5));
                const double speed = std::sqrt(t.vx * t.vx + t.vy * t.vy);
                int margin = kRoiMargin + static_cast<int>(speed * kMarginPerSpeed);
                if (margin > kRoiMarginMax) margin = kRoiMarginMax;

                ResultData out;
                out.score_NCC = -2.0;
                double usedScale = 0.0;
                int usedIndex = -1;
                int rx, ry, rw, rh;
                if (MakeRoiRect(predicted, frame.cols, frame.rows, margin, rx, ry, rw, rh) &&
                    !grp.halfScales.empty()){
                    GrayImage roiGray = convert_to_gray(frame(cv::Rect(rx, ry, rw, rh)));
                    GrayImage halfRoi = ResizeGrayImage(roiGray, kRoiHalfScale);
                    if (halfRoi.gray_data != nullptr){
                        const std::vector<int> halfIndices = SelectNearbyIndices(
                            t.ref, t.scale, grp.halfRefIds, grp.halfScaleValues, kTrackScaleCount);
                        double halfScale = 0.0;
                        int halfIndex = -1;
                        ResultData halfOut = SearchTemplatesPool(
                            searchPool, halfRoi, grp.halfScales, grp.halfScaleValues,
                            halfIndices, kRoiHalfTau, 1, halfScale, halfIndex);
                        if (halfOut.found){
                            ResultData cand;
                            cand.x = halfOut.x * 2 + rx;
                            cand.y = halfOut.y * 2 + ry;
                            cand.wth = halfOut.wth * 2;
                            cand.hgth = halfOut.hgth * 2;
                            cand.score_NCC = halfOut.score_NCC;
                            int frx, fry, frw, frh;
                            if (MakeRoiRect(cand, frame.cols, frame.rows, kRoiMargin,
                                            frx, fry, frw, frh)){
                                GrayImage refineRoi = convert_to_gray(frame(cv::Rect(frx, fry, frw, frh)));
                                if (refineRoi.gray_data != nullptr){
                                    const std::vector<int> fullIndices = SelectNearbyIndices(
                                        t.ref, halfScale, grp.refIds, grp.scaleValues, kTrackScaleCount);
                                    out = SearchTemplatesPool(
                                        searchPool, refineRoi, grp.scales, grp.scaleValues,
                                        fullIndices, kNccTauTrack, 1, usedScale, usedIndex);
                                    ReleaseGray(refineRoi);
                                    out.x += frx;
                                    out.y += fry;
                                    if (out.found && useBcConfirm){
                                        const double bc = HistBcForBoxFromColor(
                                            frameColor, out, grp.colors);
                                        out.score_STATIC = bc;
                                        const double gate = (out.score_NCC >= kNccHighBcTau)
                                                                ? kHistAdmitTau : kHistExitTau;
                                        if (bc < gate) out.found = false;
                                    }
                                }
                            }
                        }
                    }
                    ReleaseGray(halfRoi);
                    ReleaseGray(roiGray);
                }

                if (out.found){
                    const double cx = out.x + out.wth * 0.5;
                    const double cy = out.y + out.hgth * 0.5;
                    if (t.haveVelocity){
                        const double measuredVx = (cx - t.lastCx) / detectGap;
                        const double measuredVy = (cy - t.lastCy) / detectGap;
                        t.vx = kVelocityAlpha * measuredVx + (1.0 - kVelocityAlpha) * t.vx;
                        t.vy = kVelocityAlpha * measuredVy + (1.0 - kVelocityAlpha) * t.vy;
                    } else {
                        t.vx = (cx - t.lastCx) / detectGap;
                        t.vy = (cy - t.lastCy) / detectGap;
                        t.haveVelocity = true;
                    }
                    t.lastCx = cx;
                    t.lastCy = cy;
                    t.box = out;
                    t.lastDetectFrame = frameIndex;
                    if (usedIndex >= 0 && usedIndex < static_cast<int>(grp.refIds.size())){
                        t.ref = grp.refIds[static_cast<size_t>(usedIndex)];
                    }
                    t.scale = usedScale;
                    t.miss = 0;
                    t.seenThisFrame = true;
                    ++ti;
                } else {
                    ++t.miss;
                    t.vx = 0.0;
                    t.vy = 0.0;
                    t.haveVelocity = false;
                    if (t.miss >= kMaxMissFrames){
                        targets.erase(targets.begin() + static_cast<long long>(ti));
                        lostAny = true;
                    } else {
                        ++ti;
                    }
                }
            }
        }

        // ---- 2) 后台全图发现结果 + 候选确认（每帧最多确认 1 个候选，避免单帧卡顿）----
        MultiBgResult bgRes;
        if (RefreshMultiBgResult(bgRes)){
            const int age = frameIndex - bgRes.frameIndex;
            std::cout << "    [后台全图发现] 来源帧=" << bgRes.frameIndex
                      << " 年龄=" << age << " 帧 耗时=" << bgRes.ms
                      << " ms 候选数=" << bgRes.cands.size() << std::endl;
            if (age <= kBgMaxAge){
                pendingCands = std::move(bgRes.cands);
                pendingAge = age;
            }
        }
        if (static_cast<int>(targets.size()) < kMaxTargets && !pendingCands.empty()){
            if (pendingAge > kBgMaxAge){
                pendingCands.clear();
            } else {
                std::vector<MultiTargetCand> one(1, pendingCands.front());
                pendingCands.erase(pendingCands.begin());
                tryAddTargets(one, pendingAge);
            }
        }
        ++pendingAge;

        // ---- 3) 首帧同步全图多峰发现（保证起步有目标）----
        if (frameIndex == 0 && static_cast<int>(targets.size()) < kMaxTargets){
            const auto tSync0 = std::chrono::steady_clock::now();
            const auto tFind0 = std::chrono::steady_clock::now();
            std::vector<MultiTargetCand> cands = DiscoverFullFrame(frame);
            const double findMs = ElapsedMs(tFind0);
            tryAddTargets(cands, 0);
            nextBgPublishFrame = frameIndex + kBgPublishEvery;
            std::cout << "    [首帧发现] 全图多峰=" << findMs
                      << " ms 总=" << ElapsedMs(tSync0)
                      << " ms 候选数=" << cands.size()
                      << " 目标数=" << targets.size() << std::endl;
        }

        // ---- 4) 投递后台发现帧：目标未满且后台空闲时才投递 ----
        if (lostAny) nextBgPublishFrame = frameIndex;
        if (static_cast<int>(targets.size()) < kMaxTargets &&
            frameIndex >= nextBgPublishFrame){
            if (PublishBgSearch(frame, frameIndex)){
                nextBgPublishFrame = frameIndex + kBgPublishEvery;
                std::cout << "    [后台全图发现已投递] 帧=" << frameIndex << std::endl;
            }
        }

        // ---- 5) 目标去重：重叠框只保留分数更高的 ----
        for (size_t i = 0; i < targets.size(); ++i){
            for (size_t j = i + 1; j < targets.size(); ){
                if (BoxIoU(targets[i].box, targets[j].box) > kMergeIoU){
                    if (targets[j].box.score_NCC > targets[i].box.score_NCC){
                        targets[i] = targets[j];
                    }
                    targets.erase(targets.begin() + static_cast<long long>(j));
                } else {
                    ++j;
                }
            }
        }

        // ---- 6) 日志 ----
        std::cout << "帧 " << frameIndex << ": 目标数=" << targets.size()
                  << (doDetect ? " [检测]" : " [预测]");
        for (size_t ti = 0; ti < targets.size(); ++ti){
            const MultiTargetState& t = targets[ti];
            std::cout << "  [" << ti << "] NCC=" << t.box.score_NCC;
            if (useBcConfirm) std::cout << " BC=" << t.box.score_STATIC;
            std::cout << " 组=" << t.group
                      << " 参考=" << t.ref
                      << " 尺度=" << t.scale
                      << " 位置=(" << t.box.x << "," << t.box.y << ")"
                      << " 大小=" << t.box.wth << "x" << t.box.hgth
                      << (t.seenThisFrame ? " 找到" : " 预测/丢失");
        }
        if (targets.empty()) std::cout << " 未找到目标";
        std::cout << "  {" << (doDetect ? "DETECT" : "PREDICT") << "}" << std::endl;

        // ---- 7) 显示 ----
        cv::Mat vis = frame.clone();
        for (size_t ti = 0; ti < targets.size(); ++ti){
            const MultiTargetState& t = targets[ti];
            const cv::Scalar color = t.seenThisFrame ? cv::Scalar(0, 255, 0)
                                                     : cv::Scalar(0, 165, 255);
            if (t.seenThisFrame){
                DrawResult(vis, t.box, color);
            } else {
                DrawBox(vis, t.box.x, t.box.y, t.box.wth, t.box.hgth, color, 2);
                cv::putText(vis, "PRED",
                            cv::Point(std::max(0, t.box.x), std::max(15, t.box.y - 6)),
                            cv::FONT_HERSHEY_SIMPLEX, 0.6, color, 2);
            }
            cv::putText(vis, "G" + std::to_string(t.group + 1),
                        cv::Point(std::max(0, t.box.x),
                                  std::min(vis.rows - 5, t.box.y + t.box.hgth + 16)),
                        cv::FONT_HERSHEY_SIMPLEX, 0.6, color, 1, cv::LINE_AA);
        }
        cv::putText(vis, "Targets=" + std::to_string(targets.size()),
                    cv::Point(10, 26), cv::FONT_HERSHEY_SIMPLEX, 0.7,
                    cv::Scalar(0, 255, 0), 2);
        videoOut.write(vis);
        cv::imshow("Mode 6 - mode5 + multi-target", vis);

        ReleaseColor(frameColor);

        // ---- 8) 帧率封顶 ----
        const double usedMs = ElapsedMs(tFrame0);
        int waitMs = static_cast<int>(paceMs - usedMs);
        if (waitMs < 1) waitMs = 1;
        const int key = cv::waitKey(waitMs);
        if (key == 27 || key == 'q' || key == 'Q') break;
        ++frameIndex;
    }

    {
        std::lock_guard<std::mutex> lock(bgMutex);
        bgStop = true;
    }
    bgCv.notify_all();
    if (bgWorker.joinable()) bgWorker.join();

    videoOut.close();
    for (int g = 0; g < groupCount; ++g){
        RefGroup& grp = groups[static_cast<size_t>(g)];
        for (size_t i = 0; i < grp.scales.size(); ++i) ReleaseGray(grp.scales[i]);
        for (size_t i = 0; i < grp.halfScales.size(); ++i) ReleaseGray(grp.halfScales[i]);
        for (size_t i = 0; i < grp.searchScales.size(); ++i) ReleaseGray(grp.searchScales[i]);
        for (size_t i = 0; i < grp.colors.size(); ++i) ReleaseColor(grp.colors[i]);
    }
    cv::destroyAllWindows();
    return 0;
}

int RunVideoMultiRefReserved(){
    std::cout << "模式 3（视频找多参考）尚未实现（预留）" << std::endl;
    return 0;
}
