#include <iostream>
#include <stdio.h>
#include <signal.h>
#include <atomic>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <cmath>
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

        // Find comma separator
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

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("usage: %s <weapon.txt>\n", argv[0]);
        return 1;
    }

    // Load config.json
    std::string cfg = readFile("config.json");
    if (cfg.empty()) {
        printf("failed to read config.json\n");
        return 1;
    }
    std::string ip   = jsonString(cfg, "ip");
    std::string port = jsonString(cfg, "port");
    std::string mac  = jsonString(cfg, "mac");
    double sensitivity = jsonDouble(cfg, "sensitivity");
    if (ip.empty() || port.empty() || mac.empty() || sensitivity == 0.0) {
        printf("config.json missing fields\n");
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

    signal(SIGINT, sighandler);
    signal(SIGTERM, sighandler);

    int ret = kmNet_init((char*)ip.c_str(), (char*)port.c_str(), (char*)mac.c_str());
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

        // Execute recoil pattern — subdivided for smoother movement
        const int substeps = 12;
        for (int s = 0; s < numSteps && running; s++) {
            if (kmNet_monitor_mouse_left() != 1)
                break;

            short totalX = pat.steps[s].first;
            short totalY = pat.steps[s].second;
            int subDelay = pat.interval / substeps;

            for (int i = 0; i < substeps; i++) {
                short dx = totalX / substeps;
                short dy = totalY / substeps;
                if (i == substeps - 1) {
                    dx = totalX - dx * (substeps - 1);
                    dy = totalY - dy * (substeps - 1);
                }
                kmNet_mouse_move(dx, dy);
                Sleep(subDelay);
            }
        }

        while (kmNet_monitor_mouse_left() == 1) Sleep(1);
    }

    printf("exiting\n");
    return 0;
}
