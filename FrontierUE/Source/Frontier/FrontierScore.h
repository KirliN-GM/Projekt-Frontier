#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>

// Four bars per phrase, 80 BPM. The pad, pulse and delayed bell are generated
// in short blocks, independently of the radio and SFX channels.
namespace FrontierScore
{
    constexpr int Rate=24000;
    constexpr int Bar=Rate*3;
    constexpr int Length=8*Bar;
    inline double Tone(double Hz,double Time)
    {
        return std::sin(6.283185307179586*Hz*Time);
    }
    inline double Bell(double Hz,double t)
    {
        if (t<=0.) return 0.;
        return (Tone(Hz,t)+.18*Tone(Hz*2.002,t))*(1.-std::exp(-62.*t))*std::exp(-4.6*t);
    }
    inline int16_t Sample(int I)
    {
        constexpr double Chords[][4]={
            {73.416,110.,174.614,220.},{58.27,87.307,146.832,220.},
            {65.406,98.,164.814,196.},{55.,82.407,130.813,196.},
            {73.416,110.,174.614,261.626},{87.307,130.813,164.814,220.},
            {65.406,98.,164.814,246.942},{55.,82.407,138.591,220.}
        };
        constexpr int Pattern[2][8]={{1,2,3,2,1,3,2,3},{1,3,2,1,3,2,1,2}};
        const int Measure=(I/Bar)%8;
        const double* Chord=Chords[Measure];
        const double Time=double(I%Bar)/Rate;
        const double Fade=std::min({1.,Time*5.,(3.-Time)*3.});
        const int Note=(I%Bar)/(Bar/8);
        const double T=Time-.375*Note;
        const double Pitch=Chord[Pattern[(Measure/2)%2][Note]]*2.;
        const double Pluck=.19*Bell(Pitch,T)+.06*Bell(Pitch,T-.1875);
        const double Bass=Tone(Chord[0],Time)*(.22+.08*std::cos(8.37758*Time));
        const double Pad=.112*(Tone(Chord[1],Time)+Tone(Chord[2],Time)+Tone(Chord[3]*1.003,Time));
        return static_cast<int16_t>(22500.*Fade*(Bass+Pad+Pluck));
    }
}
