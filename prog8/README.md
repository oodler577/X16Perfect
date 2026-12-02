# X16Perfect Prog8 storage prototype

Build on Linux with Java 21, 64tass, and the Prog8 12.0.1 standalone compiler.
The Makefile disables the 12.0.1 optimizer for the diagnostic build used in
verification. An early optimized build stalled during the save path. Benchmark
the compiler and optimization options again before porting the editor UI.

    make prog8-storage PROG8_JAR=/path/to/prog8c-12.0.1-all.jar

The result is `build/prog8/X16P8TEST.prg`. The default Make target and the
Windows package still build the released C editor, `X16PERF.PRG`. The
experimental build and C build can both be built in one working tree.

## Emulator replay

Use X16Emu R49 plus its matching ROM. The test driver uses a private HostFS
directory and checks the complete output against each original fixture plus
the known edit.

    scratch=$(mktemp -d)
    xvfb-run -a python3 tests/prog8-storage.py replay "$scratch" \
        --emulator /path/to/x16emu --rom /path/to/rom.bin \
        --mhz 2 --ram 512 --kib 128

Repeat with `8 512 128` and `8 2048 512` for MHz, KiB of banked RAM and
fixture size in KiB respectively. Each replay needs a fresh directory. The
PRG uses fixed fixture filenames and writes new `OUTPUT.*` files on device 8.
For manual runs, use `tests/prog8-storage.py prepare` to create fixtures in
an empty directory, then use `verify` after the emulator exits.

The WPD fixture has a WordPerfect 5.x header and bold-on, bold-off and
hard-return records. The insert starts at file offset 8191, so its three
bytes span the first bank boundary. The raw PETSCII and ISO fixtures
include a logical line longer than 8 KiB, graphics or extended characters,
CR/LF/CRLF, a CRLF across a bank edge, trailing whitespace, all 256 byte
values, and no final newline. Each receives one in-place byte change.

## Storage and scope

The bank transport and gap operations in `bankram.p8` and `buffer.p8` derive
from XVI2 at 2e079cbbbae754736530b0edeff9e4ddaf7c6f87. The transport reserves
banks 0–3 and restores the selected RAM bank and interrupt state after a
transfer. The gap uses signed 32-bit positions. The prototype uses two 512-byte
buffers for gap movement and file I/O. The diagnostic treats the entire WPD as
bytes and checks its signature. Later X16Perfect code will separate the prefix
and validate formatting tokens before changing the active document.

The diagnostic exercises new-file writes in isolated HostFS tests, with a
complete host-side byte check. Transactional loading, verified close/commit,
overwrite recovery, editor commands, and interactive PETSCII/ISO support
belong to subsequent milestones. The Windows ZIP contains the C editor. CI packages the diagnostic as a
separate PRG and can attach it to a draft release for testing.

## Measured results

All three profiles passed full-file comparisons on the same diagnostic build.
DOS WordPerfect 5.1 Plus also opened the 64 KiB output and showed the
original bold and hard-return records in Reveal Codes.

| X16 profile | Fixture size | Move gap from EOF to start | Move gap 64 bytes |
|---|---:|---:|---:|
| 2 MHz / 512 KiB | 128 KiB | 178 ticks | Below one tick |
| 8 MHz / 512 KiB | 128 KiB | 41 ticks | Below one tick |
| 8 MHz / 2 MiB | 512 KiB | 164 ticks | Below one tick |

These are KERNAL jiffy counts in the emulator (about 60 ticks/s), with
I/O excluded. The diagnostic PRG occupies 7,425 file bytes. Its main-RAM
image and static storage extend through $29F7 in the assembler map.
They do not include a complete editor or give its eventual size.
