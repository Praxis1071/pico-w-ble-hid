#!/usr/bin/env bash
# First-time MicroPython setup for Raspberry Pi Pico W on Linux.
# This flashes official firmware and verifies the BLE API. It does not yet
# install a HID application; that follows after HOGP is validated on hardware.
set -Eeuo pipefail

readonly FIRMWARE_VERSION="1.29.0"
readonly FIRMWARE_URL="https://www.micropython.org/resources/firmware/RPI_PICO_W-20260824-v1.29.0.uf2"
readonly FIRMWARE_FILE="RPI_PICO_W-${FIRMWARE_VERSION}.uf2"
readonly CACHE_ROOT="${XDG_CACHE_HOME:-$HOME/.cache}/pico-w-ble-hid"
readonly VENV_DIR="$CACHE_ROOT/venv"
TMP_DIR=""

info() { printf '\033[1;34m[INFO]\033[0m %s\n' "$*"; }
success() { printf '\033[1;32m[ OK ]\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33m[WARN]\033[0m %s\n' "$*" >&2; }
die() { printf '\033[1;31m[FAIL]\033[0m %s\n' "$*" >&2; exit 1; }
cleanup() { [[ -z "$TMP_DIR" ]] || rm -rf "$TMP_DIR"; }
trap cleanup EXIT

need_command() { command -v "$1" >/dev/null 2>&1 || die "Gerekli komut bulunamadı: $1"; }
find_bootsel_device() {
    lsblk -rpno NAME,LABEL 2>/dev/null | awk '$2 == "RPI-RP2" { print $1; exit }'
}
find_mountpoint() { lsblk -rno MOUNTPOINT "$1" 2>/dev/null | sed -n '1p'; }

printf '\nPico W BLE HID - ilk kurulum\n----------------------------------------\n'
info "Hedef: Raspberry Pi Pico W (RP2040), MicroPython v$FIRMWARE_VERSION"
for cmd in curl python3 lsblk awk sed; do need_command "$cmd"; done

TMP_DIR="$(mktemp -d)"
UF2_PATH="$TMP_DIR/$FIRMWARE_FILE"
info "Resmî MicroPython firmware indiriliyor..."
curl --fail --location --silent --show-error "$FIRMWARE_URL" -o "$UF2_PATH"

info "UF2 dosya yapısı doğrulanıyor..."
python3 - "$UF2_PATH" <<'PY'
import pathlib, struct, sys
data = pathlib.Path(sys.argv[1]).read_bytes()
if not data or len(data) % 512:
    raise SystemExit("Geçersiz UF2 boyutu.")
for i in range(0, len(data), 512):
    block = data[i:i + 512]
    a, b = struct.unpack_from("<II", block, 0)
    c, = struct.unpack_from("<I", block, 508)
    if (a, b, c) != (0x0A324655, 0x9E5D5157, 0x0AB16F30):
        raise SystemExit(f"UF2 doğrulaması başarısız (blok {i // 512}).")
print(f"UF2 doğrulandı: {len(data):,} bayt.")
PY
success "Firmware indirildi ve UF2 yapısı doğrulandı."

printf '\n'
warn "Pico W'nin USB bağlantısını çıkar."
warn "BOOTSEL düğmesini basılı tutarken USB'ye bağla; RPI-RP2 görünce düğmeyi bırak."
read -r -p "Kart BOOTSEL modunda ve bilgisayara bağlı mı? [e/H] " answer
[[ "$answer" =~ ^([eE]|[eE][vV][eE][tT])$ ]] || die "İşlem iptal edildi."

info "RPI-RP2 aygıtı bekleniyor..."
BOOTSEL_DEVICE=""
for _ in $(seq 1 60); do
    BOOTSEL_DEVICE="$(find_bootsel_device || true)"
    [[ -n "$BOOTSEL_DEVICE" ]] && break
    sleep 1
done
[[ -n "$BOOTSEL_DEVICE" ]] || die "RPI-RP2 bulunamadı. BOOTSEL modunu ve USB veri kablosunu kontrol et."

BOOTSEL_MOUNT="$(find_mountpoint "$BOOTSEL_DEVICE")"
if [[ -z "$BOOTSEL_MOUNT" ]] && command -v udisksctl >/dev/null 2>&1; then
    info "BOOTSEL sürücüsü bağlanıyor..."
    udisksctl mount -b "$BOOTSEL_DEVICE" >/dev/null
    BOOTSEL_MOUNT="$(find_mountpoint "$BOOTSEL_DEVICE")"
fi
[[ -n "$BOOTSEL_MOUNT" && -d "$BOOTSEL_MOUNT" ]] ||
    die "RPI-RP2 bulundu ancak bağlanamadı. Dosya yöneticisinden bağla ve yeniden dene."
[[ -w "$BOOTSEL_MOUNT" ]] || die "BOOTSEL sürücüsüne yazma izni yok: $BOOTSEL_MOUNT"

info "MicroPython UF2 karta kopyalanıyor..."
cp "$UF2_PATH" "$BOOTSEL_MOUNT/$FIRMWARE_FILE"
sync
success "Firmware kopyalandı; Pico W otomatik yeniden başlayacak."

info "MicroPython USB seri bağlantısı bekleniyor..."
SERIAL_FOUND=0
for _ in $(seq 1 45); do
    if compgen -G '/dev/ttyACM*' >/dev/null; then SERIAL_FOUND=1; break; fi
    sleep 1
done
[[ "$SERIAL_FOUND" -eq 1 ]] || die "Pico W yeniden başladı ancak /dev/ttyACM* bulunamadı."

if [[ ! -x "$VENV_DIR/bin/mpremote" ]]; then
    info "mpremote izole Python ortamına kuruluyor..."
    mkdir -p "$CACHE_ROOT"
    python3 -m venv "$VENV_DIR"
    "$VENV_DIR/bin/python" -m pip install --disable-pip-version-check --upgrade mpremote
fi
MPREMOTE="$VENV_DIR/bin/mpremote"

info "MicroPython BLE API'si kontrol ediliyor..."
"$MPREMOTE" connect auto exec "import bluetooth; ble = bluetooth.BLE(); ble.active(True); print('BLE API OK:', ble.active())"
success "BLE API erişilebilir ve etkinleştirilebildi."
"$MPREMOTE" connect auto reset >/dev/null 2>&1 || true

printf '\n'
success "İlk firmware kurulumu ve BLE API kontrolü tamamlandı."
warn "HID/HOGP klavye uygulaması henüz karta yüklenmedi; bu sonraki geliştirme aşamasıdır."
