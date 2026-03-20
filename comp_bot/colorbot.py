import cv2
import numpy as np
import win32api
import winsound
from capture import Capture
from mouse import MouseController
from settings import Settings

class Colorbot:
    settings = Settings()

    def __init__(self, x, y, xfov, yfov):
        self.settings = Settings()
        self.mouse = MouseController()
        self.grabber = Capture(x, y, xfov, yfov)
        self.LOWER_COLORS, self.UPPER_COLORS = self.get_colors()  # Now a list of colors
        self.aimbot_active_f1 = False  # Initial state with F1 deactivated
        self.F1_KEY = 0x70  # Key code for F1
        self.configure()

    def configure(self):
        self.xspeed = lambda: self.settings.get_float('AIMBOT', 'xSpeed')
        self.yspeed = lambda: self.settings.get_float('AIMBOT', 'ySpeed')
        self.AIMBOT_KEY = int(self.settings.get('AIMBOT', 'toggleKey'), 16)
        self.TARGET_OFFSET = float(self.settings.get('AIMBOT', 'targetOffset'))

    def get_colors(self):
        """Function that returns lower and upper bounds for each target color."""
        # Define HSV ranges for purple, orange, blue, and pink
        lower_colors = [
            np.array([165, 140, 150]),  # Purple
            np.array([14, 140, 220]),    # Orange
            np.array([157, 140, 200]),   # Pink
            np.array([174, 140, 150])    # red
        ]
        upper_colors = [
            np.array([172, 200, 220]),  # Purple
            np.array([21, 170, 255]),   # Orange
            np.array([163, 180, 240]),   # Pink
            np.array([179, 175, 255])  # Red
        ]
        return lower_colors, upper_colors

    def toggle_aimbot_f1(self):
        """Toggle aimbot with F1 key."""
        self.aimbot_active_f1 = not self.aimbot_active_f1

        if self.aimbot_active_f1:
            winsound.Beep(1000, 300)  # Tone when activated (frequency: 1000Hz, duration: 300ms)
            print("Aimbot activated with F1")
        else:
            winsound.Beep(500, 300)   # Tone when deactivated (frequency: 500Hz, duration: 300ms)
            print("Aimbot deactivated with F1")

    def listen(self):
        while True:
            if win32api.GetAsyncKeyState(self.F1_KEY) < 0:
                self.toggle_aimbot_f1()
                while win32api.GetAsyncKeyState(self.F1_KEY) < 0:
                    pass

            if win32api.GetAsyncKeyState(self.AIMBOT_KEY) < 0:
                self.process()

            if self.aimbot_active_f1:
                self.process()

    def process(self):
        hsv = cv2.cvtColor(self.grabber.get_screen(), cv2.COLOR_BGR2HSV)
        
        # Create masks for each color and combine them
        combined_mask = np.zeros(hsv.shape[:2], dtype="uint8")
        for lower, upper in zip(self.LOWER_COLORS, self.UPPER_COLORS):
            mask = cv2.inRange(hsv, lower, upper)
            combined_mask = cv2.bitwise_or(combined_mask, mask)
        
        # Process the combined mask
        kernel = np.ones((3, 3), np.uint8)
        dilated = cv2.dilate(combined_mask, kernel, iterations=5)
        thresh = cv2.threshold(dilated, 60, 255, cv2.THRESH_BINARY)[1]
        contours, _ = cv2.findContours(thresh, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_NONE)

        if contours:
            screen_center = (self.grabber.xfov // 2, self.grabber.yfov // 2)
            min_distance = float('inf')
            closest_contour = None

            for contour in contours:
                x, y, w, h = cv2.boundingRect(contour)
                center = (x + w // 2, y + h // 2)
                distance = ((center[0] - screen_center[0]) ** 2 + (center[1] - screen_center[1]) ** 2) ** 0.5

                if distance < min_distance:
                    min_distance = distance
                    closest_contour = contour

            x, y, w, h = cv2.boundingRect(closest_contour)
            center = (x + w // 2, y + h // 2)
            cX = center[0]
            cY = y + int(h * self.TARGET_OFFSET)
            x_diff = cX - self.grabber.xfov // 2
            y_diff = cY - self.grabber.yfov // 2
            self.mouse.move(self.xspeed() * x_diff, self.yspeed() * y_diff)
