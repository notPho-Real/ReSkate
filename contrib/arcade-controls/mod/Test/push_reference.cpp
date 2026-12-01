#include "Extension/ArcadeMode/arcade_push.h"
#include <array>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <limits>
using dingosdk::arcade_mode::AutomaticPush;

int main() {
    std::cout << std::boolalpha << "return {\n";
    unsigned id{};
    const auto run = [&](auto sequence) {
        AutomaticPush policy;
        ++id;
        const auto sample = [&](std::uint64_t now, std::int16_t x, std::int16_t y,
                                float speed, bool gameplay = true, bool permitted = true,
                                bool reset = false) {
            if (reset) policy.reset();
            const bool output = policy.poll(now, x, y, speed, gameplay, permitted);
            std::cout << "{id=" << id << ",now=" << now << ",x=" << x << ",y=" << y << ",speed=";
            if (std::isnan(speed)) std::cout << "(0/0)";
            else if (std::isinf(speed)) std::cout << (speed < 0 ? "-math.huge" : "math.huge");
            else std::cout << speed;
            std::cout << ",gameplay=" << gameplay << ",permitted=" << permitted << ",reset=" << reset
                      << ",output=" << output << ",movement=" << policy.movement_intent() << "},\n";
        };
        sequence(sample);
    };
    // Exact cone boundaries, both steering signs and backward exclusion.
    for (const std::int16_t x : std::array<std::int16_t,11>{-32768,-13000,-12999,-9000,-8999,0,8999,9000,12999,13000,32767}) {
        for (const std::int16_t y : std::array<std::int16_t,11>{-32768,-13000,-9001,-9000,-8999,0,8999,9000,12999,13000,32767}) {
            run([&](auto sample) {
                sample(0,x,y,0); // Held on enable must not start pushing.
                sample(1,0,0,0);
                sample(2,x,y,0);
                sample(3,x,y,8,true,false);
                sample(4,x,y,8);
            });
        }
    }
    for (const unsigned step : {8u,16u,33u}) {
        run([&](auto sample) {
            sample(0,0,0,0);
            for (unsigned now=step;now<=1200;now+=step)
                sample(now,0,25000,static_cast<float>(now)/100.0f,true,now<500||now>600);
            sample(1201,0,25000,15,false);
            sample(1202,0,25000,15);
            sample(1203,0,0,15);
            sample(1204,0,25000,15);
            sample(1,0,25000,15); // Clock rollback cancels and requires neutral.
            sample(2,0,25000,15);
            sample(3,0,0,15);
            sample(4,0,25000,15);
            sample(5,0,25000,15,true,true,true); // Owner/unload cancellation.
            sample(6,0,25000,15);
            sample(7,0,0,15);
            sample(8,0,25000,15);
        });
    }
    for (const float speed : {0.0f,4.5f,6.0f,15.0f,-1.0f,
            std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity(),
            -std::numeric_limits<float>::infinity()}) {
        run([&](auto sample) {
            sample(0,0,0,0);
            sample(1,0,25000,speed);
            sample(2,0,25000,speed,true,false);
            sample(3,0,25000,6);
        });
    }
    std::cout << "}\n";
}
