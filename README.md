# X16Perfect

X16Perfect is a native 65C02 WordPerfect-compatible editor milestone for the Commander X16. The build uses an original interface and the X16 ROM font.

## Windows quick start

Download the [Windows build of X16Emu R49](https://github.com/X16Community/x16-emulator/releases/tag/r49) separately. Extract the X16Perfect ZIP into its own folder directly inside the emulator directory. Keep `x16emu.exe`, `rom.bin`, and the emulator DLLs together in that parent directory. Double-click `RUN-WINDOWS.bat` next to `X16PERF.PRG`. The launcher uses 8 MHz, 512 KiB of RAM, and 2× display scaling. Files opened or saved through device 8 are next to the PRG. Use F5 to list files and F10 to save.

The release ZIP includes `GUIDE.WPD`. From a blank document, press Shift+F10, enter `GUIDE.WPD`, and press Enter. See the [wiki](https://github.com/oodler577/X16Perfect/wiki) for the keyboard reference, file workflows, and troubleshooting.

## Build and run

With cc65 installed, run `make`. The tested compiler is Debian cc65 2.19. Run the same PRG in X16Emu R49 with its matching ROM. For example, from this directory:

```sh
x16emu -c02 -mhz 2 -ram 512 -sdcard working.img -prg X16PERF.PRG -run
x16emu -c02 -mhz 8 -ram 512 -sdcard working.img -prg X16PERF.PRG -run
x16emu -c02 -mhz 8 -ram 2048 -sdcard working.img -prg X16PERF.PRG -run
```

Use a disposable copy of a FAT32 image. The X16Emu distribution provides an empty SD image. To boot on an X16, load the PRG from device 8 and run it from BASIC:

```text
LOAD "X16PERF.PRG",8
RUN
```

## Editor

- F3 opens Commands. Choose R to retrieve, L for layout commands, P for Print, S for Printer Setup, or N for New. F5 prompts for a filename pattern. Press Enter to list up to 40 accessible files, use the arrows to highlight a file, and press 1 to retrieve it. Use < or > to change pages. F1 cancels modal prompts.
- Shift+F10 retrieves by filename. In a blank document it opens the file at the start. In a nonempty document it inserts at the cursor and keeps the active filename. F5 asks for confirmation before inserting into a nonempty document.
- F6 toggles bold and F8 toggles underline. X16Perfect represents these with text colors. Alt+F3 or F11 toggles split-screen Reveal Codes. Use Left/Right to move across code records and Backspace to remove a record to the left.
- F2 searches forward and Shift+F2 searches backward. Alt+F2 replaces matches with optional confirmation. Press F2 at the search prompt to reuse the previous term. Alt+F4 or F12 marks a block, with a 8 KiB clipboard available through Ctrl+C, Ctrl+X and Ctrl+V.
- F10 offers the current filename. Accept it with Enter, or enter another name. If that file exists, press Y to replace it. Enter defaults to No and F1 or Esc cancels. Replacement writes a complete temporary copy before moving the original. F7 offers to save unsaved edits, then asks for exit confirmation.
- After 15 seconds without a keypress, X16Perfect saves changed text to a separate recovery copy on device 8, even for an untitled document. A message shows when the copy is being saved and names it when it finishes. Recovery files use names such as `X16A00.WPD`. Retrieve one from a blank document with Shift+F10 and use F10 to save under the name you want. The editor keeps recovery files across sessions.
- Layout entries insert document margin records and hard page breaks. Margin fields use integer 1200ths of an inch. The editor’s screen wrap has its own dimensions.
- Shift+F7 opens Print. Choose 6 View Document for a graphical page overview. Use the arrows to change pages and F1 to return. Printing and printer configuration are intentional no-ops.

A banked gap buffer holds the document. A separate banked staging region protects the current buffer while another file is read and checked. The reader supports basic ASCII text and a subset of unencrypted WP 5.x documents. F10 writes a WP 5.x document after opening or inserting text. It preserves the imported prefix verbatim for editable files. Files with unsupported inline records can open read-only, and malformed records cause retrieval to fail. View Document shows a fixed-paper bitmap with the supported margins, text density, bold and underline markers, and explicit page breaks. F3 then T opens Text Out for basic DOS Text or WordPerfect 4.2 export. The supported 4.2 subset covers text, tabs, hard breaks, bold, and underline. A document with unmapped 4.2 formatting is rejected on import or export.

## Document size

The document body can hold 240 KiB with 512 KiB of banked RAM or 1,008 KiB with 2 MiB of banked RAM. Formatting codes count toward this body allowance. The reader accepts WP5 prefixes up to 65,535 bytes. Prefix bytes beyond the first 8 KiB reserve additional whole banks from the body budget. The storage tests verified formatted bodies of 128 KiB with 512 KiB of RAM and 512 KiB with 2 MiB of RAM. The limits are derived from the memory layout.

## Verification

See [COVERAGE.md](COVERAGE.md) for native tests and [REFERENCE.md](REFERENCE.md) for the DOS command and format inventory. To build the native storage diagnostic, run `make STORAGE.PRG`. It expects `BIG.WPD` on device 8. Generate a fixture with `python3 tests/make-fixture.py 128 BIG.WPD` (or use 64 or 512). The fixture must contain supported records, have more than 8192 body bytes, contain the literal `unique phrase`, and have a character token at body offset 8191. Use a disposable image without an existing `LARGEOUT.WPD`. With X16Emu add `-echo iso` to see the reported KERNAL ticks. Use `python3 tests/check-storage.py BIG.WPD LARGEOUT.WPD` to check both insertions byte for byte.

## References

- [WordPerfect 5.1 Developer’s Toolkit](https://mendelson.org/wpdos/WP51DevelopersToolkit.pdf)
- [WordPerfect 5.1 reference manual](https://mendelson.org/wpdos/WPDOS51Reference.pdf)
- [Commander X16 reference manual](https://github.com/X16Community/x16-docs)
- [X16Emu R49](https://github.com/X16Community/x16-emulator/releases/tag/r49)

## CI packages

GitHub Actions builds the native PRG and storage diagnostics and replays the cursor and recovery regressions in X16Emu R49 on pushes and pull requests targeting `master`. The `X16Perfect` artifact contains the standalone PRG and the Windows ZIP. The ZIP also includes the launcher, in-editor guide, and demo documents.

To produce the same Windows package locally, build with `make` and run `python3 scripts/package.py dist/X16Perfect-Windows.zip`.

Pushing a `v*` tag also publishes the same PRG and Windows ZIP on [GitHub Releases](https://github.com/oodler577/X16Perfect/releases). Tags with a suffix such as `-preview.1` publish as prereleases.

## Experimental Prog8 storage build

The Prog8 branch includes a native storage diagnostic and uses a separate
Make target and PRG. See [the prototype notes](prog8/README.md) for its
build command, test fixtures, and planned transition to an editor.
