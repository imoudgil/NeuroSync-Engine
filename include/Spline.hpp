#pragma once

#include <array>
#include <stdexcept>

struct State {
    double p;
    double v;
    double a;
};

class QuinticSpline {
public:
    void solve(double T, const State& start, const State& end) {
        if (T <= 0.0) {
            throw std::invalid_argument("Spline duration must be > 0");
        }

        T_ = T;

        c_[0] = start.p;
        c_[1] = start.v;
        c_[2] = 0.5 * start.a;

        const double T2 = T * T;
        const double T3 = T2 * T;
        const double T4 = T3 * T;
        const double T5 = T4 * T;

        const double b0 = end.p - (c_[0] + c_[1] * T + c_[2] * T2);
        const double b1 = end.v - (c_[1] + 2.0 * c_[2] * T);
        const double b2 = end.a - (2.0 * c_[2]);

        c_[3] = (10.0 * b0 - 4.0 * b1 * T + 0.5 * b2 * T2) / T3;
        c_[4] = (-15.0 * b0 + 7.0 * b1 * T - 1.0 * b2 * T2) / T4;
        c_[5] = (6.0 * b0 - 3.0 * b1 * T + 0.5 * b2 * T2) / T5;
    }

    State getPoint(double t) const {
        if (t < 0.0) t = 0.0;
        if (t > T_) t = T_;

        const double t2 = t * t;
        const double t3 = t2 * t;
        const double t4 = t3 * t;
        const double t5 = t4 * t;

        State s{};
        s.p = c_[0] + c_[1] * t + c_[2] * t2 + c_[3] * t3 + c_[4] * t4 + c_[5] * t5;
        s.v = c_[1] + 2.0 * c_[2] * t + 3.0 * c_[3] * t2 + 4.0 * c_[4] * t3 + 5.0 * c_[5] * t4;
        s.a = 2.0 * c_[2] + 6.0 * c_[3] * t + 12.0 * c_[4] * t2 + 20.0 * c_[5] * t3;
        return s;
    }

    double duration() const {
        return T_;
    }

private:
    double T_{1.0};
    std::array<double, 6> c_{0, 0, 0, 0, 0, 0};
};