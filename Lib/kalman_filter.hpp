#ifndef GOALDETECT_KALMAN_FILTER_HPP
#define GOALDETECT_KALMAN_FILTER_HPP

// 四阶卡尔曼滤波（1 维状态 [位置, 速度, 加速度, 加加速度]）。
// 使用常加加速度（constant jerk）运动模型，测量量为位置。
// x、y 两个坐标分别维护一组 4 维状态和 4x4 协方差。
class HighOrderKalman2D {
public:
    explicit HighOrderKalman2D(double processNoise = 0.3, double measurementNoise = 9.0);

    void Init(double x, double y);
    void Predict(double dt);
    void Update(double x, double y);

    bool Initialized() const { return initialized_; }
    double PositionX() const { return state_[0][0]; }
    double PositionY() const { return state_[1][0]; }
    double VelocityX() const { return state_[0][1]; }
    double VelocityY() const { return state_[1][1]; }
    double AccelerationX() const { return state_[0][2]; }
    double AccelerationY() const { return state_[1][2]; }
    double JerkX() const { return state_[0][3]; }
    double JerkY() const { return state_[1][3]; }

private:
    void PredictAxis(int axis, double dt);
    void UpdateAxis(int axis, double z);

    double state_[2][4];
    double covariance_[2][4][4];
    double processNoise_;
    double measurementNoise_;
    bool initialized_;
};

#endif
