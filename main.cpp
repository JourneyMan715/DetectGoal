#include"Lib/includes.hpp"
using namespace cv;
using namespace std;
string video_path="case\\CARS.mp4";

int main() {
	Mat PresentFrame=imread(video_path);
	if(PresentFrame.empty()){
		cout<<"NOT FOUND!"<<endl;
		return -1;
	}
	GrayImage gray_frame_present=convert_to_gray(PresentFrame);
	
	
	return 0;
}