#ifndef KARMAN_FILT_HPP
#define KARMAN_FILT_HPP
#include"data_structure.hpp"
#include"convert_to_gray.hpp"
#include"optimize.hpp"
#include"ncc.hpp"
#include<cmath>
void SimpleSmooth(){

}

inline bool MakeRoiRect(const ResultData& prev, int frameW, int frameH, int margin,
                        int& rx, int& ry, int& rw, int& rh){
    if (prev.wth <= 0 || prev.hgth <= 0) return false;
    const int cx = prev.x + prev.wth / 2;
    const int cy = prev.y + prev.hgth / 2;
    const int halfW = prev.wth / 2 + margin;
    const int halfH = prev.hgth / 2 + margin;

    int x0 = cx - halfW;
    int y0 = cy - halfH;
    int x1 = cx + halfW;
    int y1 = cy + halfH;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > frameW) x1 = frameW;
    if (y1 > frameH) y1 = frameH;
    if (x1 <= x0 || y1 <= y0) return false;

    rx = x0;
    ry = y0;
    rw = x1 - x0;
    rh = y1 - y0;
    return true;
}


inline ResultData RoiMatch(const GrayImage& frame, const GrayImage& tmpl,
                           const ResultData& prev, double tau, int margin = 60){
    ResultData none;
    none.score_NCC = -2.0;

    const int tw = tmpl.width;
    const int th = tmpl.height;
    if (tw <= 0 || th <= 0 || tw > frame.width || th > frame.height) return none;

    // 以上一帧目标框中心为基准，向四周外扩
    const int cx = prev.x + prev.wth / 2;
    const int cy = prev.y + prev.hgth / 2;
    int halfW = prev.wth / 2 + margin;
    int halfH = prev.hgth / 2 + margin;

    
    if (2 * halfW < tw) halfW = (tw + 1) / 2;
    if (2 * halfH < th) halfH = (th + 1) / 2;// 搜索区域至少要放得下模板

    int x0 = cx - halfW;
    int y0 = cy - halfH;
    int x1 = cx + halfW;
    int y1 = cy + halfH;

    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > frame.width) x1 = frame.width;
    if (y1 > frame.height) y1 = frame.height;

    // 贴边裁剪后不够放下模板，则往另一侧补足
    if (x1 - x0 < tw){
        x1 = (x0 + tw > frame.width) ? frame.width : x0 + tw;
        x0 = x1 - tw;
    }
    if (y1 - y0 < th){
        y1 = (y0 + th > frame.height) ? frame.height : y0 + th;
        y0 = y1 - th;
    }
    if (x0 < 0 || y0 < 0 || x1 - x0 < tw || y1 - y0 < th) return none;

    const int rw = x1 - x0;
    const int rh = y1 - y0;

    GrayImage roi = FastCropGray(frame, x0, y0, rw, rh);
    if (roi.gray_data == nullptr) return none;

    ResultData r = nccMatchImp(roi, tmpl, tau);
    ReleaseGray(roi);

    
    r.x += x0;
    r.y += y0;
    return r;// 把 ROI 内的坐标换算回整帧坐标
}

#endif
