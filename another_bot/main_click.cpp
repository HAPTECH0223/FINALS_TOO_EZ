#include <stdio.h>
#include <signal.h>
#include <atomic>
#include <cstdlib>
#include <ctime>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>


// DD.dll
typedef int (__stdcall *DD_btn_t)(int btn);
static DD_btn_t pDD_btn = nullptr;

static bool loadDD() {
    HMODULE hDD = LoadLibraryA("DD.dll");
    if (!hDD) {
        printf("failed to load DD.dll (error %lu)\n", GetLastError());
        return false;
    }
    pDD_btn = (DD_btn_t)GetProcAddress(hDD, "DD_btn");
    if (!pDD_btn) {
        printf("failed to find DD_btn in DD.dll\n");
        return false;
    }
    if (pDD_btn(0) != 1) {
        printf("DD driver not active (DD_btn(0) != 1)\n");
        return false;
    }
    return true;
}

// Cursor visibility check — suspend when cursor is shown
static bool isCursorShown() {
    CURSORINFO ci;
    ci.cbSize = sizeof(ci);
    if (GetCursorInfo(&ci))
        return (ci.flags & CURSOR_SHOWING) != 0;
    return true;
}

// Random delay matching AHK RandomPlus(): ~31-67 ms
static int randomPlus() {
    int L  = 29 + rand() % 19;          // 29..47
    int H  = 48 + rand() % 18;          // 48..65
    int rS = L  + rand() % (H - L + 1); // L..H
    return rS + 2;
}

static inline bool keyDown(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

int main() {
    srand((unsigned)time(nullptr));

    if (!loadDD()) return 1;
    printf("DD.dll loaded\n");

    Beep(750, 200);

    // signal(SIGINT,  sighandler);
    // signal(SIGTERM, sighandler);

    printf("ready\n");

    while (true) {
        // Skip when cursor visible
        if (isCursorShown()) {
            Sleep(50);
            continue;
        }

        // Wait for RButton held
        if (!keyDown(VK_RBUTTON)) {
            Sleep(1);
            continue;
        }

        // RButton held — wait for LButton
        while (keyDown(VK_RBUTTON) && !keyDown(VK_LBUTTON)) Sleep(10);
        pDD_btn(2);

        // Rapid fire: DD click while RButton held
        while (keyDown(VK_RBUTTON)) {
            // if (isCursorShown()) break;
            pDD_btn(1);          // press
            Sleep(randomPlus());
            pDD_btn(2);          // release
            Sleep(randomPlus());
        }
    }

    printf("exiting\n");
    return 0;
}
