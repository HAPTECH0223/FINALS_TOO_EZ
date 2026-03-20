import pyautogui
import ctypes
import os
import shutil
from dd import dd
from colorbot import Colorbot
from settings import Settings
import configparser

# ANSI codes for colors
GREEN_NEON = "\033[92m"  # Bright Green
PURPLE = "\033[95m"      # Purple
RESET = "\033[0m"        # Reset color

class Main:
    def __init__(self):
        self.config = configparser.ConfigParser()
        self.config.read('settings.ini')
        self.settings = Settings()
        self.monitor = pyautogui.size()
        self.CENTER_X, self.CENTER_Y = self.monitor.width // 2, self.monitor.height // 2
        self.XFOV = 2 * self.settings.get_int('AIMBOT', 'xFov')
        self.YFOV = 2 * self.settings.get_int('AIMBOT', 'yFov')
        self.Colorbot = Colorbot(self.CENTER_X - self.XFOV // 2, self.CENTER_Y - self.YFOV // 2, self.XFOV, self.YFOV)

    def better_cmd(self, width, height):
        hwnd = ctypes.windll.kernel32.GetConsoleWindow()
        if hwnd:
            style = ctypes.windll.user32.GetWindowLongW(hwnd, -16)
            style &= -262145
            style &= -65537
            ctypes.windll.user32.SetWindowLongW(hwnd, -16, style)
        STD_OUTPUT_HANDLE_ID = ctypes.c_ulong(4294967285)
        windll = ctypes.windll.kernel32
        handle = windll.GetStdHandle(STD_OUTPUT_HANDLE_ID)
        rect = ctypes.wintypes.SMALL_RECT(0, 0, width - 1, height - 1)
        windll.SetConsoleScreenBufferSize(handle, ctypes.wintypes._COORD(width, height))
        windll.SetConsoleWindowInfo(handle, ctypes.c_int(True), ctypes.pointer(rect))

    def get_console_width(self):
        """Get the console width."""
        size = shutil.get_terminal_size((80, 20))  # (default width, height)
        return size.columns

    def center_text(self, text):
        """Center text in the console."""
        console_width = self.get_console_width()
        for line in text.splitlines():
            print(line.center(console_width))

    def configure_sensitivity(self):
        """Display sensitivity settings and allow the user to change them."""
        x_speed = self.config.getfloat('AIMBOT', 'xSpeed')
        y_speed = self.config.getfloat('AIMBOT', 'ySpeed')

        # ANSI color codes for each color name
        PURPLE_TEXT = "\033[95mPurple\033[0m"
        ORANGE_TEXT = "\033[93mOrange\033[0m"  # Yellow used for orange effect
        BLUE_TEXT = "\033[94mBlue\033[0m"
        PINK_TEXT = "\033[38;2;255;192;203mPink\033[0m"      # Using purple for pink effect

        # Display the target colors message with each color in its respective color code
        print(f"Target colors in-game: {PURPLE_TEXT}, {ORANGE_TEXT}, {BLUE_TEXT}, and {PINK_TEXT}.")
        print()
        print(f'Current sensitivity: {x_speed} (X)')
        change = input(f'{GREEN_NEON}Do you want to change the sensitivity? (Y/N): {RESET}').strip().lower()

        if change == 'y':
            # Prompt for new sensitivity values in a single line
            new_sensitivity = input(f'New sensitivity (Current: {x_speed} (X), {y_speed} (Y)): ').strip()

            if new_sensitivity:
                # Separate new values entered by the user
                try:
                    new_x_speed, new_y_speed = map(float, new_sensitivity.split(','))
                    self.config.set('AIMBOT', 'xSpeed', str(new_x_speed))
                    self.config.set('AIMBOT', 'ySpeed', str(new_y_speed))
                    
                    # Save changes to the settings.ini file
                    with open('settings.ini', 'w') as configfile:
                        self.config.write(configfile)

                    print(f'Updated sensitivity: {new_x_speed} (X)')
                except ValueError:
                    print("Error: Please enter values in the correct format (example: 2.0, 1.5).")
        else:
            print("Cheat running...")  # Message when sensitivity is not changed

    def configure_toggle_key(self):
            print("Cheat running...")  # Message when toggle key is not changed

    def info(self):
        os.system('cls')  # Clear the console
        ascii_art = """
        
░█████╗░░█████╗░██╗░░░░░░█████╗░██████╗░░░░░░░██████╗░░█████╗░████████╗
██╔══██╗██╔══██╗██║░░░░░██╔══██╗██╔══██╗░░░░░░██╔══██╗██╔══██╗╚══██╔══╝
██║░░╚═╝██║░░██║██║░░░░░██║░░██║██████╔╝█████╗██████╦╝██║░░██║░░░██║░░░
██║░░██╗██║░░██║██║░░░░░██║░░██║██╔══██╗╚════╝██╔══██╗██║░░██║░░░██║░░░
╚█████╔╝╚█████╔╝███████╗╚█████╔╝██║░░██║░░░░░░██████╦╝╚█████╔╝░░░██║░░░
░╚════╝░░╚════╝░╚══════╝░╚════╝░╚═╝░░╚═╝░░░░░░╚═════╝░░╚════╝░░░░╚═╝░░░
        """
        self.center_text(ascii_art)  # Center the ASCII art
        self.configure_sensitivity()  # Configure sensitivity

    def run(self):
        self.better_cmd(120, 30)
        self.configure_toggle_key()  # Configure toggle key before running the program
        self.info()
        self.Colorbot.listen()

if __name__ == '__main__':
    Main().run()
