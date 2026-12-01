# X16Perfect milestone coverage

X16Perfect is an original X16 implementation of an editable WP 5.x subset. It does not yet meet the requested full DOS WordPerfect muscle-memory acceptance test.

| Workflow | Native coverage | Remaining work |
|---|---|---|
| F5 List Files | Device 8 pattern prompt, sorted results across up to 40 entries, option 1 retrieves, No stays in the list | Look, the other file-list actions, unbounded results, directory navigation, and matching DOS selection and display behavior |
| F6 Bold and F8 Underline | Inline WP on/off records with distinct screen colors | Block-specific formatting, nested styles, typographic rendering and DOS edge cases |
| Alt+F3 / F11 Reveal Codes | Split editor and codes panes with a shared logical cursor and token deletion | Adjustable pane height, full code names, DOS viewport and deletion-confirmation rules |
| F10 Save / Shift+F10 Retrieve | WP 5.x subset and basic ASCII, opens into a blank document, inserts at the cursor in a nonempty document, confirmed replacement with No as the default | Complete format and conversion support, full prompt field editing, and reference filename/path handling |
| F7 Exit | Save decision, exit confirmation and cancel | Remaining original edge cases and exact default behavior |
| F2 Search / Shift+F2 Replace | F2 forward, Shift+F2 backward, Alt+F2 replacement with optional confirmation, repeat prompt, and literal replace all | Extended and code searches, and remaining DOS prompt and case rules |
| Alt+F4 Block | Mark selection and an 8 KiB banked clipboard | Original move/copy menus, rectangular blocks and cross-document operations |
| Page and paragraph formatting | Document margins, hard breaks, soft left tabs, word wrap, and a bitmap page overview | Full layout engine, editing form size/orientation and font metadata, indents, tab stops and page numbering |
| Shift+F7 Print and printer setup | Navigable output and setup choices, intentionally inactive | Complete DOS submenu, prompt and cancel parity. Printing stays outside scope. |
| Advanced editing | Some tokens visible generically or protected by read-only access | Tables, styles, columns, headers, footnotes, graphics, macros, merge, undo and proofreading |
| WordPerfect 5.1 Plus additions | Original reference used | In-scope conversion formats, additional file-list options, mail and fax paths |

Remaining gaps include rendering WordPerfect character sets and printer-dependent formatting, cross-document packet remapping, and opening protected or encrypted documents. See [REFERENCE.md](REFERENCE.md) for the first-level DOS inventory and file-format release gate. Nested menus, key variants, and command evidence remain incomplete.

## Verification

R49 was run with 65C02, its matching ROM, and FAT32 SD images. The formatted smoke document was retrieved, edited and saved as a separate file on each profile. Test tools checked that the exported bytes matched across profiles. libwpd recognized the text, bold and underline as separate formatted spans.

The native storage diagnostic uses the same document module as the editor. It opens a synthetic formatted WP 5.x document from an emulated SD card, scans for a marker near the end, inserts text at the start and across an 8 KiB bank boundary, and writes a new document. A host check compares the **entire file** with the source plus the two insertions. The diagnostic scan measures a straight document scan, which is distinct from the interactive F2 workflow.

Early GUI responsiveness measurements used 40 synthetic single keypresses on a blank document and observed changes in the VM's X11 framebuffer. The 2 MHz run measured about 68 ms p95, above the requested 50 ms. It observed a frame change for all 40 injections. It did not test held-key repeat, interrupted I/O, long-paragraph reflow, page-move timing or end-to-end latency on hardware. Physical display, keyboard and SD behavior require hardware testing. A follow-up on the DC VM, timed from the X11 keyboard injection command to a changed framebuffer and the expected VERA character, observed 40/40 single strokes at p95 186.1 ms for 2 MHz / 512 KiB and 192.3 ms for 8 MHz / 512 KiB. The expanded-profile replay stopped after 14 strokes. A 1.5-second held key produced 23 characters on each completed run, with no independent count of repeat events. The measurements do not establish a pass for responsiveness, zero dropped repeats, local reflow or page moves.

