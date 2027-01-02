# Development guide

For a developer, or an assistant such as Claude, who starts on a machine without the history of the
work: where the things are, how a package is built and put on a reader, how a change is measured,
and the rules the owner of the project has set. Read this file first; it replaces a long search.

## The project in a paragraph

CoolReader 3 for PocketBook e-ink readers (the CRGUI front end, no Qt): the fork of
`blchinezu/pocketbook-coolreader` moved to CREngine 3.2.59, with an OPDS catalog browser, reading
statistics, an update over the network from the GitHub releases, a dictionary window, touch lists.
The device at hand is an InkPad 4 (PB743G, firmware 6.11); a tester has a PocketBook 632. The
package target is `pro5` (firmware 5 and 6, toolchain `SDK_481`).

## Branches and versions

| Line | Branch | Versions | State |
|---|---|---|---|
| current | `master` | `0.0.9.x-opds`, test builds `-alphaN` | released: `0.0.9.4-opds` |
| colour screens | in `master` since `0.0.8.7-opds` (alpha2) | were `0.0.8.7_color-alpha0.1` to `alpha0.4` | `cr3gui/src/pb_color.h`; the branch `color` on GitHub is not built any more |

The version is `CR_PB_VERSION` and `CR_PB_BUILD_DATE` in `cr3gui/src/cr3pocketbook.h`. A test build
is a GitHub pre-release; the update screen of the program offers pre-releases only with *Test
versions* on. Release notes: English first, then `## Русский` and `## Українська`.

There is one line of versions, in `master`. The branch `pdf-djvu` (PDF and DjVu, the test builds
`0.0.8-opds-alphaN`) became `master` with the release `0.0.8-opds` and was removed.

## Where the code is

| Path | What |
|---|---|
| `crengine/` | the engine: parsing, styles, layout, drawing (`src/lvdocview.cpp`, `lvtinydom.cpp`, `lvrend.cpp`, `lvtextfm.cpp`, `lvstsheet.cpp`), the window toolkit `crgui` |
| `cr3gui/src/` | the program: `cr3pocketbook.cpp` (device layer, events, screen), `mainwnd.cpp` (book window), `settings.cpp` (settings menu), `viewdlg.cpp` (text windows), `citedlg.cpp`, `pb_*.cpp` (dictionaries, statistics, font lists, contents list, debugging), `ota_update.cpp`, `web.cpp` |
| `cr3gui/src/opds/` | the OPDS browser and the touch list `OpdsMenu` every list screen is made of |
| `cr3gui/po/` | translations (`cr3_ru.po`, `cr3_uk.po`, ...) |
| `cr3gui/data/devices/pb360/skins/` | skins by screen (`pb740fw5`, `pbXfw5`, `pb626fw5`, ...) |
| `data/common/` | what goes into a package as is: `system/share/cr3` (styles, manuals in ru, en, uk), `install.sh`, `applications/` (the item CoolReader of the Applications screen and its icon); `data/firmware-specific/pro5` adds the files of firmware 5 and 6 |
| `thirdparty/` | bundled libraries, listed with versions in `thirdparty/versions.json` |
| `tools/` | cmake toolchain files |
| `dev/tools/` | `analyze_cr3log.py`: the log of the reader read on the PC |
| `CHANGELOG.md` | every change with the functions touched, the reason and the measurement |
| `dev/` | this folder: build scripts, the PC bench, sample books |

## The build environment

Windows with WSL (Ubuntu). The clone lies on the Windows side (`core.autocrlf=true`, CRLF in the
working tree); the build runs inside WSL on a copy with LF line ends.

Inside WSL, `~/PBDEV` (the layout of `blchinezu/pocketbook-sdk`):

