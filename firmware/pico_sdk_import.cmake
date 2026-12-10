# Resolve the official Pico SDK import file from PICO_SDK_PATH.
# The installer and CI set this environment variable before configuring CMake.
include("$ENV{PICO_SDK_PATH}/external/pico_sdk_import.cmake")
