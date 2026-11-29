#include <opencv2/opencv.hpp>
#include <iostream>
#include<windows.h>
#include "l.hpp"
using namespace cv;
using namespace std;
int main()
{
    cout << "OpenCV version : " << CV_VERSION << endl;
    cout << "build info     : " << getBuildInformation().substr(0, 0) << "(ok)" << endl;
    Mat img(300, 500, CV_8UC3, Scalar(40, 40, 40));
    circle(img, Point(150, 150), 80, Scalar(0, 255, 0), 3);
    putText(img, "OpenCV " CV_VERSION, Point(30, 260),
                FONT_HERSHEY_SIMPLEX, 1.0, Scalar(255, 255, 255), 2);
    string out = "D:/opencv/test/out.png";
    if (!imwrite(out, img)) {
        cerr << "imwrite FAILED" << endl;
        return 2;
    }
    cout << "imwrite ok     : " << out << endl;
    imshow("opencv check", img);
    waitKey(1500);
    Sleep(10);
    cout << "ALL OK" << endl;
    printf();
    return 0;
}