#include "runtime_support.hpp"

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <iomanip>
#include <sstream>

double ElapsedMs(const std::chrono::steady_clock::time_point& t0){
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
}

bool OptionalVideoWriter::open(const std::string& videoPath, int mode, bool enabled, double fps,
                               const cv::Size& size){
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

void OptionalVideoWriter::write(const cv::Mat& frame){
    if (enabled) writer.write(frame);
}

void OptionalVideoWriter::close(){
    if (writer.isOpened()) writer.release();
    if (enabled && !path.empty()) std::cout << "检测视频已保存: " << path << std::endl;
    enabled = false;
}

OptionalVideoWriter::~OptionalVideoWriter(){
    if (writer.isOpened()) writer.release();
}

int TeeBuf::overflow(int c){
    if (c == EOF) return traits_type::not_eof(c);
    if (a_->sputc(static_cast<char>(c)) == EOF) return EOF;
    if (b_->sputc(static_cast<char>(c)) == EOF) return EOF;
    return c;
}

std::streamsize TeeBuf::xsputn(const char* s, std::streamsize n){
    const std::streamsize a = a_->sputn(s, n);
    const std::streamsize b = b_->sputn(s, n);
    return std::min(a, b);
}

int TeeBuf::sync(){
    const int a = a_->pubsync();
    const int b = b_->pubsync();
    return (a == 0 && b == 0) ? 0 : -1;
}

RunLogRecorder::RunLogRecorder(bool enabled) : enabled_(enabled){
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

void RunLogRecorder::finish(){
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

RunLogRecorder::~RunLogRecorder(){
    finish();
}
