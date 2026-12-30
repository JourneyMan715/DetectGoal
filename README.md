# This is a introduction to our selections and project

当前版本：**V1.0（控制台基线，未包装 Qt）**。版本策略见 [版本管理](doc/process/版本管理.md)。

## 0.Introduction to the project
配置：VSCode/VS2026 MSVC编译的OpenCV库  

**前期探索阶段:**
>[!NOTE]
 >1. opencv的图片/视频读取 
>>[!TIP]
 >> imread()，imshow()等等
 >2. opencv的基础操作  
 >3. 图像处理基础(像素与颜色通道，视频基础)
 >>[!TIP]
 >> 像素，彩色图，灰度图，分辨率，RGB编码
 >4. 数学基础（统计学）
 >>[!TIP]
 >>协方差，均值，方差，归一化，卡尔曼滤波算法
 >5. 内存操作
 >6. 视频基础
 >>[!TIP]
 >> 帧，FPS，时间连续性等
 
## 1. Introductions of detecting algorithms
### NCC template matching
>[!NOTE]
> 建议方案

  $\color{skyblue}{\text{detail}}$  灰度转换，把参考图当成印章，从左上到右下遍历该帧/图片(ROI，region of interest)，看该状态印下去的相似度。相似度最高即为目标位置。  
  
  | advantages | disadvantages |  
  |-----|-----|
  |数学上很简单，便于实现  |精度不高|
  |结果较为直观，比较好调试|尺度敏感|
  |CSDN上有较多的基础案例参考|旋转敏感|
  ||形变敏感|

### 颜色直方图
>[!TIP]
>备选方案  

 $\color{skyblue}{\text{detail}}$ 用颜色分布与比例在帧/图片里搜寻，（利用RGB分类），滑动窗口比较，可以使用：巴氏距离/直方图交集等算法计算相似度。
 | advantages | disadvantages |  
  |-----|-----|
  |形变与遮挡不会产生较大影响|精度低|
  |计算更快|背景同色或者颜色单一时精度难保证| 
  |较易实现|颜色空间信息丢失，只知道比例|

  ### SIFT+RANSAC
  >[!CAUTION]
  >较难，不建议挑战

$\color{skyblue}{\text{detail}}$ 找关键点。对每一个关键点生成一个具有128维向量的描述子来描述周围梯度方向分布。通过匹配参考图与帧里关键点的描述子相似度，找到对应点对；RANSAC剔除错误匹配。
>[!CAUTION]
 > 具体实现：  
>1.生成高斯金字塔（在不同尺度下的模糊图）  
> 2.差分，得到DoG，寻找尺度空间极值点  
> 3.定位关键点  
> 4.分配主方向  
> 5.关键点周围统计梯度方向直方图并生成描述子  
> 6.对两描述子做最邻近匹配  
> 7.RANSAC随机抽样拟合变换矩阵

 | advantages | disadvantages |  
  |-----|-----|
  |尺度，旋转，形变，遮挡具有鲁棒性|计算量大，不易优化，速度慢|
  ||难以实现，难以手写代码|


### HOG+sliding window
>[!CAUTION]
>较难，需较多训练样本

$\color{skyblue}{\text{detail}}$ HOG就是方向梯度直方图，先划分图像到格子，再对格子做梯度方向分布统计，并拼成特征向量。然后sliding window取特征交给SVM分类器判断。SVM使用正样本+负样本训练
|advantages|disadvantages|
|----|--|
|多用于行人检测|需训练SVM|
|光照，形变鲁棒性|只是检测流量，而不是特定目标追踪|
|比SIFT快|代码量偏大|


## 2.Our Selections
NCC模板匹配+颜色直方图交叉验证  
对于首帧，需对全图进行逐像素滑动窗口NCC匹配；  
对于后续帧，只需在上一次匹配的基础上缩小范围匹配以简化加快计算。（一阶低通滤波/卡尔曼滤波）  
参考图的设置：设置几组不同大小的参考图    




## 3.STEPS
>[!NOTE]
   >1. IDE环境配置，安装OpenCV  
   >2. 选择算法，确定方案，预留拓展接口  
   >3. 实现openCV基础操作  
   >>全员必会。本周实现·第零周W11
   >4. 单帧匹配——在一张静态图片上匹配成功
   >5. 接入视频帧循环；实现算法优化匹配速度 
   >>前一周半W12,W13实现4和5
   >6. 加入卡尔曼滤波，让框平滑过渡  
   >>第二，第三周W13,W14实现6
   >7. Qt实现可视化 
   >>第四周W15实现
   >8. 调试  
