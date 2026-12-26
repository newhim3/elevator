#pragma once
#include "Common.h"
#include <vector>
struct GreedyStep {
    int floor,car,mask,pos[ELEVATOR_NUM];
    Direction dir;
};
// Only the display and final report read these samples.
struct Telemetry {
    long long wait=0,sum=0,empty=0;
    int queue=0,peak=0,boarded=0,served=0,when=-1;
    int on[MAX_FLOOR+1][2]{}; // t+1, index 1 for up
    std::vector<GreedyStep> steps;
};
