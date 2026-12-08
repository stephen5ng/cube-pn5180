# Builds only the parts of GFX Library for Arduino the AMOLED brick uses: the
# core drawing classes, the ESP32 QSPI bus and the CO5300 display driver.
#
# PlatformIO compiles every source in a library, and several of this library's
# other buses (the RGB panel among them) need Arduino-ESP32 core 3, which the
# pinned espressif32 platform does not provide. None of them is linked into the
# brick, so they are skipped rather than the whole platform moved to core 3.
Import("env")

import os

LIBRARY_DIR = os.sep + "GFX Library for Arduino" + os.sep
KEEP = {
    "Arduino_DataBus.cpp",
    "Arduino_G.cpp",
    "Arduino_GFX.cpp",
    "Arduino_OLED.cpp",
    "Arduino_TFT.cpp",
    os.path.join("databus", "Arduino_ESP32QSPI.cpp"),
    os.path.join("display", "Arduino_CO5300.cpp"),
}


def only_qspi_co5300(node):
    path = node.srcnode().get_abspath()
    if LIBRARY_DIR not in path:
        return node
    relative = path.split(LIBRARY_DIR, 1)[1]
    if relative.startswith("src" + os.sep):
        relative = relative[len("src" + os.sep):]
    return node if relative in KEEP else None


env.AddBuildMiddleware(only_qspi_co5300)
