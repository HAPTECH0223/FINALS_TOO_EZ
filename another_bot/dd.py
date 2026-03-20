# https://github.com/ddxoft/master
# https://github.com/chaidy/Class_DD
from ctypes import windll

__local__="\\".join(__file__.split("\\")[:-1])

class dd:
    def __init__(self) -> None:
        self.dd = windll.LoadLibrary(rf"{__local__}\DD.dll")

    def loaded(self)->bool:
        return self.dd.DD_btn(0) == 1

    def solve_vk(self,key:int)->int: # https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes
        return self.dd.DD_todc(key)

    def press(self,key:int)->int: # it should works but DD_key take 1 args
        self.dd.DD_key(key, 1)
        return self.dd.DD_key(key, 2)
    def press_vk(self,key:int)->int:
        return self.press(self.solve_vk(key))
    def press_str(self,key:str)->int:
        """ A-Z 0-9 """
        return self.dd.DD_str(key)

    def mouse(self,key:int)->int:
        """
          1 = LButton Down

          2 = LButton Up

          4 = RButton Down

          8 = RButton Up

         16 = MButton Down  

         32 = MButton Up

         64 = Button 4 Down  

        128 = Button 4 Up

        256 = Button 5 Down  

        512 = Button 5 Up
        """
        return self.dd.DD_btn(key)
    # def mouse_move(self,x:int,y:int)->int:
    #     return self.dd.DD_movR(x,y)
    def mouse_moveR(self,x:int,y:int)->int:
        return self.dd.DD_movR(x,y)
    def mouse_wheel(self,key)->int:
        """ 1 = up / 2 = down"""
        return self.dd.DD_whl(key)
