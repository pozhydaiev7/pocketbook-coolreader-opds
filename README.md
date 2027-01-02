# CoolReader 3 for PocketBook — OPDS edition

[![Latest release](https://img.shields.io/github/v/release/pozhydaiev7/pocketbook-coolreader-opds)](https://github.com/pozhydaiev7/pocketbook-coolreader-opds/releases/latest)
[![License: GPL v2](https://img.shields.io/badge/license-GPL%20v2-blue.svg)](LICENSE)

A fork of [blchinezu/pocketbook-coolreader](https://github.com/blchinezu/pocketbook-coolreader) (0.0.6-17-62.1)
for PocketBook readers on firmware 5.x and 6.x.

## Features

What this version has over the CoolReader it comes from:

- **New firmware:** runs on the current firmware of PocketBook, 6.11 included.
- **New engine,** CREngine 3.2.59: book layout closer to the original, faster page turns and opening. DOCX, ODT and FB3 books are added.
- **PDF and DjVu:** as in the original, or as an ordinary book in your own font, with the dictionary and search (when the file has text). Pages are zoomed from 50 to 500 % in the reading menu or with a pinch.
- **Night mode for everything:** the menus, the settings and all the other windows are dark together with the page.
- **Page background:** old paper, cloth, wood or a picture of your own under the text of a book, as strong as you like.
- **File manager** with two panels, covers, favourites and recent books; it copies and moves books together with their reading place, and a cross goes back to the book from any folder.
- **Network folders:** FTP, WebDAV and shared folders of Windows.
- **Books sent over Wi-Fi** from a phone or a computer through a browser, without a cable.
- **OPDS catalogs:** find, download and read books right on the reader, from your own Calibre library too.
- **StarDict and XDXF dictionaries,** a word looked up in several dictionaries at once.
- **Reading position sync** with KOReader and other readers.
- **Reading statistics:** by book, by day, by month and for all time.
- **The way back after a jump.** After a link, the slider, the contents, a bookmark or a citation a button at the bottom of the page leads back to where you were reading; the pages are turned as usual meanwhile.
- **Footnotes at the bottom of the page** in EPUB, not only in FB2, **or over the page:** a tap on the mark of a note shows its text in a window.
- **Colour on colour screens:** covers, illustrations, PDF and DjVu, and a color of your choice for the text.
- **Right-to-left books:** Arabic, Hebrew and Persian, with pages turned from right to left.
- **Contents** with levels that fold and a search of a chapter by its name, **bookmarks** with names, **citations** selected with a finger, with your comments.
- **Illustrations on the whole screen:** a long tap on a picture opens it, enlarged up to 8 times, moved with a finger and turned.
- **Search results as a list:** every place found, with a piece of its text, the chapter and the page.
- **A renamed book file** opens where the book was left.
- **Main menu** you can set up for yourself; on screens of 7 inches and more it opens over the page, and so do the settings.
- **Works without a touch screen too:** every window can be used with the keys alone.
- **Update from the program:** any version can be chosen, and the previous one comes back if the new one does not start.
- **Its own icon** on the *Applications* screen.

It also has the changes of the community build 0.0.6-17-62.2 by sergkv12
([4pda](https://4pda.to/forum/index.php?showtopic=886480&st=2420#entry76669650)). More details are below.

Tested on **PocketBook 743G (InkPad 4)** with firmware **U743g 6.11.1683**; the colour on
**PocketBook 700 Era Color** with firmware **U700k3.6.10.2359**.

--------------------------------------------------------------------------------

## What's new in this fork

### CREngine 3.2.59

Since 0.0.7-opds the program is built on CREngine 3.2.59-1 (official CoolReader, 2026) with the PocketBook port
of [dderugin/pocketbook-coolreader](https://github.com/dderugin/pocketbook-coolreader), instead of CREngine 3.1.2 of 2014.

- **Page layout by CSS:** tables, floats, borders and margins of a book are drawn as its stylesheet asks.
- **More formats:** DOCX, ODT and FB3 books.
- **Illustrations on the whole screen** (since 0.0.9.2): a long tap on a picture of a book opens it; the panel enlarges it up to 8 times, fits it and turns it by a quarter, a finger moves it.
- **Search** (since 0.0.9.2): a panel on the page while a search is on, and a list of the places found with a piece of the text, the chapter and the page; in books, PDF and DjVu.
- **Chapters** (since 0.0.9.2): a chapter is found by a part of its name in a long contents, and a tap zone can go to the next or the previous chapter.
- **Right-to-left books** (since 0.0.9.1): Arabic, Hebrew, Persian and other languages written from right to left, with joined letters, vowel marks and mixed lines. A swipe to the right turns their pages forward, and the tap zones change sides (*Control settings → Right-to-left books*).
- **Font weight** from 300 to 900, *Letter spacing in justified lines*, hyphenation dictionaries in the format of the new engine.
- **Speed:**
  - the page is written straight to the screen canvas of the firmware instead of the firmware call `Stretch()`, which took 88 ms of the 145 ms of a page turn on InkPad 4;
  - the touch menu opens in 45–56 ms instead of 132–220 ms;
  - glyph, skin and paragraph caches, faster parsing of EPUB, a faster start;
  - since 0.0.7.1: the next page is drawn in memory while a page is read, so a page turn only shows it (*Display settings → Prepare next page*, on by default).
- **Wait icon** while a big book is laid out again; taps made meanwhile are dropped.
- Reading positions and bookmarks of the earlier versions are converted. A book is laid out again at its first opening: the cache files of the old engine are not used.

### PDF and DjVu

Since 0.0.8-opds.

- **The file as it is.** A PDF or a DjVu, also one inside a zip, is shown page by page as the file has it: the view for scanned and photographed books. You choose the scale (whole page, page width, the content without the margins, or automatic, where every page is levelled by itself, which helps with crooked scans) and the way the pages are turned (a page at once, by frames, or as a ribbon).
- **The file as a book** (a large one shows its first page, the percent and a cross while it is prepared). A PDF with text and a DjVu with a text layer open as an ordinary book: in your font and size, with hyphenation, the dictionary, citations, bookmarks and search. Headings, the contents, tables, pictures and footnotes are carried over; running titles and page numbers are left out. The book is made when the file is opened for the first time, which takes a while for a big file; after that it opens at once.
- **From one view to the other.** The first item of the main menu, *View as the original* or *View as a book*, changes the view and keeps your place. The same can be put on a tap zone.
- **Everything a book has.** In the original view the tap zones, the touch menu, the status line, the contents, bookmarks, *Go to page* and the dictionary (tap a word of the page) work as in a book. The main menu has the same rows; those that cannot work over a picture of a page are gray.
- **Night mode and gestures over the pages** (since 0.0.8.4). With *Display settings → Inverse display* on, the pages are shown inverted with their status line, as the page of a book is; the photographs and drawings of a PDF stay as they are, a cover or a photograph that takes the whole page too (since 0.0.9.3). A vertical swipe sets the front light as over a book (*Control settings → Front Light Swipes*); *Forward by 10 Pages*, *Back by 10 Pages* and *Toggle status bar* of a tap zone or a key work as over a book; *Book info* has the sections of a book.
- **Search over the pages** (since 0.0.8.1). A PDF with text and a DjVu with a text layer are searched in the original view too: the places found are shown on the page, and a panel under it leads to the previous and to the next one.
- **A frame for the odd and one for the even pages** (since 0.0.9.3). *Set the frame* sets one frame for all pages, or, with *Separate*, one for each: for scans whose margins are not alike on them.
- **A line where the last screen ended** (since 0.0.9.3): *Settings → PDF and DjVu settings*, for pages turned by frames or as a ribbon.
- **An orientation of their own.** *Settings → PDF and DjVu settings → Orientation of the pages*: for example scans in landscape while books stay upright.
- *Settings → File associations* gives any kind of file back to the reading program of the firmware.

### Colour screens

Since 0.0.8.7-opds.

- **Found by itself.** On a reader with a colour screen (the screen of the firmware has 24 bits a pixel) covers, the pictures of a book and the pages of a PDF or a DjVu that have colour are shown in colour. A reader with a gray screen works as before.
- **The screen** follows KOReader: an area with colour gets the colour adjustment of the firmware and its high quality update, a page of text the usual fast one.
- **The setting:** *Display settings → Color on a color screen*, on by default; the row is there only on a colour reader.
- **On a colour reader** a book is closed with the page on the screen, a second book opened from the library starts its own CoolReader, and the library of the reader does not show how far a book opened in CoolReader was read: the firmware of PocketBook 700 Era Color did not open its library after some exits otherwise. The place in the book is kept by CoolReader.

### File manager and network folders

Since 0.0.9.0-opds.

- **Its own icon.** CoolReader is on the *Applications* screen among the other applications and can be put on the home screen. It opens the book read last, or the file manager when the program was left there. At its first start it puts itself first in the file associations; *Settings → File associations → Reset the file associations* gives them back to the firmware.
- **The file manager** opens by the folder icon right of *Home* in the touch menu: the reader's memory, the SD card, favourite folders and recent books, with covers, titles and authors, how far a book was read; books are opened, their information shown, deleted, folders put in the favourites. It has two panels, a strip at the right edge shows the other one: marked books, files and whole folders are copied, moved, renamed and deleted between folders of the reader, the SD card and servers, and a book moved inside the reader keeps its place and bookmarks. *File manager settings* hold the view, the covers, the sorting and the first screen.
- **Search of books** (since 0.0.9.3): *Find a book* on the first screen of the manager, or the magnifier at the right edge of a folder. By words of the title, the author, the series or the file name, in a folder with everything in it or in the whole storage.
- **Network folders:** FTP, WebDAV and SMB 2/3, added on the first screen of the manager. Books are opened from them, downloaded to the reader and sent from it. *Anonymous connection* is on for a new folder; turned off, it shows the login and the password.

### Books sent over Wi-Fi

Since 0.0.9.0-opds.

- *Settings → Wi-Fi transfer settings → Start the Wi-Fi transfer* makes the reader a small web server in the home network: the screen shows an address like `http://192.168.1.20:8080` and its QR code. Files chosen or dropped on that page in a browser of a phone or a computer are sent at once.
- No password and no limit of kind or size; at least 200 MB of the reader are always left free. While the transfer is on, the reader does not sleep; it stops by its button, when the program is left, or after the time set without files.

### Reading position sync

Since 0.0.8-opds.

- The place where you stopped is kept on a KOReader sync server and taken by your other devices: KOReader on a phone, a computer or another reader, or CoolReader on another PocketBook. The file must be the same on all of them.
- *Settings → Reading position sync settings*: the switch (off by default) and *Server and login...*. The server of KOReader is set from the start; a server of your own works as well (Calibre-Web-Automated, Kavita, korrosync). You can register right from the reader.
- The place is sent when you close the book or leave the program and asked for when you open it. A newer place from another device is offered with a question. Without Wi-Fi the place is kept and sent later.

### Contents and main menu

Since 0.0.8-opds.

- **Levels that fold.** A long contents list opens with its first level and the branch you are reading; a tap on the triangle opens or closes a branch. *Display settings → Contents: levels closed* shows every level as before. A book without a contents list gets one made of its headings. *End* is the last entry of every contents list.
- **Windows in the night mode.** With *Inverse display* on, all the windows of the program are dark: the contents (since 0.0.8.4), and since 0.0.9.3 the menus, the settings, the file manager, the catalogs, the statistics. Covers stay as they are. A book that sets a white background in its styles is dark too.
- **Main menu of your own.** *Control settings → Main menu*: choose what each of its items does.
- **OPDS catalogs with a login.** A catalog closed by a password (a Calibre library, for example) opens with the login and the password set in its card.
- **Bookmark names** (since 0.0.8.2). A bookmark set from the list of the bookmarks gets a name typed on the keyboard, shown in the list; *Bookmark name* of the menu of a long press changes it. A page has one bookmark, and a ribbon at its top right shows it; one tap zone or key sets the bookmark and takes it off (since 0.0.9.4).
- **One CoolReader for all books** (since 0.0.8.2). A book opened while CoolReader waits in the background is taken by that CoolReader, as KOReader does, instead of a second copy of the program.

### Program update

*Settings → Program update* installs a newer version from the [releases](https://github.com/pozhydaiev7/pocketbook-coolreader-opds/releases) of this repository.

- **Check for updates** asks GitHub now. **Check automatically** (on by default) does it at every start of the program, only when Wi-Fi is connected already; a version answered with *Not now* is not announced again.
- **The card of a version** shows its date, size and release notes in the language of the interface. The download starts only after a *Yes*. Its screens are leafed as the pages of a book: by the tap zones and, when your books are leafed by swipes, by swipes (since 0.0.8.3).
- **Choose a version:** any published version can be installed, an older one too.
- **Test versions:** a switch that also offers alpha and beta versions (pre-releases).
- **Checks:** the package is checked by its size, SHA-256 and contents before it is installed.
- **Your files are kept:** settings, reading history and statistics are never touched; the book cache, your fonts and every file you added to `system/share/cr3` are carried over.
- **Rollback:** when the new version does not start, the launcher brings the previous one back.

Release notes are written in English; a section under the heading `## Русский` or `## Українська` is shown instead to an interface in that language.

### Page numbers of the paper book

- **An EPUB with the publisher's page list** (since 0.0.9.3) shows the pages of the printed edition in the status line and in the reading menu, and *Go to page* takes them: *Page settings → Status line settings → Page numbers of the paper book (EPUB)*.

### Citations

- **Text selected by touch** in the citation window: the first tap takes a word, the second one the text up to another word, the next ones move the nearer end; or drag from a word to a word.
- **Buttons** *A*, *A+*, *A−*, *C+*, *C−* add or remove a paragraph or a sentence at a tap; the arrows move a bound of the selection.
- **List of citations:** a tap on a citation offers *Go to*, *Edit* and *Delete*; the first row starts a new citation. An edited citation keeps its type, comment and place in the list.
- **Citations of all books** (since 0.0.9.3): the second row of that list. The books that have citations, the citations of each, the whole text of one, and the way to its place in the book. All of them can be saved to one text file. The citations of a book that is no longer on the reader stay.
- **A comment to a citation** (since 0.0.9.4): a long tap on the tick of the citation panel saves the citation and asks for the comment; *Comment* in the menu of a citation writes or changes it later. It is shown in the lists and saved to the text file.

### OPDS catalog browser

Browse an online library, search it, download a book and open it in the reader, without leaving CoolReader.

- **Catalogs:** [Flibusta](https://flibusta.is/opds) is always in the list (its address can be changed to a mirror, it cannot be deleted); any other OPDS catalog can be added with its address and name.
- **How to open it:**
  - the catalog icon in the touch quick menu (tap the centre of the page) opens the default catalog, or the list of catalogs when none is the default;
  - *Settings → OPDS catalog settings* shows the list: open a catalog, add one, or edit them (name, address, default catalog, delete);
  - *Other catalog…* in the catalog menu switches catalogs.
- **Navigation:** the arrow at the caption and the first row of every screen go one level up; from the catalog start page, back to the book.
- **Catalog sections and search.** Search is two-step, as the catalog serves it: first choose authors or books, then the result list.
- **Book lists.** Each book takes two lines, title and author, in a compact font.
  - The screens are turned with the arrows of the title; the next part of the catalog is loaded on demand.
  - The row *Catalog menu* opens the catalog menu: back, search, catalog start page, catalog address, close.
- **Book screen.** It shows:
  - the full title and author; tap it to open the description screen (title, author, genres, year, format, language, size, series and the description);
  - *Download and open* for every format the catalog offers, best first: FB2.ZIP, EPUB, MOBI, RTF, TXT, HTML, DOC, CHM;
  - links to other books by the author and in the series.
- **Downloads.**
  - Books are saved to `/mnt/ext1/Books/Flibusta` and opened right away.
  - The current book's position is saved first.
  - A download that turns out to be an HTML error page is rejected.
  - The book appears in the PocketBook library at once: the reader starts the firmware library scanner in the background. Firmware without the scanner lists it after the next USB connection or reboot.
- **Any skin.** The catalog works with every interface skin, including `default` and `pb62x`.
- **Network.** If Wi-Fi is off, the reader asks the system to connect. Requests time out instead of hanging.
- **Settings in `cr3.ini`:**
  - `cr3.pocketbook.opds.catalog.<N>.name` and `.url` — the catalogs by number, 0 is Flibusta; `cr3.pocketbook.opds.default` — the number of the default catalog plus one, 0 for none;
  - `cr3.pocketbook.opds.dir` — the download folder.

### Firmware 6.11 support

On firmware 6.11 the earlier CoolReader builds do not start: the firmware no longer ships `libpng12.so.0`. This fork changes two things:

- **libpng, libjpeg-turbo, FreeType and zlib are linked statically.** They are built from `thirdparty/` with `-Wl,--exclude-libs,ALL`, so the reader does not export them. The firmware's `libinkview` keeps using its own libraries.
- **The launcher** (`system/bin/cr3-pb.app`) exports `GLIBC_TUNABLES=glibc.rtld.execstack=2`. This is the workaround for the 6.11 rule against system libraries that request an executable stack; KOReader hit the same rule ([koreader#15720](https://github.com/koreader/koreader/issues/15720)). Older firmware ignores the variable.

The binary needs only `libinkview`, `libcurl` and the C/C++ runtime from the firmware, so it also runs on the earlier 6.x firmware.

### StarDict and XDXF dictionaries

Besides the PocketBook `.dic` dictionaries (read by the firmware), CoolReader reads StarDict and XDXF dictionaries itself. All of them are in one list; StarDict and XDXF dictionaries have their type after the name, because the firmware reader cannot use them.

- **Where:** `system/dictionaries` on the reader (or on the SD card), the same folder as the `.dic` files. Unpack each dictionary into a folder of its own there, or put its files straight into `system/dictionaries`.
- **StarDict files:** `*.ifo`, `*.idx` or `*.idx.gz`, `*.dict` or `*.dict.dz`, and optionally `*.syn` (word forms: *домами* finds *дом*).
- **XDXF files:** a plain `*.xdxf` file (XDXF 1 or 2), easy to edit in a text editor. Every `<k>` of an article is a key; the name comes from `<full_name>` or `<full_title>`, otherwise from the file or folder name.
- **Articles:** plain text, HTML, Pango and XDXF markup; bold, italic and colors are kept.
- **Limits:**
  - at most 200 StarDict and XDXF dictionaries are looked for;
  - the first lookup in a dictionary loads its index into memory, which stays there until CoolReader exits.
- **Dictionary settings** (*Settings → Dictionary settings*):
  - *Dictionary window*: away from the selected word, at the top or at the bottom of the screen;
  - *Word search*: *With nearest words* (a word that is not in the dictionary opens the list of the nearest words) or *Exact* (only the article of the word itself, otherwise "word not found");
  - *Search keyboard* (touch devices only): the keyboard of CoolReader (the English, Russian and Ukrainian layouts of the firmware keyboard), which follows the night mode, or the firmware keyboard. Without a touch screen the firmware keyboard is always used.
- **Selected dictionaries:** the first row of the dictionary list. With it, both a tap on a word and the search look the word up in the dictionaries checked under *Check dictionaries…*, up to 5, of any kind; with none checked, nothing is looked up. The articles of different dictionaries are separated by a line, each with a small subtitle naming the dictionary; a word found through a word form also names the dictionary word.

Free StarDict dictionaries: [FreeDict](https://freedict.org/downloads/) (choose the StarDict format), [Wiktionary dictionaries by Vuizur](https://github.com/Vuizur/Wiktionary-Dictionaries).

### Reading statistics

CoolReader records how long every page stays on the screen and shows reports, as the statistics module of KOReader does.

- **How to open it:** the chart icon in the touch quick menu, or *Settings → Reading statistics*.
- **What counts as reading:**
  - a page shown for less than 5 seconds was only turned over and is not counted;
  - more than 2 minutes on one page counts as 2 minutes (the reader went away or the device slept);
  - standby and exit stop the clock.
- **This book:** reading started and finished, reading days, pages read of the total (a font size change is taken into account), total time, estimated time to finish, average time per page and per reading day, reading time of each day.
- **Today, this week (from Monday), this month, this year, all time, or any period** (`dd.mm.yyyy-dd.mm.yyyy`): pages and words read with the averages per reading day and per day of the period, books read, books read to the end, total time, reading time by days and by books.
- **All books:** every book with its total reading time; a tap opens the book report.
- **The log:** `system/state/cr3/cr3stats.txt`, a text file with one line per page. It is kept by updates; delete it to start over.

### Contents and rotation

- **Old contents mode** (*Display settings → Use new TOC menu* off): a plain touch list of chapters with indents and page numbers, for every skin. The firmware contents window used before crashes on firmware 6.11.
- **Auto rotation:** with *Control settings → Rotate → 360°* (the default), CoolReader reads the G-sensor while the book is on the screen and turns the page by 90 degrees when the reader stands on a side edge, for example when reading lying on one's side. Firmware 6.11 does not send rotation events to CoolReader, so it asks for the orientation itself, twice a second; only CoolReader is rotated.

### Skins

The package has the FW5 touch skins pb618fw5 (758×1024), pb626fw5 (758×1024), pb631fw5 (1072×1448), pb700fw5 (1264×1680), pb740fw5 and pbXfw5 (1404×1872; pbXfw5 has smaller fonts), plus the older `default` and `pb62x`. Every FW5 skin has the catalog and statistics icons in its own style, the TOC with page numbers and the larger dictionary toolbar. Without a chosen skin, CoolReader takes one by the screen size.

### Changes from the 0.0.6-17-62.2 community build

That build was published as a binary only. Its changes are re-implemented here from the description:

- **pb740fw5 skin** for 1404×1872 screens (InkPad 4 and others), with the touch quick menu, the new TOC and partial screen updates.
- **Cite toolbar.** Every button works by touch, and there are new *Up* / *Down* buttons.
- **Dictionary:**
  - tapping a word in the list selects the right entry;
  - the exact-match lookup is disabled;
  - the list shows as many lines as fit in the window.
- **Bigger elements on high-density screens:** settings menu fonts, the page counter of the touch menu and the battery icon.
- **Page margins** up to 350.
- **Data files** from that build: `keymaps.ini`, `dict.css` and the Russian manual.

### Other changes

- **Debugging.** Logging is off by default. *Settings → Debugging* turns the log on and off on the device, with the level *Info* or *Error*. The log is `/mnt/ext1/cr3log.log`; it goes on from one start of the program to the next, and its older half is `cr3log.prev.log` (2 MB each at the most). Turning the debugging off deletes both.
- **The font of the menus** (since 0.0.9.4): size and style, in *Font settings*. The size stays within what can be read and what fits the screen.
- **Font chosen by a sample** (since 0.0.7.1): the lists of the font face, the font size and the font weight have a sample under them, a sentence with every letter of the alphabet drawn with the value tapped. The value chosen is set when the list is left.
- **Text windows** (the manual, *Key functions*, *Book information*): pages are turned by the tap zones and swipes of the book.
- ***Document embedded fonts*** turned off also drops the font family named by the styles of a book, so the text is drawn with the chosen font.
- **Manuals** in Russian, Ukrainian and English.
- Russian and Ukrainian translations for all new strings.

See [CHANGELOG.md](CHANGELOG.md) for the full list.

--------------------------------------------------------------------------------

## Install

### An update: the reader has CoolReader

- **From the program** (0.0.6-17-67-opds-alpha18 or later): *Settings → Program update → Check for updates*, then install. Settings, reading history, your fonts and the file associations are kept; nothing else is needed.
- **By USB** (an older version, or no network): download `cr3-v<version>-pro5.zip` from the [latest release](https://github.com/pozhydaiev7/pocketbook-coolreader-opds/releases/latest), connect the reader, copy the folders `system` and `applications` of the archive to the root of the reader's storage, replacing the files, and restart the reader. The folder `system` of the reader is hidden: turn on the hidden files in the file manager of the PC. To be able to roll back, first save `system/share/cr3` and `system/bin/cr3-pb.app` of the reader.
- If the menu still looks like the old 3×3 grid after an update from an old version, choose the skin: *Settings → Display settings → Skin → pb740fw5.cr3skin*.

### A new install: the reader never had CoolReader

1. Download `cr3-v<version>-pro5.zip` from the [latest release](https://github.com/pozhydaiev7/pocketbook-coolreader-opds/releases/latest).
2. Connect the reader by USB and copy the folders `system` and `applications` of the archive to the root of the reader's storage. The folder `system` of the reader is hidden: turn on the hidden files in the file manager of the PC.
3. Disconnect USB and restart the reader.
4. Start CoolReader once: the item *CoolReader* of the *Applications* screen. At its first start it puts itself first in the file associations; from then on a tap on a book opens FB2, EPUB, TXT, RTF, HTML, PDF and DjVu in CoolReader. The reading program of the firmware stays in the menu of a long tap, *Open with*.

What the archive brings besides the program:

- `applications/CoolReader.app` and its icon `applications/icons/coolreader*.bmp`: the item *CoolReader* of the *Applications* screen. It opens the book read last; the program names its icon to the firmware (`system/config/desktop/view.json`, firmware 6).

The archive has nothing of `system/config`: the file associations of the reader (`system/config/extensions.cfg`), with the lines of other programs, `cr3.ini` and the other settings are kept. Up to 0.0.8.7 the archive had the file associations and the switch `Cool Reader Selector`, which replaced the list of the reader; the switch is removed by the install and by the program.

To take CoolReader out of the file associations: *Settings → File associations → Reset the file associations*. Then delete the folders of the program, and the reader is as before the install.

To roll back, restore the files saved before the update by USB.

The package is the `pro5` build, for PocketBook devices on firmware 5.x and 6.x. Only this target is built and tested in this fork.

--------------------------------------------------------------------------------

## Build

The toolchain is [blchinezu/pocketbook-sdk](https://github.com/blchinezu/pocketbook-sdk) (`SDK_481`, gcc 4.8.1, glibc 2.9). It runs on any x86-64 Linux, including WSL 2 on Windows. [dev/README.md](dev/README.md) is the full guide: a new machine from scratch, the package, the install on a reader, the PC bench.

```bash
sudo apt-get install build-essential cmake gettext zip unzip rsync python3 curl git
git clone https://github.com/blchinezu/pocketbook-sdk ~/PBDEV
git clone https://github.com/pozhydaiev7/pocketbook-coolreader-opds.git ~/cr3   # any folder; on Windows the clone may stay on the Windows side

# 1. configure the build tree and compile the program (about ten minutes the first time)
JOBS=4 bash ~/cr3/dev/build/build_package.sh master check
# 2. MuPDF and DjVuLibre for the reader: the release archives, checked by their sha256, built against the tree of step 1
bash ~/cr3/dev/pdfdjvu/fetch_sources.sh
JOBS=4 bash ~/cr3/dev/pdfdjvu/build_libs_arm.sh master
# 3. the package, with PDF and DjVu
JOBS=4 bash ~/cr3/dev/build/build_package.sh master
```

The package `cr3-v<version>-pro5.zip` is written to `/mnt/c/Temp/cr3-opds-build/beta` (set `CR3_OUT` for another folder); the build tree is `~/PBDEV/sources/cr3-line-master`. Later builds compile only what changed. Without step 2 the package is built without PDF and DjVu.

### OPDS parser test

The catalog parser builds on the host and comes with saved Flibusta feeds:

```bash
cd cr3gui/src/opds/test
g++ -std=c++11 -Wall -I.. opdsfeed_test.cpp ../opdsfeed.cpp -o opdsfeed_test && ./opdsfeed_test
```

--------------------------------------------------------------------------------

## Source layout

    cr3gui/src/opds   - OPDS feed parser (opdsfeed.*), catalog browser UI (opdsbrowser.*), touch lists (opdsmenu.*)
    cr3gui/src        - CR3 GUI for e-ink devices, PocketBook frontend in cr3pocketbook.*
    crengine          - CREngine, the DOM/XML/CSS e-book rendering library
    thirdparty        - third-party libraries (libpng, libjpeg-turbo, freetype, zlib, cJSON are built from here)
    tinydict          - .dict dictionary support
    data              - files packaged with the reader (launcher, keymaps, manuals, css)
    tools             - toolchain and configuration files
    dev               - development guide, build and install scripts, the PC bench, PDF and DjVu tools

--------------------------------------------------------------------------------

## Credits

- **CoolReader 3 and CREngine:** Vadim Lopatin ([buggins/coolreader](https://github.com/buggins/coolreader)).
- **PocketBook port of CREngine 3.2.59 and the updated bundled libraries:** Dmitrij Derjugin ([dderugin/pocketbook-coolreader](https://github.com/dderugin/pocketbook-coolreader)).
  The picture viewer, the list of search results, the search of a chapter in the contents, the actions "Next Chapter" and "Previous Chapter" for tap zones
  and the book known under another file name are made after the same features of his fork, written anew for this program.
- **PocketBook port:** pkb ([sourceforge](https://sourceforge.net/p/crengine/crengine/ci/pocketbook-port/tree/)).
- **PocketBook fork 0.0.6-17-62.1:** blchinezu ([blchinezu/pocketbook-coolreader](https://github.com/blchinezu/pocketbook-coolreader)) and its contributors.
- **Community build 0.0.6-17-62.2 and the pb740fw5 skin:** sergkv12 ([4pda](https://4pda.to/forum/index.php?showtopic=886480)).

The upstream feature list, discussion and translation links are in the
[original README](https://github.com/blchinezu/pocketbook-coolreader#readme).

## License

All source code, except the `thirdparty` directory, is provided under the terms of the
GNU GPL, version 2 or (at your option) any later version (see [LICENSE](LICENSE) and the headers
of the source files). The libraries in `thirdparty` keep their own licenses. The page backgrounds
`tx_*` and `bg_*` in `data/common/system/share/cr3/textures` are those of [CoolReader for Android](https://github.com/buggins/coolreader), under the same
license.

Since 0.0.8 the program shows PDF files with [MuPDF](https://mupdf.com/)
(GNU AGPL, version 3) and DjVu files with [DjVuLibre](https://djvu.sourceforge.net/) (GNU GPL,
version 2 or later). Their sources are not in this repository: `dev/pdfdjvu/fetch_sources.sh`
downloads the unchanged release archives by their checksums. A program built with them is
distributed under the terms of the GNU GPL, version 3, together with the GNU AGPL, version 3,
for the part that is MuPDF.

The OPDS browser is a generic client. The default catalog address is only a preset. You are responsible
for complying with the copyright law of your country when you download books.