| X16Emu profile | Formatted body | Open | Stream scan | Save | Byte comparison |
|---|---:|---:|---:|---:|---|
| 2 MHz / 512 KiB | 64 KiB | 18.70 s | 14.20 s | 7.02 s | Passed |
| 2 MHz / 512 KiB | 128 KiB | 37.23 s | 28.38 s | 13.83 s | Passed |
| 8 MHz / 512 KiB | 128 KiB | 8.78 s | 6.57 s | 3.92 s | Passed |
| 8 MHz / 2 MiB | 512 KiB | 35.05 s | 26.23 s | 15.57 s | Passed |

Times are KERNAL ticks divided by 60. Save timing excludes the preceding gap relocation and insert operations. The three profiles used the same storage diagnostic binary.

### Screen boundary and recovery

The 0.2.0 reproduction entered 26 numbered lines, typed a word on the new
line, pressed Home, and inserted a letter. The resulting WPD kept all
original text and saved the edit on line 26 instead of line 27.

The emulator regression drives the keyboard on all three profiles. It
checks a hard-return scroll, a word-wrap scroll, Home, Up above the first
visible row, and the exact saved document body. It verifies recovery for an
untitled document and an edited named document, preserves an existing
recovery filename and the manually saved file, and retrieves the recovery
copy in a new emulator session. The emulated SD diagnostic also covers
recovery filename collisions, updating the recovery copy, and preservation
of the normal file. Physical hardware is outside this test matrix.

### F10 replacement

WordPerfect 5.1 Plus offers the current filename, then asks whether to replace an existing file with No as the default. The X16Perfect F10 replay on R49 HostFS covered a new filename, the prefilled filename, Enter, N, Esc and Y at the replacement prompt. File comparisons checked that declining or canceling kept the original bytes and that Y wrote the edited document.

Build the native diagnostic with `make SAVETEST.PRG` and run it in an empty HostFS working directory or with an empty writable SD image. It creates `CHECK.WPD` and two files whose names match replacement scratch names. It verifies their contents after replacement and reports `SAVE REPLACE PASS`. The same binary passed on all three SD profiles and on HostFS at 8 MHz / 512 KiB. On a full SD image at 8 MHz / 512 KiB, replacement failed as expected and a host comparison confirmed that `FULL.WPD` remained byte-identical. Recovery after interrupted power and behavior on physical media remain unverified.

### Retrieve replay

DOSBox 0.74-3 ran the English 5.1 Plus media dated March 21, 1994. Shift+F10 displays a filename prompt when the block is off. An empty document opens at its start and takes the filename. Retrieval into a nonempty document inserts at the cursor, which stays before the insertion, and F10 keeps the active filename. An unnamed destination remains unnamed. F1 cancels the filename prompt. With a block active, Shift+F10 and F5 leave the selection active. A missing file leaves the document intact. The DOS reference imported the two-line ASCII fixture. X16Perfect rejects malformed WordPerfect records and unsupported binary data.

In DOS, F5 first offers a directory pattern. Option 1 retrieves the selected file, with no insert confirmation for an empty document. For a nonempty document, Y inserts at the current position. Enter or No keeps the listing open. DOS also offers Look as the default action and displays directory entries. X16Perfect verifies the retrieve action against the same rules and still needs the other list actions and directory traversal.

R49 HostFS editor replays verified the prompt, blank open, in-place formatted insertion, cursor and name retention, cancellation, missing and malformed inputs, block gating, F5 decline and confirm, ASCII import, and F10 default and confirmed replacement. The emulator replay used F12 to activate Block, since the emulator closes on Alt+F4. The native `RETRIEVE.PRG` diagnostic adds an insertion spanning an 8 KiB bank boundary, failed-insert preservation, and an ASCII CRLF crossing the input header boundary. Run it on a disposable empty device 8. Both the Retrieve and F10 diagnostics passed on HostFS and on SD in all three profiles, and the full-card test retained the original file byte for byte.

### DOS exchange

WordPerfect 5.1 Plus opened the native editor's formatted fixture in DOSBox 0.74-3 and saved an additional character. The X16 document module then loaded that DOS-saved file from emulated SD, inserted another character and saved it. A byte comparison verified its entire 335-byte DOS prefix and every original formatting code. The returned file was retrieved and displayed by WordPerfect. An independent libwpd check verified the returned text and both attributes.

The current replay also round-tripped a combined formatted and ASCII document. DOSBox displayed the X16-created file and added a character. X16Perfect opened the DOS save, inserted another character, and saved it. The entire 335-byte DOS prefix and all existing body bytes matched. DOSBox reopened the returned file. See the format inventory for cases outside these fixtures.

