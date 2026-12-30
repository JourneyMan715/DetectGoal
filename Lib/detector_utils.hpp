#ifndef GOALDETECT_DETECTOR_UTILS_HPP
#define GOALDETECT_DETECTOR_UTILS_HPP

#include "runtime_support.hpp"
#include "data_structure.hpp"
#include <vector>

ResultData SearchTemplates(const GrayImage& gray,
                           const std::vector<GrayImage>& templates,
                           const std::vector<double>& scales,
                           double tau, double& bestScale);

ResultData SearchTemplatesPool(ThreadPool& pool,
                               const GrayImage& gray,
                               const std::vector<GrayImage>& templates,
                               const std::vector<double>& scales,
                               const std::vector<int>& indices,
                               double tau, int stride,
                               double& bestScale, int& bestTemplateIndex);

std::vector<int> AllTemplateIndices(size_t n);
std::vector<int> SelectNearbyIndices(int activeRef, double centerScale,
                                     const std::vector<int>& refIds,
                                     const std::vector<double>& scales,
                                     int maxCount);

double HistBcForBox(const cv::Mat& frame, const ResultData& r,
                    const std::vector<ColorImage>& tmplColors);
double HistBcForBoxFromColor(const ColorImage& frameColor, const ResultData& r,
                             const std::vector<ColorImage>& tmplColors);

std::vector<ResultData> NccPeaks(const GrayImage& frame, const GrayImage& tmpl,
                                 double tau, int maxPeaks, double nmsIoU,
                                 int stride = 1);

double BoxIoU(const ResultData& a, const ResultData& b);

std::vector<MultiTargetCand> FindMultiPeaksPool(
        ThreadPool& pool,
        const GrayImage& gray,
        const std::vector<GrayImage>& tmpls,
        const std::vector<double>& scales,
        const std::vector<int>& refIds,
        double tau, int peaksPerTemplate, double nmsIoU, int stride,
        int offX, int offY, double coordScale);

#endif
