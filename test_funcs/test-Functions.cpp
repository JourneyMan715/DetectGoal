#include"Lib/includes.hpp"
using namespace cv;
using namespace std;

string test_img_path=".\\\case_test\\jpg\\cars.jpg";
string ref_test_img_path=".\\case_test\\jpg\\reference_car.png";

int main() {

	Mat src_test_frame=imread(test_img_path);
	Mat ref_test_frame=imread(ref_test_img_path);
	
	if(src_test_frame.empty()||ref_test_frame.empty()){
		cout<<"NOT FOUND!"<<endl;
		return -1;
	}
	cout<<"Image 1 :";
	ColorImage color_frame_present_1=ResizeColorImage(convert_to_color(ref_test_frame),20);

	ColorImage color_frame_present=convert_to_color(src_test_frame);//视频当前帧转化成灰度图数据并缩放
	GrayImage c=convert_to_gray(src_test_frame);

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


}