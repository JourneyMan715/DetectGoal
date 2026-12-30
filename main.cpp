#ifdef _WIN32
// windows.h 要在 Lib/includes.hpp 之前包含，
// 避免 windows.h 在 data_structure.hpp 的 using namespace std 之后解析。
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "Lib/includes.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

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
