#pragma once //防止被多个文件重复包含
#include <string>

// 1. 全局常量
const int MAX_FLOOR = 14;      //最大的楼层数
const int ELEVATOR_NUM = 4;    //电梯的数量
const int MAX_CAPACITY = 12;   //电梯承载的最大的人数
const int MOVE_TIME = 5;       //电梯上下行时间
const int MAX_IDLE_TIME = 10;  //待机10s后回到一楼

// 2. 公共枚举
enum Direction { DIR_IDLE = 0, DIR_UP = 1, DIR_DOWN = -1 };
enum PassengerState { P_NOT_ARRIVED, P_WAITING, P_RIDING, P_FINISHED, P_TIMEOUT };

// 3. 纯数据结构体
struct Passenger {
    int id = 0;
    int arriveTime = 0;
    int startFloor = 1;
    int targetFloor = 1;
    int boardTime = -1;
    int finishTime = -1;
    PassengerState state = P_NOT_ARRIVED;
};

struct FloorStat {
    int floorNum = 0;
    int upBoardCount = 0;
    int downBoardCount = 0;
    int alightCount = 0;
    int totalUsage = 0;
};
