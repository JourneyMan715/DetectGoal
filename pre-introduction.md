# This is a introduction to our selections and project

## 1. Introductions of detecting algorithms
### NCC template matching
  **<font color="skyblue">detail</font>**  把参考图当成印章，从左上到右下遍历该帧/图片，看该状态印下去的相似度。相似度最高即为目标位置。  
  
  | advantages | disadvantages |  
  |-----|-----|
  |数学上很简单，便于实现  |精度不高|
  |结果较为直观，比较好调试|尺度敏感|
  ||旋转敏感|
  ||形变敏感|

### 颜色直方图
 **<font color="skyblue">detail</font>** 用颜色分布与比例在帧/图片里搜寻，（利用RGB分类），滑动窗口比较，可以使用：巴氏距离/直方图交集等算法计算相似度。
 | advantages | disadvantages |  
  |-----|-----|
  |形变与遮挡不会产生较大影响|精度低|
  |计算更快|背景同色或者颜色单一时精度难保证| 
  |较易实现|颜色空间信息丢失，只知道比例|

  ### SIFT+RANSAC
 **<font color="skyblue">detail</font>** 找关键点。对每一个关键点生成一个具有128维向量的描述子来描述周围梯度方向分布。通过匹配参考图与帧里关键点的描述子相似度，找到对应点对；RANSAC剔除错误匹配。
 | advantages | disadvantages |  
  |-----|-----|



