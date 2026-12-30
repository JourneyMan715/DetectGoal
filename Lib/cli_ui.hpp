#ifndef GOALDETECT_CLI_UI_HPP
#define GOALDETECT_CLI_UI_HPP

#include <string>
#include <vector>

extern const wchar_t kImageFilterW[];
extern const wchar_t kVideoFilterW[];

bool AskSaveVideo();
std::string PickFile(const wchar_t* title, const wchar_t* filter,
                     const std::string& initialDir,
                     const std::string& initialFile);
std::vector<std::string> PickFilesMulti(const wchar_t* title, const wchar_t* filter,
                                        const std::string& initialDir,
                                        const std::string& initialFile);
void PrintMenu();

#endif
