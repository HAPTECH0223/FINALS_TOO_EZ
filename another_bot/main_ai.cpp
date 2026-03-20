#include <stdio.h>
#include <signal.h>
#include <atomic>
#include <vector>
#include <string>
#include <fstream>
#include <sstream>
#include <cmath>
#include <thread>
#include <mutex>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <d3d11.h>
#include <dxgi1_2.h>
#include <onnxruntime_cxx_api.h>

#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "onnxruntime.lib")

static std::atomic<bool> running(true);

static void sighandler(int) {
    running = false;
}

// ── DD.dll function pointers ────────────────────────────────────────────────

typedef int (__stdcall *DD_btn_t)(int btn);
typedef int (__stdcall *DD_movR_t)(int dx, int dy);

static DD_btn_t  pDD_btn  = nullptr;
static DD_movR_t pDD_movR = nullptr;

static bool loadDD() {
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
    if (pDD_btn(0) != 1) {
        printf("DD driver not active (DD_btn(0) != 1)\n");
        return false;
    }
    return true;
}

// ── JSON / file helpers ─────────────────────────────────────────────────────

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

// ── Recoil pattern ──────────────────────────────────────────────────────────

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

// ── Timing / input helpers ──────────────────────────────────────────────────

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

// ── Thread-safe DD_movR wrapper ─────────────────────────────────────────────

static std::mutex ddMutex;

static void safeMovR(int dx, int dy) {
    std::lock_guard<std::mutex> lock(ddMutex);
    pDD_movR(dx, dy);
}

// ── Aim assist config ───────────────────────────────────────────────────────

static double      aim_sens    = 0.2;
static int         aim_fov     = 320;
static int         aim_ydiff   = 13;
static double      aim_conf    = 0.5;
static int         aim_boxsize = 640;
static std::string aim_model   = "./cfg/10kTheFinals.onnx";

// ── DXGI Desktop Duplication ────────────────────────────────────────────────

static ID3D11Device*           d3dDevice  = nullptr;
static ID3D11DeviceContext*    d3dCtx     = nullptr;
static IDXGIOutputDuplication* deskDupl   = nullptr;
static ID3D11Texture2D*        stagingTex = nullptr;
static int captureLeft = 0, captureTop = 0;

static bool initDXGI() {
    D3D_FEATURE_LEVEL featureLevel;
    HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr,
                                   0, nullptr, 0, D3D11_SDK_VERSION,
                                   &d3dDevice, &featureLevel, &d3dCtx);
    if (FAILED(hr)) {
        printf("D3D11CreateDevice failed (0x%lx)\n", hr);
        return false;
    }

    IDXGIDevice* dxgiDevice = nullptr;
    d3dDevice->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDevice);

    IDXGIAdapter* adapter = nullptr;
    dxgiDevice->GetAdapter(&adapter);
    dxgiDevice->Release();

    IDXGIOutput* output = nullptr;
    hr = adapter->EnumOutputs(0, &output);
    adapter->Release();
    if (FAILED(hr)) {
        printf("EnumOutputs failed (0x%lx)\n", hr);
        return false;
    }

    DXGI_OUTPUT_DESC outDesc;
    output->GetDesc(&outDesc);
    int screenW = outDesc.DesktopCoordinates.right  - outDesc.DesktopCoordinates.left;
    int screenH = outDesc.DesktopCoordinates.bottom - outDesc.DesktopCoordinates.top;
    captureLeft = screenW / 2 - aim_boxsize / 2;
    captureTop  = screenH / 2 - aim_boxsize / 2;

    IDXGIOutput1* output1 = nullptr;
    output->QueryInterface(__uuidof(IDXGIOutput1), (void**)&output1);
    output->Release();

    hr = output1->DuplicateOutput(d3dDevice, &deskDupl);
    output1->Release();
    if (FAILED(hr)) {
        printf("DuplicateOutput failed (0x%lx)\n", hr);
        return false;
    }

    D3D11_TEXTURE2D_DESC desc = {};
    desc.Width            = aim_boxsize;
    desc.Height           = aim_boxsize;
    desc.MipLevels        = 1;
    desc.ArraySize        = 1;
    desc.Format           = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.SampleDesc.Count = 1;
    desc.Usage            = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags   = D3D11_CPU_ACCESS_READ;

    hr = d3dDevice->CreateTexture2D(&desc, nullptr, &stagingTex);
    if (FAILED(hr)) {
        printf("CreateTexture2D staging failed (0x%lx)\n", hr);
        return false;
    }

    printf("DXGI init ok (capture %dx%d at %d,%d)\n",
           aim_boxsize, aim_boxsize, captureLeft, captureTop);
    return true;
}