- `~/PBDEV/SDK_481`: the PocketBook SDK for firmware 5 (<https://github.com/pocketbook/SDK_481>):
  `arm-obreey-linux-gnueabi`, gcc 4.8.1 (crosstool-NG 1.19.0), glibc 2.9, armv7-a softfp neon.
  C code needs `-std=gnu99` for C99 library macros; the compiler defaults to C90.
- `~/PBDEV/sources/cr3-line-<line>`: the build tree of a line, made by the build script.
- `~/PBDEV/releases/coolreader3/dev`: release archives made by `updateReleases.sh`.
- Host packages: `cmake`, `make`, `gettext`, `zip`, `unzip`, `rsync`, `python3`.

Rules of the owner for WSL: say before a build starts; at most 4 jobs, with `nice`; batch the
changes and build once; `wsl.exe --shutdown` when the work in WSL is over (a runaway build once
took all the memory of the PC). From Git Bash a WSL script is started as
`MSYS_NO_PATHCONV=1 wsl.exe -e bash /mnt/c/...`.

## A new machine from scratch

What it takes to go on with the work on a PC that has nothing yet. Steps 1 to 5 give a package;
6 and 7 are for the bench and for the PDF and DjVu line.

1. **Windows with WSL 2 and Ubuntu** (`wsl --install -d Ubuntu`; the first machine has Ubuntu
   26.04). Git for Windows and Python 3 on the Windows side (the install and check scripts).
2. **Packages inside WSL**:

       sudo apt install build-essential cmake gettext zip unzip rsync python3 curl git

   The cross compiler is a set of static 32-bit x86 programs; WSL 2 runs them as they are.
3. **The SDK inside WSL**: `~/PBDEV` is a clone of the SDK collection, the toolchain for
   firmware 5 and 6 is its folder `SDK_481`:

       git clone https://github.com/blchinezu/pocketbook-sdk ~/PBDEV
       ~/PBDEV/SDK_481/bin/arm-obreey-linux-gnueabi-gcc --version      # 4.8.1

   Nothing else is installed for the device build: curl, inkview and the other device libraries
   are in the sysroot of the SDK, the rest is in `thirdparty/` of this repository.
4. **The clone on the Windows side**, with `core.autocrlf=true`. The paths of this guide are
   those of the first machine (`C:\Temp\pocketbook-coolreader-opds-master`); any folder will do, the
   build script takes the clone it lies in:

       git clone https://github.com/pozhydaiev7/pocketbook-coolreader-opds C:\Temp\pocketbook-coolreader-opds-master

5. **The first build** (a full one, about ten minutes with 4 jobs), from Git Bash:

       MSYS_NO_PATHCONV=1 wsl.exe -e bash -lc 'JOBS=4 bash /mnt/c/Temp/pocketbook-coolreader-opds-master/dev/build/build_package.sh master'

   The package appears in `C:\Temp\cr3-opds-build\beta` (set `CR3_OUT` for another folder). A
   correct environment gives 0 errors and the line `package.files: 115 files`.
6. **The bench**: copy a few TrueType fonts into `~/PBDEV/bench/fonts` (the first machine has
   Arial and Georgia with their bold and italic faces from `C:\Windows\Fonts`), then
   `bash dev/bench/bench2.sh books` and the commands of "The PC bench" below. Page hashes depend
   on the fonts, so pages are compared between two trees on one machine, not between machines.
7. **PDF and DjVu**: `dev/pdfdjvu/STATUS.md` is the state of that work;
   `fetch_sources.sh` downloads MuPDF and DjVuLibre into `~/PBDEV/pdfdjvu`, the `build_*.sh`
   scripts build them for the reader and for the PC.

What stays on the first machine and is not needed to go on: the packages already built, the logs
taken from the reader, the books of the owner used by the bench.

## Building a package

    JOBS=4 bash <clone>/dev/build/build_package.sh <line> [clean|check]

`<line>` is `master`; it only names the build tree, the sources are those of the clone the
script lies in. The script copies the clone into the tree (`sync.py`), runs cmake and make in
`<tree>/pbpro5`, strips the binary, runs `updateReleases.sh pro5` and writes the checked package
`cr3-v<version>-pro5.zip` to `C:\Temp\cr3-opds-build\beta` (`CR3_OUT`). The first build of a tree
is a full one; later builds compile what changed.

The package sets up a reader that never had CoolReader as well as it updates one. Besides the
program it has `applications/CoolReader.app` and its icons `applications/icons/coolreader*.bmp`
(`data/common/applications`): the item of the Applications screen, which starts the program
without a book (the book read last opens). Since 0.0.9.0 a package has nothing of `system/config`
and nothing of `system/state`; the build script checks it. The file associations are set by the
program at its first start on a reader (`pbOpenWithFirstStart`, `cr3gui/src/pb_openwith.h`; the
marker `system/config/cr3/associations.set`) and taken out by *Reset the file associations*; the
entry of the item in the list of the firmware (`system/config/desktop/view.json`) is put in by the
program too (`cr3gui/src/pb_appitem.h`). Up to 0.0.8.7 the package had `system/Config/extensions.cfg`
and the switch `Cool Reader Selector.app`, which replaced the list of the reader with the lines of
other programs; `install.sh` and the program remove the switch.

`check` stops after the program is compiled and linked: no release archive and no package. It is
for the times the owner says "do not build a package" and the code for the reader still has to be
known to build. A line whose sources have the picture mode of PDF and DjVu is built with the
libraries of `<PBDEV>/pdfdjvu/arm/lib` when they are there.

Before a build: raise `CR_PB_VERSION` and `CR_PB_BUILD_DATE`, add the changelog entry.

Checks and install (Windows side, the reader connected by USB as drive `D:`):

    python -I dev/build/check_pkg.py <zip> <version> [text expected in the binary...]
    python -I dev/build/install_pkg.py <zip> D:/

`install_pkg.py` copies `system/bin` and `system/share/cr3` and compares every file. Ask the owner
to connect the reader before touching `D:`; never delete anything on the reader (he does that
himself); after the install give him exact steps with the names of the menu items in Russian.

The log of the program on the reader: *Настройки → Отладка* writes
`system/share/cr3/crlog.ini`; the log is `/mnt/ext1/cr3log.log`, drive root on the PC. It goes on
from one start to the next (a line `=== the log of a new start`, which also tells when the run before did not end by
itself); at 2 MB it becomes `cr3log.prev.log`. Timing lines start with `perf:`; lines `step:` tell the
memory, threads and open files of the program at its key moments, and
`python -I dev/tools/analyze_cr3log.py cr3log.prev.log cr3log.log` shows what grows from one
repetition of a scenario to the next, copies of the program, slow places and errors. The log must
never change what the program does.

## The PC bench

`dev/bench` builds the engine for the PC inside WSL and runs books through it: page images hashed
page by page, times of parsing, layout and drawing. It is how a change of the engine is proved
harmless (every page of every book the same) and how a speed-up is measured before a device sees it.

    bash dev/bench/bench2.sh books                    # copy the test books to ~/PBDEV/bench/books
    bash dev/bench/bench2.sh sync ng <name>           # tree <name> from the build tree of master
    SRCNG=clone bash dev/bench/bench2.sh sync ng <name>   # ... with the engine of the clone
    bash dev/bench/bench2.sh build ng <name>
    bash dev/bench/bench2.sh run ng <name> std|user [books...]
    bash dev/bench/bench2.sh compare ng <a> <b> std|user

- `bench2.cpp` is the bench program; environment switches `BENCH_*` (`BENCH_RELAYOUT`,
  `BENCH_PREPARE`, `BENCH_IMAGE`, `BENCH_SAMPLE` with `sample_report.py`, `BENCH_ELEMFACES`,
  `BENCH_DUMP`) are described at its top.
- It needs `~/PBDEV/bench/fonts`: a folder of TrueType fonts (the fonts of the reader).
- `dev/samples/lab.fb2`, `lab.epub`: laboratory books made by `dev/bench/make_lab_books.py`, with
  every element the engine lays out (tables with merged cells, lists, footnotes, verse, pictures
  inline and floating, the kinds of CSS selectors, 72 nested blocks, right-to-left text). They are
  generated, so they are free to share. The other books of the bench list (`ALLBOOKS` in
  `bench2.sh`: public domain books and the books of the owner) are not in the repository: put your
  own into `dev/bench/books/<any>/` or run the bench with the lab books only.
- `dev/bench/make_rtl_books.py <folder>`: sample books in Arabic, Hebrew and Persian and a mixed FB2
  (public texts). `BENCH_FACE`, `BENCH_ALLFONTS`, `BENCH_FALLBACK` choose the fonts, `BENCH_SELECT`
  draws a selection.
- `timeit.sh`, `prepare_test.sh`, `xdxf_test.sh`, `exp_elemfaces.sh`: narrower checks named in
  `CHANGELOG.md` next to the change they proved.

The device is 30 to 50 times slower than the PC of the bench (an image drawn in 10 ms on the PC took
285 ms on InkPad 4; a layout of 54 ms took 2.7 s).

## The tests

`dev/tests/filemgr/run.sh [ops|history|net|draw]` builds and runs the checks of the file manager in WSL: files
and folders, real books that open at their page after a move, FTP and WebDAV against `servers.py`, FAT32.

`dev/tests/ui` is an emulator of the reader: the real ARM program of the last build under `qemu-arm`, with
`fakeink.cpp` in the place of the firmware library, on FAT32 images. A script taps, types, waits and takes
pictures of the screen; the head of `run.sh` lists its commands and checks.

    build_package.sh master check                          # the program that is run
    bash dev/tests/ui/run.sh dev/tests/ui/manager.txt      # one script (as root in WSL)
    bash dev/tests/ui/suite.sh both                        # all scripts and formats, by day and at night
    bash dev/tests/ui/manual.sh FOLDER                     # the windows for the user manuals, in Russian and Ukrainian;
                                                           # then python -I dev/tests/ui/manual.py put FOLDER
    bash dev/tests/ui/suite.sh both skins                  # the windows on every skin, upright and turned (skins.py)
    bash dev/tests/ui/suite.sh day crawl                   # every row of the groups of the settings (crawl.py)
    bash dev/tests/ui/suite.sh day exits                   # a book opened and closed sixty times: a fault of the last moment is rare
    bash dev/tests/ui/suite.sh day pagework                # the next page of a PDF drawn by a thread: disturbed and ended at 24 moments

A run in the night mode fails when one of its pictures is light; a cover or a photograph is named in the script: `#light NAME`.
The last line of the set counts the taps by coordinates that the program has not answered at all: after a change of the look
they show what a script does not hit any more (the taps on a gray arrow are meant to do nothing).

The clock of the program is virtual there: it jumps over the time in which nothing is to be done, unless a thread of the
program lives. The set takes a minute by day, a minute at night, the skins half a minute.

- Results: `~/PBDEV/bench/ui/last-<script>`: `ui.log`, `program.log`, `shots/`, `after/` (the storage after
  the run). `CRLOG=TRACE` keeps the log of the program, `UI_SIZE`, `UI_DEPTH`, `UI_BATTERY`, `UI_NO_TOUCH`, `UI_CORES` (two) describe
  another reader. `PAPER=1`, `QUOTES=1`, `SCAN=1`, `FWLIB=1`, `DICT=1` (a dictionary), `NOTES=1` (books with footnotes), `PDF2=1`, `KINDS=1` (FB2 books that mark their notes in nineteen ways, `mknotes.py`) add books and a history to the storage (`library.sh`),
  `TEXTURES=1` pictures for the background of a page (`TEXTURES=big`: large ones too, of your own, `~/PBDEV/bench/textures`).
  `UI_COLOR=1` is a reader with a colour screen: every picture has a twin in colour, `NAME.ppm`.
  After a crash at the exit `program.log` has the addresses of the stack for `addr2line` (or `nm -C -n`).
- The menus, questions, messages and the keyboard of the firmware are stand-ins; its fonts, its flicker, the ghosts
  of e-ink and SMB are not covered. After a fix run the scripts it touches; the whole set once, before a package.
- `UI_EXTRA='window.status.line=1\n'` gives a setting to every run of the set. `UI_PERTURB=85` overwrites the memory the program frees: a
  use of it afterwards is seen at once.
- Two sets at a time need `UI_WORK` and `UI_PORT` of their own and no script in common: the second run of a script deletes the
  folder of the first one while it works. The keys of the catalog (`keys_opds`) want the usual port.
- The pictures are for the eye: look at them when the look of a window was changed.

The pictures of the skins are made by `python -I dev/tools/make_line_icons.py .`, the application icon by
`dev/tools/make_app_icon.py`.

## Rules of the owner

- He writes and reads Russian; code, comments, commit messages, changelog and this folder are English.
- Commit, push, tag and release only on his word, each time. A commit is one dense subject line
  ending with the version, no body.
- A device package is built and put on the reader only on his word, and only when everything he
  listed is done: every plug cycle wears the USB socket. No closing list of "not done yet".
- A feature comes with its strings in `cr3gui/po`, its section in the three manuals
  (`data/common/system/share/cr3/manual`), and its changelog entry.
- No diagnostic text on the screens of the program; diagnostics go to the log.
- Speed matters more than the beauty of the code: measure, keep what was computed, do heavy work
  ahead in the pause, avoid copies and virtual calls in pixel loops. After a feature works and is
  checked, a pass of optimisation with numbers from the bench.
- Settings: a group is a folder of the settings menu; a setting with two or three values is
  switched by a tap in place, a list is opened only for more values.
- Files are edited as files (no inline `sed`/`perl` rewriting); unit tests only when asked.
- Nothing is published to outside services without his word; his books and device logs are private
  and never go into the repository.

## The recorder

`dev/probe/build.sh` after a usual package makes `cr3-v<version>-engineer.zip`: the same program with `probe.cpp` between it and the
firmware (`--wrap` of the linker). It records only while `/mnt/ext1/system/cr3probe` exists: one text file a start (the lines are
explained at the top of `probe.cpp`) and raw pictures of the canvas after a window of the firmware opens. The same program runs in
the emulator with `APP=~/PBDEV/probe/app/cr3-pb.app UI_PROBE=1`, so the two records can be compared. Never published; the records have
names of books and stay out of the repository.
