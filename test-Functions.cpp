#include"Lib/includes.hpp"
using namespace cv;
using namespace std;
string video_path=".\\case_test\\jpg\\01.jpg";
string video_path_2=".\\case_test\\jpg\\05.jpg";
int main() {
	Mat PresentFrame=imread(video_path);
	Mat PresentFrame_2=imread(video_path_2);
	if(PresentFrame.empty()){
		cout<<"NOT FOUND!"<<endl;
		return -1;
	}
	
	GrayImage gray_frame_present=ResizeImage(convert_to_gray(PresentFrame),0.1);//视频当前帧转化成灰度图数据并缩放
	GrayImage gray_frame_presen1=convert_to_gray(PresentFrame_2);

	int hist[256];
	GrayColorStatcFuc(gray_frame_present,hist);
	for(int i=0;i<256;i++){
		cout<<i<<": "<<hist[i]<<endl;//颜色统计测试
	}
	cv::Mat gray_test_mat=GrayImageToMat(gray_frame_present);//可视化测试
	cv::imshow("GRAY",gray_test_mat);
	waitKey(100);
	GrayImage a,b;
	a.width=a.height=1000;
	b.width=b.height=1000;
	a.total_pixel=b.total_pixel=1000000;
	a.gray_data=new unsigned char[a.total_pixel];
	b.gray_data=new unsigned char[b.total_pixel];
	
	for(int k=0;k<a.total_pixel;k++){
		a.gray_data[k]=k>=300000?100:1;
		b.gray_data[k]=k>=300000?1:255;
	}

	cout<<CompareColorStac(a,b);

	Mat as=GrayImageToMat(a);
	cv::imshow("UI",as);
	waitKey(5000);
	
	delete[]gray_frame_present.gray_data;//
	return 0;
}