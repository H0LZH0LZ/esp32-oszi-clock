# PlatformIO: gibt der Firmware die automatisch gezählte Version mit (siehe version.py).
# Wird vom Hauptordner (Oszilloskop-Uhr) und von ESP32S3_TDisplayClock/ (Display-Uhr) benutzt.
import os
import sys

Import("env", "projenv")
project = env.subst("$PROJECT_DIR")
s3 = os.path.basename(project) == "ESP32S3_TDisplayClock"
sys.path.insert(0, os.path.join(project, *([".."] if s3 else []), "tools"))
from version import version  # noqa: E402

number = version("s3" if s3 else "scope")
print("Version", number)
projenv.Append(CPPDEFINES=[("BUILD_VERSION", number)])
