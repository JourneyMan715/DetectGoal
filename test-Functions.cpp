#include"Lib/includes.hpp"
using namespace cv;
using namespace std;
string video_path=".\\case_test\\jpg\\01.jpg";
string video_path_2=".\\case_test\\jpg\\reference_car.png";
int main() {
	Mat PresentFrame=imread(video_path);
	Mat PresentFrame_2=imread(video_path_2);
	if(PresentFrame.empty()||PresentFrame_2.empty()){
		cout<<"NOT FOUND!"<<endl;
		return -1;
	}
	cout<<"Image 1 :";
	ColorImage color_frame_present_1=ResizeColorImage(convert_to_color(PresentFrame_2),20);

	ColorImage color_frame_present=convert_to_color(PresentFrame);//视频当前帧转化成灰度图数据并缩放
	GrayImage c=convert_to_gray(PresentFrame);

	long int hist[RGB_SIZE],hist1[RGB_SIZE];
	ColorStac(color_frame_present_1,hist);
	ColorStac(color_frame_present,hist1);
	for(int i=0;i<RGB_SIZE;i++){
		cout<<i<<": "<<hist[i]<<"  "<<hist1[i]<<endl;//颜色统计测试
	}

	cout<<CompareColorStac(color_frame_present_1,color_frame_present)<<endl;
	imshow("MAT",ColorImageToMat(color_frame_present_1));
	waitKey(5000);
	print_Image_data(color_frame_present);
	print_Image_data(c);
	delete[]color_frame_present.BGR_data;
	delete[]color_frame_present_1.BGR_data;
	return 0;
}