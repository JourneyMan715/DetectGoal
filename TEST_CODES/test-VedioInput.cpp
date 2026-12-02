#include<opencv2/opencv.hpp>
#include<iostream>
#include<string>
using namespace std;
using namespace cv;
int main(){
    string Path_Of_Img01 = "D:/Codes/Cpp_Codes/Project1_GoalDetect/case_test/jpg/01.jpg";
    Mat Img01 = imread(Path_Of_Img01);
    if(Img01.empty()){
        cout<<"Failed in "<<Path_Of_Img01<<endl;
        //return -1;
    }
    else{
        cout<<"SIZE of 01 is "<<Img01.cols<<" x "<<Img01.rows<<endl;//读取01.jpg的大小
        imshow("Reference",Img01);
        waitKey(100);
    }   
    string PathOfVideo01 = "D:/Codes/Cpp_Codes/Project1_GoalDetect/case_test/video/002_cars.mp4";
    VideoCapture capVideo001(PathOfVideo01);
    if(!capVideo001.isOpened()){
        cout<<"Failed in "<<PathOfVideo01<<endl;
        return -1;
    }
    double fpsOf001 = capVideo001.get(CAP_PROP_FPS);
    cout<<"FPS: "<<fpsOf001<<endl;
    int totalFrames = (int)capVideo001.get(CAP_PROP_FRAME_COUNT);
    int weigtht = (int)capVideo001.get(CAP_PROP_FRAME_WIDTH);
    int height = (int)capVideo001.get(CAP_PROP_FRAME_HEIGHT);
    cout<<"W: "<<weigtht<<endl;
    cout<<"H: "<<height<<endl;
    cout<<"TOTAL Frames: "<<totalFrames<<endl;

/*    
    Mat frame;
    int frameIndex = 0;
    int t=0,s;
    while(true){
        if(!capVideo001.read(frame)||frame.empty()){
            cout<<"Video Ends."<<endl;
            break;
        }
        capVideo001.read(frame);
        namedWindow("frame",WINDOW_NORMAL);
        resizeWindow("frame",850.0*1.5,850.0);
        if(t==0){
            cin>>s;
            t++;
        }
        imshow("frame",frame);
        int key=waitKey(30);
        if(key==27)break;
    }
    capVideo001.release();*/
    waitKey(10000);
    destroyAllWindows();
    
    return 0;
}

