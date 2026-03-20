import win32api, cv2, time
import numpy as np
import onnxruntime as ort
import bettercam
from dd import dd

confidence_threshold = 0.1
fovsize = 320
ydiff = -70
sens = 0.2

boxsize = 640
hbox = boxsize / 2
screen_w = win32api.GetSystemMetrics(0)
screen_h = win32api.GetSystemMetrics(1)
left = int(screen_w / 2 - hbox)
top = int(screen_h / 2 - hbox)
region = (left, top, left + boxsize, top + boxsize)

fov_min_x = (boxsize - fovsize) / 2.0
fov_max_x = (boxsize + fovsize) / 2.0
fov_min_y = (boxsize - fovsize) / 2.0
fov_max_y = (boxsize + fovsize) / 2.0
boxcenter = np.array([boxsize / 2, boxsize / 2])

so = ort.SessionOptions()
so.intra_op_num_threads = 5
so.graph_optimization_level = ort.GraphOptimizationLevel.ORT_ENABLE_ALL
so.execution_mode = ort.ExecutionMode.ORT_PARALLEL

available = ort.get_available_providers()
providers = ["CUDAExecutionProvider"]
# if "TensorrtExecutionProvider" in available:
#     providers.insert(0, ("TensorrtExecutionProvider", {
#         "trt_fp16_enable": True,
#         "trt_engine_cache_enable": True,
#         "trt_engine_cache_path": "./trt_cache",
#     }))
model = ort.InferenceSession("./cfg/TheFinals_Healthbar.onnx", sess_options=so, providers=providers)
print(f"[*] Using: {model.get_providers()}")

camera = bettercam.create(output_color="BGR")
dd = dd()

recording = False
writer = None
VK_HOME = 0x24

show_preview = True
VK_F1 = 0x70

def main(frame):
    im = frame.transpose(2, 0, 1).astype(np.float32) / 255.0
    im = im[np.newaxis]

    outputs = model.run(None, {"images": im})[0]

    conf = outputs[0, 4, :]
    mask = conf >= confidence_threshold

    if not np.any(mask):
        if show_preview:
            preview = frame.copy()
            cv2.rectangle(preview, (int(fov_min_x), int(fov_min_y)), (int(fov_max_x), int(fov_max_y)), (255, 255, 0), 1)
            cv2.imshow("Preview", preview)
            cv2.waitKey(1)
        return

    x_center = outputs[0, 0, mask]
    y_center = outputs[0, 1, mask]
    w = outputs[0, 2, mask]
    h = outputs[0, 3, mask]

    x_min = x_center - w / 2
    y_min = y_center - h / 2
    x_max = x_center + w / 2
    y_max = y_center + h / 2

    fov_mask = (
        (x_min >= fov_min_x) & (x_min <= fov_max_x) &
        (y_min >= fov_min_y) & (y_min <= fov_max_y) &
        (x_max >= fov_min_x) & (x_max <= fov_max_x) &
        (y_max >= fov_min_y) & (y_max <= fov_max_y)
    )

    if show_preview:
        preview = frame.copy()
        # draw FOV rectangle
        # cv2.rectangle(preview, (int(fov_min_x), int(fov_min_y)), (int(fov_max_x), int(fov_max_y)), (255, 255, 0), 1)
        # draw all detections in green
        for i in range(len(x_min)):
            cv2.rectangle(preview, (int(x_min[i]), int(y_min[i])), (int(x_max[i]), int(y_max[i])), (0, 255, 0), 2)
            cv2.putText(preview, f"{conf[mask][i]:.2f}", (int(x_min[i]), int(y_min[i]) - 5),cv2.FONT_HERSHEY_SIMPLEX, 0.5, (0, 255, 0), 1)

    if not np.any(fov_mask):
        if show_preview:
            cv2.imshow("Preview", preview)
            cv2.waitKey(1)
        return

    cx = (x_min[fov_mask] + x_max[fov_mask]) / 2.0
    cy = (y_min[fov_mask] + y_max[fov_mask]) / 2.0
    pos = np.stack([cx, cy], axis=1)

    closest = np.argmin(np.linalg.norm(pos - boxcenter, axis=1))
    x, y = pos[closest]

    if show_preview:
        # highlight closest target in red
        fov_indices = np.where(fov_mask)[0]
        ci = fov_indices[closest]
        cv2.rectangle(preview, (int(x_min[ci]), int(y_min[ci])), (int(x_max[ci]), int(y_max[ci])), (0, 0, 255), 2)
        # crosshair on target
        cv2.drawMarker(preview, (int(x), int(y)), (0, 0, 255), cv2.MARKER_CROSS, 15, 2)
        cv2.imshow("Preview", preview)
        cv2.waitKey(1)

    dd.mouse_moveR(int((x - hbox) * sens), int(((y - ydiff) - hbox) * sens))


if __name__ == "__main__":
    if dd.loaded():
        print("[*] Ready To Go")
    else:
        print("[*] Mouse Fail")
        exit()

    f1_prev = False
    print("[*] F1 = Toggle Preview | Preview:", "ON" if show_preview else "OFF")

    while True:
        f1_down = win32api.GetKeyState(VK_F1) < 0
        if f1_down and not f1_prev:
            show_preview = not show_preview
            if show_preview:
                print("[*] Preview ON")
            else:
                cv2.destroyAllWindows()
                print("[*] Preview OFF")
        f1_prev = f1_down

        if win32api.GetKeyState(0x02) < 0:
            frame = camera.grab(region=region)
            if frame is not None:
                main(frame)
        else:
            time.sleep(0.01)
