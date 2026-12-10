#!/usr/bin/env bash
# Build and flash native BLE HID firmware for Raspberry Pi Pico W.
# Run on Linux while the Pico W is in BOOTSEL mode.
set -Eeuo pipefail
readonly SDK_VERSION="2.3.1"
readonly SDK_URL="https://github.com/raspberrypi/pico-sdk.git"
readonly CACHE_ROOT="${XDG_CACHE_HOME:-$HOME/.cache}/pico-w-ble-hid"
readonly SDK_DIR="$CACHE_ROOT/pico-sdk"
readonly BUILD_DIR="$CACHE_ROOT/build"
readonly PROJECT_ROOT="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
readonly UF2_FILE="$BUILD_DIR/pico_w_ble_hid.uf2"

info() { printf '\033[1;34m[INFO]\033[0m %s\n' "$*"; }
success() { printf '\033[1;32m[ OK ]\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33m[WARN]\033[0m %s\n' "$*" >&2; }
die() { printf '\033[1;31m[FAIL]\033[0m %s\n' "$*" >&2; exit 1; }

find_bootsel_device() {
    lsblk -rpno NAME,LABEL 2>/dev/null | awk '$2 == "RPI-RP2" { print $1; exit }'
}
find_mountpoint() { lsblk -rno MOUNTPOINT "$1" 2>/dev/null | sed -n '1p'; }

printf '\nPico W BLE HID - build + BOOTSEL installer\n'
printf '%s\n' '================================================'
info "Native Pico SDK + BTstack firmware for Pico W."
required_tools=(bash git cmake python3 make lsblk awk sed nproc arm-none-eabi-gcc arm-none-eabi-g++ arm-none-eabi-objcopy)
missing_tools=()
for cmd in "${required_tools[@]}"; do
    command -v "$cmd" >/dev/null 2>&1 || missing_tools+=("$cmd")
done

if (("${#missing_tools[@]}" > 0)); then
    warn "Missing build tools: ${missing_tools[*]}"
    if command -v pacman >/dev/null 2>&1; then
        read -r -p "Install CachyOS/Arch build dependencies with pacman (sudo required)? [e/H] " answer
        [[ "$answer" =~ ^([eE]|[eE][vV][eE][tT])$ ]] || die "Install base-devel coreutils cmake git python util-linux gawk sed arm-none-eabi-gcc arm-none-eabi-newlib arm-none-eabi-binutils, then rerun."
        sudo pacman -S --needed base-devel coreutils cmake git python util-linux gawk sed arm-none-eabi-gcc arm-none-eabi-newlib arm-none-eabi-binutils
    else
        die "Install CMake, Git, Python 3, Make, util-linux, gawk, sed and the ARM bare-metal GCC/newlib toolchain."
    fi
fi

for cmd in "${required_tools[@]}"; do
    command -v "$cmd" >/dev/null 2>&1 || die "Required command still missing after dependency installation: $cmd"
done


# picousb.py uses pyserial to communicate over USB CDC.
if ! python3 -c 'import serial' >/dev/null 2>&1; then
    warn "Python package pyserial is missing."
    if command -v pacman >/dev/null 2>&1; then
        sudo pacman -S --needed python-pyserial
    elif command -v apt-get >/dev/null 2>&1; then
        sudo apt-get update
        sudo apt-get install -y python3-serial
    else
        die "Install pyserial with your distribution package manager, then rerun."
    fi
fi
python3 -c 'import serial' >/dev/null 2>&1 || die "pyserial is still unavailable to python3."

newlib_archive="$(arm-none-eabi-gcc -print-file-name=libc.a)"
if [[ ! -f "$newlib_archive" ]]; then
    warn "ARM newlib C library is missing."
    if command -v pacman >/dev/null 2>&1; then
        read -r -p "Install arm-none-eabi-newlib now? [e/H] " answer
        [[ "$answer" =~ ^([eE]|[eE][vV][eE][tT])$ ]] || die "Install arm-none-eabi-newlib, then rerun."
        sudo pacman -S --needed arm-none-eabi-newlib
    else
        die "Install arm-none-eabi-newlib, then rerun."
    fi
