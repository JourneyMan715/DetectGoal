#include"Lib/includes.hpp"
using namespace cv;
using namespace std;
string video_path="D:\\Codes\\Cpp_Codes\\Project1_GoalDetect\\case_test\\jpg\\01.jpg";

int main() {
	Mat PresentFrame=imread(video_path);
	if(PresentFrame.empty()){
		cout<<"NOT FOUND!"<<endl;
		return -1;
	}
	
	GrayImage gray_frame_present=convert_to_gray(PresentFrame);//视频当前帧转化成灰度图数据
	
	delete[]gray_frame_present.gray_data;//
	return 0;
}