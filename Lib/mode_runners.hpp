#ifndef GOALDETECT_MODE_RUNNERS_HPP
#define GOALDETECT_MODE_RUNNERS_HPP

#include "data_structure.hpp"
#include <string>
#include <vector>

int RunImageMode(const std::string& imagePath, const std::string& tmplPath);

int RunVideoSingleRef(const std::string& videoPath, const std::string& tmplPath,
                      bool saveVideo);

int RunVideoSingleRefTest(const std::string& videoPath,
                          const std::vector<std::string>& tmplPaths,
                          bool useBcConfirm, bool saveVideo, bool useKalman);

int RunVideoMultiTargetTest(const std::string& videoPath,
                            const std::vector<std::vector<std::string>>& refGroups,
                            bool useBcConfirm, bool saveVideo);

int RunVideoMultiRefReserved();

#endif
