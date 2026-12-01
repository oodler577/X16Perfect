"""Replay screen-edge edits and idle recovery in the released PRG entry point."""

import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
from contextlib import contextmanager


def xdo(*args):
    return subprocess.check_output(["xdotool", *args], text=True).strip()


def wait_for(probe, description, timeout=10):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        result = probe()
        if result:
            return result
        time.sleep(0.1)
    raise AssertionError(f"Timed out waiting for {description}")


def window_for(pid):
    result = subprocess.run(
        ["xdotool", "search", "--onlyvisible", "--pid", str(pid)],
        stdout=subprocess.PIPE, text=True,
    )
    return result.stdout.splitlines()[-1] if result.returncode == 0 else None


@contextmanager
def editor(emu, prg, mhz, ram, disk):
    env = dict(os.environ, SDL_AUDIODRIVER="dummy", SDL_RENDER_DRIVER="software")
    with (disk / "emulator.log").open("wb") as log:
        process = subprocess.Popen(
            [str(emu), "-rom", str(emu.with_name("rom.bin")), "-c02",
             "-mhz", mhz, "-ram", ram, "-scale", "1", "-sound", "none",
             "-prg", str(prg), "-run"],
            cwd=disk, env=env, stdout=log, stderr=subprocess.STDOUT,
        )
        try:
            window = wait_for(lambda: window_for(process.pid), "editor window")
            xdo("windowfocus", window)
            time.sleep(7)
            yield
        finally:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait()


def key(*keys):
    commands = []
    for name in keys:
        if name.startswith("Shift_L+"):
            name = name.removeprefix("Shift_L+")
            commands.extend(("keydown", "Shift_L", "sleep", "0.10"))
            release_shift = True
        else:
            release_shift = False
        commands.extend(("keydown", name, "sleep", "0.10", "keyup", name))
        if release_shift:
            commands.extend(("sleep", "0.07", "keyup", "Shift_L"))
        commands.extend(("sleep", "0.13"))
    xdo(*commands)


def type_text(text):
    named = {".": "period", " ": "space"}
    key(*(f"Shift_L+{c.lower()}" if c.isupper() else named.get(c, c)
          for c in text))

def body(path):
    try:
        data = path.read_bytes()
    except FileNotFoundError:
        return None
    if data[:4] == b"\xffWPC":
        return data[int.from_bytes(data[4:8], "little"):]


def check_body(path, expected, timeout=8):
    try:
        wait_for(lambda: body(path) == expected, path.name, timeout)
    except AssertionError as error:
        raise AssertionError(
            f"{path.name}: expected {expected!r}, got {body(path)!r}"
        ) from error


def save(name, previous_name=""):
    key("F10")
    if previous_name:
        key(*(["BackSpace"] * len(previous_name)))
    type_text(name)
    key("Return")


def numbered_lines(count):
    for n in range(1, count + 1):
        type_text(f"{n:02}")
        key("Return")
    return "".join(f"{n:02}\n" for n in range(1, count + 1)).encode()


def run(emu, prg, mhz, ram, root):
    hard = root / "hard"
    hard.mkdir()
    collision = hard / "X16A00.WPD"
    collision.write_bytes(b"existing recovery copy")

    with editor(emu, prg, mhz, ram, hard):
        prefix = numbered_lines(26)
        type_text("tail")
        key("Home")
        type_text("x")
        key(*(["Up"] * 14), "Home")
        type_text("z")
        expected = prefix.replace(b"13\n", b"z13\n") + b"xtail"
        recovery = hard / "X16A01.WPD"
        check_body(recovery, expected, timeout=100)
        assert collision.read_bytes() == b"existing recovery copy"
        # F10 still treats the document as untitled after creating a snapshot.
        save("story.wpd")
        story = hard / "story.wpd"
        check_body(story, expected)
        originals = story.read_bytes()
        key("Home")
        type_text("y")
        latest = expected.replace(b"z13\n", b"yz13\n")
        check_body(recovery, latest, timeout=100)
        assert story.read_bytes() == originals
        assert sorted(f.name.lower() for f in hard.glob("*")
                      if f.suffix.lower() == ".wpd") == [
                          "story.wpd", "x16a00.wpd", "x16a01.wpd"]

    with editor(emu, prg, mhz, ram, hard):
        key("F3", "r")
        type_text(recovery.name)
        key("Return")
        time.sleep(1)
        save("check.wpd", previous_name=recovery.name)
        check_body(hard / "check.wpd", latest)

    wrap = root / "wrap"
    wrap.mkdir()
    with editor(emu, prg, mhz, ram, wrap):
        prefix = numbered_lines(25)
        text = "a" * 77 + " xyzuvw"
        type_text(text)
        key("Home")
        type_text("q")
        key("Up", "Home")
        type_text("b")
        save("wrap.wpd")
        check_body(wrap / "wrap.wpd", prefix + b"b" + b"a" * 77 + b" qxyzuvw")


if __name__ == "__main__":
    emulator, program, mhz, ram = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix="x16perfect-editor-") as temp:
        run(Path(emulator).resolve(), Path(program).resolve(), mhz, ram, Path(temp))
    print(f"Editor regression passed at {mhz} MHz / {ram} KiB")
