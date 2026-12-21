#pragma once
// Alpha 6.1c: three measured Follow fixes (from the Ctrl+D ride log of 6.1b, 1784 samples, Classic Chase, 6 m). Pure functions; chase.h applies them,
// tools/fix61c_test.cpp runs them over the logged data (tools/data/flw61b_ride.csv) and shows before / after.
#include <cmath>
#include <algorithm>
namespace fix61c{
// 1. A rider switch is over when the drone is in place - horizontally. It used to end only at a 3D distance < 0.5 m (the height never matches that closely),
//    so the approach mode (no terrain feed-forward, no catch-up rule, the planner's creep speed) lingered 25.3 s and 12.1 s after the drone had arrived
//    (measured: horizontal distance to the goal < 2 m after 4 s / 11 s, the mode ended after 29.4 s / 23.2 s).
inline bool switchArrived(float D3,float horizToGoal,float dyToGoal,float gap,float relSpeed){
    return D3<.5f||(horizToGoal<std::max(1.5f,.25f*gap)&&std::fabs(dyToGoal)<2.5f&&relSpeed<5.f);}   // (relSpeed: the drone's speed relative to the rider, m/s)
// 2. The "wall" test (a drawn obstacle between the rider and the wanted spot shortens the distance) mistakes a jump face, a ramp or a landing for a wall:
//    3 of the 4 logged wall episodes were a climb or a flight (rider climbing 7.2 m/s: the distance shrank to 0.62 x 6 m = 3.7 m, the drone came to 3.5 m).
//    While the rider climbs / descends steeply or is in the air, the test is not used (the shortened distance recovers as before).
inline bool wallTestAllowed(float riderVy,float air){return std::fabs(riderVy)<=2.f&&air<=.3f;}
// 3. Crash start: the drone began its crash camera at the distance it had, and the rider stops faster than the drone can brake (59 -> 24 km/h in 0.7 s: the
//    distance fell from 5.7 to 4.2 m). The crash camera starts one metre further out and reaches max(6 m, gap) as before.
inline float crashStartRadius(float d){return std::max(d+1.f,3.5f);}
}
