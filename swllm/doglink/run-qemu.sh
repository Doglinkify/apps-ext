#!/usr/bin/env bash
set -eu

if [ "$#" -lt 1 ]; then
    printf 'Usage: bash %s DoglinkOS-2nd.img [QEMU arguments...]\n' "$0" >&2
    exit 2
fi

image=$1
shift
qemu_args=()
firmware_dir=/usr/share/OVMF
if [[ -n ${QEMU_ROOT:-} ]]; then
    qemu="$QEMU_ROOT/usr/bin/qemu-system-x86_64"
    firmware_dir="$QEMU_ROOT/usr/share/OVMF"
    qemu_args=(-L "$QEMU_ROOT/usr/share/qemu" -L "$QEMU_ROOT/usr/share/seabios")
    export LD_LIBRARY_PATH="$QEMU_ROOT/usr/lib/x86_64-linux-gnu${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
else
    qemu=$(command -v qemu-system-x86_64) || {
        printf 'Install QEMU or set QEMU_ROOT to an extracted QEMU directory\n' >&2
        exit 1
    }
fi
firmware_dir=${OVMF_DIR:-$firmware_dir}
ovmf_code="$firmware_dir/OVMF_CODE_4M.fd"
ovmf_vars_source="$firmware_dir/OVMF_VARS_4M.fd"
if [ ! -x "$qemu" ]; then
    printf 'QEMU binary not found: %s\n' "$qemu" >&2
    exit 1
fi
if [ ! -f "$ovmf_code" ] || [ ! -f "$ovmf_vars_source" ]; then
    printf 'OVMF firmware not found in %s; set OVMF_DIR if needed\n' "$firmware_dir" >&2
    exit 1
fi

ovmf_vars=$(mktemp)
trap 'rm -f "$ovmf_vars"' EXIT
cp "$ovmf_vars_source" "$ovmf_vars"

"$qemu" "${qemu_args[@]}" \
    -machine q35,accel=tcg \
    -m 512M -smp 1 -cpu qemu64,+x2apic \
    -drive if=pflash,format=raw,readonly=on,file="$ovmf_code" \
    -drive if=pflash,format=raw,file="$ovmf_vars" \
    -display none -serial stdio -monitor none -nic none -snapshot \
    -drive if=none,format=raw,id=disk1,file="$image" \
    -device ahci,id=ahci \
    -device ide-hd,drive=disk1,bus=ahci.0 \
    "$@"
