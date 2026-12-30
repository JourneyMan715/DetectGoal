#ifdef _WIN32
// windows.h 要在 Lib/includes.hpp 之前包含：
// includes.hpp 里的 data_structure.hpp 有 using namespace std，之后再解析 windows 头文件会
// 与 std::byte 冲突（C2872）。NOMINMAX 用于避免 min/max 宏破坏 std::min/std::max。
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <mmsystem.h>
#ifdef _MSC_VER
#pragma comment(lib, "comdlg32.lib")   // GetOpenFileNameW 需要
#pragma comment(lib, "winmm.lib")      // timeBeginPeriod 精确帧率等待
#endif
#endif

#include "Lib/includes.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <queue>
#include <sstream>
#include <streambuf>
#include <string>
#include <thread>
#include <utility>
#include <vector>

static double ElapsedMs(const std::chrono::steady_clock::time_point& t0){
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

#ifdef _WIN32
// 把 Windows 计时器精度设为 1 ms；否则 waitKey(32) 实际可能睡 46 ms（15.6 ms 粒度）
class HighResolutionTimer {
public:
    HighResolutionTimer(){ timeBeginPeriod(1); }
    ~HighResolutionTimer(){ timeEndPeriod(1); }
};
#endif

// 可选的检测视频输出：首次使用时创建 writer，结束时在析构/close 中释放。
class OptionalVideoWriter {
public:
    bool open(const std::string& videoPath, int mode, bool enabled, double fps, const cv::Size& size){
        this->enabled = enabled;
        if (!enabled) return true;
        if (fps <= 1.0) fps = 30.0;
        std::error_code ec;
        const std::filesystem::path outDir = std::filesystem::path("build") / "output";
        std::filesystem::create_directories(outDir, ec);
        const auto now = std::chrono::system_clock::now();
        const std::time_t tt = std::chrono::system_clock::to_time_t(now);
        std::tm tm{};
#ifdef _WIN32
        localtime_s(&tm, &tt);
#else
        localtime_r(&tt, &tm);
#endif
        std::ostringstream name;
        name << "mode" << mode << "_" << std::put_time(&tm, "%Y%m%d_%H%M%S") << ".avi";
        path = (outDir / name.str()).string();
        writer.open(path, cv::VideoWriter::fourcc('M', 'J', 'P', 'G'), fps, size);
        if (!writer.isOpened()){
            std::cerr << "无法创建检测视频: " << path << std::endl;
            enabled = false;
            return false;
        }
        std::cout << "检测视频将保存到: " << path << std::endl;
        return true;
    }
    void write(const cv::Mat& frame){
        if (enabled) writer.write(frame);
    }
    void close(){
        if (writer.isOpened()) writer.release();
        if (enabled && !path.empty()) std::cout << "检测视频已保存: " << path << std::endl;
        enabled = false;
    }
    ~OptionalVideoWriter(){
        if (writer.isOpened()) writer.release();
    }
    bool enabled = false;
    std::string path;
    cv::VideoWriter writer;
};

static bool AskSaveVideo(){
    std::cout << "是否保存检测视频？(y/N): " << std::flush;
    char ans = 'n';
    if (std::cin >> ans) return ans == 'y' || ans == 'Y';
    return false;
}

class TeeBuf : public std::streambuf {
public:
    TeeBuf(std::streambuf* a, std::streambuf* b) : a_(a), b_(b) {}
protected:
    int overflow(int c) override {
        if (c == EOF) return traits_type::not_eof(c);
        if (a_->sputc(static_cast<char>(c)) == EOF) return EOF;
        if (b_->sputc(static_cast<char>(c)) == EOF) return EOF;
        return c;
    }
    std::streamsize xsputn(const char* s, std::streamsize n) override {
        const std::streamsize a = a_->sputn(s, n);
        const std::streamsize b = b_->sputn(s, n);
        return std::min(a, b);
    }
    int sync() override {
        const int a = a_->pubsync();
        const int b = b_->pubsync();
        return (a == 0 && b == 0) ? 0 : -1;
    }
private:
    std::streambuf* a_;
    std::streambuf* b_;
};

// 可选：把当前运行的控制台输出写入临时日志，结束后交给 PowerShell 脚本归档。
class RunLogRecorder {
public:
    explicit RunLogRecorder(bool enabled) : enabled_(enabled){
        if (!enabled_) return;
        std::error_code ec;
        const std::filesystem::path outDir = std::filesystem::path("build");
        std::filesystem::create_directories(outDir, ec);
        const auto now = std::chrono::system_clock::now();
        const std::time_t tt = std::chrono::system_clock::to_time_t(now);
        std::tm tm{};
#ifdef _WIN32
        localtime_s(&tm, &tt);
#else
        localtime_r(&tt, &tm);
#endif
        std::ostringstream name;
        name << "run_" << std::put_time(&tm, "%Y%m%d_%H%M%S") << ".log";
        path_ = (outDir / name.str()).string();
        file_.open(path_, std::ios::out | std::ios::trunc);
        if (!file_){
            std::cerr << "无法创建实验日志: " << path_ << std::endl;
            enabled_ = false;
            return;
        }
        oldCout_ = std::cout.rdbuf();
        tee_ = std::make_unique<TeeBuf>(oldCout_, file_.rdbuf());
        std::cout.rdbuf(tee_.get());
        start_ = std::chrono::steady_clock::now();
        runStart_ = start_;
    }
    void setMode(int mode){ mode_ = mode; }
    void startRunClock(){ runStart_ = std::chrono::steady_clock::now(); }
    ~RunLogRecorder(){ finish(); }
private:
    void finish(){
        if (!enabled_) return;
        const auto end = std::chrono::steady_clock::now();
        const double seconds = std::chrono::duration<double>(end - runStart_).count();
        std::cout.rdbuf(oldCout_);
        file_.flush();
        file_.close();
        enabled_ = false;
        if (mode_ < 1 || mode_ > 6){
            std::error_code ec;
            std::filesystem::remove(path_, ec);
            return;
        }
        std::ostringstream cmd;
        cmd << "powershell.exe -NoProfile -ExecutionPolicy Bypass "
            << "-File scripts\\record_current_run.ps1 -LogPath \"" << path_
            << "\" -Mode " << mode_ << " -RunSeconds " << std::fixed << std::setprecision(1) << seconds;
        std::cout << "正在记录本次实验数据..." << std::endl;
        const int rc = std::system(cmd.str().c_str());
        if (rc != 0){
            std::cerr << "实验数据记录失败，临时日志保留: " << path_ << std::endl;
        }
    }
    bool enabled_ = false;
    int mode_ = -1;
    std::ofstream file_;
    std::string path_;
    std::streambuf* oldCout_ = nullptr;
    std::unique_ptr<TeeBuf> tee_;
    std::chrono::steady_clock::time_point start_;
    std::chrono::steady_clock::time_point runStart_;
};

// 固定线程池：搜索时复用这些线程，避免每帧/每次搜索都新建线程
class ThreadPool {
public:
    explicit ThreadPool(int threadCount){
        for (int i = 0; i < threadCount; ++i){
            workers.emplace_back([this](){ workerLoop(); });
        }
    }

    ~ThreadPool(){
        {
            std::lock_guard<std::mutex> lock(mutex);
            stop = true;
        }
        cv.notify_all();
        for (size_t i = 0; i < workers.size(); ++i) workers[i].join();
    }

    ThreadPool(const ThreadPool&) = delete;
    ThreadPool& operator=(const ThreadPool&) = delete;

    template <class F>
    void parallelFor(int count, F fn){
        if (count <= 0) return;
        std::atomic<int> remaining{count};
        std::mutex doneMutex;
        std::condition_variable doneCv;
        for (int i = 0; i < count; ++i){
            enqueue([&, i](){
                fn(i);
                if (remaining.fetch_sub(1) == 1){
                    std::lock_guard<std::mutex> lock(doneMutex);
                    doneCv.notify_one();
                }
            });
        }
        std::unique_lock<std::mutex> lock(doneMutex);
        doneCv.wait(lock, [&](){ return remaining.load() == 0; });
    }

private:
    void enqueue(std::function<void()> job){
        {
            std::lock_guard<std::mutex> lock(mutex);
            jobs.push(std::move(job));
        }
        cv.notify_one();
    }

    void workerLoop(){
        for (;;){
            std::function<void()> job;
            {
                std::unique_lock<std::mutex> lock(mutex);
                cv.wait(lock, [&](){ return stop || !jobs.empty(); });
                if (stop && jobs.empty()) return;
                job = std::move(jobs.front());
                jobs.pop();
            }
            job();
        }
    }

    std::vector<std::thread> workers;
    std::queue<std::function<void()>> jobs;
    std::mutex mutex;
    std::condition_variable cv;
    bool stop = false;
};

static const wchar_t kImageFilterW[] =
    L"图片文件 (*.png;*.jpg;*.jpeg;*.bmp)\0*.png;*.jpg;*.jpeg;*.bmp\0所有文件 (*.*)\0*.*\0";
static const wchar_t kVideoFilterW[] =
    L"视频文件 (*.mp4;*.avi;*.mov;*.mkv)\0*.mp4;*.avi;*.mov;*.mkv\0所有文件 (*.*)\0*.*\0";

// ============================================================================
// 文件选择：Windows 原生「打开文件」对话框
// ============================================================================
#ifdef _WIN32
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

// 弹出 Windows 原生「打开」对话框，允许一次选择多张参考图；取消返回空列表
static std::vector<std::string> PickFilesMulti(const wchar_t* title, const wchar_t* filter,
                                               const std::string& initialDir,
                                               const std::string& initialFile){
    const DWORD kBufChars = 32768;
    std::vector<wchar_t> fileName(static_cast<size_t>(kBufChars), L'\0');
    if (!initialFile.empty()){
        const std::wstring wInit = Utf8ToWide(initialFile);
        const size_t n = (std::min)(wInit.size(), static_cast<size_t>(kBufChars - 1));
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
    ofn.nMaxFile = kBufChars;
    ofn.lpstrInitialDir = wDir.empty() ? nullptr : wDir.c_str();
    ofn.lpstrTitle = title;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
                OFN_ALLOWMULTISELECT | OFN_EXPLORER;

    if (!GetOpenFileNameW(&ofn)) return {};

    std::vector<std::string> files;
    const wchar_t* p = fileName.data();
    const std::wstring first(p);
    p += first.size() + 1;
    if (*p == L'\0'){
        // 只选了一个文件时，缓冲里就是完整路径
        files.push_back(WideToAcp(first));
        return files;
    }

    // 多个文件时：第一个是目录，后面是文件名，各自以 '\0' 分隔
    while (*p != L'\0'){
        const std::wstring name(p);
        std::wstring full = first;
        if (!full.empty() && full.back() != L'\\') full += L'\\';
        full += name;
        files.push_back(WideToAcp(full));
        p += name.size() + 1;
    }
    return files;
}
#else
static std::string PickFile(const wchar_t*, const wchar_t*,
                            const std::string&,
                            const std::string& initialFile){
    return initialFile;
}
static std::vector<std::string> PickFilesMulti(const wchar_t*, const wchar_t*,
                                               const std::string&,
                                               const std::string& initialFile){
    if (initialFile.empty()) return {};
    return {initialFile};
}
#endif

// ============================================================================
// 模式 1：图片找参考（NCC + 颜色直方图验证）
// ============================================================================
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

    const auto tNcc0 = std::chrono::steady_clock::now();
    ResultData result = nccMatchOri(frameGray, tmplGray, kNccTau);
    const double msNcc = ElapsedMs(tNcc0);

    double histScore = 0.0;
    double msBc = 0.0;
    if (result.found){
        const auto tBc0 = std::chrono::steady_clock::now();
        // 在候选框位置从原彩图中裁剪，与彩色模板比较颜色直方图
        ColorImage candidate = FastCropColor(
            frameColor, result.x, result.y, result.wth, result.hgth);
        histScore = FastCompareColorHist(candidate, tmplColor);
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

// ============================================================================
// 公共：在给定灰度图上，用一组模板找最高分（坐标相对该灰度图）
// ============================================================================
static ResultData SearchTemplates(const GrayImage& gray,
                                  const std::vector<GrayImage>& templates,
                                  const std::vector<double>& scales,
                                  double tau, double& bestScale){
    ResultData best;
    best.score_NCC = -2.0;
    bestScale = 0.0;
    for (size_t i = 0; i < templates.size(); ++i){
        if (templates[i].width > gray.width || templates[i].height > gray.height) continue;
        ResultData r = nccMatchImp(gray, templates[i], tau);
        if (r.score_NCC > best.score_NCC){
            best = r;
            bestScale = scales[i];
        }
    }
    return best;
}

// 模式 5 用：固定线程池 + 每个搜索帧只建一次 SAT；只搜索 indices 指定的模板
static ResultData SearchTemplatesPool(ThreadPool& pool,
                                      const GrayImage& gray,
                                      const std::vector<GrayImage>& templates,
                                      const std::vector<double>& scales,
                                      const std::vector<int>& indices,
                                      double tau, int stride,
                                      double& bestScale, int& bestTemplateIndex){
    ResultData best;
    best.score_NCC = -2.0;
    bestScale = 0.0;
    bestTemplateIndex = -1;
    if (indices.empty() || gray.gray_data == nullptr) return best;

    NccPreparedFrame prepared;
    PrepareNccFrame(gray, prepared);
    const int n = static_cast<int>(indices.size());
    std::vector<ResultData> results(n);
    for (int k = 0; k < n; ++k) results[k].score_NCC = -2.0;

    pool.parallelFor(n, [&](int k){
        const int idx = indices[k];
        if (idx >= 0 && idx < static_cast<int>(templates.size())){
            results[k] = nccMatchPrepared(prepared, templates[idx], tau, stride);
        }
    });

    for (int k = 0; k < n; ++k){
        const int idx = indices[k];
        if (idx < 0 || idx >= static_cast<int>(templates.size())) continue;
        if (results[k].score_NCC > best.score_NCC){
            best = results[k];
            bestScale = scales[idx];
            bestTemplateIndex = idx;
        }
    }
    return best;
}

static std::vector<int> AllTemplateIndices(size_t n){
    std::vector<int> v(n);
    for (size_t i = 0; i < n; ++i) v[i] = static_cast<int>(i);
    return v;
}

// TRACK 用：只取 activeRef 里、离 centerScale 最近的 maxCount 个尺度下标
static std::vector<int> SelectNearbyIndices(int activeRef, double centerScale,
                                            const std::vector<int>& refIds,
                                            const std::vector<double>& scales,
                                            int maxCount){
    const std::vector<int> all = AllTemplateIndices(refIds.size());
    if (activeRef < 0 || centerScale <= 0.0) return all;

    std::vector<std::pair<double, int>> candidates;
    for (size_t i = 0; i < refIds.size(); ++i){
        if (refIds[i] != activeRef) continue;
        const double ratio = scales[i] / centerScale;
        if (ratio <= 0.0) continue;
        candidates.push_back({std::fabs(std::log(ratio)), static_cast<int>(i)});
    }
    if (candidates.empty()) return all;
    std::sort(candidates.begin(), candidates.end());
    std::vector<int> selected;
    for (size_t i = 0; i < candidates.size() && static_cast<int>(selected.size()) < maxCount; ++i){
        selected.push_back(candidates[i].second);
    }
    return selected;
}

// 模式 5 用：把 BGR 的 cv::Mat 快速复制成 ColorImage（按行 memcpy）
static ColorImage FastColorFromMat(const cv::Mat& color_image){
    ColorImage result;
    if (color_image.empty() || color_image.type() != CV_8UC3) return result;
    result.width = color_image.cols;
    result.height = color_image.rows;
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

// 计算候选框（裁到画面内）与多张参考图的颜色直方图 BC，取最高分
static double HistBcForBox(const cv::Mat& frame, const ResultData& r,
                           const std::vector<ColorImage>& tmplColors){
    if (frame.empty() || tmplColors.empty() || r.wth <= 0 || r.hgth <= 0) return 0.0;
    const int x0 = std::max(0, r.x);
    const int y0 = std::max(0, r.y);
    const int x1 = std::min(frame.cols, r.x + r.wth);
    const int y1 = std::min(frame.rows, r.y + r.hgth);
    if (x1 <= x0 || y1 <= y0) return 0.0;

    ColorImage frameColor = FastColorFromMat(frame);
    ColorImage candidate = FastCropColor(frameColor, x0, y0, x1 - x0, y1 - y0);
    double bcBest = 0.0;
    if (candidate.BGR_data != nullptr){
        for (size_t i = 0; i < tmplColors.size(); ++i){
            if (tmplColors[i].BGR_data == nullptr) continue;
            const double bc = FastCompareColorHist(candidate, tmplColors[i]);
            if (bc > bcBest) bcBest = bc;
        }
    }
    ReleaseColor(candidate);
    ReleaseColor(frameColor);
    return bcBest;
}

// 模式 6 用：已有整帧 ColorImage 时直接裁剪候选框算 BC，避免每个候选都整帧转彩色
static double HistBcForBoxFromColor(const ColorImage& frameColor, const ResultData& r,
                                    const std::vector<ColorImage>& tmplColors){
    if (frameColor.BGR_data == nullptr || tmplColors.empty() || r.wth <= 0 || r.hgth <= 0) return 0.0;
    const int x0 = std::max(0, r.x);
    const int y0 = std::max(0, r.y);
    const int x1 = std::min(frameColor.width, r.x + r.wth);
    const int y1 = std::min(frameColor.height, r.y + r.hgth);
    if (x1 <= x0 || y1 <= y0) return 0.0;

    ColorImage candidate = FastCropColor(frameColor, x0, y0, x1 - x0, y1 - y0);
    double bcBest = 0.0;
    if (candidate.BGR_data != nullptr){
        for (size_t i = 0; i < tmplColors.size(); ++i){
            if (tmplColors[i].BGR_data == nullptr) continue;
            const double bc = FastCompareColorHist(candidate, tmplColors[i]);
            if (bc > bcBest) bcBest = bc;
        }
    }
    ReleaseColor(candidate);
    return bcBest;
}

// ============================================================================
// 模式 2：视频找单参考（多尺度 NCC + ROI + 速度预测 + 搜索/跟踪状态机）
//   SEARCH：隔几帧做一次全图粗搜（0.5× 缩放）→ 下一帧在原分辨率 ROI 精搜确认；
//           连续确认 2 次后进入跟踪
//   TRACK ：用「上一帧中心 + 速度」预测位置，只在 ROI 内做多尺度 NCC；
//           连续丢失若干帧后回到 SEARCH
// ============================================================================
static int RunVideoSingleRef(const std::string& videoPath, const std::string& tmplPath, bool saveVideo){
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

    enum class State { SEARCH, TRACK };
    State state = State::SEARCH;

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
        if (state == State::TRACK){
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
        if (state == State::TRACK){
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
                // 极端情况：连 ROI 都裁不出来，直接回 SEARCH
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
                searchInterval = kSearchEvery;
                if (confirmCount >= kConfirmFrames){
                    // 连续确认成功 -> 进入跟踪
                    state = State::TRACK;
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

// ============================================================================
// 模式 5：模式 2 的测试版（多参考 + 颜色准入 + 后台粗搜 + 隔帧检测/预测 + 帧率封顶）
//   注意：这是实验版，模式 2 保持不变，用于对照；模式 3/4 仍是预留。
//   1) SEARCH：全图粗搜放到后台线程（0.25× 降采样，按尺度并行，跳点步长 kSearchStride），
//      主线程只做原图 ROI 精搜；粗到精仍然保留，只是粗搜不再卡主线程。
//   2) SEARCH 准入 / TRACK 退出都用颜色直方图 BC：准入阈值高、退出阈值低；
//      BC 颜色确认可通过菜单/命令行开关整体打开或关闭；
//   3) TRACK 每 kDetectEvery 帧检测一次，其余帧显示上一次 NCC 框（橙色 PRED）；
//   4) 每帧按源视频 FPS 封顶 30 fps（处理得比 30 fps 快时等待）。
// ============================================================================
static int RunVideoSingleRefTest(const std::string& videoPath, const std::vector<std::string>& tmplPaths,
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
    const double kNccTauTrack   = 0.65;    // TRACK 时 NCC 阈值
    const double kNccTauAcquire = 0.55;    // SEARCH 精搜确认阈值
    const double kHistAdmitTau  = 0.75;    // 颜色准入阈值（进 TRACK）
    const double kHistExitTau   = 0.65;    // 颜色退出阈值（留在 TRACK）
    const double kNccHighBcTau  = 0.70;    // TRACK 中 NCC 达到该值时，BC 改用准入门槛
    const int    kConfirmFrames = 2;       // SEARCH 连续确认次数
    const int    kMaxMissFrames = 3;       // TRACK 连续检测失败次数 -> SEARCH
    const double kSearchScale   = 0.25;    // 后台全图粗搜降采样倍数
    const double kSearchTau     = 0.35;    // 后台粗搜候选阈值
    const int    kSearchStride  = 2;       // 粗搜跳点步长（2 = 隔点搜索）
    const double kRoiHalfScale  = 0.5;     // TRACK ROI 先在半分辨率粗找
    const double kRoiHalfTau    = 0.30;    // 半分辨率 ROI 粗找阈值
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
        GrayImage tmplGray = FastGrayFromMat(tmplMat);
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
        if (useBcConfirm) tmplColors.push_back(FastColorFromMat(tmplMat));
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

    enum class State { SEARCH, TRACK };
    State state = State::SEARCH;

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
    struct BgJob {
        cv::Mat frame;
        int frameIndex = -1;
    };
    struct BgResult {
        bool found = false;
        ResultData cand;
        int frameIndex = -1;
        double ms = 0.0;
    };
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
            GrayImage frameGray = FastGrayFromMat(job.frame);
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
        if (useKalman && state == State::TRACK && kalmanReady){
            kalman.Predict(1.0);
        }

        if (state == State::SEARCH){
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
                        GrayImage roiGray = FastGrayFromMatRegion(frame, rx, ry, rw, rh);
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
                        state = State::TRACK;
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
            if (state == State::SEARCH && !haveBg && frameIndex >= nextSearchFrame){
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
                    GrayImage roiGray = FastGrayFromMatRegion(frame, rx, ry, rw, rh);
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
                            GrayImage refineRoi = FastGrayFromMatRegion(frame, frx, fry, frw, frh);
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
                        state = State::SEARCH;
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
                if (useKalman && kalmanReady){
                    predicted = prevResult;
                    predicted.x = static_cast<int>(std::lround(
                        kalman.PositionX() - prevResult.wth * 0.5));
                    predicted.y = static_cast<int>(std::lround(
                        kalman.PositionY() - prevResult.hgth * 0.5));
                } else {
                    // 模式 5：预测帧的 PRED 框直接显示上一次 NCC 命中的框。
                    predicted = prevResult;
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
            if (state == State::TRACK && out.found && haveVelocity){
                std::cout << "  v=(" << std::lround(velX) << "," << std::lround(velY) << ")";
            }
        } else if (didPredict){
            std::cout << "[预测] 位置=(" << predicted.x << "," << predicted.y << ")"
                      << "  大小=" << predicted.wth << "x" << predicted.hgth;
        } else if (didPublish){
            std::cout << "[后台粗搜已投递]";
        } else {
            std::cout << "[搜索中：等待后台结果]";
        }
        std::cout << "  {" << (state == State::TRACK ? "TRACK" : "SEARCH") << "}" << std::endl;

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

// ============================================================================
// 模式 6：模式 5 + 多线程多目标（多目标实验版）
//   - 每个目标一组参考（最多 4 个目标，每组最多 6 张参考）
//   - 多目标引擎移植自 doc/legacy/main_11modes.cpp：
//     NccPeaks / FindMultiPeaks / MultiTargetCand / MultiTargetState / RunVideoMultiTarget
//   - 同时接入模式 5 的固定线程池、0.25× 后台全图粗搜（跳点步长）、
//     半分辨 ROI 粗找 + activeRef 附近尺度精找、BC 准入/退出阈值、隔帧检测 + 速度预测
//   - 多峰结果做跨模板 NMS；候选逐个 ROI 精搜确认；目标池最多 4 个并做重叠去重
// ============================================================================

// [移植] 单模板多峰：在灰度图上找 score >= tau 的局部极大（5x5 邻域），按分数降序并做 NMS
// stride > 1 时只在上采样网格点算 NCC 分数（模式 6 后台全图发现用，降低计算量）
static std::vector<ResultData> NccPeaks(const GrayImage& frame, const GrayImage& tmpl,
                                        double tau, int maxPeaks, double nmsIoU,
                                        int stride = 1){
    std::vector<ResultData> out;
    if (maxPeaks <= 0) return out;
    if (frame.gray_data == nullptr || tmpl.gray_data == nullptr) return out;
    if (tmpl.width > frame.width || tmpl.height > frame.height) return out;
    if (stride < 1) stride = 1;

    const int W = frame.width, H = frame.height;
    const int w = tmpl.width, h = tmpl.height;
    const int MW = W - w + 1, MH = H - h + 1;
    if (MW <= 0 || MH <= 0) return out;

    const double n = static_cast<double>(w) * h;
    double S_T = 0.0, S_TT = 0.0;
    for (int k = 0; k < w * h; ++k){
        const double b = tmpl.gray_data[k];
        S_T += b;
        S_TT += b * b;
    }

    // 积分图（SAT1 像素和、SAT2 像素平方和）
    const int SW = W + 1;
    std::vector<double> SAT1(static_cast<size_t>(SW) * (H + 1), 0.0);
    std::vector<double> SAT2(static_cast<size_t>(SW) * (H + 1), 0.0);
    for (int y = 0; y < H; ++y){
        for (int x = 0; x < W; ++x){
            const double v = frame.gray_data[y * W + x];
            const size_t at = static_cast<size_t>(y + 1) * SW + (x + 1);
            SAT1[at] = v + SAT1[static_cast<size_t>(y) * SW + (x + 1)] +
                           SAT1[static_cast<size_t>(y + 1) * SW + x] -
                           SAT1[static_cast<size_t>(y) * SW + x];
            SAT2[at] = v * v + SAT2[static_cast<size_t>(y) * SW + (x + 1)] +
                           SAT2[static_cast<size_t>(y + 1) * SW + x] -
                           SAT2[static_cast<size_t>(y) * SW + x];
        }
    }
    auto win = [SW](const std::vector<double>& S, int x, int y, int ww, int hh) -> double {
        return S[static_cast<size_t>(y + hh) * SW + (x + ww)] -
               S[static_cast<size_t>(y) * SW + (x + ww)] -
               S[static_cast<size_t>(y + hh) * SW + x] +
               S[static_cast<size_t>(y) * SW + x];
    };

    std::vector<float> map(static_cast<size_t>(MW) * MH, 0.0f);
    auto evaluate = [&](int x, int y){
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
    };
    for (int y = 0; y < MH; y += stride){
        for (int x = 0; x < MW; x += stride) evaluate(x, y);
        if (stride > 1 && (MW - 1) % stride != 0) evaluate(MW - 1, y);
    }
    if (stride > 1 && (MH - 1) % stride != 0){
        const int y = MH - 1;
        for (int x = 0; x < MW; x += stride) evaluate(x, y);
        if ((MW - 1) % stride != 0) evaluate(MW - 1, y);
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
            if (isMax) peaks.push_back({v, x, y});
        }
    }
    std::sort(peaks.begin(), peaks.end(), [](const Peak& a, const Peak& b){ return a.score > b.score; });

    for (size_t i = 0; i < peaks.size() && static_cast<int>(out.size()) < maxPeaks; ++i){
        bool ok = true;
        for (size_t j = 0; j < out.size(); ++j){
            const int ax = peaks[i].x, ay = peaks[i].y;
            const int bx = out[j].x, by = out[j].y;
            const int ix1 = std::max(ax, bx), iy1 = std::max(ay, by);
            const int ix2 = std::min(ax + w, bx + w), iy2 = std::min(ay + h, by + h);
            const double inter = (ix2 > ix1 && iy2 > iy1)
                                     ? static_cast<double>(ix2 - ix1) * (iy2 - iy1) : 0.0;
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
    const double ix1 = std::max(a.x, b.x);
    const double iy1 = std::max(a.y, b.y);
    const double ix2 = std::min(a.x + a.wth, b.x + b.wth);
    const double iy2 = std::min(a.y + a.hgth, b.y + b.hgth);
    const double inter = (ix2 > ix1 && iy2 > iy1) ? (ix2 - ix1) * (iy2 - iy1) : 0.0;
    const double uni = static_cast<double>(a.wth) * a.hgth +
                       static_cast<double>(b.wth) * b.hgth - inter;
    return uni > 0 ? inter / uni : 0.0;
}

struct MultiTargetCand {
    ResultData box;
    double scale = 0.0;
    int ref = -1;
    int group = 0;          // 所属目标组（每个目标组有自己的参考图集合）
};

struct MultiTargetState {
    ResultData box;
    double vx = 0.0, vy = 0.0;
    double lastCx = 0.0, lastCy = 0.0;
    int ref = -1;           // 组内参考 id
    int group = 0;          // 目标组 id
    double scale = 0.0;
    int miss = 0;
    bool haveVelocity = false;
    int lastDetectFrame = 0;
    bool seenThisFrame = false;
};

// [移植+线程池] 所有模板并行找多峰 → 合并 → 按分数排序并在模板间 NMS
static std::vector<MultiTargetCand> FindMultiPeaksPool(
        ThreadPool& pool,
        const GrayImage& gray,
        const std::vector<GrayImage>& tmpls,
        const std::vector<double>& scales,
        const std::vector<int>& refIds,
        double tau, int peaksPerTemplate, double nmsIoU, int stride,
        int offX, int offY, double coordScale){
    const size_t n = std::min(tmpls.size(), std::min(scales.size(), refIds.size()));
    std::vector<std::vector<ResultData>> per(n);
    if (n > 0){
        pool.parallelFor(static_cast<int>(n), [&](int i){
            const GrayImage& t = tmpls[static_cast<size_t>(i)];
            if (t.width > gray.width || t.height > gray.height) return;
            per[static_cast<size_t>(i)] = NccPeaks(gray, t, tau, peaksPerTemplate, nmsIoU, stride);
        });
    }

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

static int RunVideoMultiTargetTest(const std::string& videoPath,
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
    struct RefGroup {
        std::vector<std::string> paths;
        std::vector<cv::Size> sizes;
        std::vector<GrayImage> scales, halfScales, searchScales;
        std::vector<double> scaleValues, halfScaleValues, searchScaleValues;
        std::vector<int> refIds, halfRefIds, searchRefIds;
        std::vector<ColorImage> colors;
    };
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
            GrayImage tg = FastGrayFromMat(m);
            if (useBcConfirm) grp.colors.push_back(FastColorFromMat(m));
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
        GrayImage frameGray = FastGrayFromMat(img);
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
            GrayImage roiGray = FastGrayFromMatRegion(frame, rx, ry, rw, rh);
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
    struct BgJob {
        bool has = false;
        int frameIndex = -1;
        cv::Mat frame;
    };
    struct BgResult {
        bool has = false;
        int frameIndex = -1;
        double ms = 0.0;
        std::vector<MultiTargetCand> cands;
    };
    BgJob bgJob;
    BgResult bgResult;
    bool bgHasJob = false;
    bool bgBusy = false;
    bool bgFresh = false;
    bool bgStop = false;
    std::thread bgWorker([&]{
        for (;;){
            BgJob job;
            {
                std::unique_lock<std::mutex> lock(bgMutex);
                bgCv.wait(lock, [&]{ return bgStop || bgHasJob; });
                if (bgStop && !bgHasJob) break;
                job = bgJob;
                bgJob = BgJob();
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

    auto RefreshBgResult = [&](BgResult& res) -> bool {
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
        if (useBcConfirm) frameColor = FastColorFromMat(frame);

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
                    GrayImage roiGray = FastGrayFromMatRegion(frame, rx, ry, rw, rh);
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
                                GrayImage refineRoi = FastGrayFromMatRegion(frame, frx, fry, frw, frh);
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
        BgResult bgRes;
        if (RefreshBgResult(bgRes)){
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

// ============================================================================
// 模式 3：视频找多参考（预留）
// ============================================================================
static int RunVideoMultiRefReserved(){
    std::cout << "模式 3（视频找多参考）尚未实现（预留）" << std::endl;
    return 0;
}

static void PrintMenu(){
    std::cout << "========== GoalDetect ==========\n"
              << " 1. 图片找参考\n"
              << " 2. 视频找单参考（NCC + ROI + 速度预测）\n"
              << " 3. 视频找多参考（预留）\n"
              << " 4. 模式 5 + 高阶卡尔曼滤波（实验版）\n"
              << " 5. 模式 2 的测试版（多参考 + 后台粗搜 + 隔帧预测 + 帧率封顶）\n"
              << " 6. 模式 5 + 多线程多目标（多目标实验版；每个目标一组参考）\n"
              << " 0. 退出\n"
              << "请选择模式: " << std::flush;
}

int main(int argc, char** argv){
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);   // 让终端正确显示 UTF-8 输出
#endif
    bool recordData = false;
    std::vector<char*> filteredArgs;
    filteredArgs.reserve(static_cast<size_t>(argc));
    filteredArgs.push_back(argv[0]);
    for (int i = 1; i < argc; ++i){
        const std::string arg = argv[i];
        if (arg == "--record-data"){
            recordData = true;
            continue;
        }
        filteredArgs.push_back(argv[i]);
    }
    argv = filteredArgs.data();
    argc = static_cast<int>(filteredArgs.size());

    if (!recordData && argc == 1){
        std::cout << "是否记录实验数据？(y/N): " << std::flush;
        char ans = 'n';
        if (std::cin >> ans && (ans == 'y' || ans == 'Y')){
            recordData = true;
        }
    }

    RunLogRecorder recorder(recordData);

    int mode = -1;
    if (argc > 1){
        mode = std::atoi(argv[1]);
    } else {
        PrintMenu();
        if (!(std::cin >> mode)) return 1;
    }
    recorder.setMode(mode);
    recorder.startRunClock();

    switch (mode){
        case 1: {
            // 命令行：main.exe 1 <参考图> <待检测图片>
            std::string tmpl, target;
            if (argc > 3){
                tmpl = argv[2];
                target = argv[3];
            } else {
                tmpl = PickFile(L"选择目标（参考）图片", kImageFilterW,
                                "case_test/jpg", "reference_car.png");
                if (tmpl.empty()){
                    std::cout << "未选择参考文件，已取消" << std::endl;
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
        case 2: {
            // 命令行：main.exe 2 [--save-video|--no-save-video] <参考图> <视频>
            // 菜单：逐个选择参考图、视频，再询问是否保存检测视频。
            std::string tmpl, video;
            bool saveVideo = false;
            std::vector<std::string> pos;
            for (int i = 2; i < argc - 1; ++i){
                const std::string arg = argv[i];
                if (arg == "--save-video"){ saveVideo = true; continue; }
                if (arg == "--no-save-video"){ saveVideo = false; continue; }
                pos.push_back(arg);
            }
            if (!pos.empty() && argc > 3){
                tmpl = pos[0];
                video = argv[argc - 1];
                if (pos.size() > 1){
                    std::cout << "提示：模式 2 只使用第一个参考图: " << tmpl << std::endl;
                }
            } else {
                tmpl = PickFile(L"选择目标（参考）图片", kImageFilterW,
                                "cases/img", "redcar_reference_01_02.png");
                if (tmpl.empty()){
                    std::cout << "未选择参考文件，已取消" << std::endl;
                    return 1;
                }
                video = PickFile(L"选择待检测/追踪视频", kVideoFilterW,
                                 "cases/video", "huanqiu_video01.mp4");
                if (video.empty()){
                    std::cout << "未选择视频文件，已取消" << std::endl;
                    return 1;
                }
                saveVideo = AskSaveVideo();
            }
            return RunVideoSingleRef(video, tmpl, saveVideo);
        }
        case 4:
        case 5: {
            // 命令行：main.exe 4/5 [--bc|--no-bc] <参考图1> [参考图2 ...] <视频>
            // 模式 4 在模式 5 基础上使用四阶卡尔曼滤波；模式 5 是普通测试版。
            std::vector<std::string> refs;
            std::string video;
            bool useBcConfirm = true;
            bool saveVideo = false;
            if (argc > 3){
                for (int i = 2; i < argc - 1; ++i){
                    const std::string arg = argv[i];
                    if (arg == "--no-bc"){
                        useBcConfirm = false;
                        continue;
                    }
                    if (arg == "--bc"){
                        useBcConfirm = true;
                        continue;
                    }
                    if (arg == "--save-video"){
                        saveVideo = true;
                        continue;
                    }
                    if (arg == "--no-save-video"){
                        saveVideo = false;
                        continue;
                    }
                    refs.push_back(arg);
                }
                video = argv[argc - 1];
            } else {
                refs = PickFilesMulti(L"选择目标参考图（可多选）", kImageFilterW,
                                      "cases/img", "redcar_reference_01_02.png");
                if (refs.empty()){
                    std::cout << "未选择参考文件，已取消" << std::endl;
                    return 1;
                }
                if (refs.size() > 6){
                    std::cout << "选了 " << refs.size() << " 张参考图，只使用前 6 张" << std::endl;
                    refs.resize(6);
                }
                video = PickFile(L"选择待检测/追踪视频", kVideoFilterW,
                                 "cases/video", "huanqiu_video01.mp4");
                if (video.empty()){
                    std::cout << "未选择视频文件，已取消" << std::endl;
                    return 1;
                }
                std::cout << "是否启用 BC 颜色确认？(Y/n): " << std::flush;
                char ans = 'y';
                if (std::cin >> ans) useBcConfirm = !(ans == 'n' || ans == 'N');
                saveVideo = AskSaveVideo();
            }
            return RunVideoSingleRefTest(video, refs, useBcConfirm, saveVideo, mode == 4);
        }
        case 6: {
            // 命令行：main.exe 6 [--bc|--no-bc] <目标1参考...> [-- <目标2参考...> ...] <视频>
            // 多目标：最多 4 个目标，每个目标最多 6 张参考；BC 颜色确认默认开。
            std::vector<std::vector<std::string>> refGroups;
            std::string video;
            bool useBcConfirm = true;
            bool saveVideo = false;
            if (argc > 3){
                std::vector<std::string> cur;
                for (int i = 2; i < argc - 1; ++i){
                    const std::string arg = argv[i];
                    if (arg == "--bc"){
                        useBcConfirm = true;
                        continue;
                    }
                    if (arg == "--no-bc"){
                        useBcConfirm = false;
                        continue;
                    }
                    if (arg == "--save-video"){
                        saveVideo = true;
                        continue;
                    }
                    if (arg == "--no-save-video"){
                        saveVideo = false;
                        continue;
                    }
                    if (arg == "--"){
                        if (!cur.empty()){
                            refGroups.push_back(cur);
                            cur.clear();
                        }
                        continue;
                    }
                    cur.push_back(arg);
                }
                if (!cur.empty()) refGroups.push_back(cur);
                video = argv[argc - 1];
                if (refGroups.empty()){
                    std::cout << "模式 6 需要至少一个目标组，格式: main.exe 6 [--bc|--no-bc] "
                              << "<目标1参考...> [-- <目标2参考...> ...] <视频>" << std::endl;
                    return 1;
                }
            } else {
                // 菜单：按目标逐组选择参考图（每组可多选），最多 4 个目标
                for (;;){
                    if (refGroups.size() >= 4){
                        std::cout << "已达到最多 4 个目标，停止添加目标组。" << std::endl;
                        break;
                    }
                    const std::wstring title = L"选择目标 " + std::to_wstring(refGroups.size() + 1) +
                                               L" 的参考图片（最多 6 张，可多选）";
                    std::vector<std::string> picked = PickFilesMulti(
                        title.c_str(), kImageFilterW, "cases/img", "redcar_reference_01_02.png");
                    if (picked.empty()){
                        if (refGroups.empty()){
                            std::cout << "未选择参考文件，已取消" << std::endl;
                            return 1;
                        }
                        break;
                    }
                    if (picked.size() > 6){
                        std::cout << "选了 " << picked.size() << " 张参考图，只使用前 6 张" << std::endl;
                        picked.resize(6);
                    }
                    refGroups.push_back(picked);
                    std::cout << "目标 " << refGroups.size() << " 已选择 " << picked.size()
                              << " 张参考图";
                    if (refGroups.size() >= 4){
                        std::cout << "；已达到最多 4 个目标。" << std::endl;
                        break;
                    }
                    std::cout << "；继续添加下一个目标？(y/n): " << std::flush;
                    std::string ans;
                    if (!(std::cin >> ans) || ans.empty() ||
                        (ans[0] != 'y' && ans[0] != 'Y')){
                        break;
                    }
                }
                if (refGroups.empty()){
                    std::cout << "未选择参考文件，已取消" << std::endl;
                    return 1;
                }
                video = PickFile(L"选择待检测/追踪视频", kVideoFilterW,
                                 "cases/video", "huanqiu_video01.mp4");
                if (video.empty()){
                    std::cout << "未选择视频文件，已取消" << std::endl;
                    return 1;
                }
                std::cout << "是否启用 BC 颜色确认？(Y/n): " << std::flush;
                char ans = 'y';
                if (std::cin >> ans) useBcConfirm = !(ans == 'n' || ans == 'N');
                saveVideo = AskSaveVideo();
            }
            if (refGroups.size() > 4){
                std::cout << "最多同时跟踪 4 个目标，只使用前 4 个目标组" << std::endl;
                refGroups.resize(4);
            }
            for (size_t g = 0; g < refGroups.size(); ++g){
                if (refGroups[g].size() > 6){
                    std::cout << "目标组 " << (g + 1) << " 有 " << refGroups[g].size()
                              << " 张参考，只使用前 6 张" << std::endl;
                    refGroups[g].resize(6);
                }
            }
            return RunVideoMultiTargetTest(video, refGroups, useBcConfirm, saveVideo);
        }
        case 3: return RunVideoMultiRefReserved();
        case 0: return 0;
        default:
            std::cout << "无效模式: " << mode << std::endl;
            return 1;
    }
}
