#pragma once
#include <algorithm>
#include <array>
namespace livevil {
// Group each denominator T, straight, dotted. Last value is straight.
// Fractions are durations in quarter-note beats, with bar entries in host meter.
inline constexpr std::array<double,17> echoBeats{{
    1./12,1./8,3./16,1./6,1./4,3./8,1./3,1./2,3./4,
    2./3,1,1.5,4./3,2,3,8./3,4}};
inline constexpr std::array<double,17> tremBeats{{
    1./48,1./32,3./64,1./24,1./16,3./32,1./12,1./8,3./16,
    1./6,1./4,3./8,1./3,1./2,3./4,2./3,1}};
inline double musicalBeats(int i,double bar=4){
    i=std::clamp(i,0,16);
    // Clip fractions to one bar in non-4/4 meters.
    return i==15?bar*2./3:i==16?bar:std::min(echoBeats[std::size_t(i)],bar);
}
inline double tremoloBeats(int i){return tremBeats[std::size_t(std::clamp(i,0,16))];}
inline double reverseBeats(int i,double bar=4){
    switch(std::clamp(i,0,4)){
        case 0:return 1;case 1:return 2;case 2:return bar;case 3:return 1.5*bar;default:return 2*bar;
    }
}
}
