"""Prepare and verify binary round-trip fixtures for the Prog8 storage PRG."""

import argparse
import os
import select
import time
from pathlib import Path
import subprocess
import sys


def prepare(disk: Path, kib: int) -> None:
    disk.mkdir(parents=True, exist_ok=True)
    if any(disk.iterdir()):
        raise ValueError("Prepare fixtures in an empty work directory")
    subprocess.run(
        [sys.executable, str(Path(__file__).with_name("make-fixture.py")),
         str(kib), str(disk / "INPUT.WPD")], check=True
    )
    assert 32 <= (disk / "INPUT.WPD").read_bytes()[8191] <= 126
    for name, header in [
        ("PET", b"petscii \xc1\xda\xb0\x12\rSECOND\nTHIRD\r\n"),
        ("ISO", b"iso \xe0\xe9\xa4\rSECOND\nTHIRD\r\n"),
    ]:
        text = bytearray(header + b"L" * 16400)
        text[8191] = ord("L")
        text[16383:16385] = b"\r\n"
        text.extend(b"  \n" + bytes(range(256)) + b"  no final newline")
        text.extend(b"Q" * (kib * 1024 - len(text)))
        (disk / f"INPUT.{name}").write_bytes(text)


def verify(disk: Path) -> None:
    for suffix, edit, removed in [
        ("WPD", b"P8!", 0), ("PET", b"\xda", 1), ("ISO", b"\xe9", 1)
    ]:
        original = (disk / f"INPUT.{suffix}").read_bytes()
        output = (disk / f"OUTPUT.{suffix}").read_bytes()
        expected = original[:8191] + edit + original[8191 + removed:]
        if output != expected:
            position = next(
                (i for i, pair in enumerate(zip(output, expected)) if pair[0] != pair[1]),
                min(len(output), len(expected)),
            )
            raise AssertionError(f"{suffix}: first difference at {position}, "
                                 f"expected {len(expected)} bytes, got {len(output)}")
        print(f"{suffix}: compared all {len(output)} bytes")


def replay(disk: Path, emulator: Path, rom: Path, prg: Path,
           mhz: int, ram: int) -> None:
    # Keep both source and output away from the user's device 8.
    if any(disk.glob("OUTPUT.*")):
        raise ValueError("Use a work directory with no previous outputs")
    originals = {path: path.read_bytes() for path in disk.glob("INPUT.*")}
    command = ["stdbuf", "-o0", str(emulator.resolve()), "-rom", str(rom.resolve()),
               "-c02", "-mhz", str(mhz), "-ram", str(ram), "-sound",
               "none", "-warp", "-echo", "iso", "-prg", str(prg.resolve()), "-run"]
    env = dict(os.environ, SDL_AUDIODRIVER="dummy")
    output = bytearray()
    with subprocess.Popen(command, cwd=disk, env=env, stdout=subprocess.PIPE,
                          stderr=subprocess.STDOUT) as proc:
        assert proc.stdout is not None
        try:
            deadline = time.monotonic() + 280
            while time.monotonic() < deadline:
                if select.select([proc.stdout], [], [], 1)[0]:
                    block = os.read(proc.stdout.fileno(), 4096)
                    output.extend(block)
                    if not block or b"PROG8 STORAGE PASS" in output or b"PROG8 STORAGE FAILED" in output:
                        break
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait()
            (disk / "emulator.log").write_bytes(output)
    log = output.decode("utf-8", errors="replace")
    print(log[log.find("FAR TICKS"):] if "FAR TICKS" in log else log)
    if b"PROG8 STORAGE PASS" not in output:
        raise AssertionError("Native storage diagnostic failed or timed out")
    for path, original in originals.items():
        if path.read_bytes() != original:
            raise AssertionError(f"Source file changed: {path.name}")
    verify(disk)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["prepare", "verify", "replay"])
    parser.add_argument("disk", type=Path)
    parser.add_argument("--kib", type=int, choices=[64, 128, 512], default=128)
    parser.add_argument("--emulator", type=Path)
    parser.add_argument("--rom", type=Path)
    parser.add_argument("--prg", type=Path, default=Path("build/prog8/X16P8TEST.prg"))
    parser.add_argument("--mhz", type=int, choices=[2, 8], default=8)
    parser.add_argument("--ram", type=int, choices=[512, 2048], default=512)
    options = parser.parse_args()
    if options.action == "prepare":
        prepare(options.disk, options.kib)
    elif options.action == "verify":
        verify(options.disk)
    else:
        if options.emulator is None or options.rom is None:
            parser.error("replay requires --emulator and --rom")
        prepare(options.disk, options.kib)
        replay(options.disk, options.emulator, options.rom, options.prg,
               options.mhz, options.ram)
