#include <iostream>
#include <stdio.h>
#include <signal.h>
#include <atomic>
#include "math.h"
#include "kmlib/kmboxNet.h"
#include "kmlib/HidTable.h"

#ifndef _WIN32
#include <unistd.h>
inline void Sleep(int ms) { usleep(ms * 1000); }
#endif

static std::atomic<bool> running(true);

static void sighandler(int) {
    running = false;
}

// Recoil pattern from nrxp.ahk
// Each stage: {x, y} deltas (pre-MU), 8 loops @ 6ms sleep
static const double MU = 1.49;

struct RecoilStage {
    double x;
    double y;
};

static const RecoilStage stages[15] = {
    {  0.0,  5.0 },  // Stage  1
    { -1.0,  4.0 },  // Stage  2
    { -1.0,  5.0 },  // Stage  3
    { -0.5,  4.0 },  // Stage  4
    { -1.0,  4.5 },  // Stage  5
    { -1.0,  4.0 },  // Stage  6
    { -1.0,  4.0 },  // Stage  7
    { -1.0,  2.0 },  // Stage  8
    { -1.0,  0.5 },  // Stage  9
    { -0.5,  0.0 },  // Stage 10
    { -1.0, -0.5 },  // Stage 11
    { -0.5, -0.5 },  // Stage 12
    { -1.0, -0.5 },  // Stage 13
    { -1.0, -0.5 },  // Stage 14
    {  0.0, -0.5 },  // Stage 15
};

int main() {
    signal(SIGINT, sighandler);
    signal(SIGTERM, sighandler);

    int ret = kmNet_init((char*)"192.168.2.188", (char*)"8808", (char*)"00315C53");
    if (ret != 0) {
        printf("kmNet_init failed: %d\n", ret);
        return 1;
    }
    printf("connected\n");

    ret = kmNet_monitor(10000);
    if (ret != 0) {
        printf("kmNet_monitor failed: %d\n", ret);
        return 1;
    }
    Sleep(1000);
    printf("monitoring active\n");

    while (running) {
        // Wait for RButton held + LButton pressed
        if (kmNet_monitor_mouse_right() != 1 || kmNet_monitor_mouse_left() != 1) {
            Sleep(1);
            continue;
        }

        // Execute 15-stage recoil pattern
        for (int s = 0; s < 15 && running; s++) {
            // Check LButton still held (matching AHK: if (!GetKeyState("LButton")) Return)
            if (kmNet_monitor_mouse_left() != 1)
                break;

            short mx = (short)(stages[s].x * MU);
            short my = (short)(stages[s].y * MU);

            for (int i = 0; i < 8; i++) {
                Sleep(6);
                kmNet_mouse_move(mx, my);
            }
        }

        while (kmNet_monitor_mouse_left() == 1) Sleep(1);
    }

    printf("exiting\n");
    return 0;
}