static bool captureFrame(D3D11_MAPPED_SUBRESOURCE& mapped) {
    IDXGIResource* desktopResource = nullptr;
    DXGI_OUTDUPL_FRAME_INFO frameInfo;

    HRESULT hr = deskDupl->AcquireNextFrame(0, &frameInfo, &desktopResource);
    if (FAILED(hr)) return false;   // DXGI_ERROR_WAIT_TIMEOUT when no new frame

    ID3D11Texture2D* desktopTex = nullptr;
    desktopResource->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&desktopTex);
    desktopResource->Release();

    D3D11_BOX box;
    box.left   = captureLeft;
    box.top    = captureTop;
    box.right  = captureLeft + aim_boxsize;
    box.bottom = captureTop  + aim_boxsize;
    box.front  = 0;
    box.back   = 1;

    d3dCtx->CopySubresourceRegion(stagingTex, 0, 0, 0, 0, desktopTex, 0, &box);
    desktopTex->Release();

    hr = d3dCtx->Map(stagingTex, 0, D3D11_MAP_READ, 0, &mapped);
    if (FAILED(hr)) {
        deskDupl->ReleaseFrame();
        return false;
    }
    return true;
}

static void releaseFrame() {
    d3dCtx->Unmap(stagingTex, 0);
    deskDupl->ReleaseFrame();
}

static void cleanupDXGI() {
    if (stagingTex) { stagingTex->Release(); stagingTex = nullptr; }
    if (deskDupl)   { deskDupl->Release();   deskDupl   = nullptr; }
    if (d3dCtx)     { d3dCtx->Release();     d3dCtx     = nullptr; }
    if (d3dDevice)  { d3dDevice->Release();  d3dDevice  = nullptr; }
}

// ── ONNX Runtime ────────────────────────────────────────────────────────────

static Ort::Env*     ortEnv     = nullptr;
static Ort::Session* ortSession = nullptr;
static std::string   ortInputName;
static std::string   ortOutputName;

static bool initONNX() {
    ortEnv = new Ort::Env(ORT_LOGGING_LEVEL_WARNING, "nore");

    Ort::SessionOptions opts;
    opts.SetIntraOpNumThreads(5);
    opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);
    opts.SetExecutionMode(ExecutionMode::ORT_PARALLEL);

    // Try TensorRT first, then CUDA
    // try {
    //     OrtTensorRTProviderOptions trtOpts = {};
    //     trtOpts.trt_fp16_enable        = 1;
    //     trtOpts.trt_engine_cache_enable = 1;
    //     trtOpts.trt_engine_cache_path   = "./trt_cache";
    //     opts.AppendExecutionProvider_TensorRT(trtOpts);
    //     printf("TensorRT provider added\n");
    // } catch (...) {
    //     printf("TensorRT not available, skipping\n");
    // }

    try {
        OrtCUDAProviderOptions cudaOpts = {};
        opts.AppendExecutionProvider_CUDA(cudaOpts);
        printf("CUDA provider added\n");
    } catch (...) {
        printf("CUDA not available, using CPU\n");
    }

    std::wstring wpath(aim_model.begin(), aim_model.end());
    try {
        ortSession = new Ort::Session(*ortEnv, wpath.c_str(), opts);
    } catch (const Ort::Exception& e) {
        printf("ONNX session failed: %s\n", e.what());
        return false;
    }

    // Query input/output names from model
    Ort::AllocatorWithDefaultOptions alloc;
    ortInputName  = ortSession->GetInputNameAllocated(0, alloc).get();
    ortOutputName = ortSession->GetOutputNameAllocated(0, alloc).get();

    printf("ONNX loaded: %s (in=%s, out=%s)\n",
           aim_model.c_str(), ortInputName.c_str(), ortOutputName.c_str());
    return true;
}

