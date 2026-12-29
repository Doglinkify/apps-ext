#!/usr/bin/env python3
import argparse
import os
from pathlib import Path
import re
import selectors
import signal
import subprocess
import sys
import time


def wait_for(process, selector, transcript, start, pattern, timeout):
    deadline = time.monotonic() + timeout
    while True:
        match = re.search(pattern, transcript[start:])
        if match:
            return start + match.end()
        left = deadline - time.monotonic()
        if left <= 0 or not selector.select(left):
            raise RuntimeError(f"Timed out waiting for {pattern!r}")
        data = os.read(process.stdout.fileno(), 8192)
        if not data:
            raise RuntimeError(f"QEMU exited waiting for {pattern!r} (status {process.poll()})")
        transcript.extend(data)
        sys.stdout.buffer.write(data)
        sys.stdout.buffer.flush()


def main():
    parser = argparse.ArgumentParser(description="Run swllm on an unmodified DoglinkOS disk")
    parser.add_argument("image", type=Path)
    parser.add_argument("payload", type=Path)
    parser.add_argument("--expected", type=Path, help="Host greedy output to compare against")
    parser.add_argument("--timeout", type=float, default=180)
    args = parser.parse_args()
    wrapper = Path(__file__).resolve().with_name("run-qemu.sh")
    command = ["bash", str(wrapper), str(args.image.resolve()),
               "-drive", f"if=none,format=raw,id=payload,file={args.payload.resolve()}",
               "-device", "ide-hd,drive=payload,bus=ahci.1"]
    prompt = rb"\[User@DoglinkOS-2nd /\]\$ "
    transcript = bytearray()
    with subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT, start_new_session=True) as process:
        with selectors.DefaultSelector() as selector:
            selector.register(process.stdout, selectors.EVENT_READ)

            def send(line):
                process.stdin.write(line + b"\n")
                process.stdin.flush()

            try:
                pos = wait_for(process, selector, transcript, 0, prompt, args.timeout)
                send(b"mount ahci 1 0 /llm/")
                pos = wait_for(process, selector, transcript, pos, prompt, args.timeout)
                send(b"/llm/swllm")
                start = wait_for(process, selector, transcript, pos,
                                 rb"DoglinkOS: generating\r?\n", args.timeout)
                decode_start = time.monotonic()
                end = wait_for(process, selector, transcript, start,
                               rb"DoglinkOS: generated [1-9][0-9]* tokens[^\n]*\n", args.timeout)
                elapsed = time.monotonic() - decode_start
                wait_for(process, selector, transcript, end, prompt, args.timeout)
                if args.expected:
                    actual = re.sub(rb"\x1b\[[0-9;]*m", b"", transcript[start:end])
                    actual = actual.split(b"DoglinkOS: generated ", 1)[0].replace(b"\r\n", b"\n")
                    expected = args.expected.read_bytes()
                    if not expected or actual != expected:
                        raise RuntimeError("Guest output does not match the host reference")
                    print("Guest output matches host reference byte for byte.", flush=True)
                print(f"DoglinkOS smoke test passed: generated in {elapsed:.2f} s and returned to shell.",
                      flush=True)
            finally:
                if process.poll() is None:
                    os.killpg(process.pid, signal.SIGTERM)
                    try:
                        process.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        os.killpg(process.pid, signal.SIGKILL)


if __name__ == "__main__":
    try:
        main()
    except (RuntimeError, OSError) as exc:
        sys.exit(str(exc))
