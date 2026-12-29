#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 3 ]]; then
    printf 'Usage: bash %s ELF MODEL.gguf NEW_PAYLOAD.img\n' "$0" >&2
    exit 2
fi

elf=$1
model=$2
image=$3
if [[ ! -s "$elf" || ! -s "$model" ]]; then
    printf 'Expected a built ELF and a nonempty GGUF file\n' >&2
    exit 2
fi

for tool in sgdisk mformat mcopy; do
    command -v "$tool" >/dev/null || { printf 'Missing tool: %s\n' "$tool" >&2; exit 2; }
done

size=$(($(stat -c %s -- "$elf") + $(stat -c %s -- "$model")))
# Leave space for the GPT, FAT tables, root directory and cluster rounding.
sectors=$(( (size + 16 * 1024 * 1024 + 511) / 512 ))
partition_start=2048
partition_end=$((sectors - 34))
(set -o noclobber; : > "$image")
trap 'rm -f -- "$image"' EXIT
truncate -s "$((sectors * 512))" -- "$image"
sgdisk --new="1:$partition_start:$partition_end" --typecode=1:0700 -- "$image"
volume="$image@@$((partition_start * 512))"
mformat -i "$volume" -T "$((partition_end - partition_start + 1))" ::
mcopy -i "$volume" -- "$elf" ::/swllm
mcopy -i "$volume" -- "$model" ::/model.gguf
trap - EXIT
printf 'Created payload disk: %s\n' "$image"
