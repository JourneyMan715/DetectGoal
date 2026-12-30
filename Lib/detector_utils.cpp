#include "detector_utils.hpp"
#include "convert_to_gray.hpp"
#include "ncc.hpp"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

ResultData SearchTemplates(const GrayImage& gray,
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

ResultData SearchTemplatesPool(ThreadPool& pool,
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

std::vector<int> AllTemplateIndices(size_t n){
    std::vector<int> v(n);
    for (size_t i = 0; i < n; ++i) v[i] = static_cast<int>(i);
    return v;
}

std::vector<int> SelectNearbyIndices(int activeRef, double centerScale,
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

double HistBcForBox(const cv::Mat& frame, const ResultData& r,
                           const std::vector<ColorImage>& tmplColors){
    if (frame.empty() || tmplColors.empty() || r.wth <= 0 || r.hgth <= 0) return 0.0;
    const int x0 = std::max(0, r.x);
    const int y0 = std::max(0, r.y);
    const int x1 = std::min(frame.cols, r.x + r.wth);
    const int y1 = std::min(frame.rows, r.y + r.hgth);
    if (x1 <= x0 || y1 <= y0) return 0.0;

    ColorImage frameColor = convert_to_color(frame);
    ColorImage candidate = CropColorTemplate(frameColor, x0, y0, x1 - x0, y1 - y0);
    double bcBest = 0.0;
    if (candidate.BGR_data != nullptr){
        for (size_t i = 0; i < tmplColors.size(); ++i){
            if (tmplColors[i].BGR_data == nullptr) continue;
            const double bc = CompareColorStac(candidate, tmplColors[i]);
            if (bc > bcBest) bcBest = bc;
        }
    }
    ReleaseColor(candidate);
    ReleaseColor(frameColor);
    return bcBest;
}

double HistBcForBoxFromColor(const ColorImage& frameColor, const ResultData& r,
                                    const std::vector<ColorImage>& tmplColors){
    if (frameColor.BGR_data == nullptr || tmplColors.empty() || r.wth <= 0 || r.hgth <= 0) return 0.0;
    const int x0 = std::max(0, r.x);
    const int y0 = std::max(0, r.y);
    const int x1 = std::min(frameColor.width, r.x + r.wth);
    const int y1 = std::min(frameColor.height, r.y + r.hgth);
    if (x1 <= x0 || y1 <= y0) return 0.0;

    ColorImage candidate = CropColorTemplate(frameColor, x0, y0, x1 - x0, y1 - y0);
    double bcBest = 0.0;
    if (candidate.BGR_data != nullptr){
        for (size_t i = 0; i < tmplColors.size(); ++i){
            if (tmplColors[i].BGR_data == nullptr) continue;
            const double bc = CompareColorStac(candidate, tmplColors[i]);
            if (bc > bcBest) bcBest = bc;
        }
    }
    ReleaseColor(candidate);
    return bcBest;
}

std::vector<ResultData> NccPeaks(const GrayImage& frame, const GrayImage& tmpl,
                                        double tau, int maxPeaks, double nmsIoU,
                                        int stride){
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

    std::vector<NccPeak> peaks;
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
    std::sort(peaks.begin(), peaks.end(), [](const NccPeak& a, const NccPeak& b){ return a.score > b.score; });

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

double BoxIoU(const ResultData& a, const ResultData& b){
    const double ix1 = std::max(a.x, b.x);
    const double iy1 = std::max(a.y, b.y);
    const double ix2 = std::min(a.x + a.wth, b.x + b.wth);
    const double iy2 = std::min(a.y + a.hgth, b.y + b.hgth);
    const double inter = (ix2 > ix1 && iy2 > iy1) ? (ix2 - ix1) * (iy2 - iy1) : 0.0;
    const double uni = static_cast<double>(a.wth) * a.hgth +
                       static_cast<double>(b.wth) * b.hgth - inter;
    return uni > 0 ? inter / uni : 0.0;
}

std::vector<MultiTargetCand> FindMultiPeaksPool(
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