The preview.2 release PRG rebuilt byte for byte from a clean build. SHA-256 is `fbec2ca06a77d2d451e463fafb7b206f45772f6cd201b4427f37aa6b050b0a69`.


### DOS workflow update

The public WP 5.0 and 5.1 files both accepted an insertion at the beginning
of their document bodies. The X16 saves preserved the entire original prefix
and every untouched body byte. A HostFS replay also checked Enter, F1 and Y
at F10 replacement for both public files. DOSBox WordPerfect 5.1 Plus reopened both
outputs and displayed the inserted character and original text. Inserting
these context-dependent files into a nonempty document remains protected
because their font and layout records rely on the source context.

The expanded Retrieve diagnostic exercised 4.2 basic formatting import, 4.2
and DOS Text export, retention of the dirty flag on export, and an 8 KiB
clipboard transfer. It passed on R49 HostFS at 8 MHz / 512 KiB and on SD
at all three profiles. The existing Save Replace diagnostic passed on HostFS at 8 MHz / 512 KiB
and on SD at all three profiles. A 4.2 fixture exported by the
editor reopened in DOS WordPerfect 5.1 Plus on the intended two pages.
The public WP4.2 fixture, custom .CRS maps, WP5.0-specific export and
Windows 5.2-authored fixture verification remain outstanding.

R49 HostFS replays at 8 MHz / 512 KiB exercised synchronized split Reveal
Codes with F1 and F11, case-aware forward search, repeat, backward search,
and unprompted replacement of all matching ordinary text. The two-page
bitmap test checked both rendered pages in VERA and confirmed that F1
returned to the Print menu and then to the same editing position. This is
a fixed-paper page overview. Letterforms, paper size and orientation, and
faithful word wrapping and pagination remain open. The native Print and
Printer Setup replay confirmed every currently exposed output and setup
choice and canceled a confirmation. The editor returned to the same
document and cursor, and a HostFS directory-wide byte comparison showed
that no files were added or modified. DOS submenu and cancellation parity
remain open.

In the full-card R49 replay at 8 MHz / 512 KiB, the editor reported that the
write failed and the original was kept. After removing the SD image from
the emulator, a partition-offset extraction confirmed the original file
was byte-identical.


The feature build's blank-document GUI replay captured 40 of 40 individual
strokes on each profile. The timings start at X11 injection, so they include
host scheduling and emulator overhead.

| Profile | p95 to VERA character | p95 to host framebuffer | Characters from a 1.5 s held key |
|---|---:|---:|---:|
| 2 MHz / 512 KiB | 53.0 ms | 131.3 ms | 22 |
| 8 MHz / 512 KiB | 78.5 ms | 189.8 ms | 21 |
| 8 MHz / 2 MiB | 79.6 ms | 162.3 ms | 21 |

This run missed the 50 ms gate. Held-key character counts lack an independent
repeat-event count. Local reflow and page-move timing still need controlled
measurement, followed by hardware validation.

The F5 HostFS replay listed 35 matching files across two screens and retrieved
entry 27 from the second screen. Shift+F10 and Shift+F7 also worked in the
preview replay.

After batching ordinary text within each buffer, the SD interactive replay
used the formatted storage fixture and searched for
its marker near the end. These are host wall times from the loaded DC VM.
They include input, emulator scheduling and rendering overhead and should
be read independently of the earlier KERNAL tick table.

| R49 profile | Body | Retrieve | F2 search |
|---|---:|---:|---:|
| 2 MHz / 512 KiB | 128 KiB | 54.64 s | 61.78 s, found |
| 8 MHz / 512 KiB | 128 KiB | 18.81 s | 19.50 s, found |
| 8 MHz / 2 MiB | 512 KiB | 78.04 s | 79.32 s, found |

The updated storage diagnostic again produced byte-identical documents with
only the two expected insertions for 64 and 128 KiB at 2 MHz, 128 KiB at
8 MHz / 512 KiB, and 512 KiB at 8 MHz / 2 MiB. The expanded run recorded
2,103 open ticks, 1,578 stream-scan ticks, and 934 save ticks
(35.05 s, 26.30 s, and 15.57 s at 60 ticks per second). Exit R49 normally
before reading the SD image from the host. Its final directory update can
remain buffered while the emulator window is open.
