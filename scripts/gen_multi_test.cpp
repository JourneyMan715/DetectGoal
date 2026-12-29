#include <opencv2/opencv.hpp>
int main(){
    cv::Mat tmpl = cv::imread("cases/img/redcar_reference_01_02.png");
    if (tmpl.empty()) return 2;
    cv::VideoWriter vw("build/multi_test.avi", cv::VideoWriter::fourcc('M','J','P','G'), 30, cv::Size(640, 360));
    if (!vw.isOpened()) return 3;
    cv::Mat tmpl2;
    cv::resize(tmpl, tmpl2, cv::Size(), 1.2, 1.2, cv::INTER_LINEAR);
    for (int f = 0; f < 120; ++f){
        cv::Mat canvas(360, 640, CV_8UC3, cv::Scalar(200, 200, 200));
        int x1 = 40 + f * 4, y1 = 60;
        int x2 = 520 - f * 3, y2 = 210;
        if (x1 >= 0 && y1 >= 0 && x1 + tmpl.cols <= 640 && y1 + tmpl.rows <= 360)
            tmpl.copyTo(canvas(cv::Rect(x1, y1, tmpl.cols, tmpl.rows)));
        if (x2 >= 0 && y2 >= 0 && x2 + tmpl2.cols <= 640 && y2 + tmpl2.rows <= 360)
            tmpl2.copyTo(canvas(cv::Rect(x2, y2, tmpl2.cols, tmpl2.rows)));
        vw.write(canvas);
    }
    return 0;
}

