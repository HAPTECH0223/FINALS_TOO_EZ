#include <stdio.h>
#include <signal.h>
#include <atomic>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <cmath>
#include <thread>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

static std::atomic<bool> running(true);

static void sighandler(int) {
    running = false;
}

// DD.dll function pointers
typedef int (__stdcall *DD_btn_t)(int btn);
typedef int (__stdcall *DD_movR_t)(int dx, int dy);

static DD_btn_t  pDD_btn  = nullptr;
static DD_movR_t pDD_movR = nullptr;

static bool loadDD() {
    // Load DD.dll from same directory as the exe
    HMODULE hDD = LoadLibraryA("DD.dll");
    if (!hDD) {
        printf("failed to load DD.dll (error %lu)\n", GetLastError());
        return false;
    }
    pDD_btn  = (DD_btn_t)GetProcAddress(hDD, "DD_btn");
    pDD_movR = (DD_movR_t)GetProcAddress(hDD, "DD_movR");
    if (!pDD_btn || !pDD_movR) {
        printf("failed to find DD_btn/DD_movR in DD.dll\n");
        return false;
    }
    // DD_btn(0) returns 1 if the driver is active
    if (pDD_btn(0) != 1) {
        printf("DD driver not active (DD_btn(0) != 1)\n");
        return false;
    }
    return true;
}

static std::string readFile(const char* path) {
    std::ifstream f(path);
    if (!f.is_open()) return "";
    std::stringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

static std::string jsonString(const std::string& json, const char* key) {
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return "";
    pos = json.find(':', pos);
    if (pos == std::string::npos) return "";
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return "";
    size_t end = json.find('"', pos + 1);
    if (end == std::string::npos) return "";
    return json.substr(pos + 1, end - pos - 1);
}

static double jsonDouble(const std::string& json, const char* key) {
    std::string needle = std::string("\"") + key + "\"";
    size_t pos = json.find(needle);
    if (pos == std::string::npos) return 0.0;
    pos = json.find(':', pos);
    if (pos == std::string::npos) return 0.0;
    pos++;
    while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) pos++;
    return atof(json.c_str() + pos);
}

struct Pattern {
    std::vector<std::pair<short, short>> steps;
    int interval;
};

static Pattern loadPattern(const char* path, double yaw) {
    Pattern pat;
    pat.interval = 0;

    std::ifstream f(path);
    if (!f.is_open()) return pat;

    std::string line;

    // First line is interval (ms)
    if (std::getline(f, line)) {
        pat.interval = atoi(line.c_str());
    }

    // Remaining lines are "x, y" pairs
    while (std::getline(f, line)) {
        if (line.empty()) continue;

        size_t comma = line.find(',');
        if (comma == std::string::npos) continue;

        double rawX = atof(line.c_str());
        double rawY = atof(line.c_str() + comma + 1);

        short x = (short)round(rawX / yaw);
        short y = (short)round(rawY / yaw);
        pat.steps.push_back(std::make_pair(x, y));
    }

    return pat;
}

static LARGE_INTEGER qpcFreq;

static inline void spinSleep(int ms) {
    LARGE_INTEGER start, now;
    QueryPerformanceCounter(&start);
    LONGLONG target = (LONGLONG)ms * qpcFreq.QuadPart / 1000;
    do {
        YieldProcessor();
        QueryPerformanceCounter(&now);
    } while (now.QuadPart - start.QuadPart < target);
}

static inline bool mouseDown(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("usage: %s <weapon.txt>\n", argv[0]);
        return 1;
    }

    // Load DD.dll
    if (!loadDD()) return 1;
    printf("DD.dll loaded\n");

    // Load config.json (only sensitivity needed)
    std::string cfg = readFile("config.json");
    if (cfg.empty()) {
        printf("failed to read config.json\n");
        return 1;
    }
    double sensitivity = jsonDouble(cfg, "sensitivity");
    if (sensitivity == 0.0) {
        printf("config.json missing sensitivity\n");
        return 1;
    }

    double yaw = sensitivity * 0.00101;

    // Load weapon pattern
    Pattern pat = loadPattern(argv[1], yaw);
    if (pat.steps.empty() || pat.interval <= 0) {
        printf("failed to load pattern from %s\n", argv[1]);
        return 1;
    }
    int numSteps = (int)pat.steps.size();
    printf("loaded %d steps from %s (sensitivity=%.2f, yaw=%.6f, interval=%dms)\n",
           numSteps, argv[1], sensitivity, yaw, pat.interval);

    QueryPerformanceFrequency(&qpcFreq);

    signal(SIGINT, sighandler);
    signal(SIGTERM, sighandler);

    printf("ready\n");

    while (running) {
        // Wait for RButton held + LButton held
        if (!mouseDown(VK_RBUTTON) || !mouseDown(VK_LBUTTON)) {
            Sleep(1);
            continue;
        }

        // Execute recoil pattern — subdivided for smoother movement
        const int substeps = 12;
        for (int s = 0; s < numSteps && running; s++) {
            if (!mouseDown(VK_LBUTTON))
                break;

            short totalX = pat.steps[s].first;
            short totalY = pat.steps[s].second;
            int subDelay = pat.interval / substeps;
            // printf("%d %hd %hd\n",s,totalX,totalY);

            for (int i = 0; i < substeps; i++) {
                short dx = totalX / substeps;
                short dy = totalY / substeps;
                if (i == substeps - 1) {
                    dx = totalX - dx * (substeps - 1);
                    dy = totalY - dy * (substeps - 1);
                }
                // std::thread([=]{ pDD_movR(dx, dy); }).detach();
                pDD_movR(dx, dy);
                spinSleep(subDelay); // Sleep is ass custom sleep better
            }
        }

        while (mouseDown(VK_LBUTTON)) Sleep(1);
    }

    printf("exiting\n");
    return 0;
}
