#include "cli_ui.hpp"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#ifdef _MSC_VER
#pragma comment(lib, "comdlg32.lib")
#endif
#endif

#include <algorithm>
#include <iostream>
#include <string>
#include <vector>

static bool AskSaveVideo(){
    std::cout << "是否保存检测视频？(y/N): " << std::flush;
    char ans = 'n';
    if (std::cin >> ans) return ans == 'y' || ans == 'Y';
    return false;
}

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