static void cleanupONNX() {
    delete ortSession; ortSession = nullptr;
    delete ortEnv;     ortEnv     = nullptr;
}

// ── Preprocessing (BGRA → CHW float, /255) ──────────────────────────────────

static void preprocessFrame(const BYTE* bgra, int w, int h, int pitch,
                             float* chw) {
    // Desktop Duplication gives BGRA byte order.
    // Python bettercam outputs BGR and transposes directly (no RGB swap),
    // so we preserve BGR channel order: ch0=B, ch1=G, ch2=R.
    int planeSize = w * h;
    float* ch0 = chw;
    float* ch1 = chw + planeSize;
    float* ch2 = chw + planeSize * 2;

    for (int y = 0; y < h; y++) {
        const BYTE* row = bgra + y * pitch;
        int off = y * w;
        for (int x = 0; x < w; x++) {
            int px = x * 4;
            ch0[off + x] = row[px + 0] / 255.0f;   // B
            ch1[off + x] = row[px + 1] / 255.0f;   // G
            ch2[off + x] = row[px + 2] / 255.0f;   // R
        }
    }
}

// ── Post-processing (NMS-free: confidence + FOV filter → closest) ───────────

static void postProcess(const float* output, int numDetections,
                         int* movX, int* movY) {
    *movX = 0;
    *movY = 0;

    double hbox    = aim_boxsize / 2.0;
    double fov_min = (aim_boxsize - aim_fov) / 2.0;
    double fov_max = (aim_boxsize + aim_fov) / 2.0;

    // Output layout [1, 5, N] row-major → rows at offsets 0, N, 2N, 3N, 4N
    const float* xc_row   = output;
    const float* yc_row   = output + numDetections;
    const float* w_row    = output + numDetections * 2;
    const float* h_row    = output + numDetections * 3;
    const float* conf_row = output + numDetections * 4;

    double bestDist = 1e9;
    double bestX = 0, bestY = 0;
    bool   found = false;

    for (int i = 0; i < numDetections; i++) {
        if (conf_row[i] < aim_conf) continue;

        double cx = xc_row[i];
        double cy = yc_row[i];
        double bw = w_row[i];
        double bh = h_row[i];

        double x_min = cx - bw / 2.0;
        double y_min = cy - bh / 2.0;
        double x_max = cx + bw / 2.0;
        double y_max = cy + bh / 2.0;

        // Entire bbox must be inside the FOV region
        if (x_min < fov_min || x_max > fov_max ||
            y_min < fov_min || y_max > fov_max)
            continue;

        double dx = cx - hbox;
        double dy = cy - hbox;
        double dist = dx * dx + dy * dy;
        if (dist < bestDist) {
            bestDist = dist;
            bestX = cx;
            bestY = cy;
            found = true;
        }
    }

    if (found) {
        *movX = (int)((bestX - hbox) * aim_sens);
        *movY = (int)(((bestY - aim_ydiff) - hbox) * aim_sens);
    }
}

// ── Aim assist thread ───────────────────────────────────────────────────────

