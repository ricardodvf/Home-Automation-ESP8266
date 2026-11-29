# Runs the esptool bundled with the esp8266 core 3.1.2 (adds its pyserial to the path), e.g.
#   python3.exe tools/esptool.py --chip esp8266 --port COM3 --baud 460800 write_flash 0x0 sketch.bin 0x200000 littlefs.bin
import sys
T = "C:/Users/ricar/AppData/Local/Arduino15/packages/esp8266/hardware/esp8266/3.1.2/tools"
sys.path.insert(0, T + "/pyserial")
sys.path.insert(0, T + "/esptool")
import esptool
sys.argv = ["esptool"] + sys.argv[1:]
esptool._main()
