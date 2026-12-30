#include "kalman_filter.hpp"

#include <algorithm>
#include <cmath>

HighOrderKalman2D::HighOrderKalman2D(double processNoise, double measurementNoise)
    : processNoise_(std::max(0.0, processNoise)),
      measurementNoise_(std::max(1e-6, measurementNoise)),
      initialized_(false){
    for (int a = 0; a < 2; ++a){
        for (int i = 0; i < 4; ++i){
            state_[a][i] = 0.0;
            for (int j = 0; j < 4; ++j) covariance_[a][i][j] = 0.0;
        }
    }
}

void HighOrderKalman2D::Init(double x, double y){
    for (int a = 0; a < 2; ++a){
        for (int i = 0; i < 4; ++i){
            state_[a][i] = 0.0;
            for (int j = 0; j < 4; ++j) covariance_[a][i][j] = 0.0;
        }
    }
    state_[0][0] = x;
    state_[1][0] = y;
    // 初始位置不确定度用测量噪声，速度和更高阶量给适中的不确定度。
    for (int a = 0; a < 2; ++a){
        covariance_[a][0][0] = measurementNoise_;
        covariance_[a][1][1] = 16.0;
        covariance_[a][2][2] = 1.0;
        covariance_[a][3][3] = 0.01;
    }
    initialized_ = true;
}

void HighOrderKalman2D::Predict(double dt){
    if (!initialized_) return;
    if (dt <= 1e-6) dt = 1.0;
    PredictAxis(0, dt);
    PredictAxis(1, dt);
}

void HighOrderKalman2D::PredictAxis(int axis, double dt){
    double F[4][4] = {};
    const double dt2 = dt * dt;
    const double dt3 = dt2 * dt;
    F[0][0] = 1.0; F[0][1] = dt;   F[0][2] = dt2 * 0.5; F[0][3] = dt3 / 6.0;
    F[1][1] = 1.0; F[1][2] = dt;   F[1][3] = dt2 * 0.5;
    F[2][2] = 1.0; F[2][3] = dt;
    F[3][3] = 1.0;

    // 常加加速度模型的噪声输入矩阵 G（jerk 噪声通过 G 进入各阶状态）。
    const double G[4] = {dt3 * dt / 24.0, dt3 / 6.0, dt2 * 0.5, dt};

    double newState[4] = {};
    for (int i = 0; i < 4; ++i){
        for (int j = 0; j < 4; ++j) newState[i] += F[i][j] * state_[axis][j];
    }

    double newCov[4][4] = {};
    for (int i = 0; i < 4; ++i){
        for (int j = 0; j < 4; ++j){
            double v = 0.0;
            for (int k = 0; k < 4; ++k){
                for (int l = 0; l < 4; ++l){
                    v += F[i][k] * covariance_[axis][k][l] * F[j][l];
                }
            }
            newCov[i][j] = v + processNoise_ * G[i] * G[j];
        }
    }
    for (int i = 0; i < 4; ++i){
        state_[axis][i] = newState[i];
        for (int j = 0; j < 4; ++j) covariance_[axis][i][j] = newCov[i][j];
    }
}

void HighOrderKalman2D::Update(double x, double y){
    if (!initialized_) return;
    UpdateAxis(0, x);
    UpdateAxis(1, y);
}

void HighOrderKalman2D::UpdateAxis(int axis, double z){
    const double S = covariance_[axis][0][0] + measurementNoise_;
    if (S <= 1e-12) return;

    double K[4];
    const double innovation = z - state_[axis][0];
    for (int i = 0; i < 4; ++i){
        K[i] = covariance_[axis][i][0] / S;
        state_[axis][i] += K[i] * innovation;
    }

    // P = (I - K H) P，H 只取位置行。
    double row0[4];
    for (int j = 0; j < 4; ++j) row0[j] = covariance_[axis][0][j];
    for (int i = 0; i < 4; ++i){
        for (int j = 0; j < 4; ++j){
            covariance_[axis][i][j] -= K[i] * row0[j];
        }
    }
    // 对称化，避免数值误差让协方差偏离对称矩阵。
    for (int i = 0; i < 4; ++i){
        for (int j = i + 1; j < 4; ++j){
            const double v = 0.5 * (covariance_[axis][i][j] + covariance_[axis][j][i]);
            covariance_[axis][i][j] = v;
            covariance_[axis][j][i] = v;
        }
    }
}