static void aimAssistLoop() {
    size_t inputSize = 3 * (size_t)aim_boxsize * aim_boxsize;
    float* chwBuf = new float[inputSize];

    const char* inNames[]  = { ortInputName.c_str() };
    const char* outNames[] = { ortOutputName.c_str() };

    Ort::MemoryInfo memInfo =
        Ort::MemoryInfo::CreateCpu(OrtArenaAllocator, OrtMemTypeDefault);

    int64_t inputShape[] = {
        1, 3, (int64_t)aim_boxsize, (int64_t)aim_boxsize
    };

    printf("aim thread started\n");

    while (running) {
        if (!mouseDown(VK_RBUTTON)) {
            Sleep(10);
            continue;
        }

        D3D11_MAPPED_SUBRESOURCE mapped;
        if (!captureFrame(mapped)) {
            Sleep(1);
            continue;
        }

        preprocessFrame((const BYTE*)mapped.pData,
                         aim_boxsize, aim_boxsize, mapped.RowPitch, chwBuf);
        releaseFrame();

        // Run inference
        Ort::Value inputTensor = Ort::Value::CreateTensor<float>(
            memInfo, chwBuf, inputSize, inputShape, 4);

        try {
            auto results = ortSession->Run(
                Ort::RunOptions{nullptr},
                inNames,  &inputTensor, 1,
                outNames, 1);

            auto& outTensor = results[0];
            auto shape = outTensor.GetTensorTypeAndShapeInfo().GetShape();
            // shape = [1, 5, N]
            int numDetections = (int)shape[2];
            const float* outData = outTensor.GetTensorData<float>();

            int movX, movY;
            postProcess(outData, numDetections, &movX, &movY);
            if (movX != 0 || movY != 0) {
                safeMovR(movX, movY);
            }
        } catch (const Ort::Exception& e) {
            printf("inference error: %s\n", e.what());
        }
    }

    delete[] chwBuf;
    printf("aim thread stopped\n");
}

// ── main ────────────────────────────────────────────────────────────────────

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printf("usage: %s <weapon.txt>\n", argv[0]);
        return 1;
    }

    // Load DD.dll
    if (!loadDD()) return 1;
    printf("DD.dll loaded\n");

    // Load config.json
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

    // Aim config (defaults defined above, override if present)
    if (cfg.find("\"aim_sens\"")    != std::string::npos)
        aim_sens = jsonDouble(cfg, "aim_sens");
    if (cfg.find("\"aim_fov\"")     != std::string::npos)
        aim_fov = (int)jsonDouble(cfg, "aim_fov");
    if (cfg.find("\"aim_ydiff\"")   != std::string::npos)
        aim_ydiff = (int)jsonDouble(cfg, "aim_ydiff");
    if (cfg.find("\"aim_conf\"")    != std::string::npos)
        aim_conf = jsonDouble(cfg, "aim_conf");
    if (cfg.find("\"aim_boxsize\"") != std::string::npos)
        aim_boxsize = (int)jsonDouble(cfg, "aim_boxsize");
    {
        std::string m = jsonString(cfg, "aim_model");
        if (!m.empty()) aim_model = m;
    }

    printf("aim config: sens=%.2f fov=%d ydiff=%d conf=%.2f box=%d model=%s\n",
           aim_sens, aim_fov, aim_ydiff, aim_conf, aim_boxsize, aim_model.c_str());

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

    // Init DXGI + ONNX
    if (!initDXGI()) return 1;
    if (!initONNX()) return 1;

    QueryPerformanceFrequency(&qpcFreq);

    signal(SIGINT, sighandler);
    signal(SIGTERM, sighandler);

    // Launch aim assist thread
    std::thread aimThread(aimAssistLoop);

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

            for (int i = 0; i < substeps; i++) {
                short dx = totalX / substeps;
                short dy = totalY / substeps;
                if (i == substeps - 1) {
                    dx = totalX - dx * (substeps - 1);
                    dy = totalY - dy * (substeps - 1);
                }
                safeMovR(dx, dy);
                spinSleep(subDelay);
            }
        }

        while (mouseDown(VK_LBUTTON)) Sleep(1);
    }

    // Clean shutdown
    aimThread.join();
    cleanupONNX();
    cleanupDXGI();

    printf("exiting\n");
    return 0;
}