fi

if [[ -d "$SDK_DIR/.git" ]]; then
    cached_sdk_tag="$(git -C "$SDK_DIR" describe --tags --exact-match 2>/dev/null || true)"
    if [[ "$cached_sdk_tag" != "$SDK_VERSION" ]]; then
        warn "Cached Pico SDK is not v$SDK_VERSION; replacing it."
        rm -rf "$SDK_DIR" "$BUILD_DIR"
    fi
fi

warn "Put the Pico W into BOOTSEL mode: unplug USB, hold BOOTSEL, reconnect USB, then release."
read -r -p "Is the Pico W connected in BOOTSEL mode? [e/H] " answer
[[ "$answer" =~ ^([eE]|[eE][vV][eE][tT])$ ]] || die "Cancelled by user."

info "Waiting for RPI-RP2..."
BOOTSEL_DEVICE=""
for _ in $(seq 1 60); do
    BOOTSEL_DEVICE="$(find_bootsel_device || true)"
    [[ -n "$BOOTSEL_DEVICE" ]] && break
    sleep 1
done
[[ -n "$BOOTSEL_DEVICE" ]] || die "RPI-RP2 not found. Check BOOTSEL mode and USB data cable."

BOOTSEL_MOUNT="$(find_mountpoint "$BOOTSEL_DEVICE")"
if [[ -z "$BOOTSEL_MOUNT" ]] && command -v udisksctl >/dev/null 2>&1; then
    udisksctl mount -b "$BOOTSEL_DEVICE" >/dev/null
    BOOTSEL_MOUNT="$(find_mountpoint "$BOOTSEL_DEVICE")"
fi
if [[ -z "$BOOTSEL_MOUNT" ]]; then
    warn "RPI-RP2 detected but not mounted. Mount it in your file manager, then press Enter."
    read -r
    BOOTSEL_MOUNT="$(find_mountpoint "$BOOTSEL_DEVICE")"
fi
[[ -n "$BOOTSEL_MOUNT" && -d "$BOOTSEL_MOUNT" ]] || die "Could not mount RPI-RP2."
[[ -w "$BOOTSEL_MOUNT" ]] || die "No write permission for $BOOTSEL_MOUNT"

mkdir -p "$CACHE_ROOT"
if [[ ! -d "$SDK_DIR/.git" ]]; then
    rm -rf "$SDK_DIR"
    info "Downloading Pico SDK v$SDK_VERSION and submodules..."
    git clone --depth 1 --branch "$SDK_VERSION" --recurse-submodules --shallow-submodules "$SDK_URL" "$SDK_DIR"
else
    info "Using cached Pico SDK; checking submodules..."
    git -C "$SDK_DIR" submodule update --init --recursive
fi

export PICO_SDK_PATH="$SDK_DIR"
info "Configuring firmware..."
cmake -S "$PROJECT_ROOT/firmware" -B "$BUILD_DIR" \
    -DPICO_SDK_PATH="$SDK_DIR" -DPICO_BOARD=pico_w -DCMAKE_BUILD_TYPE=Release

info "Building BLE HID firmware..."
cmake --build "$BUILD_DIR" --parallel "$(nproc)"
[[ -s "$UF2_FILE" ]] || die "UF2 not created: $UF2_FILE"
success "Firmware build completed."

info "Copying UF2 to Pico W..."
cp "$UF2_FILE" "$BOOTSEL_MOUNT/pico_w_ble_hid.uf2"
if ! sync; then
    warn "The BOOTSEL drive may have disconnected during its automatic reboot; verify that the Pico W restarted."
fi

success "Firmware copied. Pico W will reboot automatically."
info "Pair 'PicoW BLE Keyboard' once in the host Bluetooth settings."
info "After pairing, use the USB terminal tool to send explicit commands."
warn "Use only on your own or explicitly authorized test computer."
