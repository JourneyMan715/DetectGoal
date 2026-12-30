#ifndef GOALDETECT_RUNTIME_SUPPORT_HPP
#define GOALDETECT_RUNTIME_SUPPORT_HPP

// 该头文件包含 Windows 计时器和 OpenCV 视频写入器。
// Lib/includes.hpp 会先包含它，再包含带有 using namespace std 的 data_structure.hpp，
// 避免 windows.h 在 using namespace std 之后解析产生 std::byte 冲突。
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>
#ifdef _MSC_VER
#pragma comment(lib, "winmm.lib")
#endif
#endif

#include <opencv2/opencv.hpp>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <filesystem>
#include <fstream>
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

double ElapsedMs(const std::chrono::steady_clock::time_point& t0);

#ifdef _WIN32
// 把 Windows 计时器精度设为 1 ms；否则 waitKey(32) 实际可能睡 46 ms。
class HighResolutionTimer {
public:
    HighResolutionTimer(){ timeBeginPeriod(1); }
    ~HighResolutionTimer(){ timeEndPeriod(1); }
};
#endif

// 可选的检测视频输出：首次使用时创建 writer，结束时在析构/close 中释放。
class OptionalVideoWriter {
public:
    bool open(const std::string& videoPath, int mode, bool enabled, double fps, const cv::Size& size);
    void write(const cv::Mat& frame);
    void close();
    ~OptionalVideoWriter();

    bool enabled = false;
    std::string path;
    cv::VideoWriter writer;
};

class TeeBuf : public std::streambuf {
public:
    TeeBuf(std::streambuf* a, std::streambuf* b) : a_(a), b_(b) {}
protected:
    int overflow(int c) override;
    std::streamsize xsputn(const char* s, std::streamsize n) override;
    int sync() override;
private:
    std::streambuf* a_;
    std::streambuf* b_;
};

// 把当前运行的控制台输出写入临时日志，结束后交给 PowerShell 脚本归档。
class RunLogRecorder {
public:
    explicit RunLogRecorder(bool enabled);
    void setMode(int mode){ mode_ = mode; }
    void startRunClock(){ runStart_ = std::chrono::steady_clock::now(); }
    ~RunLogRecorder();
private:
    void finish();

    bool enabled_ = false;
    int mode_ = -1;
    std::ofstream file_;
    std::string path_;
    std::streambuf* oldCout_ = nullptr;
    std::unique_ptr<TeeBuf> tee_;
    std::chrono::steady_clock::time_point start_;
    std::chrono::steady_clock::time_point runStart_;
};

// 固定线程池：搜索时复用这些线程，避免每帧/每次搜索都新建线程。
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

#endif
