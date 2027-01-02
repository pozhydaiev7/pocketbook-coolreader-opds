# Changelog

## 0.0.9.5-opds-alpha3 — 2027-01-02

The night build of everything since 0.0.9.4-opds: alpha1 and alpha2 were commits only.

- **The same book tapped again right after "Close book" left the program without its name** (`pbQuitForegrounded`, `pbInstancePublish`): the program
  stayed, as it should, but the next book was opened by a second copy beside it. Possible before for 0.15 s; since alpha2 for as long as the place is
  on its way to the sync server, up to 8 s. The program names itself again. Emulator: `syncback`.

## 0.0.9.5-opds-alpha2 — 2027-01-02

Work for the second core, which stood idle, asked for by the owner: only what can be shared out safely, and only where it is felt. The
book of a PDF was measured on InkPad 4; **the rest has not run on a reader yet**.

- **The book of a PDF is made by as many threads as the reader has cores** (`pbPdfToBook`, `readPages`, `PagePart`, `Translator::take`,
  `cr3gui/src/pb_pdftext.cpp`; `pbWorkThreads`, `pb_cores.h`). InkPad 4, two cores: 300 pages of text 6.5 -> 3.7 s, 80 pages with photographs 9.1 -> 5.3 s.
  - Every reader of pages has a context of MuPDF, the document opened once more and a file of pictures of its own. What a page gives is
    kept by itself and put together in the order of the pages; the numbers of the pictures are given then.
  - The one thing that goes from a page to the next, whether the page before is a list of entries hanging out (`findStyle`), is not known to a
    reader that begins in the middle: a page it makes a difference for is read once more when it was taken wrong.
  - MuPDF keeps the context a JPEG 2000 picture is unpacked for in a variable of the whole program (`load-jpx.c`): all contexts have a common
    lock for it now (`pb_mupdflocks.h`).
  - Less memory, fewer threads: 60 MB are counted for each, 150 MB stay free. The store of the library is 32 MB for every reader: with half of it a
    file with a large picture under every page took longer by two threads than by one.
  - Checked on the PC: 22 files by 1, 2 and 4 threads, gray and in colour, the same book byte for byte as before the change, but for one file (the next item);
    9 files under the thread sanitizer, no message.
- **Formulas in the cells of a table had a link to nothing** (`gather`, `takeLine`): a space was put behind the number of the picture (`#i379 `). Books
  made before keep the fault: their version is not raised, which would lose the places in all of them.
- **The next page of a PDF or a DjVu shown as its pages is drawn by a thread** (`PbPageWindow::Work`, `takeWork`, `Look`, `pb_pageview.cpp`). The program drew
  it itself in the pause after a page turned, and answered nothing for 0.2 to 2.5 s. The document belongs to one of the two at a time: the window gets at it
  through `Document`, which waits for the thread first. Menus, Home and the status line do not wait: the number of pages, whether the page has text, and
  the places of the pages on the ribbon are known without the document.
  - The reader sleeps between the events and a thread sleeps with it: one stood still for 13 s. A hard timer of 200 ms while it works keeps it at full speed.
  - On a reader with one core the page is drawn as before.
- **"Close book" and another book opened do not wait for the sync server** (`PbKosync::pushBeside`, `pushedBeside`; `pbQuitEnd`). The place was sent
  before anything else was done: 0.4 to 0.8 s, and 5 s with a server that does not answer. It is written to a file first (`system/state/cr3/kosync.sending`), then
  sent by the thread of the sync, and the file goes; after "Close book" the program stays behind the home screen for it, 8 s at most. What was not
  sent goes to the queue, at the next start at the latest. (Not kept in the queue from the beginning: that is in the settings, which are not this copy's any
  more after "Close book", and a place that was sent would be sent again over a newer one.)
- **The cache file of a new book is written in pieces of 50 ms and not of 150** (`PB_CACHE_SLICE_MS`): a tap waits no longer than that, or than the one piece
  that is begun. For it `ldomDocument::saveChanges` does not write a part once more when the time was over just as it was written; the last part,
  on a storage slower than the piece, would have been written again and again for ever.
- `cr3.pocketbook.cores` in `cr3.ini`, not in the menu: 0 all by one thread, 1 the book alone, 2 the pages alone, 3 both (as it is without the line).
- **Looked at and left**: the layout of a book (the fonts, the work buffers and the counters of the engine belong to one thread; a process beside it would
  give 15 to 20 % and both would write the cache file); parsing, styles, the drawing of pages, the search; the history and the statistics (a record could be lost);
  the book of a DjVu (1.7 of the two cores are at work already).
- Emulator: two cores as in the reader (`UI_CORES`), `pagework` (the thread of the pages disturbed and ended at 24 moments), `syncclose`, `synctwo` (a slow and a
  dead sync server).

## 0.0.9.5-opds-alpha1 — 2027-01-02

Issue 7 of the repository, and what the owner saw while it was looked into. Measured on InkPad 4 before the work (80 pages of a PDF
with photographs 13.4 s, a DjVu of 120 pages 22.0 s); **not run on a reader yet**.

- **A large PDF or DjVu stopped the program while its book was made** (a tester: ten minutes for a DjVu of 30 MB, and once the program was
  gone; the owner: a DjVu hung, Home was pressed, and the program was gone without a line about it). The work was done by the program
  itself, which answered nothing meanwhile. It is done by **a process of its own** now (`pb_bookmaker.h`): the program started once
  more with `--make-book`, which tells how far it is through a pipe, takes the blame when memory runs out (`oom_score_adj`) and dies with
  its parent. To stop it is to kill it, 10 to 15 ms on InkPad 4.
  - Ready within three seconds (`PB_BOOK_SOON_MS`): opened as ever. Longer: the first page of the file, pale, and a window with the sign of a
    long work, the percent, the time left and a cross (`WaitWindow`).
  - The cross while a file is being opened: the book that was open before, or out of the program. Over the pages of the file ("View as a
    book"): back to the same page. Home, another book, the end of the program: the work is stopped; the same file again begins it anew.
  - Until the book is there nothing counts as open (`pbNothingOpen`): no history, no page for the firmware, no last book.
  - The book is written as `.new` and gets its name when it is whole; what a stopped work has left is swept away. A file no book can be made
    of is shown as the original from then on.
- **The pictures of such a book are packed as plain JPEG** (`pb_jpegpack.h`). MuPDF writes a progressive one: the same pixels, several times
  slower (5.4 s of the 13.4); the file of the book is 5 to 15 % larger for it. On the PC a PDF of 70 MB 1.73 -> 1.19 s, DjVu files of 30 MB 4.9 -> 3.5
  and 5.6 -> 4.1 s, the text and every pixel of the pictures the same (11 files). Two pages of a DjVu are decoded ahead and not one: 22.0 -> 19.8 s on InkPad 4, the same book.
  - Tried and not taken: a light copy of the file made first (longer than the book itself), JPEG decoded straight to gray (a few hundredths,
    other pixels), fewer looks at the pages of a DjVu (may lose a picture), the library djvu-rs 1.0.0 (slower on pages of text).
- **The way back after a jump** (issue 7): a plate "To page 123" with a cross at the bottom of the page (`pb_returnbar.h`). After a link there was
  a window with small arrows, and no page could be turned under it. After a link the plate stays; after the slider, the contents, a page typed,
  a bookmark, a citation, the beginning and the end it goes when three pages have been turned. Over the pages of a PDF and a DjVu too. By keys:
  Back, and a long Back to close it.
- **The log goes on from one start to the next** (`InitCREngineLog`, `keepLogFile`). It was begun anew at every start, and the copy of the run
  before was made for the name `*.txt` alone, while the log is `cr3log.log`: the lines of a fault were gone when the program was started again.
  A new start writes a line, with a word when the run before did not end by itself; at 2 MB the log becomes `cr3log.prev.log`.
- Without a touch screen and with a key map of one's own, the keys of a panel (OK, Back, the arrows) did nothing: a header of the system gives
  the same names other numbers (`PB_KEY`).
- **A fall at the exit** when a book was closed just as the automatic update check was due, five seconds after the first page: its timer
  outlived the window it reads the settings of. So did the timers of the clock in the status line and of the standby, and a key let go after
  "Close book". Older than this version; found by the new scripts.
- A part of the screen that is not as wide as the page was shown from the left edge of the page when the program does not write to the
  canvas itself (`drawStretch`, 8 bits of gray). Nothing was shown so before; the new window was, on screens of 600x800.
- On a screen of 16 levels of gray the last column of the screen, and of every part of it drawn anew, was black (`Draw4Bits`).
- **The power key** was taken for any other key of the program: the SDK brings a header of the system with other numbers for the same names
  (116 for 1). It is left to the firmware, as it was meant to be (`PB_KEY`).
- Found by the review of the code, all of them rare: the window of the waiting drew over the cover of the standby; a book that was made and could
  not be kept was made again and again; the cross did nothing when the book before was gone, and nothing was open when neither of the two could be
  read (the program ends); a book ready in the second before Home was thrown away; the cover of the power-off screen could be that of the
  book before; the plate went, or stayed, by the number of a page after the letters were made larger. With the log on the program could fall as it closed itself.
- With an orientation of their own for the pages of PDF and DjVu, a book or a file tapped in the library was turned at the first touch only.
- The menu of a bookmark and of a citation was headed "Empty slot".
- **Declined**: the pages of an FB2 counted by characters, in the status line and in the statistics (a second count of pages beside that of the
  screen, and a third one for PDF and DjVu; "Words read" of a period does not depend on the font).
- Emulator: `links`, `returnpages`, `returnkinds`, `keys_return`, `bookwait` and its kin, `bookkills` (the work stopped at 48 moments), `exitlate`
  (every timer due between the end of the windows and EVT_EXIT); its clock does not run ahead while a process of the program works,
  a wait until a moment ends when it should, and the way back to the screen is EVT_FOREGROUND alone, as on a reader.

## 0.0.9.4-opds — 2027-01-02

The release: the code of `0.0.9.4-opds-alpha5` with the version of the release. Test builds: `alpha1`, `alpha2`, `alpha4` and `alpha5`
(published) and `alpha3`, their sections are below. Issues 5 and 6 of the repository are in it. The background of the pages was
looked at on InkPad 4 in `alpha4`; the choice of the color of the text has not been on a reader with a colour screen yet.

## 0.0.9.4-opds-alpha5 — 2027-01-01

- **The color of the text is chosen in the menu** on a reader with a colour screen (the owner: not by editing the ini file): *Font
  settings* > *Font color*, sixteen dark colors with a sample (`PbFontPick::COLOR`), chosen for a Kaleido screen: its 4096 colors, paler and
  half as sharp as black. One written into the settings by hand stays in
  the list by its number. On a gray screen the item is gray and does nothing, and such a color works as ever.
  - The inverse of the display changed the colors of the text and of the page: with a blue text the page of the night was blue. On
    a colour screen the page is black now and the text light in the same tint (`LVDocView::turnedTextColor`, `propsApply`).
  - Emulator: `fontcolor` (a colour screen, day and night), `fontgray`.

## 0.0.9.4-opds-alpha4 — 2027-01-01

- **A background under the text of a book** (the owner: old paper, as CoolReader for Android has it): *Display settings* >
  *Page background*, off at first. A list with a piece of every picture and a sample of text in the font of the book
  (`pb_paperpick.cpp`, the way of the choice of a font), and a scale of the strength from 0 to 10, 5 at first.
  - Twelve light textures of the Android version and three papers of our own with folds, wrinkles and fibres
    (`dev/tools/make_papers.py`), and a test picture, the letter Q, that shows at a glance how strong a background is, are in the
    package, in `share/cr3/textures`; a picture the reader puts there
    (JPG, PNG, GIF) is in the list too, and an update keeps it. Narrower than half of the screen: tiles; larger: the whole screen.
    Their dark twins are left out: the night mode makes a picture dark by itself, its relief and tint on a dark ground.
  - The scale is made for e-ink (the owner on his reader: "10 looks like 1"). A texture as it is in its file is nearly white, its
    pattern one of sixteen grays or none. Full strength gives every picture a ground of 165 of 255 at most and a pattern with a
    spread of 38 at least (`PbPaperSheet::tone`), the other numbers go evenly down to white.
  - The page is laid over the picture when it goes to the canvas (`pbPaperUnder`, `PbPaperSheet::apply`), not by the engine
    (`setBackgroundImage`), which then prepares no page ahead and leaves a plain stripe where the clock is drawn anew. The
    images of the pages stay plain.
    The empty page with the paper is made once; where nothing is drawn it is copied. Pixel by pixel it took 160 ms a page on InkPad 4
    (the log of the owner), the page turn 215 ms in place of 55.
  - Any picture may be chosen (the owner: no limits, a working copy). A large one is read once, line by line, and its lines are
    summed into a picture as large as the screen needs (`Reducer`, `readPicture`): 12 megapixels take the memory of that picture
    and not 70 MB. The copy and a sketch for the list are kept in `system/state/cr3/textures`, by the name, the size and the time
    of the file, and go when it goes (`pbPaperForget`). The PNG reader of the engine kept a picture whole; from 16 MB on it reads
    line by line. Refused: damaged files, over 120 megapixels, over 12 when the format has to be kept whole.
  - The pictures of the book are left as they are: a buffer of a page remembers where pictures were drawn
    (`LVDrawBuf::getDrawnImageRects`); those as low as two lines of text, signs and formulas, are of the text.
  - No background: the cover, PDF and DjVu as the original, all the windows, a canvas of four levels of gray.
  - Review by Fable, its findings mended: a photograph of 12 megapixels took 70 MB at the smooth scaling, the sample was read from the file at every draw, coloured specks in the previews at night on a colour
    screen, a file with nothing to see was accepted, the setting was offered on a screen of four levels; a light paper went to the
    screen by the update for black and white on a page with no other grays (`pbPaperLaid`).
  - A second review, of the working copies: nothing serious; a sketch that cannot be read is made anew, a picture that broke off
    while it was read is not kept as its copy.
  - Emulator: `paperbg`, `papershow` (16 levels and a colour screen too, `UI_COLOR=1`), `paperpdf`, `papergone`, by day and at night; `paperbig`,
    `paperturn` with pictures of 12 and 108 megapixels: a ring in the picture stays round upright and turned.
- **Fixed: a tap in the middle of a page could open the old menu of nine fields** (`CRGUIWindowManager::loadSkin`, `crgui.cpp`): the
  name of the skin was read through a pointer into a string that was gone, as in the original program. With that memory taken by
  something else the program did not know its skin. Found by a run on disturbed memory (`UI_PERTURB`).

## 0.0.9.4-opds-alpha3 — 2027-01-01

- **The page number in the corner of PDF and DjVu is gone, with its setting** (the owner: "who ordered it?"). It is older than the
  status line over these pages, which came a day later and shows the same number, so there were two of them. With the line off a
  page has no number, as a page of a book. `PbPageWindow::drawNumber`, `cr3.pocketbook.pages.page.number`.
- **The zoom of PDF and DjVu goes under 100 %** (the owner: "why can I not make it 70 or 80"): 50 to 500, by 10 under 100
  (`PB_PAGE_ZOOM_MIN`, `pbPageZoomStep`), with the buttons, the keys and a pinch. The page gets smaller about its middle; as wide
  as the screen, it shows more of its height. The ribbon gets narrower and stays a ribbon, its top row in its place
  (`stripOf`, `placeWith`). Minus is gray at 50. "Set the frame" begins from the smaller page too, and keeps it for good.
  Emulator: `zoomsmall` in the three leafings.
- **The status line over PDF and DjVu is the one of a book** (the owner: "the style differs a little"). It had the battery of the
  window titles, larger than that of a book, and was higher for it (`LVDocView::getBatteryIcons`, `PbPageWindow::setupHead`).
  A title without an author began two spaces in, in books as well (`LVDocView::drawPageHeader`).

## 0.0.9.4-opds-alpha2 — 2027-01-01

Issue 6 of the repository: one fault and five wishes of a reader of `0.0.9.4-opds-alpha1`.

- **More footnotes open over the page.** A tap jumped to the end of the book for some ways a book marks its notes: the number in the
  title of the note (`<title><p id="n1">1</p></title>`, the text came out empty), a raised sign for the number (¹), a body of notes
  named in another case. The window asked its own rules, while the engine has found the notes already when the book was parsed
  (`booknotes.cpp`, for the bottom of the page), by more of them: its marks (`NoteBody`, the hint of `fb2.css`) are asked first now
  (`foundNote`, `pb_notes.cpp`). A ZIP around the book changes nothing. Why a link is taken for no note is told in the log.
  Nineteen ways to mark a note are samples now (`dev/tests/ui/mknotes.py`); the four that failed were found by them, whether the
  book of the reader is one of these is not known.
- **One tap zone or key sets the bookmark of the page and takes it off again** ("Set or delete bookmark", it only set one), in books
  as over the pages of PDF and DjVu. A bookmark with a name is asked about first: the name was typed. Both are saved at once.
- **The status line at the bottom of the screen**: *Page settings*, top / bottom / off, for books and for PDF and DjVu. The engine
  could do it, the setting was left out of the menu. The action that turns the line on puts it where it was. The number in the corner
  of a PDF page is not drawn right above the same number in the line.
- **"Remove from recent books"** in the file manager and in the list of the recent books. The book leaves the lists and nothing else:
  its place, bookmarks and citations stay (`doc-unlisted` in the history file), and it is back when it is opened. "Delete record",
  which the list had, deleted the place and the bookmarks.
- **Comments to citations**: a long tap on the tick of the citation panel saves the citation and opens the keyboard; "Comment" in the
  menu of a citation and in the citations of all books writes, changes or erases it later. Shown in the lists, saved in the history
  and in the text files, which had a place for it.
- **The size of a book with the small covers** of the file manager too, at the right with the kind; a long list of authors gives way.
- **Round corners of windows and buttons** (the owner): every window that stands free over the page, which are the settings and the
  menus, the tap zones, the choice of a font; the buttons of the lists, the zoom of PDF pages, the search field, the keys, the mark of
  a button chosen. 2.7 mm for windows, 2 mm for buttons and fields and no more than a third of their height, on every screen. A
  window draws itself with square corners as before; `CRRoundCorners` (`crgui.cpp`), called from the one place all windows are drawn
  through, puts the page back outside of the arcs. What is joined to an edge of the screen stays square: the note, the dictionary, the
  panels. The questions and the messages are drawn by the firmware.
- **The menu of a long tap is a window of the program** (`pb_popup.cpp`; the owner: it stood at the bottom edge, a tap beside it did
  not close it, its letters were very large). It was the menu of the firmware, put at the row and pushed up from the edge; no event
  came to the program while it was open. Now it is in the middle, has a cross, closes by a tap beside it, follows the night mode and
  the font of the menus. In the file manager, the bookmarks, citations, recent books, links and the kinds of a network folder. The
  row "Cancel" is gone. The quick menu of readers without a touch screen is the one of the firmware as before.
- **The font of the menus can be set** (the owner): *Font settings* → the size and the style, for the settings, the main
  menu, the menu of a long tap and the panel of a tap in the middle: the page number, the name of the chapter, the zoom of a PDF. With
  nothing chosen everything looks as it did. The lists mark what is in use, with the usual value named so. The size is kept between
  2.3 mm (2.6 mm from 9 inches on) and 5.5 mm or an eighteenth of the width of the window of the menus, here and when a file of
  settings from another reader has a size out of it (`pbApplyMenuFont`).
  The face is not offered: one without letters would leave the menus unreadable (the owner). With a size that was chosen the rows of a screen are counted by its letters, and a label too wide for its row
  is drawn smaller, not cut. The lower panel is as high as its letters need, with 8 mm left for the bar. Window titles keep their size; the lists of books, the contents, the catalogs, the dictionary and the
  notes have fonts of their own. Both ends of the range on every skin, from 5 to 10 inches, are a part of the set of the emulator:
  `suite.sh day fontends`, where the reader has to find the way back to another size.
  The main menu, the settings and a list of values are the same pixel by pixel as before on eight skins with nothing chosen.
- **Review of the two above and of the touches** (ten remarks, eight acted on): the main menu of two skins has a size of its own and lost
  two pixels with nothing chosen; the program coming back to a book with the submenu of a long tap open deleted it twice; a quick
  second pinch took the distance of the first one; the largest size was missing from the list. Left: bold is added to the font of
  the skin, which only the old skin `default` has bold; the decisions about scans live as long as the document they are of.
- **Found by a record of a reader** (`dev/probe`, firmware 6.8.4143):
  - a finger on a word with the palm beside it opened no dictionary: with two touches on the glass the firmware tells of no long tap.
    The program counts itself: a finger that has stood for 0.9 s is one (`pbLongTapInput`);
  - the pinch did nothing: this firmware has `GetTouchInfoI(finger)` and no `GetTouchInfo()`. Both are looked up now. A pinch begins
    when two fingers have moved by 3 mm, so a palm put down does not take the tap away, and they set no front light meanwhile;
  - a book was laid out on its side and back after the start, with a waiting sign each time: the sensor gives the side the reader lay
    on for a while. The first position is taken after two seconds of the same answer.
  Seen in the emulator, which has all three ways of the reader now; whether `GetTouchInfoI` gives the places of the fingers as it is
  read here is not checked on a reader.
- **"Whole page" stood over the frame of its button** in Russian on a PB743G: the system panel there, whose height the menu takes, is 137
  pixels and not 101 as in the emulator. The labels of the zoom are made to fit; the emulator has the height of the record now.
- **The zoom buttons of a PDF stand lower in their panel**, with the page number: they were all but on its upper line. The panel is
  as high as before.
- **Fixed: an enlarged photograph of a PDF turned into a negative at night**, in parts of it (`PbPageDoc::photosOf`). Whether the
  picture that is the page is paper or a photograph was told by what the screen showed of it, and the light even ground of a
  photograph is like paper. It is told once by the whole page now, seen whole or drawn small, and kept. By day the photographs
  are not looked for. Found by the night run of `zoom`; 70 pages of 9 files that are one picture give the same answer whole and enlarged. New script
  `zoomphoto`; the emulator leads a finger with the event of the firmware (`drag`, `lift`), so the bar of the pages is seen moving.
- **A recorder of the firmware for the emulator** (`dev/probe`, the owner's idea): an engineering build, the same object files linked
  once more with a module between the program and `libinkview`. It writes the events, the updates of the screen, the windows,
  the timers and what the device is into `system/cr3probe`, when that folder is there. Nothing of it is in a usual package.
- **Fixed: the dictionary looked up another word than the one under the finger.** The word of a tap was the one whose middle is the
  nearest: a finger on the first letters of a long word took the short one before it ("не" for "отношение"), and a word divided
  between two lines was found by its beginning only, its second half gave a word of another line. The distance is measured to the
  edges of the words now, for a divided one in both its halves (`ldomMarkedRange::distanceFrom`, `findNearestWord`).
- **Fixed: a crash when the program ends**, once in some hundred times, after everything was saved. The thread that tells the library
  of the firmware the page of the book was still at work while the objects of the program were taken apart. It is waited for up to
  half a second; when the firmware has not answered by then, the program ends at once (`pbThreadsEnded`). Found by opening and
  closing a book some hundred times in the emulator, now a part of the suite (`exits`).

Reviewed by Fable, five of six remarks fixed: a comment written in the citations of all books over the pages of a PDF was lost for the
book that lies under them; the answer about a bookmark with a name is for its page only; "Delete bookmark" on a PDF page without one
set it; the comment typed goes to the citation it was asked for; the action of the status line goes the way of the settings. Left: what
the firmware does after the program has ended at once.
A second round, over the corners and the word of the dictionary: the corners are drawn
the same however often a window is drawn again; the first word chosen by keys is not one divided between two lines by chance.
Checked in the emulator by day and at night, on the eight skins and by keys alone.

Not checked on a reader: the traces of the round corners and of the line at the bottom, how easy the long tap on the tick is, the end of the program.

## 0.0.9.4-opds-alpha1 — 2027-01-01

Issue 5 of the repository: two faults and four wishes of a reader of `0.0.9.3-opds`. Both faults were reproduced in the emulator
first.

- **The orientation no longer gets stuck between PDF files and books.** With an orientation of the PDF pages of their own, a PDF
  opened over another PDF stood upright, and the book opened after it lay on its side. The turn back is posted when the window of
  the pages goes; the next window was there before it was made and took the turned screen for the orientation of the books. The
  angle of the books now outlives the window (`PbPageWindow::_bookAngle`, `turnForBooks`), and the turn back is not made while
  another file is shown as its pages.
- **The word list of the dictionary opens the word that is tapped.** The right third of every row turned the page of the list, with
  nothing to show it. It has a strip with two arrows at the right now, the whole row opens its word. And the list comes back as it
  was after an article was read: it was made anew from the word chosen, and the words between that one and the end of the page
  before were left out.
- **The title of the dictionary window**: the cross at the right, as in the other windows; a long name of a dictionary ends with an
  ellipsis; the button that leads to the text of the book is there for the keys only, a finger touches the book itself.
- **A bookmark is seen on the page**: a ribbon under the status line at the right, in books and over the pages of PDF and DjVu
  (`pb_ribbon.h`). It is drawn over the page, so a page prepared ahead is not drawn anew for it.
- **PDF and DjVu files read as pages are among the recent books**, in the list and in the file manager, with what was read of them
  (`CRFileHist::savePagesPlace`, `V3DocViewWin::pagesRead`). A file that was read both as pages and as a book is listed once, in the
  view it was read in last. The book left under the pages no longer moves to the top of the history while the pages are read.
- **The size of a book in the one-line rows of the file manager**, after its kind; the rows with covers had it.
- **Footnotes over the page** (`pb_notes.cpp`): a tap on the mark of a note shows its text at the bottom of the screen, with a cross
  and "Go to"; a long note is turned by arrows or a swipe. Page settings: "Footnotes over the page", by a tap, by a long tap or off.
  Only links that lead to a note: marked so by the book (FB2, EPUB 3), or a short raised or bracketed mark that leads forward to a
  short text. Every other link goes where it did. Without a touch screen: the links of the page, then OK.

Reviewed by Fable: a link to the chapter of the notes, or to its heading, is no note; the list of the words stays in "Selected
dictionaries" too; the place of a book is written when its pages are opened over it; what is read now is told by the window
(`openRecord`), not by the first record of the history. Checked in the emulator by day and at night, on the eight skins and by keys
alone; the emulator has a dictionary now (`DICT=1`), it had none, so the word list was never looked at. Not checked on a reader:
the traces of the ribbon at a partial update, how pale the page is beside the note.

## 0.0.9.3-opds — 2026-12-31

The release: the program of `0.0.9.3-opds-alpha5` with the version of the release. Test builds: `alpha1` to `alpha4`
(published, their sections are below) and `alpha5`. Issues 1 to 4 of the repository are in it, but for the sync with the stock
reader (declined).

What `alpha5` has over `alpha4`: what the owner saw, and what the review had put off. Checked in the emulator by day and at
night, on the eight skins, over every row of the settings; installed on InkPad 4.

- **The page beside the window of the settings is pale** (the owner: as it is under the touch menu). `CRPocketBookScreen::draw`
  calls `DimArea` of the firmware for what lies beside the window, on the canvas of the firmware only: the frame of the program
  keeps the page. A change inside the window is copied and sent by its columns alone, a black and white update would take the
  grays beside it. Without anti-aliasing the page stays black, as under the touch menu.
- **A cross in the file manager** (the owner): back to the book from any folder. By keys the long press of Back does it, which
  went one level up as the short one.
- **The photographs and drawings of a PDF are not negatives at night** (the owner: the photo of the author on a cover;
  `pb_photos.h`). `render` notes where the pictures of the page lie (`PbPageDoc::pictures`), the window inverts them back. A
  picture of more than a half of the page may be a scan: it is looked at, paper is light, of one tone and has print on it. A
  page of a DjVu is one such picture. On a colour screen the photographs keep their colours. Not covered: a photograph printed on
  a scanned page, a frame turned by a small angle.
- **A book with a white background in its styles stayed white at night**, black text of the styles was black on black
  (`setPageColors`, `inkOnPage`, `groundOnPage`, `lvrend.cpp`). On a dark page a light ground is not drawn, a dark text or border
  is inverted. Found by the new check of the emulator in the EPUB files of gutenberg.org; as old as the night mode.
- **Put off from the review of alpha4**, nothing of it is seen on the screen:
  - what window lies over the page is found by `CRGUIWindowManager::update` from the windows it draws, in place of a counter
    driven by openings and closings;
  - `OpdsMenu::cut` cuts a list into screens: nine lists counted their rows, screens and the row of the screen each for itself,
    and one that forgot the bar had its last rows pressed together. `rowsFor` is private now, `activate` takes the row to open on;
  - `CRMenu::keysOnly` (no touch screen) and `CRMenu::hasCursor` (the keys mark what they stand on) are two questions;
  - `PbPanelCursor` (`pb_panelcursor.h`): the keys over the buttons of the search, the frame and a picture were written three times.
- The emulator: at night every picture must be dark but those named by `#light`; the taps that did nothing are counted.
- The Ukrainian manual names *Меню та налаштування* as the program does.

## 0.0.9.3-opds-alpha4 — 2026-12-31

Issue 4 of the repository, and what the owner saw on the way. Checked in the emulator (all scripts by day and at night, the
eight skins upright and turned, every window by keys alone) and by `pagebench zoom`; installed on InkPad 4; the traces on the screen, the speed
and two fingers over a PDF are what only a reader shows.

- **"Go to page" of a tap zone showed a small empty frame that was gone at once** (issue 4; `pbAskPage`). The action opened the
  page selector of the firmware (`OpenPageSelector`) from a placeholder window that the first event after the tap closed, and
  the page was drawn over the selector. It opens the box for the number now, as the page number of the touch menu does, through
  `CRPocketBookKeyboardWindow`, which waits for the end of the tap. The same over the pages of a PDF. Inferred from the code: the
  selector of the firmware is not in the emulator.
- **A bar at the bottom turns the screens of a list** (issue 4: "very small arrows that are tricky to hit"). The arrows stood in
  the corner of the title, 8 x 5 mm for a finger. The bar is 9 mm high (7.5 mm on a screen under 5.6 inches, by
  `get_screen_dpi`), a third of the width for each arrow, the number of the screen between them; a list of one screen has none.
  Drawn by the program (`CRGUIWindowBase::drawPagingBar`, `getPagingBar`) for every skin with its scroll in the title, so skins
  added by a reader have it too; the dictionary and the panels keep their arrows. Lists that are cut into screens by their owner
  ask `OpdsMenu::rowsFor` for the rows with and without the bar. The layout asks `scrollPages()`, not `_pages`, which is known
  after the first drawing only. A reader without a touch screen has the bar too, a thin one.
- **A swipe turns the screens of every list** (`CRMenu::swipeTouch`, `listSwipe`), when "Page turn swipes" is on. The lists of
  the font and of the citations had it. A tap on the gray arrow closed the menu: `CRScrollButtonControl::isEnabled` was not the
  function of the base class, a `const` was missing.
- **The settings, the main menu and the list of the view of a PDF page are a window over the page** on a screen over 6.5 inches
  (`CRMenu::setPanel`, `getPanelRect`: four fifths of both sides). *Display settings → Menu and settings* gives the whole screen
  back. Submenus take the rectangle of the menu they belong to; the screens opened from the settings (font, sync, update,
  debugging) ask for it themselves. The page takes no touches. After the touch menu all of the screen is sent (`askWhole`): the
  rows beside the window had not changed for the program. Closing makes one full update. Fewer rows a screen, so that a value does
  not run into its label (`fitRows`).
  - What is covered by a window was counted wrong (`CRGUIWindowManager::update`): over the pages of a PDF the empty book under
    them was drawn beside the menu.
- **Zoom of PDF and DjVu pages** (issue 4; `PbPageWindow::zoomStep`): a row in the touch menu with minus, the percent, plus, *Fit
  width* and *Whole page*; the menu stays, the page is drawn anew under it. The actions *Increase / Decrease font size* and two
  fingers do the same. The zoom is a factor over the scale chosen (1 to 5), until the file is closed: neither the scale of every
  file nor the frame of the odd and the even pages changes. An enlarged page is read by frames whatever the leafing is, the
  percent of "Automatic" is counted from what the leafing shows. "Set the frame" begins from the enlarged page and keeps it.
- **The arrows were not seen on readers of five inches** (`pb62x`, `default`): their titles were black, and the line icons of
  alpha1 drew the arrows black. The black title and the black strip at the bottom of these two skins of 2015 are gone, they look
  as the others do.
- **The way back is all of the title** (the owner: its arrow was as small as those of the screens). The arrow is drawn by the
  program, the title is as high as the bar at the bottom (`hasBackTitle`, `CRBackControl`).
- **The keys of a reader without a touch screen did nothing in the menus.** The key table of the package
  (`data/firmware-specific/pro5`, from the community build the fork began with) had Up, Down, OK, Left, Right and Back of `[menu]`
  commented out, also those of `[cite]` and Back of `[dialog]`; the table of the sources, which is not packed, had them. Back in
  the lists of the program goes one level up, as the arrow of the title.
- **The picture of a notebook at the left of the menus is gone** (six skins, `sheet-h79.png`), and with a touch screen the mark of
  the row "chosen": a finger goes to a row at once. In a list of values the one that is set keeps its mark. Without a touch screen
  a black bar stands beside the row of the keys, also in the file manager and the catalogs, which showed nothing.
- **A way back to the page at once** (the owner): a cross at the right of the title of the settings, the main menu and the list of
  the view of a PDF page, from any depth; on a large screen a tap beside the window does the same. `leaveToPage` closes the
  windows one after another as the arrow of the title does, without drawing them: what was changed is kept. The page does not see
  the tap. By keys alone: the long press of Back, which threw the changes away.
- **A touch on the line between two rows did nothing** (16 pixels of 105).
- **The battery after the cable is taken out** (the owner): the status line was drawn again with the minute of its clock, without
  a clock not before a tap. The firmware sends no event for it. While the sign of charging is on the screen the charging is asked
  for every 3 s by a weak timer (`pbChargeWatchTimer`), after that the line is drawn once and nothing is asked.
- **Every window by keys alone.** An audit without touches found sixteen faults. The panels at the bottom of a page (the search
  of a book and of a PDF, "Set the frame", a picture) had buttons for a finger only: Left and Right choose one now, a frame shows
  it, OK presses it (the key table `[panel]`, `pbPanelKey`). The file manager, the links, the pictures of the page and the view of
  a PDF page are rows of the main menu there, and actions for everybody (`PB_CMD_PAGE_PICTURE`, `PB_CMD_PAGE_VIEW`). A long OK
  opens a branch of the contents, OK opens the contents of the manual. The bar beside the row stays where it was when a list is
  shown again (`OpdsMenu::rowKept`), goes with a screen turned by Next and Prev, and steps over rows of text: it erased the
  address of the Wi-Fi transfer. Left on the first screen of that window left the transfer running unseen. OK on the cross of the
  citation saved the citation. The key Menu threw the changed settings away. Next and Prev were swapped in `[dialog]`.
- **A text typed into the search overwrote the variable after its buffer** (`key_buffer`, one byte): in this build it was the
  language of the interface, and the list of the places found crashed. The buffer was short by the zero at the end since the
  first versions. Found by the emulator.
- **A record deleted from the recent books** threw the list to its last screen.
- **Small gray changes on a screen of four grays** went out in black and white: the line was compared with itself (since the first
  versions; also with *Gray buffer depth* set to 2 by hand).
- The next arrow of the bar is gray on the last page of a text.
- **The emulator has a clock of its own** (`fakeink.cpp`, "The virtual clock"; the idea is of the review): it jumps over the time
  in which the program has nothing to do. A script took 31 s with 2.5 s of work, and takes 2. The whole set, day and night, all
  skins, 268 runs: two and a half minutes. A run that left no result counted as passed, and does not any more.

## 0.0.9.3-opds-alpha3 — 2026-12-31

Issue 3 of the repository. Checked in the emulator (`dev/tests/ui`: `quotes` to `quotes5`, `frame`, `overlap`) and by
`dev/tests/filemgr/run.sh history`; **not run on a reader yet**.

- **Citations of all books** (`pb_quotes.cpp`, `pb_quotelist.h`; `PB_CMD_ALL_QUOTES`, the action `ALL_CITES`). They were
  seen in the book they belong to alone. The list of the citations of a book has a row for them: the books, the
  citations of one, the text of one with the way to its place; all of them into `cr3_notes/quotes.txt`. The book is
  opened as from the file manager, then the citation is looked for in its record by its text and percent: the pointers
  are rewritten when the engine reads a book in another way, and a pointer that is not found is replaced by the percent.
  A book made of a PDF or a DjVu is opened by its source (`pbPdfBookSource`; the `.src` file now stays when the made
  book is pruned). The sync does not ask for a place after such an opening (`PbKosync::stayHere`). A book that is not
  on the reader keeps its citations, without a way to it. Over the pages of a PDF the row "Citations" was gray; it
  opens this list.
- **Citations were lost with the history.** The history holds 33 books, and with the record of an older one its
  citations went; when such a book was opened again, `exportBookmarks` found no citations and deleted its text file in
  `cr3_notes` too. A record with citations is not evicted any more (`CRFileHist::limit`, `saveMergedToStream`), "Delete
  record" of the recent books takes the place and the bookmarks from it and hides it (`forgetPlace`, `isHidden`),
  another file put in place of the book leaves them (`placed`). The text file is deleted only when the reader deletes the
  last citation (`quotesDeleted`); one left from a lost record is kept as `.old.txt` (`quoteAdded`). Its name is told by
  the path of the book alone (`exportName`), so it is found for a book that is closed: `archive.zip.book.fb2.bmk.txt` for
  a book of an archive. 100 books with 1000
  citations: 4.6 ms to read, 10.3 ms to merge and write on the PC.
- **Changing the record of a book that is not open** (`V3DocViewWin::historyEdit`): in memory and in the file, as
  `historyPlaced` does; the file alone would be written over by the copy in memory.
- **The frame of a PDF or DjVu page** (`PbPageWindow::adjustEnd`). A frame set on one page was not used for the pages of
  the other parity, which stayed with the whole content, though the manual promised it: the other frame was marked as
  not set. The angle was not passed on either. One frame is now for all pages, and the panel has a row for it: "Separate"
  gives the odd and the even pages a frame each. No new field in the state of a file: two frames alike are one. A state
  with one frame set is read as one for all pages. "Set the frame" with an own frame begins from that frame, not from
  the lower part of the page that "By frames" may show.
- **The line where the last screen ended** (`PROP_POCKETBOOK_PAGES_LAST_LINE`, `lineAfterTurn`, `drawLine`), off by
  default: after a turn forward "By frames" or "As a ribbon". Drawn over the page, not into the frame prepared ahead.

## 0.0.9.3-opds-alpha2 — 2026-12-31

Two issues of the repository (1 and 2, PocketBook Era, firmware 6.10). Checked in the emulator
(`dev/tests/ui`: `quote`, `search`, `paper`); **not run on a reader yet**.

- **A quote by words** (`CiteWindow::tapWord`, `CiteSelection::moveBoundTo`). The window opens with a whole
  paragraph, and a tap inside it moved its end only: the start could not be brought forward, so the quote stayed "the
  whole paragraph". The first tap takes one word now, the second the text up to another one, before or after it;
  later taps move the nearer end. A selection changed by the buttons is not begun anew.
- **Search of books in the file manager** (`PbFileManager::readSearch`, `pb_fmsearch.h`): in the folder shown with
  everything below it, or in the whole storage without `system`. All the words must be in the title, the authors, the
  series or the file name. Titles come from the cache of the manager, then from the library of the firmware
  (`pbFwLibraryTitles`, read only), and the books neither knows are opened for up to 6 s; how many were left is told, and
  they are read by the next search. At most 1000 rows. What was found is a place of its own (`PLACE_SEARCH`): it is
  shown again after a book was opened from it, and not after a restart. Servers are not searched.
- **Page numbers of the paper book** (`PROP_SHOW_PUBLISHER_PAGES`, `LVDocView::getPublisherPage`,
  `pocketbook_compat.cpp`). CREngine reads the page list of an EPUB (NCX `pageList`, EPUB 3 `page-list`, Adobe
  `page-map`); nothing showed it. The entry is found by its place in the text, not by `getPageMap()`, which asks the
  height of every entry and lays out a paragraph for each. A page typed is looked up by its label, else the nearest
  lower number.
- **A tap on the row "No books here." (and "Nothing is found.") closed the manager**: the row had no command. It shows
  the list again.
- **Manuals**: new covers in the language of each one with the icon of the program; no "PocketBook 627" on the
  cover and in the texts (the lists of models by skin stay). The windows on the pictures are those of today, taken by the
  emulator (`dev/tests/ui/manual.sh`, `manual.py`).
- **The battery of the status line** (the owner) touched the line under it: 6 pixels above it, 2 below. It is smaller
  (33x17), as high as the text, and stands in the middle between the line and the edge of what is seen, at the top a
  pixel higher: the frame of the PB743G covers about 4 pixels of the screen at the top and 6 at the right (measured on
  a photo of the owner). What is inside of its outline has lines a pixel thicker, in the titles of the windows too. The
  height of the status line is made of the battery when that is higher than the text, so the line is nearer too.
- **The user manual over 1 000 000 bytes was not opened**, without a word (`V3DocViewWin::showHelpDialog`); the Ukrainian one
  had 973 KB. Found by the emulator with the new pictures.
- **Emulator**: `UI_FAST=1` ends a `wait` of a script when the program is idle (`pause` is a wait that stays); `UI_TEXTS`
  gives the texts of the firmware in a language.
- **Not done: the reading place shared with the stock reader.** Its place of an FB2 (`pbr:/word?page=N&offs=M`) could not be
  decoded, `position_ts` of the library is renewed by our own `bsSave` too, and a guessed place would go to the
  KOReader server as the newest one. `REQ_BOOKSTATE` is answered by `explorer.app`, not by `scanner.app` as written
  below for 0.0.9.1 (read in the firmware 6.8 of a PB743G).

## 0.0.9.3-opds-alpha1 — 2026-12-30

### Two panels in the file manager

A tester: a full two-panel file manager as Total Commander for Android, one panel on the screen, the
other one behind a button at the side; the reading place moved with the book; more books on a screen.
Checked on a PC (`dev/tests/filemgr`, the emulator `dev/tests/ui`); **not run on a reader yet**.

- **Panels** (`pb_filemgr.cpp`): the manager is the panel on the screen, the other one waits in `Panel
  _other` and `swapPanels()` changes them over; each has its own place, marks and connection to a server.
  The strip at the right edge (owner's choice) and the buttons at the bottom are cut off the area of the
  rows (`FmMenu::getClientRect`). Both panels are kept in `manager.state` (`panel`, `place2`, `folder2`).
- **Marks**: a tap on the cover or the picture. The row and the buttons are updated on the e-ink screen as two
  small areas; the change of the panel and the end of a job refresh the whole screen whatever the settings say.
- **Files** (`pb_fileops.cpp`, no header of the firmware): copy, move, delete of files and whole folders with
  everything in them, between the reader, the SD card, FTP, WebDAV and SMB in every combination
  (`pb_netside.h`); a file goes under `name.part` first; one question for all the names taken (three
  buttons, `pbQuestion3`); names a server tells apart and FAT32 does not get a number (a name that differs only by letters outside of the
  alphabets `pbFoldName` knows is refused); three failures in a row end the job. `PbNetSource::rename` is new for all three kinds. Rename and a new folder on the reader too.
- **The window of the progress stops a transfer**, also a download and a book sent.
- **What is kept of a book goes along** inside the reader (owner: not to servers): its record of the history
  (`CRFileHist::placed`, `V3DocViewWin::historyPlaced`), the state of a PDF or DjVu, the book made of it, the
  favourite folders, the text of the bookmarks at a rename.
- **Copies of a book have places of their own**: the history found a book by its name and size alone, so a copy in
  another folder shared the record. The path is compared first now (`findEntry`, `givesWay`); a book moved by a
  computer is still found by its name and size.
- **More books on a screen**: "View of the list: Compact" (about 26 rows on 1404 x 1872, 19 with "One line"), the small
  covers have two lines of text. "Show all files, not only books".
- **The look**: outlines with round ends, as the icon of the program (`pb_fmdraw.h`). The manager follows the night mode,
  covers stay as they are.

- **Limits**: the counting before a job cannot be stopped; copying a book when the history is full (33 books) pushes
  out its oldest record; a book open in another copy of the program is not protected; an archive with several books
  opens its first one, as before. SMB was not tested, there was no server for it.

### The night mode in every window

The owner: the settings stay white at night. Only the page, the contents, the dictionary and its keyboard were dark.

- `CRGUIWindowBase::flush` (`crgui.h`) draws a window as by day and inverts it when `nightMode()` is on (`darkAtNight`,
  `buttonsDark`, `drawWhole`); the windows with colours of their own are left out. The touch menu, drawn by calls of the firmware,
  inverts its two bars. Covers, the QR code of the Wi-Fi transfer and the picture on the whole screen stay as they
  are. The keyboard, questions and messages of the firmware are drawn by the firmware.

### Pictures and controls as thin lines

The owner chose the look of the application icon for all menus: outlines with round ends, no fills, which e-ink draws
sharp and refreshes faster.

- 447 pictures of all skins are made by `dev/tools/make_line_icons.py`, in the sizes they had. Panels, lists and the
  keyboard are drawn by `pb_linepic.h` and `pb_panel.h`.
- **The battery** (`pb_batterypic.h`): four thin bars, a sign when nearly empty, a flash while charged. "Battery percent"
  puts the number inside of the outline; it stood beside the page number as a text.
- **The sign of a long work** (`pb_busy.h`): the book of the icon with a page turning, in the place of the hourglass, while a
  book is opened or laid out, a catalog, a server or an update is waited for. The work itself moves it (the
  callbacks of libcurl and of the layout), no thread does; the frames go by the fast update of their own small area,
  every fourth one by the usual update, which takes the traces away. It stands still where the work has no callback
  (SMB, the search of a server name). The firmware keeps its own hourglass at the start and the end of a program.

### Found by the first run of everything in an emulator

`dev/tests/ui` runs the real program on a PC (see `dev/README.md`): every row of the groups of the settings, FB2, EPUB, MOBI, HTML, PDF and
DjVu, by day and at night. Fixed:

- **Crashes at the exit**: with a group of the settings open the submenu was deleted twice, before the book window
  wrote its place (`CRGUIWindowManager::closeAllWindows`); with the list of fonts, sizes or weights open
  (`PbFontPick` kept a font past the shutdown of the fonts).
- **"Right-to-left books" could not be switched off** (since 0.0.9.1): the setting had no value, and a tap on such a row
  does nothing. The sizes of the tap zones and the depth of the gray buffer show their values too.
- **The first tap after a menu of a long press was lost** (`CRGUIWindowManager::onTouch`): the firmware takes the lift
  of the finger, the program waited for it.
- **A quote on a page with little text** began in the last paragraph of the page before, unseen (`citecore.h`).
- **EPUB over 2 MB inside of a ZIP** did not open (`lvdocview.cpp`, up to 64 MB now).
- **MOBI** (`pdbfmt.cpp`): the title and the author were lost, and the subject of the book was taken for its title;
  photographs with Exif were not shown. KF8 (MOBI version 8): pictures were not shown, and the last pages were the style
  sheets of the book; the parts of the file are read now (`readFlows`). Damaged files are read without going
  past their ends: 400 of them opened under AddressSanitizer.
- A caption longer than its place ends with an ellipsis. "File format" names MOBI, PRC and PDB.

### Fixed: the commands of FTP went to another folder

`DELE` and `MKD` had a path without the folder of the login, and libcurl keeps the connection in the folder of the last
transfer: a file was not found there. The path begins with that folder now (`FtpSource::absolute`). Found by
`dev/tests/filemgr/net_test.cpp`; in every version since 0.0.9.0.

## 0.0.9.2-opds — 2026-12-30

The release: the program of `0.0.9.2-opds-alpha3` with the version of the release. Test builds:
`0.0.9.2-opds-alpha1`, `0.0.9.2-opds-alpha2` (published) and `0.0.9.2-opds-alpha3`, all of 2026-12-28.

### OPDS: the cause of a failed request is told

The owner: a catalog under load answers 503, other errors, or an error without a code, and the program
says that the answer is not an OPDS catalog and shows a piece of HTML.

- **The cause** (`OpdsBrowser::fetch`): of the codes only 401 and 403 were looked at. The page of any
  other error went to the parser of the catalog, and what the parser said was put on the screen. A broken
  connection, a timeout and an unknown server were one message, "Check Wi-Fi and the catalog address".
- **Changed**: `opds::whyFailed` (`cr3gui/src/opds/opdserror.cpp`) tells the cause from the HTTP code, the
  code of libcurl (`web::lastCurlCode`) and the text of the answer: the server overloaded (503, 509), too
  many requests (429), a fault of the server (the other 5xx), no such page (404, 410), no answer in time,
  a broken connection, the server not found, a check for robots, an empty answer. An error page or a line
  of text sent with the code 200 is known by the number on it ("Error 503 Backend fetch failed" of the
  cache in front of Flibusta, a page the owner saved) or by its words, English and Russian. The code stands in the
  message, HTML and the words of the parser go to the log only.
- The download of a book tells the same causes; it said "HTTP 503", or nothing for a broken connection.
- A catalog is never taken for an error page by the words in the names of its books.

### Five new features (alpha2)

Five features made after those of Dmitrij Derjugin's PocketBook fork
([dderugin/pocketbook-coolreader](https://github.com/dderugin/pocketbook-coolreader), his December 2026
work), chosen by the owner; his code was read and the features written anew for the windows, the menus
and the colour screens of this program. Compiled for the reader; **not run on a reader yet**.

### A picture of a book on the whole screen

- A long tap on a picture opens it (`cr3gui/src/pb_imageview.h`, `PbImageWindow`; his
  `CRPocketBookIllustrationWindow`, commit `b9fe3b9b`). Fitted into the screen; the panel at the bottom:
  minus, plus (1.4 times a step, up to 8 times the fitted size), "Fit", a quarter turn, the cross. A drag
  moves the picture, a pinch enlarges and reduces it when the fingers are lifted; the page keys enlarge
  and reduce, Up and Down move, Back closes.
- The picture is decoded once and kept while the window is open (at most 12 megapixels gray, 6 in
  colour); a frame is scaled from it by `pbBlitGray` / `pbBlitColor`. A colour screen shows colour; in
  the night mode the picture is not inverted, the panel is.
- A picture that is a link: the menu "View the picture" / "Go to the link". A picture with both sides
  under a twelfth of the width of the screen (an initial, an ornament) is none: the long tap of the zone.
- Not over the pages of a PDF or a DjVu shown as they are (that window has its own touch handling and
  scales); in a PDF read as a book it works as in any book. Built with the PDF and DjVu part only.
- PC: the formulas of the view drawn on a test picture (fit, a corner at 2.7 times, three quarter turns)
  and looked at.

### The places found, as a list

- **The panel of the search over a book** (`cr3gui/src/selnavig.cpp`): the window of the search had no
  height, and nothing on the screen told that a search was on. Now: the cross, the text looked for (a tap
  types another), back, on, "List". At the bottom, or at the top when a place found lies under it. A tap
  on the right half of the page or a swipe to the left goes on, the left half or a swipe to the right
  goes back.
- **The list** (`cr3gui/src/pb_searchlist.h`, his commit `4c052fe4`): every place with a piece of its
  paragraph, the chapter and the page; the places of the page shown are marked and the list opens on
  their screen. One pass of the engine over the book (`ldomDocument::findText`), at most 500 places.
- **Over the pages of a PDF or a DjVu** (`PbPageWindow::showFoundList`): the button "List" of the panel;
  a row for every page that has a place, with the words around the first one. The file is read through
  once for a text, with the progress bar.

### A chapter found by a part of its name

- Both contents windows (`pb_toc.cpp`, `pb_toclist.cpp`; his commit `52908e38`): a contents of more than
  20 entries begins with "Find a chapter". The chapters that have the text typed are shown, those of
  closed branches too; "Show the whole contents" brings the list back.
- Each contents window shows the chapters found itself. The first package showed them, and the whole
  contents after "Show the whole contents", as the plain list also when the touch contents had been
  open (the owner: "the formatting of my contents is destroyed, the font is small"). The touch contents
  window is now opened again with the chapters found as its entries (`CRTocMenu::foundMode`,
  `PbTocList::showTouch`); the plain list adds under a chapter the part of the book it is in.

### Next and previous chapter for the tap zones

- `cr3gui/src/settings.cpp`: the actions `NEXT_CHAPTER` and `PREV_CHAPTER` (the keys had them; his commit
  `a6d1d240`). In a right-to-left book their zones change sides as those of the page turns do. Over the
  pages of a PDF or a DjVu they go by the chapters of its contents (`PbPageWindow::onCommand`).

### A book whose file was renamed

- The history knew a book by its name and size: a renamed file began anew. A record now keeps a
  fingerprint of the file (`doc-fingerprint` in `.cr3hist`; the digest of 12 parts of the file the
  position sync uses, `kosync::partialMd5`; an older version of the program passes the tag by).
- A file the history does not know by name is looked for by size and fingerprint among the records whose
  own file is gone (`CRFileHist::renamedTo`); a record found takes the new name. A file that is still
  there is a copy and keeps its own place.
- The books read before this version get their fingerprints when a book is opened, once each, while
  their files are on the card.
- Not covered: a book inside an archive, a file whose content was changed, a PDF or a DjVu shown as its
  pages (its place is kept by the path of the file).

### After a review of the code of the day

The code of this version and of `0.0.9.2-opds-alpha1` was read by a reviewer (a separate Claude Opus
agent) in four rounds, until no objection was left. Found by reading, fixed before any of it ran on a
reader:

- **The search panel over a book** was never drawn: the window kept its empty rectangle, which the
  window manager does not draw, while it took every touch. It has the whole screen now. Closing it by
  the cross read the window after it was deleted.
- **"Find a chapter"**: the window of the keyboard did not pass the commands of the contents on, so the
  text typed was lost.
- **The picture window** closed by its cross stayed on the screen until the next event.
- **A renamed book in an archive** was not known: the history keeps the size of the book unpacked, the
  lookup compared the size of the archive. The size is not compared any more; a record gets a
  fingerprint only of the file that was read (its size, or a ZIP by its first bytes).
- **Rows with a second line** (`OpdsItem::Draw`) showed neither the page number nor the mark of the
  current row: the found lists had no page numbers, the list of the scales of a PDF no mark.
- **The found lists** opened on their first screen whatever the page read; made anew after the book is
  laid out again (a turn of the screen); a place on the last line could lie under the panel.
- **PDF, alpha1** (`pb_pagedoc.cpp`): groups inside the tile of a pattern are not numbered (the library
  skips the content of a tile it has kept, and the numbers of the scan and of the drawing parted); an
  isolated group is left out only when it holds no blend, or Multiply alone as the first group of the
  page (Screen or Difference would get the white paper for a backdrop). The file of the owner is drawn
  as before, at the same speed.
- A book renamed and renamed back in one run of the program keeps its record.

### Not done of the plan

- The list of the places is made in one pass with no way to stop it; the plan had it filled by parts.
- The arrow keys Left and Right do not move a picture (no commands of the key maps for them were found).

### PDF and a crash (alpha1)

### PDF: a picture drawn on many pages is decoded once

The owner: a PDF "opens very long and is not responsive" (a textbook laid out in InDesign, 193 pages,
71 MB; the leafing "As a ribbon"). His log: a screen of the ribbon prepared in 4032 ms.

- **The cause** (`cr3gui/src/pb_pagedoc.cpp`): every page draws the same picture of 3508 x 2480 pixels
  under its text (a paper texture, in a group with alpha 0.24). The decoded copy of a large picture was
  kept with its page and went with it, so the picture was decoded anew for every page.
- **Fixed**: the copies are kept across the pages by the picture (`PbPdfDoc::_shared`, 32 MB at most, the
  ones asked for longest ago go first). PC bench on that file, the first frame of pages 2 to 6:
  35-44 ms, it was 250-280 ms. The first page (a cover of 13.5 megapixels) takes as long as before.
  Not measured on a reader.

### PDF: simple transparency groups are not given to the library

The same file after the change above, the owner's log: 1.4 to 2.1 s for an ordinary page, 4.1 s for a
page with a photograph, against 35-44 ms on the PC, where a reader is usually 10 to 15 times slower.

- **The cause**: the library draws every transparency group on a canvas of its own, as large as the
  group, and lays it over the page when the group ends. A page of that book is a group, the paper
  texture under the text is another one with alpha 0.24, a photograph is a third with the blend
  Multiply: canvases of the whole page, in the colour space of the group, cleared, drawn and mixed.
- **Changed** (`cr3gui/src/pb_pagedoc.cpp`): the groups of a page are looked through once
  (`scanGroups`). A group with the normal blend that holds one opaque picture and nothing else is left
  out and the picture is drawn with the alpha of the group; a plain group with no alpha over the page
  itself is left out too (`devBeginGroup`). A picture is drawn by the program also when a rectangular
  clip cuts it (a frame that is not turned) and when it has an alpha (`drawCopy`).
- **PC bench**, 1404 x 1800, that file: pages 1-14 104 -> 58 ms a page, pages 41-50 71 -> 35 ms, a turned
  frame 206 -> 104 ms, in colour 141 -> 97 ms. `diag-book.pdf`, `diag-elements.pdf` and
  `diag-scan-photo.pdf` give the same pixels as before. Not measured on a reader.
- **The look changes** on pages with a group in a colour space of its own: a photograph laid on with
  Multiply was mixed in the CMYK of the page group and came out too dark; mixed in the gray of the
  screen it has the tones of `mutool draw` with colour management (page 7 compared by eye). The text
  is the same. `PB_PAGEDOC_GROUPS=1` in the environment gives the old way, for the bench.

### PDF as a book: the same picture is written once, and not at all when the book does not show it

The owner: "View as a book" of that PDF turned the hourglass for minutes, twice, and came back to the
pages. His log: 3 min 47 s, then `PDF as a book: the book cannot be written`.

- **The cause** (`cr3gui/src/pb_pdftext.cpp`, `takeImage`): a picture of a page was written into the file
  of the pictures as soon as it was read. The paper texture under each of the 193 pages is one JPEG of
  18 MB in the file; the book got 193 copies of it, 4 840 437 917 bytes (PC tool `pdf2book`). A file of a
  FAT32 card ends at 4 GB. The book showed none of them: a picture that is the same on three pages or
  more is left out later (`dropDecoration`).
- **Fixed**: a picture with the digest of an earlier one is not written again, its places show the first
  one; what was written and has no place in the book is left out when the book is put together
  (`Picture::binary`, `from`, `to`, `used`; `write`). The digest of a large JPEG is kept by the picture
  and not counted again for every page. `PB_PDFTEXT_VERSION` 3.
- **PC**: the book of that file 19 121 981 bytes in 2.2 s (it was 4.84 GB in 17 s), 49 pictures, each
  shown; well-formed. The books of `diag-book.pdf`, `diag-elements.pdf` and `diag-scan-photo.pdf` are
  the same byte for byte but for the version. Not run on a reader.

### A crash names its place in the log

The same log ends with `cr_sigaction(11)` two seconds after an icon of the touch menu was tapped over
the pages of that PDF, and nothing told where. Not reproduced on the PC, nor as ARM code with the
libraries of the reader under qemu: the same pages, the ribbon and the question about the text of a
page run clean. With the lines below the next log named the place (see the next section).

- `crengine/src/lvmemman.cpp`: the handler is set with `SA_SIGINFO` and writes the address touched, pc,
  lr, sp and the words of the stack that point into the code of the program (`crLogCrashPlace`, ARM).
- `dev/build/build_package.sh` keeps the program with its symbols in `~/PBDEV/symbols` before it is
  stripped, to name the functions of those addresses.
- With the log on: the icon tapped in the touch menu, every command that comes to the window of the
  pages, and the steps of the list of the view of a page.

### The list of the view of a PDF or DjVu page closed the program

The owner: the icon of the view of a page in the touch menu over a PDF closes the program (the
interface in Russian). His log with the lines above: `CRMoFileTranslator::getText` called by `tr()` in
`PbPageWindow::showMenu`, a null pointer read.

- **The cause**, two faults together. `showMenu` and `showScaleList` translated the name of the scale
  twice: `scaleName()` gives it translated, and `tr()` looked for the Russian text again. And the
  binary search of `CRMoFileTranslator::getText` (`crengine/src/cri18n.cpp`) read the item past the end
  of the list for any string that sorts after the last one of the file, which a Russian text does. What
  lies there decided: a stale pointer gave "not found", a null pointer closed the program. The search
  replayed on the `ru.mo` of the reader gives that step past the end for a Russian scale name.
- **Fixed**: the search returns the string itself when it is past the last item (this also covers any
  untranslated string that sorts after the last translated one, in every language); the names of the
  scales and their notes are translated once.

## 0.0.9.1-opds — 2026-12-28

The release: the program of `0.0.9.1-opds-alpha4` with the version of the release; only the build
scripts changed. Test builds: `0.0.9.1-opds-alpha1` (2026-12-22), `0.0.9.1-opds-alpha2` (2026-12-23),
`0.0.9.1-opds-alpha3` (2026-12-24), `0.0.9.1-opds-alpha4` (2026-12-27).

### A part of the menus in English in the test builds

The first package of the release had 676 translated strings of 900 in the Russian and the Ukrainian
interface; so had alpha1, alpha2 and alpha3 (673). The release 0.0.9.0-opds and alpha4 had them all.

- **The cause** (`updateReleases.sh`): after a package it merged the translations of the build tree with
  the template of `xgettext`, which does not see the strings of `tr()` (the statistics, the update, the
  file manager, the catalogs); `msgmerge` made 224 of them obsolete. `sync.py` copies only the files
  changed in the clone, so the next build took the damaged ones.
- **Fixed**: `updateReleases.sh` does not merge any more; `dev/build/build_package.sh` takes the
  translations from the clone at every build and refuses a package in which a language has fewer strings
  than its source.

### Books written from right to left: Arabic, Hebrew, Persian (alpha4)

Such books could not be read: the letters stood from left to right, the Arabic ones were not joined, the
paragraphs were set from the left.

- **The cause**: the engine has the code for right-to-left text, but it was built for PocketBook without
  the two libraries the code needs, HarfBuzz (the shapes and places of the letters) and FriBidi (their
  order), `USE_HARFBUZZ` and `USE_FRIBIDI` in `crengine/include/crsetup.h`.
- **The libraries**: HarfBuzz 15.2.0 and FriBidi 1.0.18 in `thirdparty`, static. Three lines of HarfBuzz
  are changed for gcc 4.8.1 (`thirdparty/versions.json`); it is built without threads (`HB_NO_MT`), as
  KOReader builds it for PocketBook. The program is 0.5 MB larger.
- **HarfBuzz takes the right-to-left letters only** (`HARFBUZZ_RTL_ONLY`; `LVFreeTypeFace::shapedByHB`):
  all other text is measured and drawn by FreeType as before, so other books keep their pages. The
  HarfBuzz font of a face is made at its first right-to-left letter (`prepareHBFont`). The setting
  `font.shaping.mode` is held at FreeType: the settings files have 1 in it, which did nothing until now.
- **Taken from KOReader** ([koreader/crengine](https://github.com/koreader/crengine), commits of poire-z
  `1e825cf4`, `096bb42c`, `c3e5d43f`, `5532772a`, `ca4d165a`, `aad5b461`, `eb1b3c19`): the direction of
  inline elements after a line break, spaces next to direction marks, preformatted text, the rectangles
  of a selection in a line of two directions. The fork of
  [dderugin](https://github.com/dderugin/pocketbook-coolreader) has the same fixes since its 1.0.13; it
  showed the places to change.
- **A selection** (the word of the dictionary, a found text, a citation, a bookmark) in such a line is
  drawn by its parts (`rangeEndsInBidiLine`, `ldomXRangeList::getRanges`); in other lines as before.
- **The page turns**: the next page of such a book is on the left. A swipe to the right turns forward,
  over the dictionary window too, and a left and a right tap zone that both turn pages change places
  (`pbTurnsRightToLeft`, `pbCommandForBookZone`). The keys are not changed. New setting *Control settings
  → Right-to-left books*: *Next page on the left* (the default) or *on the right*. A book is taken for
  such a one by the `page-progression-direction` of its EPUB, then by its language, then by the lines of
  its pages (`LVDocView::isRightToLeftBook`).
- **Titles and names** in the status line, the lists, the contents, the file manager and the dictionary
  are in the right order: a text drawn without a known direction is split into runs by FriBidi
  (`LVFreeTypeFace::drawMixedText`, `measureMixedText`).
- **The fonts**: letters the chosen font does not have come from the fallback fonts; *Droid Sans*, *DejaVu
  Sans* and *Liberation Sans* of the firmware are added to their list. *Liberation Sans* of the SDK draws
  four Arabic letters wrong (their first and middle forms are lower than the line): such a font is found
  out (`hasBrokenArabic`), and its Arabic letters come from the fallback font.
- **Fixed in passing** (`LVFontCache::findFallback`): the first font registered was never found as a
  fallback font.
- **Every book is laid out once more** at its first opening after the update (`FORMATTING_VERSION_ID`).
- **Not done**: the interface and the keyboard in these languages; the turn of the pages of a PDF or a
  DjVu; a search that does not mind the vowel marks.
- **Checked on the PC**: 22 other books in two settings, 1164 pages: the five pages that differ are those
  with Arabic or Hebrew words. Sample books in Arabic, Hebrew and Persian looked through with Arial and
  with four faces of the firmware; selections in lines of two directions; address and undefined
  behaviour sanitizers silent. The parse and the drawing of other books take the same time, a layout
  2-5 % more.
- **The bench**: `BENCH_SELECT` (a selection by a found text), `BENCH_ALLFONTS`, `BENCH_FALLBACK`;
  `make_rtl_books.py` makes the sample books.
- **Not checked on a reader.**

### Notes of EPUB and FB2 not shown at the bottom of the page (alpha3)

The notes of an EPUB were never shown at the bottom of the page their numbers are on, only as links to
the end of the book. The same with an FB2 that keeps its notes not the usual way.

- **The cause**: the engine puts a block to the bottom of the page when it is marked with
  `-cr-hint: footnote-inpage`. Only `fb2.css` marked anything: the sections of `<body name="notes">` and
  `<body name="comments">`. An EPUB had no mark at all; an FB2 had none when the body of its notes has
  another name ("Notes", "footnotes", a Russian one) or no name, or when the notes are a chapter at the
  end; when the ids stand on the paragraphs of one section, only the first note was shown.
- **Changed** (`markNotesOfBook`, new `crengine/src/booknotes.cpp`): when the book is parsed, its links
  are looked through once. A link is a call of a note when the book says so (`epub:type="noteref"`,
  `role="doc-noteref"`, `type="note"` of FB2 within a text), or when its text is a number or an
  asterisk, it stands within a text and leads forward; a number neither raised nor in brackets needs the
  note to begin with the same number or to link back. The block of the note gets the attribute
  `NoteBody` with the id of the link, and `setNodeStyle` gives it the hint. Links back, rows of links
  (contents, an index), headings, tables, sections with sections in them and targets over 8000
  characters are left alone, and so are the notes `fb2.css` marks.
- **The same look and the same settings** as the notes of `<body name="notes">`: what belongs to a found
  note gets the attribute `NotePart` (`note`, `number`, `call`), and `fb2.css` and `epub.css` give it
  the styles of the settings *Footnote*, *Footnote title* and *Footnote link* by it. The number of the
  note that is a heading or a paragraph of its own over the text is brought to the first line of the
  text (`joinNoteNumber`), as `fb2.css` does with the titles; a link the book raises itself (`<sup>`)
  is left as the book has it.
- The switch of the notes at the bottom of the page is the same as before. The notes stay at the end of
  the book too.
- **The cache files** of the books are made anew (their version is 3.12.90): every book is parsed once at
  its first opening after the update.
- **Not possible**: an asterisk without a link, a link to an id the file does not have, several asterisks
  with a link to one and the same note.
- **Checked on the PC** (new `BENCH_NOTES` of the bench): two EPUB books of the owner with 37 and 215
  notes, none shown before and all marked now; two books of Project Gutenberg with notes (1627 and 486);
  samples of eleven kinds of mark-up in EPUB and of nine in FB2; address and undefined behaviour
  sanitizers silent; no notes found in the Bible, Pride and Prejudice, Moby Dick, War and Peace, The
  Origin of Species and The Divine Comedy; the pages of books without such notes and of an ordinary FB2
  are the same as before, pixel by pixel; with the settings of footnotes of the reader a found note and a
  note of `<body name="notes">` are drawn alike. Not checked on a reader.

### A book opened in the file manager was not the first on the home screen (alpha2)

The owner, InkPad 4 (firmware 6.11): a book opened with the file manager of the program does not come
to the top of the home screen as the last one read; it does after the library was visited and left. A
book opened from the home screen is there at once.

- **How the home screen works** (`bookshelf.app` of the reader read on the PC): it asks the library
  (`explorer-3.db`, `books_settings.opentime`) for the last opened books when it comes to the screen
  (`EVT_FOREGROUND`), at the end of a scan (`EVT_SCANSTOPPED`, 216) and at a few other events, and
  draws itself anew when the books or their order have changed. It does not read `lastopen.txt`.
- **The cause**: the opening time went to the library only with the page, half a second after the
  program had left the screen: the home screen had asked by then. And it goes there through
  `scanner.app`, which answers `libbookstate` (`REQ_BOOKSTATE`): while it scans the library (after the
  reader is turned on, after the USB cable, after a scan of our own) it answers nothing in 5 s, and
  the record is lost. In the database of the reader two books opened that way had no record at all.
- **Changed**: a book opened inside the program (the file manager, a catalog, the recent books) is
  told to the firmware at once, after its page is drawn (`pbTellBookOpened`). The opening time and the
  page are written to the library directly (new `pb_fwlibrary.cpp`, `pbLibraryTell`): one row of
  `books_settings`, by a thread, with the SQLite of the firmware looked up at run time, another
  program that writes is waited for 2 s; no table, no book and no database is made. A book the library
  does not have yet is told again when it is left. `libbookstate` is called as before, after it, with
  the same time. When the record of the page is written after the Home key, the home screen gets
  `EVT_SCANSTOPPED` and asks again (`pbRefreshHome`). Not on a reader with a colour screen, where the
  library is not written; not on firmware without `explorer-3.db`.
- The book left and the book opened are told one after the other and could get the same second; the
  new one gets the later one. A book chosen again in the file manager while it was open, and a book of
  the list of the recent ones, are told too.
- **Checked on the PC** on a copy of the database of the reader: the two lost books are written and
  are the first two in the query of the home screen, also with another writer in the database;
  a book, a profile and a database that are not there; `integrity_check` ok. Checked by the owner on
  the reader.
- **Tried and taken out**: `REQ_BOOKOPENED` and `EVT_FSCHANGED` to the home screen.

### The log is not taken for a book (alpha2)

The files of the log were `cr3log.txt`, `cr3log.prev.txt` and `cr3log.copies.txt` in the root of the
memory: the reader took them for books and put them on its home screen. They are `cr3log.log`,
`cr3log.prev.log` and `cr3log.copies.log` now. A log turned on by an earlier version keeps its name
until it is turned off and on.

### The Home key right after the reader is turned on (alpha1)

The owner, InkPad 4 (firmware 6.11): the reader turned off in an FB2 book and turned on again starts
with the book; the Home key pressed in the first seconds gives a pause, a blink, and the book again.

- **In the logs of four such runs** (0.0.9.1 three times, the release 0.0.9.0-opds once): the firmware
  starts the program with four tasks and no home screen among them (`openbook`,
  `reader_controller.app`, `eink-cache-reader.app`); the home screen (`bookshelf.app`) and the scanner
  are started after it. 9.4 to 10.0 s after the start of the program (14.3 to 14.8 s after the reader
  was turned on, in the two runs that tell it) the firmware puts the program on the screen, the event
  95 and `EVT_FOREGROUND`, whenever the Home key was pressed before. No other start of the program is
  made for it: the launcher writes nothing to `cr3log.copies.txt` and leaves no book to open. So in
  the release 0.0.9.0-opds; not a change of this version.
- **What it is taken for**: the home screen opens the last book when it has started, as the reader is
  set to do when it is turned on, and the book is open already. Not proven: the code of the firmware
  is not read.
- **Changed** (`cr3pocketbook.cpp`, `pbReturnOfPowerOn`, called at `EVT_FOREGROUND`): such a return is
  given back, the program asks the firmware for the home screen again (`GoToBackground`) and draws
  nothing; with no `EVT_BACKGROUND` in 1.5 s the book is shown after all (`pbPowerOnReturnFallback`).
  Not on a reader with a colour screen, where `GoToBackground` is not called.
- **A tap on the same book comes the same way**, with no start of the program (a tap on another book
  goes through the launcher). The first version of the change gave back three such taps, 23 to 33 s
  after the reader was turned on: the owner could not enter the book. What tells the two apart in the
  logs: the first `EVT_FSCHANGED` of the run comes within 0.14 s of the return of the firmware (5 of
  5) and is seconds old at a tap. The return is given back when the program was started in the first
  10 s after the reader was turned on, the reader was turned on less than 25 s ago, the program had
  been off the screen for 0.3 s or more, the first `EVT_FSCHANGED` is not older than a second and no
  start has left a book; once in a run. The log tells the times and the tasks at every return in the
  first 40 s.
- **A second sign, tried and taken out**: the event 95 came 0.1 to 0.2 ms before `EVT_FOREGROUND` in
  four returns of the firmware and 20.4 to 20.7 ms before it at five taps, and was asked for as well.
  In the next run the firmware took 21 ms, and its return was left as it was: the owner was in the
  book again.
- **Tried and taken out**: the page of the book told to the firmware 90 s later (`bsLoad` of
  libbookstate gives nothing in 5 to 6 s in those seconds). It is asked by a thread and holds nothing
  up; the return to the book came with it and without it.
- **Left as it is**: the pause itself. The home screen is not started yet when the key is pressed,
  and comes when the firmware has started it.
- The change was read by a second reviewer (the colour screen, the fallback, the clock that is not
  set, the two signs are from that review). Not checked on a reader in this form.

### What a review of the whole code found (alpha1)

A review of the code of 0.0.9.0 (about two thirds of the code of the program and most of the changes
of the engine, read by the classes of errors of the C/C++ checklist of Trail of Bits), then a run of
cppcheck 2.23 and clang-tidy 23.1, then a second review of the fixes themselves. "Checked on the PC"
is said where it was. Nothing of it is checked on a reader yet.

**The program ended, or data was lost**

- **A damaged StarDict dictionary ended the program** (`pb_stardict.cpp`): the size of an article (up
  to 4 GB) and the numbers of words were taken from the files of the dictionary and asked of the
  memory at once; `std::bad_alloc` is caught nowhere. The size is held against the size of the file,
  the numbers against what the index has room for; so are the numbers of the kept index of an XDXF
  dictionary (`pb_xdxf.cpp`). Checked on the PC: a plain and a compressed dictionary.
- **A word longer than 255 bytes** given to the keyboard of the dictionary was copied over the end of
  `key_buffer` (`CRPbDictionaryView::searchDictionary`; so in the program this fork started from).
- **A page of a DjVu over 46340 x 46340 pixels** at its own size: the product did not fit in the 32
  bits of a `long` (`pb_pagedoc.cpp`).
- **The bookmarks of a PDF or a DjVu on a full memory** (`PbPageWindow::saveState`, `setMode`): the
  result of the writing was not looked at, and the file cut short took the place of the good one.
- **The lists of the firmware** (`extensions.cfg`, `desktop/view.json`) are on the disk (`fsync`)
  before they get their names: on FAT a file renamed without it may be empty after a loss of power.
- **An update broken off by a loss of power** (`install.sh`, `system/bin/cr3-pb.app`): between the
  two moves of the installer the launcher removed the unpacked version and the previous one. The mark
  of the update is made before the first move; the launcher puts the previous version back when there
  is no program, and has the installer end its work (`install.sh ... finish`: the files of the user,
  the launcher, the item of the Applications screen) when the new version is in its place. `sync`
  between the steps: FAT writes them to the disk in any order. The launcher is replaced by a rename,
  there is no moment without one; a package `unzip` could not unpack is not installed. The way back
  from a version that does not start is held the same way. Checked on the PC: the installer killed at
  65 places and the way back at 17, a program that runs, its launcher, the fonts and `crlog.ini` were
  there after the next starts each time. (The launcher that installs this version is the one of the
  version before: its part works from the next update on.)
- **A book sent to an SMB server over one with its name**: the old one was emptied at the start and
  deleted when the transfer broke off. The book is sent as `<name>.part` and renamed when it is whole;
  the result of the closing and of the reading is looked at (`pb_netsrc.cpp`).
- **A book that ends the program while its title or cover is read** would end it at every start that
  opens the file manager where it was left. The book being read is named in
  `system/state/cr3/books.reading`; found there after two runs in a row, it is not read again (once
  may be a reader switched off), and its title is kept when only the cover was being read.
- **The log turned on and its file not made** (no card, no room): the first bytes were written through
  a NULL pointer (`CRFileLogger`, found by clang-tidy; so in the engine).
- **The touch menu** did not set at its creation whether the finger drags the bar of the pages: a menu
  opened under a finger that moved on could take it for a drag to another page (found by clang-tidy;
  so in the program this fork started from).
- **A book sent or downloaded** is on the disk (`fsync`) before it gets its name, and before the
  sender over Wi-Fi is told that it is taken.

**It did not work as it should**

- **A book of a server with `: ? * " < > |` in its name** could not be downloaded: the FAT of the
  reader takes no such name; a name with `../` left the folder. The name goes through
  `pbSafeFileName`, which the transfer over Wi-Fi had for itself.
- **The transfer over Wi-Fi** (`pb_wifitransfer.cpp`): a long Cyrillic name was cut in the middle of a
  letter; what a file being written had written already was counted twice against the free room; two
  files sent at once could take the same room; after 200 files the count and the log stopped; the
  minutes without files were counted by the clock of the reader, which jumps when Wi-Fi sets it.
- **The text of an HTTP error of a catalog** (404, 500) could be kept as a book (`OpdsBrowser::download`);
  a file cut short by a full memory was taken as whole (`web::easycurlBinary`).
- **Two connections at once**: only the position sync waited for its own thread turning Wi-Fi on; the
  catalogs, the file manager, the transfer and the update asked the firmware for another one. One
  function for all of them: `pbEnsureNetwork`.
- **The rows of Webster's 1913**: the compiled expressions were not freed at each word.

**Speed**

- **The automatic check for an update is made by a thread** (`PbOta::autoCheck`, `autoFinish`): in the
  thread of the program it held the pages until GitHub answered, at every start with Wi-Fi on. The
  question about a new version waits for the book on the screen, with no menu and no other question
  over it (`PbOta::offer`); after the screens of the update were opened it is not asked.
- **A key of the keyboard, a mark of a list**: `PartialUpdate` of the firmware takes a width and a
  height and was given the right and the bottom edge: everything below the area was updated too (so in
  the program this fork started from). The rows drawn are updated now.
- **One request in place of two** for the update and the position sync on a reader where no check of a
  certificate works (InkPad 4): they go through `web::requestChecked`, which keeps the way that works.
  A server with a certificate of its own no longer turns the check off for the others, also when it
  is the first one asked.
- **The file manager sorts a folder** by texts made once for each row, not in every comparison.
- "Selected dictionaries" looks a word up in the first dictionary once.

**The code**

- `pb_fileutil.h`: the end of the writing of a file under a temporary name (`pbCommitFile`), a name
  of a file, a clock nobody sets. `pb_uitext.h`: the texts of the screens (`tr`, `u32`), eight copies
  before. The loop that closed the windows over a book given by another start is gone: they are closed
  before it (`pbCloseMenusOverBook`), and it would have dropped changed settings.

## 0.0.9.0-opds — 2026-12-21

The plan of the version: an item of its own on the Applications screen, file associations without
the switch, a file manager, network sources and a transfer of books over Wi-Fi.

The release: the code of `0.0.9.0-opds-alpha2` with the version of the release, nothing else
changed. Test builds: `0.0.9.0-opds-alpha1` (2026-12-20), `0.0.9.0-opds-alpha2` (not published, its
fix is in the release).

### The separator of the book rows of the file manager was "Â·" (alpha2)

- In the row of a book ("Read: 0%  ·  fb2  ·  621 KB  ·  date") and in "Book info" of the file
  manager the separator was shown as "Â·" (the owner, InkPad 4). It is UTF-8 (`DOT`,
  `opds/opdsmenu.cpp`), and `<<` of an engine string appends 8-bit text byte by byte, as
  Latin-1; the constructor of `lString32` reads UTF-8. The three places put it in through the
  constructor now (`pb_filemgr.cpp`); the other appends of the manager, the network folders and
  the transfer are of ASCII text.

### The icon of the item "CoolReader" in the look of the firmware's icons (alpha1)

- The icon was a book in heavy lines on a gray disc, the tapped one the same on a dark disc: next
  to the icons of the firmware (thin lines, no background, no fill) it looked foreign (the owner,
  by a photo of the Applications screen of InkPad 4). It is the open book of Lucide
  (`thirdparty/lucide/book-open.svg`, ISC, 1.94.0) with the letters C and R set in Segoe UI, lines
  of about 3 px of 128, no background; the tapped icon has the same picture with heavier lines.
  `dev/tools/make_app_icon.py` makes both files (Edge headless draws the picture at 1024 px).

### The item "CoolReader" of the Applications screen, file associations set by the program (alpha1)

- **A start without a book** (`main`, `pbBookForStart`, `cr3gui/src/cr3pocketbook.cpp`): it said
  "No book to open!" and ended. It opens the book that was open last now, at its page; the name
  of that book is kept in `system/state/cr3/last.book`, written when a book is named to the program
  (`pbRememberLastBook`). With no such book, or its file gone, the manual in the language of the
  reader opens. A book that does not open is forgotten, so that the next start opens the manual.
- **A copy that runs** is brought to the screen by a start without a book, with the book it has
  open: by the launcher (`system/bin/cr3-pb.app`, `SetActiveTask` of `iv2sh`) and by the program
  where the launcher could not (`pbHandBookToRunningCopy`). On a colour reader "one copy" is off,
  as before: a second copy starts.
- **`applications/CoolReader.app`**: the item of the Applications screen; it runs the launcher
  without a book. Its title and icon (`applications/icons/coolreader.bmp`, `coolreader_f.bmp`,
  128 x 128, 8-bit gray) are named to the firmware by the entry `U_CoolReader` of
  `system/config/desktop/view.json` (firmware 6), which is also named in the list `apps` of the
  first group of the screen, put in at every start when it is missing or different. The first
  build of alpha1 wrote the entry as the comment of the file describes it
  (`"icon": { "path": "applications/..." }`, not in a group): InkPad 4 showed the icon of the
  firmware. The entry has whole paths as plain strings now and is in the group, the form the
  guides of KOReader (MobileRead wiki) and Taranis give for firmware 6.8 (`pbAppItemSet`, `cr3gui/src/pb_appitem.cpp`,
  cJSON). A file that is not JSON of the known form, or no file (firmware 5), is left alone: the
  item is there with the icon the firmware gives an unknown program.
- **The package has no file associations any more**: `system/Config/extensions.cfg` replaced the
  list of the reader at every install, with the lines of other programs (KOReader). The program
  sets the list at its first start on a reader (`pbOpenWithFirstStart`, `pb_openwith.cpp`): it is
  put first in the lines of all its kinds of files, the other programs of the lines stay. Once
  only: the marker `system/config/cr3/associations.set`. A list that names the program already (a
  reader set up by a package up to 0.0.8.7), or such a list moved aside by the switch
  (`extensions.bak`), is left as it is. The web extensions the list of the package named (mht,
  asp, cgi, jsp, php, pl) get their lines from the program now.
- **Reset the file associations** (*Settings → File associations*, the last line;
  `PB_CMD_OPENWITH_RESET`, `pbOpenWithResetIn`): after a question of the firmware the program is
  taken out of every line; a line with no program left and a line that says what the list of the
  firmware says go, a list with no line left is removed. The entry of the item in `view.json` goes
  too (put back at the next start of the program, if it is kept).
- **The firmware is told** (`pbOpenWithNotify`): the event 154 to every task, by `iv2sh
  SendEventTo -1 154`, as the switch did, after the first start, a change in the settings and the
  reset. The probe of 0.0.9.0 (InkPad 4, firmware 6.8) saw the event taken.
- **`Cool Reader Selector.app` is removed**: the package does not have it; `install.sh` (while
  the marker of the first start is not there) and the program at its first start delete it from
  the Applications screen, once: a switch the user puts there afterwards stays. A list it moved aside
  (`extensions.bak`) stays.
- **The package checks** (`dev/build/build_package.sh`): nothing of `system/config` or
  `system/state`; in `applications` the item and its two icons.
- **Checked on the PC** (a check program with the lists of the owner's reader): a reader without
  a list gets 24 lines with the program first, the second start does nothing, the reset removes
  the list; the list of the package 0.0.8.7 with a line of KOReader is kept at the first start,
  and the reset leaves the line of KOReader alone; a list moved aside by the switch is kept;
  `view.json` of the reader gets the entry once, stays valid JSON, the entry is taken out; a file
  that is not JSON is left alone.
- **Seen on the reader** (InkPad 4, the first build of alpha1): the item opens the book read
  last; the first start left the list of associations as it was, wrote the marker, removed the
  switch and put the entry into `view.json`; the icon stayed that of the firmware (above). A
  package copied by USB while the program of the version before runs in the background: the
  reader ran the old program until its restart ("No book to open!" at the item).
- **Not checked on a reader**: the icon with the entry in its new form, the reset, a book of an
  archive as the book read last, a reader that never had the program.

### The file manager (alpha1, the build after the owner's check of the item and the associations)

- **The file manager** (`cr3gui/src/pb_filemgr.cpp`, `pb_filemgr.h`): the folders of the reader
  and the books in them, as in CoolReader for Android (`FileBrowser`). It opens from a new icon
  of the top row of the touch menu, right of "Home" (`touchMenuIcons`, `PB_CMD_FILE_MANAGER`).
  The first screen: the books read last (the history of the program), the internal storage, the
  SD card when `/mnt/ext2` is a mount point, the favourite folders. A tap opens a folder or a
  book; the arrow of the title goes one level up and from the first screen back to the book, a
  long press on it back to the book at once. A long tap on a row: the menu of the firmware
  (`OpenMenu`): open, book information, delete the book (after a question; not the open book and
  not a book inside an archive), a folder to the favourites or out of them.
- **The rows** (`FmItem`, a row of the touch list `OpdsMenu` that draws itself): the cover or a
  plate with the format, the title, the authors, the series with its number, and in small gray
  letters what was read (the history), the format, the size and the date of the file; a folder:
  an icon and the count of its books and folders. Not the rows of the OPDS screens (the owner).
  The rows of a screen share its height (`OpdsMenu::setupRowsOfHeight`, new).
- **The titles and the covers** (`cr3gui/src/pb_filemeta.cpp`): read from the file without
  laying the book out. FB2 (also in a ZIP): the head of the file up to the end of its description,
  parsed alone (`LVParseXMLStream`, `extractDocTitle`, `extractDocAuthors`, the sequence by its
  attributes); its cover by `GetFB2Coverpage`. EPUB: the OPF (`EpubGetRootFilePath`, the creators,
  the calibre series), the cover by `GetEpubCoverpage`. Other formats: the name of the file. Kept in
  `system/state/cr3/books.cache` (a text file of lines with the size and the time of the file: a
  file changed is read again; SQLite of the plan was not taken, it is not linked into the program
  and a text file is enough for thousands of books) and the pictures of the covers in
  `system/state/cr3/covers` (raw pixels at the size of the row, gray on a gray screen). The list
  is shown first; the counts of the folders and the covers of the rows on the screen are read
  after it, by a timer, about 350 ms at a time, and the rows drawn again (`scanStep`). A JPEG
  cover is decoded by libjpeg at 1/2, 1/4 or 1/8 of its size, the smallest not below the size of
  the row (`decodeJpeg`); other pictures by the engine. The spaces of titles, authors and series
  are made single (FB2 puts a space for a middle name that is not there).
- **Sorting**: the folders first, by name; the books by the setting. Sorted by titles or authors,
  the books of a folder not in the cache are read before the list is shown, up to 300 (a folder
  with more is sorted by what is known and read screen by screen), with the hourglass when more
  than 8 are read.
- **Opening a book** (`pbOpenBookOfManager`, `cr3gui/src/cr3pocketbook.cpp`): the page of the book
  read is told to the firmware (`saveState`), the book is opened as a book given by another start
  (`pbOpenHandedBook`: the position kept, a PDF or DjVu in the picture mode, the book that was open
  shown again when the new one does not open), and put in the list of the last opened.
- **A start from the item of the Applications screen**: the state of the manager is kept in
  `system/state/cr3/manager.state` (on the screen or not, the place). A start without a book posts
  `PB_CMD_FILE_MANAGER` with 1, done before the first picture: the manager is shown again where it
  was left, or what the setting asks for. A start with a book from the library writes that the
  manager is not on the screen (`bookShown`); a book given by another start closes it
  (`closeForBook`, `pbTakeOpenRequest`).
- **"File manager settings"** (`settings.cpp`): the view (with covers / one line), covers on or
  off, their size (small, medium, large), titles and authors from the books, the sort (file name,
  author then title, title then author, date, size) and its order, hide the folders without books
  (a walk of 6 levels and 3000 names at most a folder), show the hidden folders, what a start
  from the Applications screen shows, and the favourite folders (a tap takes one out; added by a
  long tap in the manager). Every setting of the manager is there and only there (the owner).
- **The icon** `icon_files.png` and `icon_files_tap.png` in every skin that has the icons of the
  top row (`pb618fw5`, `pb626fw5`, `pb631fw5`, `pb700fw5`, `pb740fw5`, `pbXfw5`): a half-open
  folder in lines, drawn in the look of the icon "home" of the skin (its size, its line width,
  its background and the tapped look). The top row has 10 icons; on a narrow screen they are made
  smaller so that a gap stays between them.
- **Translations and manuals**: the strings in Russian and Ukrainian; the sections "File manager"
  (the reading menu) and "File manager settings" in the three manuals, the icon in the list of the
  reading menu, the start from the Applications screen.
- **Checked on the PC** (a check program with `pb_filemeta.cpp` and the engine of the bench, the
  26 FB2, FB2.ZIP and EPUB books of the bench): titles, authors and series read for all, the covers
  of 20 books drawn right, a second read from the cache and the cover files. Time of a book on the
  PC: the title 0 to 12 ms, the cover 1 to 48 ms (FB2 with a cover of 1500 x 2400: 36 to 60 ms
  before the scaled JPEG decoding, 25 to 48 after; most of the rest is the parse of the base64 of
  the FB2 file). The fix found by it: the kind of a file name with a digit (`.fb2`) had the digit
  changed by the upper-casing, and the program crashed on EPUB without a font manager (the check
  program only; the program of the reader has one).
- **Found by a reading of the code before the first build** (`pb_filemgr.cpp`), fixed:
  - *two lists one over the other*: one level up to another screen of the parent folder, the
    answer to the question of the deletion and the deletion itself showed a new list while the
    old one was open; the old one stayed under it and came to the screen in place of the book
    when the manager was closed. `showList` closes the list that is open first; the screen to
    show is given to it (`_focus`, the `screen` of `goPlace`), so the list is drawn once, not twice.
  - *the list drawn over a window of the firmware*: the rows were read by the timer and drawn
    again while the menu of a long tap, the question of the deletion or the message "Book
    information" was on the screen; the question is closed by the program when it is drawn over
    (`CRPocketBookScreen::update`), the menu and the message would stay open and unseen. The
    reading waits (`_hold`) until the menu or the question is answered, 15 s for the message.
  - *the pictures of the covers kept for every screen turned*: up to 300 KB a picture, a folder
    of a thousand books turned through kept them all. Only those of the screen shown are kept.
  - a deleted book left its line of the cache and the files of its cover (`pbBookMetaForget`).
  - the state file was written at every turn of the screens; it is written when it has changed.
  - a place the manager does not know in the state file gave an empty list; it gives the first screen.
  - what was read of a book in an archive was not shown in the row of its folder (the history
    names it "archive@/book").
  - the books read before a list sorted by titles is shown: no longer than 6 s
    (`PB_FM_SORT_READ_MS`); an EPUB takes 3 to 12 ms on the PC, a reader is many times slower.
- **Seen on the reader** (InkPad 4, the first build with the manager), fixed:
  - *"Delete the book" → "Yes" deleted nothing*: the answer posted the deletion while the list was
    open, and the command went to the list, which does not know it (the log: `CRMenu::onCommand()
    - unsupported command 60009`). The deletion is done at once (`deleteAnswered`).
  - *no way out of the menu of a long tap*: the last line of it is "Cancel".
  - *"File manager settings" stood on the second screen of the settings*, after "File associations";
    it stands under "Control settings" now, on the first screen (the owner), in the manuals too.
- **Known and left**: the files of the covers and the lines of the cache of books removed outside
  the program stay (about 15 KB a cover on a gray screen); a start into the manager opens the
  book read last first (the time of an opening of a book); the top row has 10 icons of 150 px on
  a screen of 1404 px, drawn at 138 px.
- **Not checked on a reader**: none of it.

### Network folders in the file manager: FTP, WebDAV, SMB (alpha1)

- **Where** (the owner: "where are my FTP, WebDAV, Dropbox?"): on the first screen of the manager,
  under the favourite folders, a row for every server and the last row "Add a network folder"
  (`readRoot`, `cr3gui/src/pb_filemgr.cpp`). A tap on "Add" offers the kind (a firmware menu,
  `showKindMenu`), then the card of the server opens (`FmCard`): a tap on a row types its value
  on the keyboard of the firmware, spaces only clear it; "Check the connection", "Open", "Take out
  of the list". A long tap on the row of a server opens the card too ("Settings of the folder").
  The servers are kept in the settings by field (`cr3.pocketbook.net.server.N.*`, up to 30).
- **"First screen"** (the owner: a way to the top from any depth): every place but the first
  screen begins with that row (a house, `insertHome`); the arrow of the caption stays one level up.
- **The sources** (`cr3gui/src/pb_netsrc.h`, `.cpp`), one interface for the three kinds:
  - *FTP* through the libcurl of the firmware: MLSD, and LIST with the lines of `ls -l` servers
    and of Windows when MLSD is refused; anonymous without a login; passive or active mode;
    delete, a new folder (`CURLOPT_QUOTE`), upload (`STOR`). No FTPS (the owner).
  - *WebDAV*: PROPFIND with depth 1 read with the XML parser of the engine (names without their
    prefixes), GET, PUT, DELETE, MKCOL; any authentication the server asks for.
  - *SMB 2 and 3*: libsmb2 7.0.0 compiled into the program (`thirdparty/libsmb2`, the
    configuration of the SDK kept in `thirdparty/libsmb2-config/config.h`; no Kerberos, no
    DCE/RPC); signing on, a timeout of 30 s.
- **No Dropbox** (the owner): it was written as KOReader has it, with an app of the user made in
  the console of Dropbox (its key and secret, an access code got on a phone); a reader of this
  program will not make an app of Dropbox. Taken out with its card, its QR screen and its texts.
- **Web requests** (`cr3gui/src/web.h`, `.cpp`): a login and a password, any authentication, an
  upload from a file (PUT, STOR or POST), FTP commands, a request without a body, the active FTP
  mode, the type of the body. `requestChecked` tries the ways of the certificates in turn: of
  libcurl, the folder of the firmware `/ebrmain/share/ssl/certs`, its bundle, then no check (the
  probe of stage 0: the bundle gives code 77 on the InkPad 4); the way that worked is kept.
- **Downloads** go to the folder for the downloaded books (`/mnt/ext1/Books`, a setting of the
  manager) as `.part` with a progress bar, renamed at the end; the room is checked first and
  200 MB always stay free; a file that is there is replaced only after a question; the library
  of the firmware is asked to read the folder again; a downloaded book is offered to be opened.
- **Uploads**: a long tap on a book of the reader, "Send to a network folder", a server: the book
  goes to the folder of that server opened last, or to its top.
- **Errors** of the servers in words (`requestError`, the errors of libsmb2) in a
  message and in the row of an empty list.
- **Checked on the PC** (a test program against the public FTP server of Rebex, read only): the
  list of the top and of a folder of 16 files, a download of 379 bytes with its progress, the
  refusals of a deletion, of a new folder and of an upload in words, a wrong password, a host
  that is not there, SMB to a computer without SMB; the LIST lines of vsftpd, busybox
  and Windows and the MLSD lines read with names in Cyrillic and with spaces.
- **Found by a reading of the code before the first check on a reader**, fixed:
  - *FTP: "Delete on the server" and "New folder here" named the path from the top of the server*
    (`DELE /a.fb2`), the lists and the files from the folder the login opens (libcurl reads an FTP
    address so). On a server whose login opens a folder of its own the command would fail or
    touch another file of that name. The commands name the path from the folder of the login
    (`FtpSource::relative`).
  - *WebDAV: a book sent to a server that asks for a login could fail* with
    `CURLE_SEND_FAIL_REWIND`: the server answers 401 to the first request, and libcurl could not
    start the file again. It can (`requestSeekFile`, `CURLOPT_SEEKFUNCTION`).
  - *SMB: after an error that is not an answer about a file* (a timeout, a connection closed) the
    next action connected a context that was connected already. The context is dropped and made
    anew (`_broken`).
- **Seen on the reader** (InkPad 4, the owner's check of the build with the network folders), fixed:
  - *a book downloaded from a server and opened at the question was not seen*: it was opened under
    the list of the manager, which stayed on the screen (a tap on a book closes the list; the
    answer did not). The list is closed first (`answered`, `ASK_OPEN`). The other places a book is
    opened were looked through for the same fault: a tap on a book closes the list itself; a
    book given by another start (from the library while the program is in the background)
    closed only the list of the manager, and was opened under any other screen of the program
    left open (the card of a network folder, the OPDS catalog, the settings). Every screen over
    the book is closed then (`pbTakeOpenRequest`); the picture view of a PDF stays, it is the book.
  - *an EPUB packed in a ZIP did not open, and nothing was said*: the engine took only FB2, HTML, RTF, TXT, PML and FBD from
    an archive (`loadDocumentInt`, `crengine/src/lvdocview.cpp`). A ZIP that holds an EPUB and no
    book of those kinds is read as that EPUB now (into memory, up to 128 MB). The message "Cannot
    open the file" was shown before the screen was drawn and drawn over at once; it is shown after
    (`pbOpenBookOfManager`, and a book given by another start).
  - *WebDAV at an address of the home network with a port and without a scheme*: the address was taken as https, and the
    server, which answers over http, gave curl 35 ("SSL received a record that exceeded the maximum
    permissible length"). An address without its scheme is http now; https to a server without
    encryption is told in words.
  - *SMB without a login*: libsmb2 logged in as the user of the reader (`root`) and Windows
    refused it (`STATUS_ACCESS_DENIED`). Without a login the program logs in as "Guest" with no
    password, then anonymously; the refusal of both says that a login is needed.
  - **Anonymous connection** (the owner): a switch in the card of FTP, WebDAV and SMB, on for a
    new folder. On, the rows of the login and the password (and of the domain for SMB) are not
    shown and nothing of them is sent: FTP as anonymous, WebDAV without a login, SMB as a guest,
    then a null session. Off, the rows come back with what was typed. A folder kept before the
    switch is anonymous when it had no login and no password (`PbNetServer::anonymous`, the key
    `anonymous` of the list).
- **Known and left**: a download or an upload begun cannot be stopped (the program waits for it);
  a server whose certificate cannot be checked is used without the check, as the update does; a
  book sent to a server takes the place of a file of its name there without a question.
- **Not checked on a reader**: all of it.

### Books sent to the reader over Wi-Fi (alpha1)

- **Where**: the settings, the folder "Wi-Fi transfer settings" under "File manager settings":
  "Start the Wi-Fi transfer", the folder for the books (`/mnt/ext1/Books`), the port (8080, 8000,
  8888, 80) and the stop without files (5, 10, 20, 30 minutes, never; 10 by default). All of it
  works without a setting.
- **The screen of the transfer** (`cr3gui/src/pb_wifitransfer.h`, `.cpp`): Wi-Fi is connected
  when it is off (`pbNetConnect`), the address and its QR code (qrcodegen 1.8.0, `thirdparty/
  qrcodegen`), the folder, what is being taken with its per cent, the files taken, the room free,
  a big button "Stop the transfer"; "Connect Wi-Fi" when Wi-Fi is lost.
- **The server**: CivetWeb 1.16 (`thirdparty/civetweb`; without HTTPS, CGI and served files) on
  the port set or the next nine, 3 threads. The page (in the language of the program) sends the
  files one by one as `POST /upload?name=` with the raw body, shows the per cent of each; `/info`
  gives the room free. No password (the owner: a home network).
- **Limits** only where something breaks (the owner): the size must be told by the browser, the
  room is checked with the files already being taken and 200 MB always left free, again every
  8 MB of writing; no file of 4 GB or more on FAT32; a name that is there gets " (2)"; the file is
  written as `.part` and renamed at the end; a broken transfer leaves nothing.
- **Sleep**: while the transfer is on, the reader is kept awake and Wi-Fi alive (`BanSleep`,
  `PostponeTimedPoweroff`, `NetMgrPing`, looked up in libinkview at run time, so an older firmware
  still starts the program); the transfer stops with the button, the arrow of the caption, when
  the program leaves the screen (`EVT_EXIT`, `EVT_BACKGROUND`) and after the time without files;
  after the stop the library of the firmware reads the folder again.
- **Found by a reading of the code before the first check on a reader**, fixed:
  - *a file with no room for it was shown by the browser as a broken connection*: the refusal was
    sent while the browser was still sending the file. The page asks first (`/check?size=`), and
    shows the reason.
  - *the screen of the transfer stayed open with its address after the program had left the
    screen* (the server was stopped by the event of the firmware). The stop closes the screen
    (`stopNow`); the stop after the time without files goes back to the settings as the button does.
  - the button "Send" of the page did nothing: the files were sent as soon as they were chosen.
    It is taken out, the manuals say so.
  - the threads of the server read the translations of the program (the room free, the units);
    they are translated at the start. Two files of one name sent at once wrote into one `.part`;
    each has a number in its name. The per cent on the screen moved every 8 MB; every megabyte now.
- **Known and left**: no password, so any device of the Wi-Fi network can send a file to the
  folder while the transfer is on (the owner: a home network).
- **Not checked on a reader**: all of it.

### Steps of the work in the log, and their reading on the PC (alpha1)

- **`pbLogStep`** (`cr3gui/src/pb_debug.cpp`): with the log on, a line "step:" at the start, a
  book laid out, every 20 pages turned, the contents, the background and back, the exit, the close
  of a book, a place of the file manager, an OPDS list, the start and the stop of the Wi-Fi
  transfer: the memory in use and its peak (`VmRSS`, `VmHWM`), the threads, the open files, the
  process and the seconds since the start. Nothing is read with the log off.
- **`dev/tools/analyze_cr3log.py`** reads `cr3log.prev.txt` and `cr3log.txt`: the runs of the
  program and how they ended, copies of the program at the same time, the steps of a name from the
  first to the last with what grows (memory over 8 MB, threads, files), the slow places (1.5 s and
  more), the errors and the events of the firmware per process.

## 0.0.8.7-opds — 2026-12-20

The release: the code of `0.0.8.7-opds-alpha2` with the version of the release, nothing else changed. Test builds: `0.0.8.7-opds-alpha1` (2026-12-17), `0.0.8.7-opds-alpha2` (2026-12-19).

### Colour screens in the main line (alpha2)

- **The line `color` is joined to `master`** with its four test builds (`0.0.8.7_color-alpha0.1` to `alpha0.4`, below). One program for every reader: what concerns a colour screen runs only on one.
- **How a colour screen is told** (`pbColorSetup`, `cr3gui/src/cr3pocketbook.cpp`): the screen canvas of the firmware has 24 bits a pixel (`GetCanvas()->depth`), not a list of models. Seen on a reader: PocketBook 700 Era Color (PB700K3, firmware 6.10) gives 24. The other colour readers (InkPad Color, Verse Pro Color and the like) are taken by the same rule and have not been seen.
- **Only on a colour screen** (`pbColorScreenFound`, `pbColorModeOn`): the buffers of 32 bits, the colour updates and the colour adjustment of the firmware, covers, pictures, PDF and DjVu in colour, the row "Color on a color screen" of the settings; "Close book" on the screen without the way through the background (`pbQuitViaBackground`); no one copy of the program (`pbInstancePublish`); the book database of the firmware is not written (`CRPocketBookGlobals::saveState`, alpha0.4). A gray reader takes none of these ways.
- **On every reader**, with the same result on a gray one:
  - the registers d8-d15 are kept out of the code (`cr3gui/src/pb_vfp_reserve.h`; it is an option of the compiler for the whole program and cannot be chosen at the start), and the calls of the firmware that update the screen are watched (`PbVfpGuard`);
  - the bitmaps of the firmware (icons of the touch menu, the quick menu, the cover for the reader turned off) are made in one place (`PbBitmapBuf`), the same pixels on a gray screen;
  - the gray of a cover on a buffer of 8 bits is right (`lvgraydrawbuf.cpp`, below);
  - the update reads versions with the word `color` (`ota_core.h`, below).
- **The two switches of the tester package are back** (`cr3gui/src/cr3pocketbook.h`): `PB_OTA_ENABLED` 1, `PB_LOG_DEFAULT_ON` 0. The program update is there again; the log is off until "Debugging" turns it on (a reader that had a test build of the colour line keeps its log on until then). The lines the colour work added to the log stay: the screen, the registers, the tasks of the firmware at the exit, the steps of "Close book".
- **Changed** (`pbTasksToLog`): the tasks of the firmware at the exit are asked of the firmware only while the log is on. New in this version for a gray reader, and the log must not change what the program does.
- **New in the log** (`pbLogNeonEpdc`): whether the firmware has the NEON code of the screen that does not keep d8-d15 (`epdc_neon_0_step` of `libhwconfig.so`). KOReader found that code and turns its compiler off around the screen calls of such a firmware (`_hasNeonEpdc` in koreader-base, `ffi/framebuffer_pocketbook.lua`): the cause the logs of the tester pointed to, named by another project. Looked up only while the log is on and only in a library that is loaded already (`RTLD_NOLOAD`).
- **Not checked on a reader**: the program with d8-d15 kept out on a gray reader (a page turn and a layout as fast as `0.0.8.7-opds-alpha1`); the joined program on a colour reader.

### A frame of a PDF page left memory behind (alpha1)

- **The cause** (`PbPdfDoc::render`, `cr3gui/src/pb_pagedoc.cpp`): the device that draws the kept copies of the pictures (`ImageDevice`) holds a reference of its own to the draw device of the library behind it, and the reference the draw device is made with was never dropped. Every frame drawn (a page turn, the frame prepared ahead, the small picture of the content box) left its draw device in memory until the program was closed. In the original view of a PDF since `0.0.8-opds-alpha3`, on every reader; DjVu and the books have no such device. Found when the code of the pages was read anew.
- **Fixed**: the reference is dropped.
- **Checked on the PC**: one frame of 400 x 500 drawn 4000 times: the process grew from 9.8 MB to 78.8 MB with `0.0.8.6-opds` (17 kB a frame) and stays at 9.9 MB now; a scan drawn 1000 times does not grow either. 43 pages of the sample PDF files, four frames each, are the frames of `0.0.8.6-opds`.
- **Not checked on a reader.**

### The line for colour screens: test builds `0.0.8.7_color-alpha0.1` to `alpha0.4`

The line for readers with a colour screen: the branch `color`, made from the release `0.0.8.6-opds`. Test builds: `0.0.8.7_color-alpha0.1` (2026-12-17), `0.0.8.7_color-alpha0.2` (2026-12-17), `0.0.8.7_color-alpha0.3` (2026-12-18), `0.0.8.7_color-alpha0.4` (2026-12-18).

#### A reader with a colour screen: the book database of the firmware is not written (alpha0.4)

- **The tester about alpha0.3** (PB700K3): the library of the firmware still does not open after some exits, and the program became slower: "Close book" answers after several seconds. With alpha0.2 put back it is quick again. The colour pictures are right.
- **His two logs of alpha0.3**: `bsSave` of libbookstate took 5125.4 and 5127.2 ms (`bsLoad` 52.3 and 27.0 ms) and said "saved" both times; "Close book" waited 5185.1 and 5164.7 ms for it and the program ended properly (`EVT_HIDE`, `EVT_EXIT`). The tasks of the firmware are the same nine at the start and at the end of each run. The reader was restarted between the two runs (other process numbers of the tasks of the firmware). The book information window opened in 344 ms; slow menus are not in these logs.
- **What the times say**: the same time to a few ms in both runs is a wait of the firmware that runs out, 5 seconds, in every save on that reader. On InkPad 4 a save takes 0.34-0.36 s, and 5 s only when the book is left right after its cache file was written. A call cut short is not the cause of the hang: the library hangs with the call waited for too. The call itself is the only one into the firmware at the exit that goes wrong on that reader, and it writes the database the library of the firmware lives on.
- **Changed** (`cr3pocketbook.cpp`, `CRPocketBookGlobals::saveState`): on a reader with a colour screen libbookstate is not called at all, one line of the log says so. The wait of alpha0.3 is taken out (`waitJobs`, `stateSaved`, `PB_STATE_WAIT_MS`, the block in `closing`): with no call there is nothing to wait for. The associated file, `BookReady` and `AddLastOpen` are as they were. The rest is alpha0.2: the book is closed on the screen, one copy of the program is off. Gray readers are as they were.
- **The cost on a colour reader**: the shelf of the firmware does not show the page read in this program. The place in the book is kept by the program itself.
- **A log of the release `0.0.6-17-63` from the same reader** (the tester put that release back to compare: "hangs all the time, often does not answer a tap"): one run of 13 s with a proper "Close book". That release has no log switch; it wrote the log because `crlog.ini` of the test build was still on the reader, and it keeps the last run only. It has no guard of the registers and tells the firmware the page in the thread of the program before `CloseApp()`.
- **That this removes the hang is not known.** With it the program makes no call into the firmware at its end besides `CloseApp()`. If the library hangs all the same, the behaviour of alpha0.2 is the one to keep for colour readers.
- **Not checked on a reader.** The build for a reader has 0 errors.

#### A reader with a colour screen: the program ends after the firmware has the page of the book (alpha0.3)

- **The tester about alpha0.2** (PB700K3): the hang of the library is still there and comes unevenly: at times never, at times after the first, second or third exit; once the reader restarted itself after a hang. So neither the way a book is closed nor one copy of the program is the cause, or not alone.
- **His two logs of alpha0.2**: both runs end properly and the same way, the tasks of the firmware are the same eight at the start and at the end of both (`eink-reader.app` 1409 and `explorer.app` "@Library" 1289 among them), nothing is started or ended by the firmware while the program leaves. Which of the exits hung is not known.
- **Found in them**: the page of the book is told to the firmware (libbookstate: `bsLoad`, `bsSetCPage`, `bsSave`, `bsClose`) by a thread that is not waited for (`CRPocketBookProStateSaver::saveState`, since `0.0.8.2-opds`, made for the Home key). At "Close book" the thread is started (`book state of the firmware 0.5` ms is the time of starting it) and the program ends 20 ms later. The line the thread writes when its call is over (`perf: book state of the firmware: bsLoad ... bsSave ...`) is in neither log, and in none of the logs of alpha0.1: **every "Close book" on that reader ended the process with a thread inside the library that writes the book database of the firmware.** The versions up to `0.0.8.1-opds` made the call in the thread of the program and ended after it.
- **Changed** (`cr3pocketbook.cpp`, `closing`, `CRPocketBookProStateSaver::waitJobs`, `CRPocketBookGlobals::stateSaved`): on a reader with a colour screen "Close book" waits for the thread before `CloseApp()`, 7 s at most (`PB_STATE_WAIT_MS`; the first step of the call takes 5 s when the firmware does not answer), and writes how long it waited and whether the call was over. The page stays on the screen meanwhile. Gray readers are as they were.
- **That this is the cause of the hang is not known.** It is the last thing the program does with the firmware at its end that the versions before `0.0.8.2-opds` did otherwise. The next log shows the times of the call on that reader and whether it is ever answered.
- **Not checked on a reader.** The build for a reader has 0 errors.

#### A reader with a colour screen closes its book on the screen (alpha0.2)

- **Why**: on the PocketBook 700 Era Color of the tester the library of the firmware does not open after "Close book" until the reader is restarted, also with the registers d8-d15 put back (alpha0.1, below). The one thing left that the program does differently from other programs is how it ends: since `0.0.8-opds` it asks the firmware for the home screen and ends 0.6 s later, in the background (`pbQuitViaBackground`). **That this is the cause is not known**: the package is made to find out.
- **Changed** (`cr3pocketbook.cpp`, `pbQuitViaBackground`): on a reader with a colour screen (`pbColorScreenFound()`: the screen, not the colour setting) the function answers "no", and the book is closed as before `0.0.8-opds`: the files are written, the page is told to the firmware and the program ends, all on the screen. Gray readers keep the fast way: nothing changes for them.
- **The cost on a colour reader**: the page stays on the screen while the firmware answers about the book (libbookstate). In the logs of the tester that answer took 0.4 and 2.4 ms and the files 38 and 142 ms; the fast way was made for a reader where the firmware took up to 5 s.
- **One copy of the program is off on a reader with a colour screen too** (`pbInstancePublish`), by a decision of the owner: the copy that runs does not write `/tmp/cr3-pb.instance`, so neither the launcher script nor a start of the program hands its book over (`SetActiveTask`), and every start opens its book itself, as before the rule of one copy. With it and the way a book is closed the program does nothing with the tasks of the firmware on such a reader. The cost: a book opened from the library while the program waits behind the home screen (the Home key) starts a second copy. Gray readers keep one copy.
- **The log**: the tasks of the firmware are listed at EVT_EXIT too when the book is closed on the screen, to compare with the lists of alpha0.1.
- **The tester about alpha0.1**: covers are in colour.
- **Not checked on a reader.** The build for a reader has 0 errors.

#### The firmware of a colour reader spoils the registers d8-d15 (alpha0.1)

- **A tester**, PocketBook 700 Era Color, `0.0.8.6-opds`: covers and pictures are gray (that release has no colour), and almost every time after the program is left the home screen hangs: the icon of the library gets dark and the library does not open, only a restart of the reader helps. Two logs of `0.0.8.6-opds`: both runs ended properly (the book closed in 0.76 s, EVT_BACKGROUND, EVT_HIDE and EVT_EXIT came), the second one started 12 s after the first, so the reader did not hang after the first. The log cannot see what the firmware does after the program has ended.
- **What the logs show**: `perf: EVT_SHOW: total 73854032049319.0 ms` in each of the seven events that drew, with a sane `to screen`. The total is the time now minus `perfStart`, a local of `main_handler` (`cr3gui/src/cr3pocketbook.cpp`). The machine code keeps it in the register d8 from the start of the event to the line of the log (`vldr d8, [fp, #80]` ... `vsub.i64 d8, d16, d8`). Counted back from the log (the clock of the reader at UTC+3), the register held `0xff0000ff0000ff00` every time, in both runs: the bytes `00 ff 00 00 ff 00 00 ff`, a mask of every third byte, as code for pixels of three bytes has. By the rules of ARM (AAPCS) every function returns d8-d15 as it got them; the code of the program does (the same binary gives sane totals on InkPad 4), so the drawing code of the firmware of this reader does not.
- **What it can break**: any 64-bit integer or double the program keeps in d8-d15 over a drawing call of the firmware. gcc 4.8 of the SDK has `-mfpu=neon` by default and keeps 64-bit integers in these registers too. In the logs only the number for the log was hit. **Whether the hang of the home screen comes from it is not known**: it is the one fault the logs show.
- **The registers are kept out of the code** (`cr3gui/src/pb_vfp_reserve.h`, `CMakeLists.txt`): d8-d15 are declared as global register variables in a header the compiler includes into every source file (`-include`), so the compiler keeps nothing in them. The first try, `-ffixed-d8` ... `-ffixed-d15`, did nothing: gcc 4.8 takes the options and uses the registers as before (a trial file: 12 commands with d8-d15 with and without them; the program built with them: 87 object files with such commands). With the header: a trial file 0 commands, the program 0 in every object file of `cr3gui`, `crengine`, `tinydict` and of the libraries built with them, the three commands of the watch aside. libjpeg-turbo sets compiler flags of its own and is built without the header (40 object files use the registers, properly), as the libraries of PDF and DjVu built apart are (`dev/pdfdjvu`): no call of the firmware is made under their code (the progress of a book being made is told from the code of the program).
- **A watch over the calls of the firmware** (`cr3gui/src/pb_vfpguard.cpp/.h`, `PbVfpGuard`): the registers are read before a call and after it; changed ones are put back, and the log gets a line `registers: changed by <call>: d8 <before> -> <after>; put back` (the first three times of a place) and, as the program ends, the counts of every place (`pbVfpReport`). Watched in `cr3pocketbook.cpp`: `Stretch` (three kinds of pixels), `FullUpdate`, `SoftUpdate`, `PartialUpdate`, `PartialUpdateBW`, `FullUpdateHQ`, `PartialUpdateHQ`, `adjustAreaDefault` in `CRPocketBookScreen`, and every event as a whole in `main_handler` (`a call that is not watched, in the event <number>`): that one tells of a call of the firmware outside the screen code. Putting the registers back is safe only because the compiler keeps nothing in them; without the header (a build for the PC) the watch does nothing.
- **The tasks of the firmware as the program ends** (`pbTasksToLog`, called in `pbQuitEnd`): the list the log has at the start (`one copy: task ...`) is written once more after "Close book", before `CloseApp()`: it shows what the firmware has in the foreground at the moment the tester sees the home screen hang.
- **What the next log of the tester answers**: which call changes the registers (the lines `registers:`), whether the totals of `perf:` are sane now, the model and the firmware (the line `colour:`), and the tasks at the end.
- **Checked on the PC**: the build for a reader has 0 errors and no warning in the new files; the machine code of the watch read (`vstmia` into the object in the constructor; in the destructor `vstmia` to the stack, eight comparisons, `vldmia` from the object); the package differs from the one built before in the program file alone (130 entries, the other 129 with the same checksums). **The watch has not been run**: there is no ARM emulator on the PC.
- **On the reader of the tester** (PB700K3, firmware U700k3.6.10.2359, canvas 1264 x 1680 of 24 bits; two logs of this package, 2026-12-17):
  - **The firmware changes the registers, in its updates of the screen.** `SoftUpdate` 9 calls of 9 and `PartialUpdateHQ` 1 of 1 changed d8, d9, d12, d13, d14 and d15 (d8 `ff0000ff0000ff00`, d9 `00ff000000ff0000`, d12 `00ff0000ff0000ff`, d13 and d14 as d8, d15 `0000ff0000ff0000`: the three turns of a mask of every third byte); the same values once in the first EVT_SHOW of each run by a call that has no watch of its own. `Stretch` of three bytes a pixel (10 calls) and `adjustAreaDefault` (1) changed nothing. The program has no command with these registers, so it is not a library of the program. The registers held 0 before every call and were put back; the totals of `perf:` are sane (244.4 ms where 0.0.8.6-opds had 73854032049319.0).
  - **The hang of the home screen stays**, so the registers are not its cause. The tester: the library did not open after the second exit. Both runs in the logs end the same way in the program (EVT_BACKGROUND 206 and 215 ms after the request, the end 753 and 658 ms after the command, EVT_HIDE, EVT_EXIT). The system tasks of the second run have other, lower process numbers than those of the first (taskmgr 1218 -> 1216, bookshelf 1175 -> 1174, the program 1638 -> 1272), and it started 45 s after the first ended: the reader was restarted between them, so **the exit that hung is taken to be that of the first log** (not confirmed by the tester).
  - **What differs in the tasks of the firmware as the program ends**: in the first log (the hang) the library `explorer.app` "@Library" the book was opened from is still listed (task 1269) and a new task of the stock reader `eink-reader.app` has appeared (1656, not there when the run began); in the second (after the restart, the book opened without the library) a new `explorer.app` "@Library" has appeared (1285) and `eink-reader.app` was there from the start (1241). What starts `eink-reader.app` is not known.
- **Next to look at**: the way a book is closed. The program asks the firmware for the home screen (`GoToBackground`), and ends 0.6 s later, in the background (`pbQuitViaBackground`); other programs end on the screen. Not checked on a gray reader with this package.

#### A package for a tester (alpha0.1)

The branch is not published: the owner hands the package over himself. Two switches in `cr3gui/src/cr3pocketbook.h` make it such a package; **both go back when the branch is merged into `master`** (`PB_OTA_ENABLED` 1, `PB_LOG_DEFAULT_ON` 0).

- **No program update** (`PB_OTA_ENABLED` 0; `PbOta::supported`, `fetch`, `download`, `autoCheck`, `onCommand`, `cr3gui/src/ota_update.cpp`): the settings have no "Program update", the list of actions for keys and tap zones has none, nothing is checked at the start, no request and no download is made whatever `cr3.ini` says. The releases on GitHub are gray: an update would take the colour away. A package put on the reader by USB is installed as before.
- **The log is on from the first start** (`PB_LOG_DEFAULT_ON` 1; new `pbLogByDefault`, `cr3gui/src/pb_debug.cpp`): `crlog.ini` is written when there is none, the level is INFO. "Debugging" turns it off as before, and it stays off.

#### Colour on colour screens (alpha0.1)

Owners of PocketBook Era Color asked for covers in colour; the owner wants the colour whole: covers, pictures of books, pages of PDF and DjVu files. Nothing was in colour for one reason: the buffers of the screen were gray (`CRPocketBookScreen::createCanvas`, 2 to 8 bits), and every picture lost its colour when it was drawn. **None of the authors has a colour reader: nothing of this was seen on one.** It is written from the sources of KOReader, which shows colour on these readers (`koreader-base`, `ffi/framebuffer_pocketbook.lua`, pull requests 2605 and 2616; `koreader`, `frontend/device/pocketbook/device.lua`), and from the header of the SDK 6.5 (`pocketbook/SDK_6.3.0`, branch `6.5`).

- **A colour screen is told by the screen canvas of the firmware: 24 bits a pixel** (`pbColorSetup`, `cr3gui/src/cr3pocketbook.cpp`). The SDK has no function for it; KOReader goes by a list of models.
- **A gray reader never enters this code.** `pbColorSetup` is the only place that turns the colour on, and on a gray screen it returns before the settings are read: `cr3.pocketbook.color=1` written into `cr3.ini` by hand does nothing there (the word of the owner), the settings have no row for it, and the program writes no such line itself. The buffers stay gray, a document is not told of the colour mode (`PbPageDoc::setColorMode`), the translators of PDF and DjVu get `colour` false.
- **The log** (*Debugging* on) has one line at every start that begins with `colour:`. On a colour reader: on or off, the model, the firmware, the canvas, the depth of a bitmap of the firmware, which of the three functions below its library has, the order of the bytes. On a gray one: the model and the depth of the canvas. It is the first thing to read in a log of a tester.
- **The setting**: Display settings, "Color on a color screen (needs restart)", `cr3.pocketbook.color`, on by default. The row is there only on a reader with a colour screen. Off, the program takes the gray way. "Gray buffer depth" is not used while the colour is on. Should the screen come out wrong, `cr3.pocketbook.color=0` in `cr3.ini` turns it off without the menu; `cr3.pocketbook.color.order=bgr` swaps the bytes, should a reader show red for blue.
- **The buffers of the screen are 32 bits of colour** (`CRPocketBookScreen::createCanvas`). The page buffers of the engine follow by themselves (`CRDocViewWindow`, `LVDocView::createPageImageBuf`): the engine is not changed. Covers and pictures of every book format keep their colours; so does text a book gives a colour to.
- **To the screen** (`CRPocketBookScreen::drawStretch`; `pbColorPack`, `cr3gui/src/pb_color.cpp`): the area as three bytes a pixel, R, G, B, through `Stretch(IMAGE_RGB)`. The direct copy to the canvas and the shift of the canvas stay for a canvas of one byte a pixel.
- **The update follows KOReader** (`CRPocketBookScreen::colourUpdate`, `adjustColour`, `update`; `pbColorFound`). The area going to the screen is looked through for coloured pixels (one pixel in four, the grid of KOReader). For an area with colour the whole canvas gets the colour adjustment of the firmware (`adjustAreaDefault`: without it the panel shows the colours pale), the area gets the high quality update (`FullUpdateHQ`, `PartialUpdateHQ`), and the canvas is put back as it was drawn (`restoreCanvas`), the way KOReader does it: the adjustment changes the canvas in place, and rows left adjusted would be adjusted twice by a later update. An area without colour is updated as on a gray reader, so a page of text is as fast as before; the first one after a coloured page gets the high quality update too, which takes the coloured traces off. The three functions are looked up in the library of the firmware (the SDK 4.81 has no `adjustAreaDefault`); one that is not there is left out.
  - Different from KOReader: a pixel counts as coloured when its channels differ by more than 24 of 255, and an area when 64 of the pixels looked at do (`cr3gui/src/pb_color.h`). KOReader takes any pixel with unequal channels; a gray scan kept as a colour JPEG would get the slow update at every page.
  - Different from KOReader: a small area of a window where only black and white changed (a key of the keyboard, the mark of a list) keeps its fast update over a coloured page.
- **The frame under the touch menu** (`CRPocketBookScreen::frameAgain`): the page is copied to the canvas anew when the firmware asks for the screen with the menu open; it gets the colour adjustment there too, and stays adjusted: it is the firmware that sends it to the screen.
- **The minute of the clock** (`CRPocketBookScreen::update`, the rows of the status line alone): a status line with colour in it gets the colour update; one without colour keeps the update of the clock.
- **Bitmaps of the firmware** (`PbBitmapBuf`, `LVImageSourceRef_to_ibitmab`): the icons of the touch menu, the picture of the quick menu and the cover for the screen of the reader turned off are made in one place now; a bitmap of 24 bits is filled in colour. Bitmaps of 1 to 8 bits as before, now copied row by row (the rows of a bitmap may be longer than those of the buffer; they were copied in one piece, past the end of the buffer). A bitmap of another depth (16, 32) is left white: its rows were copied from a buffer of a byte a pixel, two to four times past its end. Found when the code was read anew for safety; what depth a colour reader gives is in the line `colour:` of the log.
- **A page with colour of a PDF or a DjVu is shown in colour** (`PbPageWindow::drawShot`, `drawRibbon`, `draw`, `cr3gui/src/pb_pageview.cpp`). A frame is one byte of gray a pixel as before, or three bytes for a page with colour (`Shot::comps`). The steps of setting a frame are gray. **In the night mode such a page goes out in gray** and is inverted with the window: in colour it would be the negative of its colours, red shown as light blue. The frame kept stays in colour, so the mode changes without reading the page anew.
- **Which page has colour** (`PbPageDoc::pageHasColor`, `cr3gui/src/pb_pagedoc.cpp`). PDF: the commands of the page go once through the device MuPDF has for this question (`fz_new_test_device`, `PbPdfDoc::colourOfList`), with a device in front that keeps the pictures to itself (`ProbeDevice`: the device of the library stops at the first picture and would not see a coloured heading after it). A page with nothing but pictures in a colour space is gray after the first drawing when none of them has colour (`Slot::tint`, `decodedOf`): a book of gray scans saved as colour JPEGs is drawn the gray way. DjVu: a page of two colours has none; any other is drawn at a twelfth of its size and looked through (`PbDjvuDoc::colourOfPage`).
- **PDF and DjVu in colour** (`renderComps`, `decodedOf`, `ensurePicture`, `pbBlitColor`): the decoded copy of a large picture is kept in colour when it has any, with at most 8 megapixels (`PB_KEPT_RGB_PIXELS`, `pbHalfRgb`); the picture of a DjVu page takes 19 MB at most.
- **A PDF or a DjVu read as a book** (`pbPdfToBook`, `pbDjvuToBook`, the argument `colour`): pictures, drawings cut out of a page and the cover are packed in colour when they have any. A formula inside a line stays gray. The kept book of a colour screen has a name of its own (`bookOf`, `cr3gui/src/pb_pdfbook.cpp`), so the place read in the gray book of a file is not carried to its coloured book: the engine finds the place by the name and the size of the file. The gray book and its place are there again when the colour is turned off.
- **Checked on the PC**: a picture with named colour bars as an FB2, a PDF and a DjVu, and the cover of an EPUB, come out in colour with every colour in its place; a page of text is the gray page of today pixel for pixel. Gray: 70 pages of the sample PDF and DjVu files, four frames each, are the frames of `0.0.8.6-opds`; the books made of nine files with the colour off are the same byte for byte. A gray scan kept as a colour JPEG stays a gray page, the same scan with a red heading is a coloured one. On the PC a page of text takes 3 to 8 ms in the buffer of 32 bits against 0.2 to 2.5 ms in gray, the search for colour 0.4 ms, the packing 0.8 ms
- **Not checked on a reader**: what `Stretch(IMAGE_RGB)`, `adjustAreaDefault` and the high quality updates do on a colour screen, how fast they are, the order of the bytes, the windows of the program on a buffer of 32 bits.
- Known: a page of text with a coloured heading or link, and the yellowed paper of a scan, are coloured pages with the slower update.
- Known: the touch menu and the quick menu are updated by calls of the firmware, not through `update()`: over a coloured page they get no high quality update.
- Known: memory. The buffers of the screen and of the engine are four bytes a pixel (8.5 MB each on 1264 x 1680), a frame in colour is 6.4 MB, the copy of a large picture of a PDF page up to 24 MB. A page of a magazine with several large photographs can take a hundred megabytes more than on a gray screen.

#### The cover of an FB2 on a gray buffer of 8 bits took the blue of the picture for its gray (alpha0.1)

- **The cause** (`LVGrayDrawBuf::DrawRescaled`, `drawRescaledFrom32`, `crengine/src/lvdrawbuf/lvgraydrawbuf.cpp`): with 8 bits a pixel the lowest byte of the colour, its blue, was written as the gray: a red or a yellow cover came out black. With 2 to 4 bits the gray was right, so a reader with the usual buffer never showed it; a screen of 8 bits, or "Gray buffer depth" set to 8 bits, does. Found on the pictures of the PC check of the colour.
- **Fixed**: the gray is `rgbToGray` of the colour, as for the pictures inside a book. Fewer than 8 bits as before. Checked on the PC on 16 pages of four books: with 8 bits the cover with the colour bars has the right grays and nothing else changed, with 4 bits every page is the same.

#### The update over the network knows the colour line (alpha0.1)

- **The cause** (`cr3gui/src/ota_core.h`): the number after the point of `alpha0.1` was not read, so `alpha0.2` was the same version as `alpha0.1`, and a gray release of the same numbers was newer than any test build of the colour line: the program would have offered to replace the colour with it.
- **Changed** (`parseVersion`, `compareVersions`): `alpha0.2` is newer than `alpha0.1`; of two versions with the same numbers the one with the word `color` is the newer. A gray version of higher numbers is offered as before. The order of the versions of the gray line is the same.

## 0.0.8.6-opds — 2026-12-15

The release: the code of `0.0.8.6-opds-alpha2` with the version of the release, nothing else changed. Test builds: `0.0.8.6-opds-alpha1` (2026-12-07), `0.0.8.6-opds-alpha2` (2026-12-11).

### Remarks of a tester on 0.0.8.6-opds-alpha1: the list of the bookmarks (alpha2)

- **One empty place after the bookmarks.** The tester: the list opened with several screens of "Empty slot", which did nothing more than one. The list of an original (`PbPageWindow::showMarks`, `cr3gui/src/pb_pageview.cpp`) filled the screens with empty places, 32 at least; the list of a book (`CRBookmarkMenu`, `cr3gui/src/bmkdlg.cpp`) did the same (`MIN_BOOKMARK_ITEMS`). Now the places up to the last bookmark and one empty place after it; in a book the places are the numbers of the bookmarks, so an empty place left by a deleted bookmark stays where it is, up to 63 places (`MAX_SHORTCUT_BOOKMARKS` of `hist.cpp`).
- **No row marked when the list opens on a touch screen.** The tester: the first row always had the triangle and a larger font, which on a touch screen misleads. `CRMenu::activated` marks a default row (the first one of a menu without settings); the list of an original also called `setCurItem`, which `activated` then replaced by the first row. `activated` of both lists now clears the mark when `QueryTouchpanel()` says there is a touch screen; the list still opens on the screen of the bookmark of the page shown. Without a touch screen the mark is where it was (the bookmark of the page shown, else the empty place) and the keys move it.
- **The marked row keeps the font of the others.** The `#bookmarks` menu of every skin had no `selitem` of its own, so a marked row took the font of the main menu (54 regular against 50 bold in `pb740fw5`): the row grew when tapped. Its item now has the id `bookmarks-item`, and a `selitem` based on it has the marker of the main menu. The lists that are based on `#bookmarks` (recent books, citations) get the same.
- **In the ribbon the bookmark goes to the page that takes more of the screen.** The tester: with parts of two pages on the screen the bookmark went to the page at the top, though most of the screen was the next one. New `PbPageWindow::markPage`: the page shown, and in the ribbon the page with the most rows on the screen (the upper one of two equal), counted as `drawRibbon` lays the strips out. Setting, removing, naming a bookmark, the mark of the bookmark icon and the row the list opens on use it.
- **The user manual** (en, ru, uk): one empty row after the bookmarks, no marked row on a touch screen; for an original, that the bookmarks stand in the order of their pages (a new one takes the place of its page, so the named bookmarks make a contents of one's own), that "Set bookmark" on a row with a bookmark replaces it, and the page of a bookmark in the ribbon.
- **Not checked on a reader.**

### An EPUB opens and changes its font faster (alpha1)

Three places found with the sampling profiler of the PC bench (`dev/bench`) on the release 0.0.8.5. The fork of dderugin (github.com/dderugin/pocketbook-coolreader) was read first to see where he looked: the first place he fixed too (his commit `0327ebbb2`), the third he took from KOReader (his `a82ad4c36`), the second he did not touch. The code here is written for this fork, none of his is copied.

- **The stylesheet of the book was parsed again for every chapter** (`ldomNode::applyNodeStylesheet`, `crengine/src/lvtinydom.cpp`). Every fragment (chapter file) of an EPUB names its style files; at the load and at every layout the rules of the reader were copied, the style files of the book parsed on top, and the copy restored after the chapter, for each of the chapters. It was 24 % of a layout of "War and Peace" (368 chapters). **Now** the rules made for a fragment are kept (new `ldomDocument::pushFragmentStyleSheet`, `keepFragmentStyleSheet`; up to six sets, found by the style file, the code base and the text of the `<stylesheet>` child) and put in place for the next fragment that asks for the same: `LVStyleSheet::pushPrepared` exchanges the rules with the kept ones, the matching `pop()` gives them back, nothing is parsed or copied. A stylesheet has a version now (`LVStyleSheet::getVersion`: equal versions mean equal rules; `pop()` brings back the version saved by `push()`), so kept rules are used only over the same rules they were made over, and rules changed while in place are dropped. The kept sets live for one pass of styles (`ldomDocument::render` clears them before and after): the rules parsed from a file depend on the setting "fonts of the book". `LVStyleSheet::pop()` also takes the saved rules back by exchange instead of one more copy (new `LVPtrVector::swap`).
- **A chapter was unpacked from the archive several times** (`ImportEpubDocument`, `crengine/src/epubfmt.cpp`). `LVHTMLParser::CheckFormat` rewinds the stream of the chapter for the check of the encoding and of the format, and a rewind of a packed item unpacks its start again; it was 22-25 % of the parse. **Now** the chapter is unpacked once into a memory stream (`LVCreateMemoryStream`, which takes up to 2 MB; a larger chapter is read as before) and the parser works on it.
- **The items of the package were asked for one index at a time** (`ImportEpubDocument`, `GetEpubCoverpage`):`nodeFromXPath("package/manifest/item[i]")` and `"package/spine/itemref[i]"` walk the children from the start at every request, 10 % of the parse of a book with 368 chapters. **Now** new `epubListElements` finds the first one the same way and collects the rest in one walk over its parent.
- **The PC bench**, the settings of the owner, the time of one pass, release 0.0.8.5 → this build, ms (a reader is about ten times slower): the parse of "War and Peace" (Gutenberg, 368 chapters) 208 → 112, its layout after a change of the font 156 → 114; "War and Peace" (Standard Ebooks) 158 → 97 and 152 → 125; the Bible 109 → 91 and 153 → 146; "Moby-Dick" 51 → 35 and 45 → 41; "Crime and Punishment" 42 → 31 and 38 → 37; "Pride and Prejudice" 33 → 29 and 32 → 32. An FB2 is not changed (69 → 70, 86 → 86). The open of a book from its cache file does not parse and is not changed.
- **The pages are the same**: the 23 books of the bench, 230 pages after two layouts with other font sizes (`bench2.sh compare`: every CRC, point and text length equal); the 12 EPUB, 120 pages each, and the font faces by element with the fonts of the book turned off in the open book: no line differs. AddressSanitizer on nine books (load, two layouts, the cache file, the fonts of the book off): no report.
- **Looked at and left**: the size of a picture of an FB2 found by a full decode of its base64 text (12 % of the first drawing of a cover, about 10 ms on the PC), the second open of the archive and the marks of the chapters in the page header at the open from the cache file (1-3 ms each on the PC), the check of the encoding of every chapter (5 % of the parse; it decides the encoding of the text). The drawing of a page spends its time in the glyphs and the pictures.
- **The bench**: new stage `BENCH_PROF=cacheopen` (the open from the cache file with the first page, under the sampling profiler), the profiler covers the stage `draw`.
- **Not checked on a reader.**

## 0.0.8.5-opds — 2026-12-05

The release: the code of `0.0.8.5-opds-alpha1` with the version of the release, nothing else changed.

### Remarks of a tester on 0.0.8.4-opds: the battery in "Book info", the look and the cover of the user manual (alpha1)

- **The tester**: in "Book info" → Status, *Battery state* shows "-3%" while the battery was at 84%.
- **The cause** (`V3DocViewWin::showAboutDialog`, `cr3gui/src/mainwnd.cpp`): the line took `getBatteryState()`, which in CREngine 3.2 is the state of the battery (-3 discharging, -1 charging, -2 no battery), not the percent it was in the old engine.
- **Fixed**: the line takes the charge from the firmware (`getBatteryStatus`, `GetBatteryPower`), as the status line and "Book info" over the pages of a PDF do; *charging...* while the reader charges.
- **The tester**: the user manual has a stylesheet of its own, not the one of an FB2 book, or ignores the page margins; on PB Era the edges of the letters are under the frame of the screen.
- **The cause** (`CRViewDialog::CRViewDialog`, `cr3gui/src/viewdlg.cpp`): the manual opens in the window of the text windows (the key functions, the book information), with their stylesheet and the borders of the window skin as page margins; of the reading settings it took the font size only.
- **Fixed** (new `V3DocViewWin::applyBookLook`, called by `showHelpDialog`): the manual is shown with `fb2.css` of the books and the style settings, the page margins (limited to a fifth of the screen as a book's are), the font and the line spacing of the reading settings. The colors stay those of the window skin; the other text windows are not changed. The settings go into the window without `propsApply`, which would also set the hyphenation shared with the book.
- **The tester**: the cover of the manual is not shown.
- **The cause** (`data/common/system/share/cr3/manual/cr3-manual-uk.fb2`): the Ukrainian manual holds the picture `cover.png`, but its `title-info` has no `<coverpage>`, and the engine shows a cover only by that element (`LVDocView::getCoverPageImage`). The Russian and the English manual have it.
- **Fixed**: `<coverpage>` with `cover.png` added after `<date>`, at its place in FB2. The text of the manual is not changed.
- **Not checked on a reader.**

## 0.0.8.4-opds — 2026-12-02

The release: the code of `0.0.8.4-opds-alpha3` with the version of the release, nothing else changed in the program; the README names the night mode and the gestures over the pages of a PDF and a DjVu, the contents in the night mode, and the build of a package as `dev/build/build_package.sh` makes it. Test builds: `0.0.8.4-opds-alpha1`, `0.0.8.4-opds-alpha2`, `0.0.8.4-opds-alpha3`.

### The highlight of a tapped button of the dictionary stood left of its icon (alpha3)

- **The owner**: the square that shows the tap on a button of the dictionary window is moved a little to the left, the round icon is not in its middle; so with every button.
- **The cause** (`cr3_dict_tools.png` of the skins `pb740fw5` and `pbXfw5`, `cr3gui/data/devices/pb360/skins`): the six buttons are one picture, and the window takes each sixth of its width for a button (`CRPbDictionaryView::getToolbarRect`, `drawTitleBar`, `onTouchEvent`): the highlight of the tap, the key cursor and the place of a tap. In these two skins the icons were not in the middle of their sixths: 7, 5, 10, 6, 4 and 2 pixels of 90 to the right, which the window draws one and a half times larger (up to 15 pixels on the screen). The other skins have them in the middle, within a pixel.
- **Fixed in the two pictures**: every icon is put into the middle of its sixth, its pixels unchanged. The code is not changed. With the highlight, the place a tap takes for a button fits the icon as well: the right edge of an icon belonged to the next button before.
- **Checked on the PC** (the offsets of the icons from the middle of their sixths, measured in the pictures of all eight skins before and after). **Not checked on a reader.**

### Remarks of a tester on a PDF read as its pages and as a book (alpha2)

- **"Book info" over the pages had no information on the program and none for debugging** (`PbPageWindow::showInfo`, `cr3gui/src/pb_pageview.cpp`; new `V3DocViewWin::addProgramInfo`, `cr3gui/src/mainwnd.cpp`). The window of the pages had a list of its own: the title, the author, the file, the pages. It has the sections of a book now, in the order of a book: *Status* (the page, the number of pages, the battery, the time, the chapter by the contents of the file), *File info* (with the size of a page), *Book info* (the title and the author the file names), *About program* and *Debug information*. The last two are made by one function for both windows.
- **The page numbers of the touch menu opened the number box from a very small place** (`CRPocketBookQuickMenuWindow::DrawBottom`, `onTouch`, `cr3gui/src/cr3pocketbook.cpp`). The tester: over the pages a tap on the numbers does not open the box where a page is typed, it opens from a small place before the first digit. `DrawBottom` kept the place of the numbers in `textX` and `textW` and then gave the same two to the name of the chapter drawn over the bar; the tap was tested against what was left in them. With a chapter name that was the width of the name, the numbers in its middle. Without one (a PDF or a DjVu without contents, a book without chapters) the width was 0 and the place the left end of the numbers: 20 pixels to each side of it. The place of the tap is kept apart now (`tapX`, `tapW`): the wider of the two texts, with the same 20 pixels beside it. A book with chapters has the place it had.
- **The night mode over the pages turned the dictionary window alone** (`PbPageWindow::draw`, `onCommand`; `pbNightMode`, `cr3gui/src/cr3pocketbook.cpp`). It was left in alpha1 for the owner to decide; the tester names it as missing. With the inverse of the display on (or a dark page with light text set for the books: what the dictionary window and the keyboard take for the night mode) the window of the pages is drawn as by day and inverted whole: the page, the status line, the panels of the search and of the frame, the page number. The frames kept and the one prepared ahead hold the page as the file has it, so the mode changes without reading a page anew. *Invert display* of a tap zone or a key draws the pages anew at once.
- **The contents in the night mode** (`CRTocMenu::draw`, `cr3gui/src/pb_toc.cpp`; `OpdsMenu::draw`, `setFollowNight`, `cr3gui/src/opds/opdsmenu.cpp`; `PbTocList::show`, `cr3gui/src/pb_toclist.cpp`). The owner, with the build on his reader: with the inverse on the contents are not inverted. The contents stand in the place of the page read, and they were drawn by the skin, light, as every list of the program is. Both windows of the contents (the one of a touch screen and the plain list, which is also the one over the pages of a PDF or a DjVu) are drawn as by day and inverted whole in the night mode, over a book and over the pages. The window is drawn whole each time then: a menu whose page stays draws only the rows that have changed, and the part left alone would be inverted once more. The other lists (the main menu, the settings, the bookmarks, the catalogs) stay light, as they were.
- **A PDF read as a book: the status line stood lower by the height of the system panel after the panel of the firmware was pulled down and put back over the touch menu** (new `CRPocketBookQuickMenuWindow::DrawAgain`, `CRPocketBookScreen::frameAgain`, `pbScreenAnew`; `main_handler`, `EVT_SHOW` and `EVT_FOREGROUND`). The tester: with the touch menu open, the panel of the firmware opened and closed, often the status line at the top is drawn lower by the height of the system panel with a line of the text over it, until the next tap. The touch menu turns the system panel on, which moves the canvas of the program down by its height, and draws the page moved up by as much. When the firmware asks for the screen (`EVT_SHOW`), or brings the program back with a cleared frame in less than two seconds (`EVT_FOREGROUND`; after two seconds the menus are closed), the windows were drawn anew: the page alone, at the top of the canvas still moved down, the menu no longer seen and still open, so the next tap closed it. Now the menu is drawn anew over the page in these two places: the frame sent last, moved up, the icons and the page bar. **Seen in the code only**: which of the two events the firmware of the tester sends is not known from a log, and the line of text he saw over the status line is not explained. The log tells when the menu is drawn anew.
- **Not checked on a reader.**

### The Ukrainian names of two actions were swapped (alpha2)

- **Found when the actions of the tap zones were gone through for alpha1** (`cr3gui/po/cr3_uk.po`): in the Ukrainian interface *Back by 10 Pages* was named «Вперед на 10 сторінок» and *Forward by 10 Pages* «Назад на 10 сторінок», so the list of the actions of a tap zone or a key offered each of the two under the name of the other. The two translations are put right; the actions themselves are not changed.
- **Checked on the PC**: the 17 other translations of the two names name the direction of the English text (the Portuguese file has none); a search of the Russian and the Ukrainian file by the words of a direction (forward, back, next, previous, up, down, left, right, increase, decrease) found no other text with its direction turned over.

### The gestures and the tap zones over the pages of a PDF or a DjVu, as over a book (alpha1)

- **The report of a tester**: over a PDF shown as its pages the swipes at the left and at the right do not set the brightness and the color temperature of the front light, as they do over a text. The owner: every gesture and every setting of the controls is to be gone through, over the pages against a book.
- **The cause** (`PbPageWindow::onTouch`, `cr3gui/src/pb_pageview.cpp`): the window of the pages took the touch, the lift and the long tap of a finger only; the drag of a finger (`CRTOUCH_MOVE`) and two fingers (`CRTOUCH_MULTI_TOUCH`) were dropped. Nothing was left out on purpose: the front light was not thought of when the window was written.
- **The front light by a vertical drag over the pages** (new `pbFrontLightSwipe`, `pbTouchReleaseTaken`, `cr3gui/src/cr3pocketbook.cpp`; new `cr3gui/src/pb_lightswipe.h`). The code of the window of a book (four copies of two expressions in `CRPocketBookDocView::onClientTouch`) is one function now, called by both windows: the left half of the screen sets the color where the device has one, the rest the brightness; *Front Light Swipes* of the control settings (off, fixed, dynamic) is followed; the lift of a finger that has set the light is no tap and no page turn. The value is counted in `pb_lightswipe.h`, without the firmware.
- **Two fingers over the pages** (new `pbTwoFingersDown`): the lift after two fingers were on the screen is no tap and no page turn. The pinch of a book changes the size of its font; the pages have no font, and the pinch does nothing there. **Seen in the code only**, not on a reader: before, the lift after a pinch was taken as the end of a swipe or a tap of the first finger.
- **The tap zones and the keys, gone through action by action.** Two did not do over the pages what they do over a book:
  - *Next 10 pages* and *Previous 10 pages* (`DCMD_PAGEDOWN`, `DCMD_PAGEUP` with 10) turned one page or one frame; they go ten pages now.
  - *Status line* (`PB_CMD_STATUS_LINE`) was left out with the actions that need the text of a book, from the time the pages had no status line; it turns the line on and off now, the setting being the one of the books.
- **Left as they are, for the owner to decide**: the pinch and the actions *Zoom in* and *Zoom out* change the size of the font in a book and do nothing over the pages (a scale of the page set by them would be a new feature); *Invert display* and *Inverse display* change the setting of the books, the pages of a PDF or a DjVu are not drawn inverted. Without a meaning over the pages and left out as before: the link under the finger, the citations.
- **Checked on the PC** (`lightswipe_test.cpp`): the values of `pb_lightswipe.h` against the expressions the window of a book had, for six heights of the screen, every row of the screen, the current values and the steps of a finger. **Not checked on a reader.**

## 0.0.8.3-opds — 2026-11-30

The release: the code of `0.0.8.3-opds-alpha3` with the version of the release, nothing else changed in the program; the README names the leafing of the screens of a version. Test builds: `0.0.8.3-opds-alpha1`, `0.0.8.3-opds-alpha2`, `0.0.8.3-opds-alpha3`.

### White text on a white page after the inverse of the display (alpha3)

- **The report of the owner**: the screen of the book went empty, twice; a user lost the picture the same way after changing the settings. The settings file of the owner had `crengine.display.inverse=0`, `background.color.default=0x00FFFFFF` and `font.color.default=#ffffff`: white text on a white page.
- **The cause** (`LVDocView::propsApply`, `crengine/src/lvdocview.cpp`; `toggleInvertDisplay`, `cr3gui/src/cr3pocketbook.cpp`). With the inverse on, the view swaps the colors it shows, and it did so by `setTextColor()`, which also writes the color into `PROP_FONT_COLOR` of the view: the color of the page (white) became the color of the text in the settings of the view. The settings menu takes the settings of the view (`propsWithView`) and saves them; with the inverse turned off, the text took that color. The command *Invert display* (a key, a tap zone) swapped the colors of the view once more by hand, with the same `setTextColor()`.
- **Fixed**: the view sets the colors it shows without writing them into the settings; *Invert display* turns the inverse on and off as the item of the settings menu does (`V3DocViewWin::applySetting`), the view swaps the colors. **A settings file saved by the versions before** with the text of the color of the page is read with black text on a light page, white on a dark one (new `pbReadableTextColor`, `cr3gui/src/pb_textcolor.h`; `V3DocViewWin::loadSettings`, `cr3gui/src/mainwnd.cpp`); the log tells when that is done.
- **Checked on the PC** (`headtest.cpp`, the engine of the clone in the bench tree `a18`): the view with black text on white, the inverse on, its settings given back with the inverse off as the settings menu does. Before: with the inverse on the settings of the view held white text, and after it white on white (2 checks of 59 failed); now: black kept in the settings, black on white again (0 failed), and the rule of the files saved before.

### The pages to the end of the chapter took the place of the percents in the status line (alpha2)

- **The report of the owner**: with *Pages to the end of the chapter*, *Show position percent* and *Show battery percent* on, the status line showed three numbers with slashes and nothing after them; he took the percents for pushed off the line.
- **The cause** (`LVDocView::drawPageHeader`, `crengine/src/lvdocview.cpp`): the text of the right part (the page, the count, the percent of the place, the percent of the battery) was made, and then put away whole for the text of the pages to the end of the chapter (`getPageHeaderPages`, "page / pages left / count") when that setting was on. Nothing was pushed off: the percents were not drawn. The pages to the end of the chapter now take the place of the page and the count only, and the percents follow them as they follow the count. The right part is drawn from the right edge and the title has what is left, as before.
- **Checked on the PC** (`headtest.cpp`, the engine of the clone in the bench tree `a18`, a view with chapters at 0, 30 and 70 % of 100 pages and a battery of 87 %): with the pages to the end of the chapter on, the percents changed nothing in the line before (2 checks of 49 failed); now they add as many pixels as without that setting, and the right part ends at three quarters of the line from the left (0 failed).

### Remarks of a tester on 0.0.8.2-opds (alpha1)

- **The gray rows of the main menu over the pages began some letters left of the others** (`CRInactiveMenuItem::Draw`, `cr3gui/src/mainwnd.cpp`). The tester: over a PDF or a DjVu in the original view, the names of the inactive rows are shifted left by about three letters. An active row is drawn by `CRRectSkin::drawText`, which puts the text inside the padding of the skin; the gray row called the drawing with a color, the one of `CRSkinnedItem`, which draws from the edge of the rectangle given. The gray row takes the padding of the skin as well, for its name and for its value.
- **The screens of the notes of a version are leafed as the pages of a book** (`OpdsMenu::setBookTurns`, `bookTapTurns`, `OpdsItem::drawnRect`, `cr3gui/src/opds/opdsmenu.cpp`; `PbOta::showCard`, `cr3gui/src/ota_update.cpp`). The tester asked for leafing the screens of "What is new" of *Program update* by taps on the left and the right part of the screen and by swipes; the owner: the controls of the book. A tap in a zone of the screen whose action in a book turns a page forward or back (*Control settings*, the tap zones) turns the screen, on a row of text or on the empty part of the list; a horizontal swipe turns it when the book turns its pages by swipes. The button that installs, the title with its arrows and its way back keep their taps. Before, a horizontal swipe turned the screens whatever the setting of the book was, and a tap on the text did nothing.
- **A PDF or a DjVu with an orientation of its own opened one screen back** (`PbPageWindow::layout`, `cr3gui/src/pb_pageview.cpp`; new `pbPageFrameAfterResize`, `cr3gui/src/pb_pagecommon.h`). The tester: a PDF in the original view, closed and opened again, opens exactly one screen back. When the page part of the window gets another size, the place inside the page went back to its top: the first frame of the page, the top of the page in the ribbon. A file with *Orientation of the pages* of its own is laid out in the orientation of the books, its place is read, and the screen is turned afterwards, so leafed by frames it opened at the first frame of the page it was read on. Now the frame whose share of the page holds the middle of the one read is shown, the same frame when the page has as many frames as before; the row of the ribbon is kept at the same share of the page. **Not confirmed as the case of the tester**: the code of his scenario was not found otherwise, and whether he uses an orientation of the pages and the leafing by frames is not known. With the leafing by pages and without an orientation of their own the place was not lost this way.
- **Checked on the PC** (`pagecommon_test.cpp`): the frame after another size, 30 checks beside the 36 of the common scale and leafing, none failed.

## 0.0.8.2-opds — 2026-11-27

The release: the code of `0.0.8.2-opds-alpha4` with the version of the release, nothing else changed in the program; the README names the bookmark names and the one copy of the program. Test builds: `0.0.8.2-opds-alpha1`, `0.0.8.2-opds-alpha2`, `0.0.8.2-opds-alpha3`, `0.0.8.2-opds-alpha4`.

### The word list leafed by a tap again; the font of the status line over the pages (alpha4)

- **The right third of the word list of the dictionary turns its page again** (`CRPbDictionaryView::onTouchEvent`, `cr3gui/src/cr3pocketbook.cpp`): the upper half back, the lower half forward, as before alpha2. The owner: alpha2 took it away, and the users miss it. A tap on the rest of a row opens the article of its word; the vertical swipe and the keys leaf the list as well. A tap on the translation in the right third leafs the list, which is why alpha2 had taken it away.
- **The font of the status line over the pages of a PDF or a DjVu did not follow the settings** (`PbPageWindow::setupHead`, `cr3gui/src/pb_pageview.cpp`). The owner, with alpha3: the font of the line got smaller and no longer changes with the settings, while that of a book does. The line is drawn by a view of the engine that holds no book, and the view makes its font (size, face, bold) anew only when it lays out its book; the settings only ask for that. Up to alpha2 the line asked the view for its place, and that laid the view out; alpha3 gives the place itself (the bar was never filled), so the view kept the font it was made with. The view is laid out each time the settings are given to it.
- **Checked on the PC** (`headtest.cpp`, the engine of the clone in the bench tree `a18`, the view set as `setupHead` sets it): the size 18 and then 36, the face Arial and then Georgia, bold off and then on, changed on the same view one after another. As in alpha3: the letters did not change (3 checks of 44 failed); now: 0 failed, the letters of the size 36 are 22 rows high against 6.

### Another book opened with a menu left open over the book before (alpha3)

- **The report of the owner**, with the package of alpha3: a DjVu shown as its pages, the settings menu opened over it and not left, the Home key, an FB2 tapped in the library at once. "I should have got the FB2. I got a frame of the DjVu first, then the menu, open; after I left the menu there was an hourglass, and only then the book. We have not worked out the reset of the state when the book is left with a menu open."
- **The cause, as the code shows it** (`main_handler`, `pbCloseMenusOverBook`, `pbTakeOpenRequest`, `pbOpenHandedBook`, `cr3gui/src/cr3pocketbook.cpp`). The windows left open over a book are closed when the program comes back to the screen, but only after two seconds or more off it: a shorter time is a window of the firmware that stood over the program for a moment. The book another start leaves for the running copy (one copy of the program, alpha1) was opened whatever the time was. Back in less than two seconds, the menu stayed, the new book was opened under it, the screen was drawn with the menu on top, and the book, not drawn yet, was laid out when the menu was left: the hourglass.
- **A book left by another start closes the windows first** (new `PbSingleCopy::closeMenusOnReturn`, `cr3gui/src/pb_singlecopy.h`): the reader has chosen a book in the library, so the book is shown, however short the way through the home screen was. The settings menu is closed the way the Back key closes it, so what was changed in it is applied and written; then the book is opened and the screen is drawn once (it was drawn a second time for the menus closed). The rule on the PC (`return_test.cpp`): 11 checks, none failed (a book left with any time away, no book left with less and with more than two seconds, the dialog of the networks); the order of the events of the firmware cannot be run on the PC.
- **The frame of the DjVu shown first is not explained**: nothing in the program draws the pages between the Home key and the new book, and the frame of the program is cleared when it leaves the screen (the trial of alpha2). What the firmware shows at that moment is seen on a reader only; the log tells (`frame:`, `one copy:`, `Back from the background:`). **Not checked on a reader.**

### PDF and DjVu: one scale and one leafing for all files; the status line over the pages (alpha3)

Two remarks of a tester, with alpha2.

- **The report**: with "As a ribbon" in the settings menu and "By frames" in the list of the file the pages go by frames; "it would be good if the settings were doubled and changed in both places at once. It took me long to see where the trouble was, until I happened to open the two menus one after the other". The item of the settings was "Leafing of a new file": what a file opened for the first time started with, each file keeping its own leafing and scale from then on.
- **The owner: one leafing and one scale for all files** (new `cr3gui/src/pb_pagecommon.h`; `PbPageWindow::readDefaults`, `loadState`, `followSettings`, `setCommon`, `onCommand`, `cr3gui/src/pb_pageview.cpp`; `cr3gui/src/settings.cpp`). The list of a file and the group "PDF and DjVu settings" show and change the same two values (`cr3.pocketbook.pages.scale`, `cr3.pocketbook.pages.leafing`): a leafing or a scale chosen in the list of a file is written to the settings at once, and one chosen in the settings is that of the open file when the menu is left. The items of the group are named "Scale" and "Leafing". **A file does not keep a leafing or a scale of its own any more**: what the state files of the files read before name is not followed.
- **The own frame stays with the file** (`pbPageScaleOfFile`, `pbPageScaleAfterSettings`). A file for which the reader has set a frame and chosen it is shown with it, whatever the common scale is, until a scale is chosen in its list or the scale of the settings is changed; the frame itself and the angles are kept, "Own frame" is in the list of the file as before. The state file is written as it was (a version before this one reads it); the scale and the leafing in it tell whether the own frame is the one chosen and what the place inside the page was counted with: a file kept with another scale or leafing starts its page from the beginning.
- **PC test of the rules** (`pagecommon_test.cpp`, a stand-in for the window with the rules of the header): 36 checks, none failed (the case of the tester, a leafing and a scale chosen in the list of a file and in the settings, another file opened after it, the own frame kept by its file and left for a scale chosen, values the settings must not hold). **Not checked on a reader.**
- **The report on the status line**: "in a PDF there is some fault with the status line (it disappears, it shifts)", the tester could not tell after what. Two faults were found in the code and seen on the PC; **whether they are what the tester saw is not known**.
- **The title was drawn on every second page only** (`LVDocView::drawPageHeader`, `crengine/src/lvdocview.cpp`). When the author and the title do not fit into the line together, the engine shows the author on the even pages and the title on the odd ones. A file that has only one of the two had no text in its line on every second page: a PDF without data is named by its file, a long name, and has no author. A book with a long title and no author had the same fault. What the file has is shown on every page; with both, they go by turns as before.
- **The bar of the status line was never filled over the pages, and the percent was left out** (`LVDocView::drawPageHeader`, the argument `percent`; `PbPageWindow::drawHead`, `setupHead`, `cr3gui/src/pb_pageview.cpp`). The line over the pages is drawn by a view of the engine that holds no book, and the bar took the place of that empty book: the beginning. The place of the file is given to the view (the page by the number of pages, as for a book), so the bar is filled as over a book, and "Show position percent" of the status line settings is followed over the pages too.
- **Checked on the PC** (`headtest.cpp`, the engine of the clone in the bench tree `a18`, the line at the top and at the bottom): before, with a long title and no author, pages 1 and 3 of four had no text, and with a long author and no title pages 2 and 4; now 40 checks, none failed (the text on every page, the author and the title by turns when the file has both, the bar filled to the middle in the middle of the file and further at its end).

### Dictionary: a word of the lowest line, a word of the list; the menu of a bookmark (alpha2)

Three remarks of a tester, with `0.0.8.1-opds`.

- **A word of the lowest line of the page could not be chosen with the dictionary window open** (`LVDocView::getCursorRect`, `crengine/src/lvdocview.cpp`; `CRPbDictionaryDialog::onTouchEvent`, `_touchOnBook`, `cr3gui/src/cr3pocketbook.cpp`). The tester: with the window open, a tap on a word of the lowest line makes the window "jump" down and open an article or the word list "by a rule one cannot see"; with the window closed, the word of the lowest line is chosen by a long tap, and the window covers it. The window goes to the half of the screen away from the word, and it asks the view where the word is. The view gave no place for any word of the lowest line: the bottom of the rectangle of such a word is the first row of the next page, and it was asked for as a point of the page (`docToWindowPoint` has the argument for the bottom of a rectangle, it was not used here). A word without a place counted as a word at the top, so the window went to the bottom, over the word and under the finger; the lift of the finger then came to the window, as a tap on its article or on its list. The bottom is asked for as the bottom of a rectangle. A touch that began over the book also stays a touch of the book where the window comes under the finger. The links of the lowest line had the same fault in the list of the links of a page (`CRLinksDialog`, `cr3gui/src/linksdlg.cpp`): no place, so they could not be tapped there.
- **Checked on the PC** (`wordtest.cpp`, the engine of the clone in the bench tree `a18`): the place of every word of 40 pages asked for as the window asks, in an FB2 with the font sizes 30, 44 and 60 and the line spacings 80, 100 and 120 %, with and without the status line, a larger FB2, an EPUB and the HTML file of the tester. Before: no place for every word of a lowest line (227 to 446 words of a run), and the window sent over the word for all of them on a page filled below its middle. Now: 0 words without a place, 0 times the window is sent over the word.
- **A word of the word list opens its own article** (`CRPbDictionaryView::openListWord`, `CRPbDictionaryMenu::getCurItemTranslation`, `cr3gui/src/cr3pocketbook.cpp`). The tester: when a dictionary has a word with a prefix sign and the same word without it ("-appointed" and "appointed"), the word without the prefix stands second in the list and does not open from it. A tap on a row looked its word up again and showed what the lookup gave: the dictionary of the firmware gives "-appointed" for "appointed". The row of the word looked up last (the first row of a list opened from its article) did nothing at all: it was "the same word". The tap shows the article the row has. With "Selected dictionaries" the word is looked up in all of them first, and the article of the row is shown when that gives no article.
- **A tap anywhere on a row of the word list opens its article** (`CRPbDictionaryView::onTouchEvent`, `cr3gui/src/cr3pocketbook.cpp`). The right third of the list turned its page, the upper half back and the lower half forward, from the time the list had no swipe. The owner, trying the list: the article opens by a tap on the word in bold only, and a tap on the translation beside it leafs the list, "not intuitive at all". The whole row opens the article; the list is leafed by a vertical swipe and by the keys, as the manual tells.
- **The word itself is looked for beside the word the firmware gives** (new `cr3gui/src/pb_dicword.h`, `pbDicFindWord`; `PbInkviewDict::find`, `lookup`, `seek`, `cr3gui/src/pb_dict.cpp`). When the word the firmware gives differs from the word asked for by characters that are no letters and no digits, up to 8 words after it and 8 before it are looked through for the word itself, as far as they differ in that way only; the dictionary is left at the word returned. So a word of the book opens the article of "appointed", not of "-appointed", and the next page of the word list goes on from the word it ended with (from "-appointed" it began with "appointed" once more). A word found at once, or one the dictionary does not have, takes one lookup as before. PC test of the rule with a stand-in for the dictionary (`dicword_test.cpp`): 31 checks, none failed (both words, three words of the same letters, the lookup landing on the first of them or in their middle, the letter case, a word not in the dictionary). **What the firmware gives for such words is known from the report of the tester only**: it is not checked on a reader with his dictionary.
- **The menu of a bookmark closed without a choice** (`pbFirmwareMenuClosed`, `pbMenuTapInput`, `pbMenuRedrawTimer`, `cr3gui/src/cr3pocketbook.cpp`; the handlers of the menus in `bmkdlg.cpp`, `recentdlg.cpp`, `pb_pageview.cpp`). The tester: the menu of a long press in the list of the bookmarks cannot be left without choosing one of its rows, a tap beside it does not close it. The menu is one of the firmware (`OpenMenu`), and a tap beside it is taken by the firmware. What the firmware does with that tap cannot be seen on the PC, so three things in the code that fit the report are closed: (1) the list of the bookmarks of a PDF or a DjVu did not take the next tap after such a menu (it still waited for the lift of the long press, which the menu had taken); (2) the lists of the book bookmarks and of the recent books sent the "no choice" of the menu on as a command; (3) nothing guarded the list from the tap that closed the menu, should the firmware give it, or its lift, to the program as well: the list would set the bookmark or go to it. That tap is dropped for 0.4 s, one tap at most, and where the firmware sends no `EVT_SHOW` after the menu, the windows are drawn anew a quarter of a second later, so the picture of the menu does not stay. The log tells the index the firmware gives and what was dropped or drawn. **Not reproduced and not checked on a reader**: which of the three the tester saw, or whether the menu of his firmware stays open by itself, a log of his reader will tell.

### The page of the book before shown when another book is opened: a trial (alpha2)

- **The owner**, with alpha1 and again with alpha2: "I still see the previous book when I open a new one, for half a second or a second". With one copy of the program the firmware brings the running copy to the screen and shows the frame that copy had drawn last, before the copy gets a word; the log of alpha1 shows no `EVT_SHOW` then, so the firmware draws that frame itself.
- **The trial** (`CRPocketBookScreen::blankFrame`, `frameBlank`, `_frameBlank`, `update`, `MakeSnapShot`, `main_handler`, `cr3gui/src/cr3pocketbook.cpp`): when the program leaves the screen (`EVT_BACKGROUND`), its frame is cleared in the memory of the firmware, white, or black in the night mode; nothing is sent to the screen. Brought back, the program has a cleared frame for the firmware to show. The next update copies the whole frame, not the rows that changed alone: the page of the new book, or, when the program is back with the book it had, the same page, drawn at once (the firmware used to show it by itself). The log tells when the frame is cleared and how long the page took to come back. Not done while the dialog of the networks of the firmware is waited for.
- **What it may cost**: a cleared screen for a moment when the program comes back to the same book. **Not checked on a reader**: that the firmware shows the frame as the program left it in memory is a guess from the log; the owner tries it.

### A question of the firmware left without an answer took every touch (alpha2)

- **The report of the owner**, with the position sync on and a PDF and a DjVu just copied to the reader: the window "Go to the place sent by ...?" came, he gave it no answer ("left the book, or tapped until the window was gone"), and after that no tap worked in any book he opened, the touch menu did not come, until the window was shown once more and answered.
- **The cause, as the code shows it.** The question is a window of the firmware (`Dialog`), and the touches go to it until it is answered. The program asks it on its own, when the answer of the server comes, not as an answer to a tap. A screen the program draws afterwards covers the picture of the window, and the window stays open: the program left by the Home key is given the next book by the launcher (one copy of the program, alpha1), opens it and draws it. The question of a new version, asked at the start, is of the same kind. **Not reproduced**: there was no log.
- **The program closes such a question itself** (`pbQuestion`, `pbQuestionClose`, `pbQuestionAnswered`, `CRPocketBookScreen::update`, `main_handler`, `cr3gui/src/cr3pocketbook.cpp`; `PbKosync::pulled`, `bookOpened`, `cr3gui/src/pb_kosync.cpp`; `PbOta::autoCheck`, `cr3gui/src/ota_update.cpp`): when the program is back on the screen, when another book is opened, when another such question is asked, and when the program draws a quarter of the screen or more while the question is open (not the rows of the clock; not in the first 0.7 s, for what the event that asked still draws). A question closed so is not answered: the place of the other device is not taken (the next exchange with the server asks again), the new version is offered again at the next automatic check. The log tells when a question is asked, answered and closed, and why.
- **Not checked on a reader.** What `CloseDialog` of the firmware does with the handler of the question is not known: the handler is taken off before the call, so a button reported then changes nothing.

### A name for a bookmark (alpha2)

- **The wish of the tester**: to name a bookmark (a short comment), "to understand what it was set for"; he never used bookmarks in fiction, and with PDF and DjVu they would be of use. The owner: do it.
- **A bookmark set from the list is asked for its name first** (`CRBookmarkMenu::newBookmark`, `onCommand`, `cr3gui/src/bmkdlg.cpp`; `PB_CMD_BOOKMARK_NEW`, `CRPocketBookDocView::onCommand`, `pbBookmarkNameTyped`, `cr3gui/src/cr3pocketbook.cpp`; `PbPageMarksMenu::choose`, `PB_PAGEVIEW_CMD_MARK_NEW`, `PbPageWindow::markCommand`, `markNameTyped`, `cr3gui/src/pb_pageview.cpp`). The first form had the name in the menu of a long press only; the owner, after trying it: a tap on an empty row should ask for the name, with Enter and Cancel; Enter sets the bookmark with the name, Enter with nothing typed (or a space) sets it as before, Cancel leaves the adding. So a tap that sets a bookmark (the mode that sets, an empty row in either mode) and "Set bookmark" of the menu open the keyboard of the firmware, the one the catalogs and the position sync use; the bookmark is set when the keyboard is confirmed, and the page is shown, as after "Set bookmark" before; the keyboard left, nothing is set and the list is shown again in its mode. In the list of a PDF or a DjVu a tap on an empty row in the mode that goes did nothing; it sets a bookmark now, as in the list of a book. A long tap on the bookmark icon of the touch menu and the number keys of the list set a bookmark at once, as before.
- **The menu of a long press has "Bookmark name"** between "Go to bookmark" and "Delete bookmark" (`CRBookmarkMenu::showContextMenu`; `PbPageMarksMenu::showContextMenu`, `marksContextChosen`): the keyboard with the name the bookmark has. A name of spaces alone takes the name off; the keyboard left, or confirmed empty, changes nothing; the list is shown again.
- **The name stands in the first line of the row**, after the page and the percent and before the chapter: "Page 5 (7.45%)  Name · Chapter" (`bookmarkRowTitle`, `cr3gui/src/bmkdlg.cpp`; `PbPageWindow::showMarks`). The first form had it as the second line, in the place of the text of the page; the owner: that text, the beginning of the page the bookmark was set on, is what one finds one's way by, it has to stay.
- **A page has one bookmark** (`PB_CMD_BOOKMARK_NEW`, `PB_CMD_SET_BOOKMARK`, `pbBookmarkNameThere`, `cr3gui/src/cr3pocketbook.cpp`; `pbMarkSet`, `cr3gui/src/pb_marknames.h`; `PbPageWindow::markCommand`). The owner: a second bookmark of the same page tells nothing, it should write over the first; how is it here. In a book a bookmark belongs to a place of the list, and the page was not looked at: a bookmark set in another place on the same page was a second bookmark of that page, with the same text (so it was in the program this one comes from). In a PDF or a DjVu a page had one bookmark, but "Set bookmark" in a taken place, on a page that had its own, took the bookmark of that place off and set none. Now, when the page shown has its bookmark, none is set in whatever place: the bookmark of the page stays where it is, the keyboard has its name, the name typed is given to it and nothing typed leaves the name it has; the place tapped is left as it is. The key action that sets a bookmark does the same check (the icon of the touch menu did it already).
- **Confirmed or left**: the keyboard of the firmware is taken to give no text at all when it is left and an empty text when it is confirmed with nothing typed; the log tells which of the two it gave (`bookmark name: the keyboard gave ...`). **Not checked on a reader**: should the firmware give an empty text when it is left, leaving the keyboard would set a bookmark without a name.
- **A bookmark of a book keeps the name as its comment** (`PB_CMD_BOOKMARK_NAME`, `_APPLY`, `_CANCEL`, `CRPocketBookDocView::onCommand`, `cr3gui/src/cr3pocketbook.cpp`; `bookmarkRowText`, `cr3gui/src/bmkdlg.cpp`): the history file has had the comment of every bookmark, used by the citations only, so no format changes and a version before this one keeps the name it does not show. The history is written at once.
- **A bookmark of a PDF or a DjVu keeps the name in the state file of the file** (new `cr3gui/src/pb_marknames.h`; `PbPageWindow::_markNames`, `setMarkName`, `loadState`, `saveState`, `markCommand`): a line `markname <page> <name>` after the lines `mark <page>`. A version before this one leaves out a line whose key it does not know, so it reads the bookmarks as before (and writes the file without the names). The name goes with its bookmark: the name of a page that has no bookmark any more is not written.
- **The name as it is kept**: one line, no spaces at its ends, 200 bytes at most (about 100 Cyrillic letters), cut between two characters.
- **Checked on the PC**: the rule of the name and the line of the state file (`marknames_test.cpp`: the rule of "Set bookmark" in a place of the list, the round trip, a name with two languages and signs, a name too long, spaces alone, a damaged line, and the loop of the version before this one reading a file with names), and the comment of a bookmark of a book through the history file with the engine of the clone (`bmkname_test.cpp`: kept by a save and by the save that merges with the file of another copy, gone when the bookmark is set anew; the bookmark of the page shown found, so that no second one is set). **The keyboard, the order of setting a bookmark and the look of the rows are not checked on a reader.**

### The position of a book was lost when another copy of the program wrote the history after it (alpha1)

- **The report.** A tester, with `0.0.8.1-opds` and its log: an HTML book (`othworld.htm`, a page of Lib.ru, 170 030 bytes) read to the page 80 of 334, the reader turned off and on, and the book opens at its first page; the same with every HTML book of his, not with FB2. His first log: the history is written twice, when the program leaves the screen and when it ends, with no error. His second log: the history is read with no error, and the engine says `last position not found`.
- **Not the engine.** The PC bench does what the program does with the history (the position saved, the history written, read by a second view, the position restored) with his file, under its name in a folder with a Russian name, with his settings (`docFlags=6`: the text preformatted, the styles and the fonts of the document off): the document is the one of his log (1093 elements, 976 blocks), and the position is found for every page, with a page of the usual size (105 pages), with a low page (288, 314 and 346 pages) and with the font sizes 70, 76 and 82 (267, 320 and 368 pages; his font is a large one), 0 pages lost; the engine of `0.0.8-opds` the same. A build that wrote every step of the position to the log was made for him; the two files below came first and told the cause, and that log is not in the program.
- **What the tester sent next**: the history file of his reader and its copy before the last write (`system/state/cr3/.cr3hist`, `.cr3hist.bak`), 33 records each, the most the program keeps. The copy has "Второе нашествие марсиан" first, kept at 80.79 %, and the record of `othworld.htm` second, 45 minutes old, at the first page; the file, written 44 seconds later, has `othworld.htm` first, at the first page again. The place he had read `othworld.htm` to is in neither. Seven more of his HTML books stand at their first page in the same way.
- **The cause, as the files and the code show it.** The firmware does not end the program when the reader leaves a book by the Home key: the program stays in the background, and a tap on another book starts another copy of it (the code of "Close book" already counts with a second copy, `pbQuitStage`). Every copy reads the history file when it starts, keeps all the records in memory and writes the whole file when it leaves the screen and when it ends (`V3DocViewWin::saveHistory`). A copy started before a book was first opened has no record of that book, so its write takes the record out of the file. When the reader is turned off every copy ends and writes; the copy that writes last decides. The tester opens a new file for every test, with the copy of the book before still in the background, and turns the reader off: the place of the new book is lost each time. A book read for days in one copy keeps its place, which is why his FB2 book did. It has nothing to do with HTML, and nothing with the pointer fixed in `0.0.8.1-opds`. Not seen directly: the older copy writes no log (the log is turned on in the newer one), so the write that drops the record is read off the two files, not off a log line.
- **A copy changes the record of its own book only** (`CRFileHist::saveMergedToStream`, `sameBook`, `putRecord`, `crengine/src/hist.cpp`; `LVDocView::getOpenFileHistRecord`, `crengine/src/lvdocview.cpp`; `V3DocViewWin::saveHistory`, `loadHistory`, `cr3gui/src/mainwnd.cpp`). At a save the file is read as it is now; the record of the book open in this copy goes first, with its position, bookmarks and citations, and the records of the other books are taken from the file, not from the memory of this copy. 33 records at most, as before. A file that is not there or is not read is written from the memory of the copy, as before. The file is not written when it would get the bytes it has (it was compared with what this copy had written last; now with the file itself). The log has a line for every save (`history: the record of the open book ... goes first ...`) and one when another copy has written the file since this one read or wrote it (`history: another copy of the program has written ...`).
- **A record deleted is not taken back** (`CRFileHist::drop`, `dropped`, `isDropped`; `CRRecentBooksMenu::removeItem`, `cr3gui/src/recentdlg.cpp`; `LVDocView::adoptArchiveHistoryRecord`): "Delete record" of the list of the recent books, and the record of a book in an archive kept under the size of the archive, are remembered by the copy and left out of what it writes.
- **The list of the recent books shows the other books as the file has them** (`V3DocViewWin::refreshHistory`, `showRecentBooksMenu`; `CRFileHist::takeOthersFrom`): read when the list is opened, so a book another copy has been reading is listed, and opened from the list, at its newest place.
- **Checked on the PC** with the history file of the tester and the engine of the clone (bench tree `a18`), two copies of the history as two copies of the program: 21 checks, none failed. The old way: a new copy writes the place of a new book, the older copy writes last, and the record of the new book is gone (the fault, reproduced). The new way: the place of the new book stays after the older copy writes last, the book of the older copy has its newest place, 33 records, the book written last first; a copy with no book open leaves the file as it is; the older copy learns the new book when it takes the other books from the file; a record deleted is not in the file after the next write; with no file yet the history of the copy is written. **Not checked on a reader**, and not with two real copies of the program.

### One copy of the program at a time (alpha1)

- **The question of the owner**: can the program be kept to one copy. The history is one file of several that every copy writes whole: the settings are another, and the queue of the position sync lies in the settings. A copy of the program also holds its book in memory.
- **A start that finds a running copy gives it the book and ends** (new `cr3gui/src/pb_singlecopy.h`; `pbInstancePublish`, `pbInstanceWithdraw`, `pbHandBookToRunningCopy`, `pbTakeOpenRequest`, `pbOpenHandedBook`, `pbTaskRows`, `pbCopiesFileLog`, `cr3gui/src/cr3pocketbook.cpp`; `data/common/system/bin/cr3-pb.app`). The owner: let the program that starts see the copy that runs, ask it to open the other book and close itself; and: how does KOReader do it. KOReader does exactly that on these readers, in its launcher script (`platform/pocketbook/koreader.app`, `tryOpenBook` of `frontend/device/pocketbook/device.lua`): the path of the book is left in a file, the running instance is given the screen by the tool of the firmware (`iv2sh SetActiveTask`), the start ends, and the instance opens the book when it comes to the screen. The same here. The copy that runs names its task and its process in `/tmp/cr3-pb.instance` when it shows its first page, and takes the name back when it ends or closes its book. The launcher script, before it starts the program, reads that file, checks that the process named is the program (`/proc/<pid>/cmdline`), writes the book to `/tmp/cr3-pb.open` and runs `iv2sh SetActiveTask` in its own place. Where the script could not (no `iv2sh`), the program does the same before it loads anything (`SetActiveTask` of libinkview). The running copy, at `EVT_FOREGROUND`, takes the file and opens the book the way the first file is opened (a book, a PDF or a DjVu as a book or as its pages); what it was showing is kept first (the position, the history), and when the new file does not open, the one that was open is opened again. The task is then named by its new book for the firmware (`pbTellTaskBook`).
- **What it gives.** One process writes the settings, the history and the queue of the position sync. The second book needs no start of the program (fonts, settings, skin). No copy is ended by another.
- **The first run on the reader of the owner** (InkPad 4, firmware 6.11). The firmware has `/usr/bin/iv2sh`: the launcher gave the book away six times, and one copy (one process, one task) opened the six books, each 224 to 365 ms after it came to the screen, at the place it was left at; no other copy ran. The remark of the owner: a pause after the tap, then the book read before for a moment, then the new one. The pause is in the log: after every Home key the copy wrote its files and asked the library of the firmware for the page of the book (`bsLoad`), which gave nothing after 5.02 to 5.05 s, every time; a book tapped within those seconds was opened only after them (4.5 to 5 s later, five times of six).
- **The library of the firmware is asked by a thread** (`CRPocketBookProStateSaver::saveState`, `runJob`, `jobThread`, `Job`, `cr3gui/src/cr3pocketbook.cpp`). The thread is given the name of the file, the page and the calls of the library, touches nothing of the program and is not waited for; one at a time, and a page told while it is at work is told when it is done (the newest one only). The program is free at once after the Home key. `CRPocketBookGlobals::setFileName` forgets the page told last when the book changes, so that the page of a book given to the copy is told even when it has the number of the page of the book before. **The next run on that reader**: asked by the thread, the library answered every time, `bsLoad` in 36 to 197 ms and `bsSave` saved, where it had given nothing after 5 s to the program itself six times of six; a book tapped right after the Home key came to the copy 0.3 to 0.9 s after the launcher and was opened in 334 to 547 ms; the events of the firmware came as before, and the program ended the proper way. The owner: it looks good now.
- **Left as it is: the book read before is seen for a moment.** The firmware shows the picture the task had when it left the screen, and the copy draws the new book 0.2 to 0.4 s later. To have the new book there at once the copy would have to open it before it gets the screen, which needs a way to wake a copy in the background; not made.
- **Tried first and not taken: a new copy asks the older ones to end** (`CloseTask`). Two runs on the reader of the owner (InkPad 4, firmware 6.11). The firmware lists 9 or 10 tasks, two of them `cr3-pb.app`, each with its book: a copy for every book, as the history files of the tester showed. `CloseTask` answers 1. A copy that was idle in the background got `EVT_EXIT` 40 ms after the request and was gone 0.1 to 0.2 s later; the new copy stayed on the screen (twice). A copy asked 3 s after the reader had pressed Home in it, while it was writing its files, was gone 1.5 to 2 s after the request, and at that moment the new copy got `EVT_BACKGROUND` with no input: the log names the active task then, `bookshelf.app`, the home screen of the firmware (twice, with a second request and without). A pause of 10 s before the request was written next and not run on the reader: the way of KOReader needs no copy to end at all. In both runs each copy wrote the record of its own book to the history with the 32 others taken from the file, and the log line `another copy of the program has written the history file` was there.
- **The log** tells every step, lines `one copy: ...` with the number of the process: at the first page the tasks the firmware lists and the number of other copies; a book given to this copy, opened or not, and in how many milliseconds. A start that gives its book away ends before it has a log of its own: its line goes to `cr3log.copies.txt` beside the log, while the log is on (the launcher script writes one there too). The events of the firmware that are no tap and no key are written with the number of the process (`event of the firmware: ...`).
- **Checked on the PC**: the rules of `pb_singlecopy.h`, 31 checks, none failed (which tasks are other copies, with the list the reader of the owner gave; the file a copy names itself in and the file of the book to open, written and read back, with what must not be taken for them; the command line of a process that is the program and of one that is not). The part of the launcher script that gives the book away, run on the PC with real processes and a tool of the firmware made up for the test: 16 checks, none failed (a running copy gets the screen and the book, with spaces, brackets, quotes and Russian letters in the path, and the start ends; the process named is another program, is gone, or the file names no copy: the start goes on and leaves no request; no tool: the start goes on; the tool at its other place is used; the line of the log). The history test above and the reading position of the file of the tester for every page (320 pages at the font size 76, 105 at 44, none lost) pass with the same sources. **Not known yet**: firmware 5, a firmware without `iv2sh` (the program then gives the book away itself; that path was not run on a reader), and the reader of the tester.

## 0.0.8.1-opds — 2026-11-25

The release: the code of `0.0.8.1-opds-alpha2` with the version of the release, nothing else changed in the program; the README names the search over the pages of a PDF and a DjVu. Test builds: `0.0.8.1-opds-alpha1`, `0.0.8.1-opds-alpha2`.

### The clock of the status line did not run with the status line at the top (alpha2)

- **Seen on the reader of the owner**: the clock stood still for two minutes, and no log of the reader, of this build or of the ones before, has a line of the clock. The timer of the clock was never set: `pbClockWanted` (`cr3gui/src/cr3pocketbook.cpp`) took the value 0 of the setting of the status line for "off", and 0 is "at the top" in the PocketBook settings (1 at the bottom, 2 off), the setting of the owner and the only one the settings menu offers besides "off". The clock of alpha1 has therefore never run on a reader; the PC bench had tested the drawing, not this check.

### The position sync does not hold the program (alpha2)

- **The remark of the owner**, from a log of the reader: "ugly lags of Wi-Fi and of the sync of the book". The log: a book opened with the sync on and Wi-Fi off, the firmware turned Wi-Fi on in 23.6 s (`NetConnectSilent`), with an hourglass and the program not answering; then three requests of 0.4 to 0.8 s each (the places kept asked and sent, the place of the book asked).
- **The automatic sync is made by a thread** (`AutoJob`, `autoJobRun`, `PbKosync::autoPull`, `autoFinish`, `shutdown`, `takeSentOffQueue`, `pulled`, `cr3gui/src/pb_kosync.cpp`). A book opened, the program back on the screen and Wi-Fi turned on start a job with a copy of what it needs (the account, the places kept, the book); the thread turns Wi-Fi on, sends the places kept and asks for the place, and touches nothing of the program. A timer of the program takes what it brought back: the places sent leave the queue as it is then (a place may have been kept meanwhile), and the place of the server is weighed against the place the book is at then, if it is the same book still. No hourglass: the reader turns pages meanwhile. One job at a time; a request that comes meanwhile (another book opened while Wi-Fi was coming up) is made when the job ends (`_autoAgain`). The timer is a hard one: a weak one waits for the next event while the device sleeps between the events, and the place of the server would come at the next touch. When the program is closed the job is told to stop (`AutoJob::abandoned`, read by the requests through `kosync::Account::stop`: no request is started, in the retries of one and between the places of the queue); a thread that is in a request is waited for, it ends within the limits of that request (2 s and 5 s), and is gone before the engine is shut down; a thread that is in the firmware turning Wi-Fi on is not waited for (half a minute, not to be stopped): the job is left to it, and it touches nothing but the job when the firmware returns. Which of the two it is, is known for sure (`AutoJob::state`). The thread starts with the signals blocked, so that those of the program stay with the thread of the program; an event of the firmware that comes in another thread than that of the program is left out and told in the log (`pbMainThread`, `main_handler`). "Send the place" and "Get the place" wait for the thread while it turns Wi-Fi on, and do not ask the firmware for a second connection (`ensureNetwork`). After the program is closed no automatic request is started (`_closed`, the timers taken off); Wi-Fi the firmware has just failed to turn on is not asked for again at once by a request that waited.
- **A program started by this one writes no line of the log before it starts** (`pbLaunchWaitBinary`, `cr3gui/src/cr3pocketbook.cpp`; the front light, the task manager): the child of `fork()` wrote two lines, and a lock of the logger held by the thread at that moment stays taken in the child for ever; the child waited for it, the program for the child. A program that does not start ends the child with `_exit`.
- **One request at a time, whichever thread makes it** (`WebLock`, `cr3gui/src/web.cpp`): the handle kept between the requests, the login of a catalog and the TLS library of the firmware are shared. A request inside another one of the same thread (the progress callback of a download) goes on as before. **The logger has a lock** (`CRLogLock`, `crengine/src/crlog.cpp`): the functions that write a line and the ones that replace or delete the logger take it, so that the thread does not write through a logger the program has just freed (the log turned on or off in "Debugging", the engine shut down), and a line is written whole; the time of a line is taken with `localtime_r`.
- **Left as it is**: the place sent when the book is closed or the program leaves the screen (one request, about half a second, behind the home screen), the actions "Send the place" and "Get the place" (asked for by the reader, with an hourglass), and the 5 seconds the book state of the firmware takes when the program leaves the screen (`bsLoad gave nothing in 5040 ms` in every log of the trial; it is not the sync, and what the firmware waits for there is not known).
- **On the reader of the owner** (the build before this one): a book opened with Wi-Fi asleep, the thread had Wi-Fi on in 3.1 s, the place kept was sent and the place asked, the program answering meanwhile. After Wi-Fi was turned off by hand in the panel of the firmware, `NetConnectSilent` returned at once without a network, three times: the answer of the firmware and the state of the network before it go to the log now. The event 94 of the firmware (its panel is about to open) comes in a thread of the firmware, not in that of the program: left out, as the program does nothing with it.
- **Not checked on a reader**: whether the firmware lets the device sleep while the thread is in it.

### Remarks of a code review of alpha1 (alpha2)

- **The search over the pages read the same pages again at every step** (`PbPageWindow::searchStops`, `foundOn`, `_findKnown`, `_findStamp`, `cr3gui/src/pb_pageview.cpp`). The places of four pages are kept; a page whose places the layout does not show (a running title the scale of the content leaves out) had no stops and was read and compared at every step of the walk once it had left the four. Such a page is marked (3) and skipped, until the layout changes.
- **The keys go from one place found to the next** (`PbPageWindow::onCommand`): while a search is on, the commands the keys Up and Down carry in the key maps (`DCMD_ZOOM_IN/OUT`, `DCMD_LINEUP/DOWN`, `MCMD_SCROLL_BACK/FORWARD`, `MCMD_PREV/NEXT_ITEM`), which do nothing else over the pages. Only the arrows of the panel did it, which a reader without a touch screen cannot tap.
- **The clock draws the header alone where it can** (`LVDocViewImageCache::staleHeader`, `_headerAlone`, `LVDocView::redrawPageHeader`, `getPageImage`, `crengine`). The page shown was laid out and drawn whole every minute, its image dropped for the old clock. An image that was prepared ahead without its header has the rows of the header proven free of text: they are cleared and the header drawn again. Other images are drawn whole as before. Checked on the PC bench with the engine of the clone ("Crime and Punishment", FB2, 693 pages, the header at the top and at the bottom): a page prepared ahead and shown, asked for again a minute later, is the same image object with 16 rows changed (the clock), and equal byte for byte to the page drawn whole at that minute.
- **The clock is not drawn over a dialog of the firmware** (`pbFirmwareDialogOn`, `cr3gui/src/cr3pocketbook.cpp`): the page selector and the menu of a link are opened over the page without a window of the program, so the page was the top window for the clock.
- **The percent of a position not read back is dropped when a place is set by its pointer** (`LVDocView::goToBookmark`, and `SetPos` with the place kept; `_posPercent`, `crengine/src/lvdocview.cpp`): left set, a later check of the position without a pointer went to the percent.

### The reading position of an HTML book is not found again (alpha1)

- **A pointer through an element with a dot in its name is read back** (`ParseXPathStep`, `isXPathPointDot`, `crengine/src/lvtinydom.cpp`). A tester (the one of the Lib.ru pages): an HTML book opened for the first time, some pages read, the book left, and opened again it is at its beginning; two logs given. The logs: in the first run twelve pages are turned and the history is written at the exit; in the second run the book comes from its cache file and the engine says `LVDocView::restorePosition() - last position not found`, with no line about a size that differs, so either the history had no record of the file or the pointer of the record was not read back. The position sync is not in these logs at all. What was found on the PC bench. The HTML parser takes any `<name` of letters, digits, `-`, `_`, `.` and `:` for a tag (`isValidIdentChar`), so a `<a.b>` or a `<www.lib.ru>` in the text of a page whose text lies in `<pre>` opens an element of that name, never closed, and the rest of the book lies inside it. `ldomXPointer::toString()` writes the name as it is, `/html/body/pre/a.b/text()[15].4999`, and `ParseXPathStep` cut a name at its first `.`, the sign that begins the point at the end of a pointer: the step was an element `a` followed by an error, `createXPointer()` gave no pointer, and the position (as well as any bookmark or citation there) was lost at the next opening, with that very line of the log. Now a `.` ends a name only when it begins the point, digits up to the end of the pointer; any other `.` is a part of the name. A pointer ending in an element whose name ends in `.digits`, with no point written after it, is read as before (the name cut there); `toString()` does not write such pointers.
- **Checked on the PC bench** with a test that does what the program does: a book opened, its cache file written, a page shown, the position saved and the history file written; a second view reads the history, takes the book from the cache file and restores the position. A Lib.ru page without its rating forms, so that its text stays in `<pre>`, with one unclosed tag put into the text: `<a.b>`, `<www.lib.ru>`, `<a.b.c>`, `<v1.2>`, `<a.b href=x.y>`. Tree `a15` (the engine of `0.0.8-opds`): the position is not found in all five. Tree `a16` (this change): found in all five, the page asked for is shown. The same in both trees, found: nine such books with other unusual tags (a name with `_`, capitals, a known tag; `<...>`, `<1>`, a Cyrillic name, an e-mail address, `<o:p>`, `<!x>` open no element), the two Lib.ru pages of alpha20, three FB2 and three EPUB books.
- **Not confirmed for the book of the tester:** his file was not at hand, so whether it has such a tag is not known. The same test finds the position in the Lib.ru pages at hand with the engine before and after the change, with and without the cache file, in a folder with a Russian name.
- **A file of the tester, at hand later** (2026-11-25): "Иное небо", a page of Lib.ru as a browser saved it from the forum; the tester says the position was lost with this file too. It has no tag with a dot in its name. The same test with the engine of `0.0.8-opds` (`a15`) and with `a17` finds the position at every page asked: for the file as it is; with the `<223>` of its text, which the browser had escaped, put back; without what the browser added; in KOI8-R; with the settings the logs of the tester show (`docFlags=6`: the text preformatted, the styles and the fonts of the document off); and for the copy whose text stays in `<pre>` with those settings. So the fault of the tester is not reproduced on the PC and is not the one fixed here. His two logs are of another book (`grad_obr.htm`, 791 658 bytes, 112 elements, 1913 pages: its text stayed preformatted), which is not at hand. The line `last position not found` of `0.0.8-opds` does not tell a file the history does not have from a pointer that is not read; this version writes the two apart and takes the percent in the second case.
- **A position whose pointer is not one of the book is taken by its percent** (`CRFileHist::restorePosition`, `crengine/src/hist.cpp`; `LVDocView::restorePosition`, `checkPos`, `_posPercent`, `crengine/src/lvdocview.cpp`). The owner: bad HTML will bring other tags nobody thought of, so the program must do something for a position it cannot read, the nearest place at least. The history keeps a percent with the pointer of the last position (`percent="42.60%"`). When the history has the file and its pointer gives no place in the document, `restorePosition` now hands that percent over, the log says `the pointer of the last position is not one of this document, the position is taken by its percent 42.60`, and the first use of the position (`checkPos`, after the layout) shows the page at that part of the height of the book; before, the book opened at its beginning. This also covers a book whose tree another version of the program builds another way: a Lib.ru page left with a version before alpha20 (text in `<pre>`) and opened with alpha20 or later (paragraphs) lost its position, the pointer `/html/body/pre/p[45]/text().1976` being of the old tree. A bookmark or a citation with such a pointer is not given this: only the reading position.
- **The percent of a position is read from the history as it was written** (`CRHistoryFileParserCallback`, `crengine/src/hist.cpp`). The second digit after the point was put in place of the first one, not added to it: `42.60%` was read as 42.00, `2.34%` as 2.04. Found by the log line above; it is the percent the list of recent books shows too.
- **Checked on the PC bench**, tree `a17` (both changes), the position kept by one engine and read by another: "Иное небо" left with `a14` (before alpha20) at page 200 of 470, 42.60 %, opens with `a15` at page 0 and with `a17` at page 128 of 303 (42.2 %); page 11 (2.34 %) at page 7; the last page (99.85 %) at page 301 of 303; "Главный полдень" at 71.01 % at page 105 of 149 (70.5 %). The pages do not hold the same text to a line, the two trees giving the parts of the book other heights. Every book of the test above keeps its exact page with `a17`, its pointer being read: the percent is used only when there is no place by the pointer.

### The clock of the status line follows the time (alpha1)

- **The status line is drawn again when the minute changes** (`pbClockArm`, `pbClockTimer`, `CRPocketBookWindowManager::clockTick`, `CRPocketBookScreen::update`, `cr3gui/src/cr3pocketbook.cpp`; `PbPageWindow::showsClock`, `cr3gui/src/pb_pageview.h`). Readers: the time on the page changes only when the page does. The owner: with a page left on the screen and the reader not asleep, the time must change without a page turn; not in the sleep. A page went to the screen with the time of that moment and kept it until the next drawing. In the original program it was the same: an update of the clock was added on 2015-03-14 (a weak timer, the whole page laid out and drawn), started on 2015-03-23 and turned off on 2015-03-24, "seems to not be working fine anymore"; that code (`statusUpdateThread`) is taken out.
- **How.** A hard timer is set for the start of the next minute (a weak one waits for the next event while the device sleeps between the events, which it does with a page on the screen). The window on the screen is drawn again: the engine draws the page of a book anew because the clock of its header is another one (`LVDocView::getPageImage`, in place since the page prepared ahead), the pages of a PDF or a DjVu draw their status line at every drawing. The rows that changed go to the screen by `PartialUpdate` of those rows alone, not counted towards the full update; more than a quarter of the screen changed goes the usual way. The page is not taken as shown again by the statistics and the page prepared ahead.
- **When it does not run.** Nothing is drawn and the timer is not set again in the standby mode of the program, in the background, while the firmware says the device is locked (`get_keylock` of libinkview, looked up at run time), with no clock in the status line, and 30 minutes after the last input (`PB_CLOCK_IDLE_MIN`): a device left with a page open does not wake up every minute for hours. An input, the return to the screen and the end of the standby mode set the timer again. With a menu or a window over the page nothing is drawn and the timer goes on. With the timing log on, every minute writes a line `clock: the minute has changed, the status line ...` with the answer of `get_keylock`.
- **Not checked on a reader**: whether the hard timer comes every minute with a page on the screen, what `get_keylock` answers under the sleep picture of the firmware, how the partial update of the status line looks. The cost is one wake-up of the device and one drawing of a page a minute while a page is on the screen.
- Built into `cr3-v0.0.8.1-opds-alpha1-pro5.zip` again (`build_package.sh master`, 0 errors, 132 entries as before); the number of the test build stays until the build is committed and pushed.

### A PDF or a DjVu read as a book keeps the page it was sent to (alpha1)

- **The question of the owner**: the position sync for PDF and DjVu, with and without a text layer, must not depend on the view the file is read in. It does not since `0.0.8-opds-alpha14`: the document is the partial MD5 of the file of the reader, the place is the page of that file from 1 (as KOReader sends it for such files) and the percentage is that page out of the pages, in the pages as they are and in the book made of the file alike (`currentBook`, `goToPlace`, `cr3gui/src/pb_kosync.cpp`). A scan has only the pages; a file with text has both views and one place. Looked through again for this question, and one fault found in the book.
- **A place taken by the book went back one page lower** (`PbBookPlace`, new `cr3gui/src/pb_pdfbook_place.h`; `pbPdfBookPlace`, `pbPdfBookGoPage`, `cr3gui/src/pb_pdfbook.cpp`). The book sent to the page N shows the screen the page starts on; the text of the book flows, so that start is seldom at the top of the screen, and the screen begins on the page N-1. The place of the book was the page its screen begins on: a book that took the page N from the server sent N-1 when it was closed (a place taken is a page turned, `movedTo`), and by "Send the place" of the menu; the way from the pages to the book and back to the pages showed N-1 too, a page lost at each pair of changes. Now the screen the book was sent to names the page it was sent to while it stands there (also for an empty page of the file, for which the next page with something on it is taken); any other screen names the page it begins on, as before.
- **Checked on the PC bench** with the engine of the tree `a17` and the header itself: 8 books made of PDF and DjVu files (8 to 161 pages; "Atolly" 161 pages with 10 empty ones, the PDF of the client 41 with 4 empty), font sizes 44 and 30, the book sent to every page of the file. By the rule before the page named back was another one for 7 to 147 pages of a book (all but those whose start fell on the top of a screen); now for none. A screen forward names the page that screen begins on, the way back to the screen names the page sent to again. Not checked on a reader, and no place of a PDF or a DjVu has been sent to a server from the reader yet (the file of the test peer of alpha14 holds the place of an EPUB only).
- **Checked against a real server**, `https://sync.send2ereader.net` (an instance of `nperez0111/koreader-sync`), the test login of the owner: two devices on a PC, the code of the reader for the server (`pb_kosync_api.cpp`, `web.cpp`) and the engine with `pb_pdfbook_place.h` for the book. Five files: a PDF with text of 12 pages, one of 161, a DjVu with a text layer of 8, a PDF of scans of 4, a DjVu of scans of 3. One device sends a page from the pages as they are; the other, opened at the first page, gets it (the question "go to the newer place" by default, the page at once by "Get the place"); for the files with text it takes the place in the book made of the file, names the same page (the page before by the former rule), sends it back, and the first device finds it is there already; then the book sends a page further on and the pages go to it. 16 checks, none failed; every request HTTP 200. The server keeps `"progress":"121","percentage":0.7515` for such a file. On a reader it is still not checked.
- **A percentage cut twice lost a ten-thousandth** (`roundPercent`, `cr3gui/src/pb_kosync_api.cpp`), seen in that test: the page 121 of 161 was 0.7515 in the place and 0.7514 on the server. The value is cut to four digits where the place is made and again where it is sent and compared; 0.7515 is kept as 0.75149999..., and the second floor gave 0.7514. A millionth of a step is added before the floor. It is the percentage of every book, not of PDF and DjVu alone; a place was found "the same" by its text anyway. The 96 checks of the logic test of alpha14 pass.

### The search in the original view of a PDF and a DjVu (alpha1)

- **Asked by a reader**: the search in a PDF and a DjVu with a text layer. A file read as a book had it, the search being that of a book; the pages shown as they are answered "not in the view of the original". Now the search works over the pages (`searchStart`, `searchMove`, `drawFound`, `cr3gui/src/pb_pageview.cpp`; new `cr3gui/src/pb_pagesearch.h`).
- **Where it is**: "Search" of the main menu, active over the pages now; the first row of the list of the view of a page (the icon of the touch menu that stands where a book has the search); a key or a tap zone with the action of the search. The keyboard is the one of the search of a book.
- **What it does**: the text of a page is its words with the place of each on the page, the ones the dictionary picks from (`PbPageDoc::words`). What is typed is looked for from the screen shown on and round the end of the file. Every screen shows its places inverted while the search lasts; the page is leafed and tapped as always. A panel under the page has a cross that ends the search, the text looked for (a tap types another one), and arrows to the previous and to the next screen that has a place. Back ends the search before it closes the file. The panel stands under the page, which is drawn a little smaller for it: a place in the last lines is not hidden.
- **How the text is compared** (`PbPageSearch`): the case of the letters aside, and without hyphens, so that a word carried over to the next line is found whole ("situ-" and "ation" by "situation") and a compound is found with its hyphen and without. Several words are found across the end of a line. A DjVu whose text layer gives a line as one zone shows the part of the line the words take, by the count of the letters.
- **Where the search stops** (`searchStops`, `PbPageSearchWalk`): with the leafing by frames on the frame that shows the place; in the ribbon the place comes a quarter of the screen under its top; with "next page at once" a page has all its frames while the search lasts, so a place in a part of the page the first frame leaves out is shown. A place the scale does not show is no stop: the scales of the content cut the margins off, and with them a running title. On the bench the title of the book at the top of every page was 70 of 106 stops with nothing to see; a text found only there gets a message that names the scale "Whole page".
- **A page is read when the search comes to it**; a page of a PDF that is not on the screen is read beside the two kept ones, which stay with their decoded pictures (`PbPdfDoc::words`, `cr3gui/src/pb_pagedoc.cpp`). A bar is shown once a pass through the file has taken a second. A file without text gets "The file has no text to search in".
- **Checked on the PC bench** with the code of the reader (`pb_pagesearch.h` over `pb_pagedoc.cpp`): 19 checks of the comparing and 29 of the walk through the stops (frames and ribbon, both ways, round the end of the file, one place alone, none), none failed. Eight PDF and DjVu files: "Atolly", 161 pages and 33 347 words, is read in 60 ms and compared in 6 ms on the PC; words carried over a line are found; the scans have no text. The places drawn on the pictures of the pages lie on the words. Not checked on a reader: the panel, the keyboard and the time of a pass there.
- **The search of a book stopped on pages with nothing found** (`pbFindOnPage`, new `cr3gui/src/pb_findpage.h`; `CRViewDialog::findPagesText`, `cr3gui/src/viewdlg.cpp`). The owner asked to check the search of EPUB and FB2 as well; nothing was changed there, and the check found an old fault. The search goes page by page, and the engine looks through a whole paragraph: of a paragraph that begins on a page and goes on, it gave the places of the next pages too, so "next" stopped on a page that showed nothing, once for every page before the word. Now only the places whose line is on the page are taken. The same search serves a PDF or a DjVu read as a book.
- **Checked on the PC bench** with the engine of the tree `a17` (its 150 engine files are those of the clone) and the header itself: 4 FB2 and 5 EPUB books of 76 to 2019 pages, 30 texts, "next" round the whole book and "previous" back. Compared with every place of the book put to the page its line is on. Before: 395 stops for a name that stands on 376 pages of a novel, 153 for "что-то" on 127, 41 for a word on 33. Now the stops are those pages in 29 of 30 cases and no place shown selected is off the page. The one left: a page that begins inside a paragraph with a drop capital, for which the engine names a wrong range; the search did not stop there before either.

### The system theme of the program is removed (alpha1)

- **The setting "Custom system theme (needs restart)" and the file `LineCustom.pbt` are gone** (`cr3gui/src/cr3pocketbook.cpp`, `cr3gui/src/settings.cpp`, `settings.h`, `crengine/include/lvdocviewprops.h`, `crengine/src/lvdocview.cpp`, `data/firmware-specific/pro5/system/share/cr3/systemtheme/`). Readers of the forum: after an install on a reader without CoolReader "the home screen hung empty, only the top toolbar was there, and it did not answer either"; and "why is `LineCustom.pbt` in your fork? That system theme was made for the 626, on a current firmware turning it on can bring the reader into a puzzling state". What the mechanism was, as the code and the file show. The setting (Display settings, off by default; the property `pocketbook.system.custom_theme`) came from the fork this one continues, with the file, in 2015 ("Added custom font with larger TOC text"). When a book was shown with the setting on, `setCustomSystemTheme()` looked at the theme named in the settings of the firmware (`global.cfg`, key `theme`, "Line" when there is none); for "Line", on a screen of 1000 points or more, it copied the file to `system/themes/LineCustom.pbt`, wrote `theme=LineCustom` into `global.cfg`, told the firmware its settings had changed and started the program again. The file is not a font: it is a whole theme of the firmware of that year (540 KB; 3110 lines of settings and the pictures), `theme.name=Line`, `theme.device=PocketBook 626`, the home screen (`desktop.*`) and the windows laid out in points of a screen 758 wide and none for another width. A current firmware gets, in place of its own theme, one for the home screen and the screen of another reader; that fits the report (the top panel only), though what the firmware does with such a theme was not looked at. A restart of the reader does not help, the name stays in `global.cfg`; the program took the theme out only when a book was opened in it with the setting off, which a reader without a home screen cannot do. **By the code the theme is never put in without the setting:** the default is off, the package carries no settings file, and `theme=LineCustom` was written in that one function. So the reader of the report most likely had the setting turned on; this was not checked on a reader (the theme was not turned on on the reader of the owner, on purpose).
- **What is left** is `pbDropCustomSystemTheme()`, called where the setting was applied: it deletes `system/share/cr3/systemtheme/LineCustom.pbt` (left by a package copied over an older one; the update over the network does not carry it, the file is in `package.files` of the old package) and `system/themes/LineCustom.pbt`, and when `global.cfg` names "LineCustom" it writes "Line" back, tells the firmware and starts the program again with the message of the old code. "Line" is the theme the setting was applied over, no other. The property in `cr3.ini` of a reader is not read any more.
- The two strings of the setting are taken out of the translation files (`cr3gui/po`, 20 files) and its section out of the three manuals (both copies: `data/common/system/share/cr3/manual`, `cr3gui/data/manual`).
- **For a reader left with the empty home screen**, by hand, from a PC: delete `system/themes/LineCustom.pbt`; in `system/config/global.cfg` change `theme=LineCustom` to `theme=Line`; in `system/share/cr3/cr3.ini` change `pocketbook.system.custom_theme=1` to `0` (a version up to 0.0.8-opds puts the theme back at the next book otherwise); restart the reader. Not checked on a reader.
- **A build folder configured without PDF and DjVu is made anew** (`dev/build/build_package.sh`). The first package of this version came out without PDF and DjVu, 0 errors, the program half its size (5.2 MB for 10 MB): the build tree `master` in WSL was configured for the former branch `master`, which had neither, and cmake is run only when the folder has no Makefile. The script now looks for `PDFDJVU_DIR` in `CMakeCache.txt` when the libraries are there and makes the folder anew without it. That package was not given to anyone.
- Built: `cr3-v0.0.8.1-opds-alpha1-pro5.zip` (`build_package.sh master`, 0 errors), with the change of the pointers above. Against the package of `0.0.8-opds`: the theme file and its folder are not in it, nothing is added; the program, the translations, the manuals and the skin archives (made again at every build) differ. Not put on a reader.

## 0.0.8-opds — 2026-11-23

The release: the code of `0.0.8-opds-alpha20` with the version and the build date of the release; the documents name one branch. PDF and DjVu, the position sync of KOReader, a contents list that folds, a main menu set in the settings, a login for OPDS catalogs. The work was done in the branch `pdf-djvu`. With this release that branch is `master`: the former `master` was joined into it with nothing taken from it (its test builds `0.0.7.2-opds-alpha1` to `-alpha10` were not released, and every change of theirs is in this list under the alpha numbers the entries name), and the branch `pdf-djvu` is removed. The plan and the state of the work: `dev/pdfdjvu/PLAN.ru.md`, `dev/pdfdjvu/STATUS.md`. Test builds: `0.0.8-opds-alpha1` (the picture mode; the first run on InkPad 4), `0.0.8-opds-alpha2` (its pages were blank), `0.0.8-opds-alpha3` (the frame-setting screen, "Open with CoolReader" for every format, the picture mode made faster, a PDF with text as a book, a DjVu with a text layer as a book; run on the reader), `0.0.8-opds-alpha4` (the owner's remarks on alpha3), `0.0.8-opds-alpha5` (the file associations and the switch of the Applications screen in the package; not built yet).

### Remarks of testers on alpha19 (alpha20)

- **An HTML book of Lib.ru with its only `<pre>` before the form is laid out in paragraphs** (`ldomDocumentWriterFilter::OnTagOpen`, `crengine/src/lvtinydom.cpp`). A tester: in such a book "the hyphenation works wrong, large pieces are left at the right side", and with the old engine (the releases before `0.0.7-opds`) the same files were fine; two of the files were given. The text of a Lib.ru book is plain text in `<pre>`, a line of the file every 70 characters or so, a paragraph begun by spaces. The engine knows such a book by a `<form>` in a `<div align=right>` and then builds a paragraph of the lines, but in 3.2.59 only inside a `<pre>` opened after that form. The two files (pages of Lib.ru of its first years, with the rating form, saved by a browser from another site) are `<body><pre><div align="right"><form ...>`: one `<pre>`, opened before the form, the whole text in it. It stayed preformatted, so every line of the file was broken apart on the page and its end was left short. Now that `<pre>`, which holds nothing but the `<div>` at that moment, becomes the same `<div ParserHint="ParseAsPre">` the engine makes of a later `<pre>`, the styles of the two nodes are set again, and the text that follows is built into paragraphs. The form repeated after the text is hidden like the first one. On the PC bench (`bench-ng`, tree `a15`; `BENCH_DUMP` writes the tree of the document): "Иное небо" 1990 paragraphs and "Главный полдень" 1562, no `<pre>` left, the lines of a paragraph joined. A book opened before keeps its old layout until its cache file is made again.
- The same in `master` as `0.0.7.2-opds-alpha10`.

### The first remarks of a tester on alpha18 (alpha19)

- **The main menu over the pages of a PDF or a DjVu has the way to the other view once** (`V3DocViewWin::showMainMenu`, `cr3gui/src/mainwnd.cpp`). The menu puts "View as a book" (over a book made of a PDF: "View as the original") as its first item by itself; a tester had also chosen the action "PDF and DjVu: book or original" for the menu in the settings, and both rows stood in it, doing the same. The row of the settings is left out when the first item is there.
- **The main menu over the pages is the menu of a book, with the rows that cannot work there in gray** (`CRInactiveMenuItem`, `V3DocViewWin::showMainMenu`, `cr3gui/src/mainwnd.cpp`). The actions with nothing to act on over the pages (`PbPageWindow::leavesOut`) were left out of the menu, and the tester took the shorter menu for a second main menu that the settings do not show: "leave them as inactive, the menu would not change". Such a row stands in its place in gray; a tap on it does nothing and the menu stays (the owner: no message, gray tells enough).
- **The recent books, the manual and the table of the keys work over the pages** (`PbPageWindow::leavesOut`, `cr3gui/src/pb_pageview.cpp`; `CRPocketBookDocView::onCommand`, `cr3gui/src/cr3pocketbook.cpp`). The tester: they do not act on the text of a book and could do over the pages what they always do. They are no longer left out. A book chosen in the list of the recent books closes the window of the pages first; the file it showed keeps its own page for the firmware (`switchToRecentBook` would write the page of the book window). The list is that of the book window: a file read only in the picture mode is not in it, and with a PDF opened in that mode at the start of the program the book read last before it is not offered (the list starts after the first record, as over a book, where the first record is the open book).
- **Font size of the article of the dictionary, set by itself** (`pbDictArticleFontSize`, `CRPbDictionaryView::translate`, `cr3gui/src/cr3pocketbook.cpp`; `cr3gui/src/settings.cpp`). The tester: the setting of alpha1 changes the word list only, the list and the article should be set apart (the rows of the list are tapped, the article is only read and may be small), and there is room for more values. New setting "Font size of the article" (`cr3.pocketbook.dict.article.font`, percent of the size the article had, 100 by default); both settings offer 50 to 200 percent (were 70 to 150). New text, in Russian and Ukrainian. The tester also wrote that the article "became larger": its size has been the same formula since the first release of the fork, and what he compares with is not known.
- **The battery of a title bar keeps away from the edge** (`batteryBoxWidth`, `CRGUIWindowBase::drawTitleBar`, `getScrollRect`, `crengine/src/crgui.cpp`). The tester: in "Book info" the battery sticks to the right edge of the screen. The icon was drawn in the middle of a box of 60 pixels at the end of the title; on a high-density screen the icon is 54 pixels wide, which left 3 pixels. It now keeps at least the distance the title text keeps from its edge (the right border of the title skin), and the page counter of a title moves left by the same. This is so in every window with a title bar, not only in "Book info": by the code the icon stood at the same place in all of them.
- **A PDF or a DjVu with an orientation of its own comes turned at the start** (`main_handler`, `EVT_SHOW`, `cr3gui/src/cr3pocketbook.cpp`). The tester, with 270 degrees set for the pages: the file opened upright and turned at the first tap. The window of the pages posts the turn of the screen as a command (`PbPageWindow::followOrientation`), and posted commands were done only after an event of the user; a file opened at the start of the program had none. They are done before the first picture now.
- **The orientation of the pages is set again when the firmware has put its own back** (`CRPocketBookDocView::onUserEvent`, `cr3gui/src/cr3pocketbook.cpp`). The tester: after the cover was closed and opened the original view was empty, the first tap brought the touch menu, the second one hid it and the page came. The orientation of the pages is that of the program alone (`SetOrientation`), and nothing set it again but a window closed over the pages (`PbPageWindow::reactivated`), which is what the second tap did. It is now set again at every event of the user while the pages have an orientation of their own, as it was on the way back from the background. **Not confirmed:** what the firmware does at the wake-up is not known from a log, and whether the screen is empty without an orientation of their own was not told.
- **The rows of the settings menu, named and ordered by the owner** (`CRSettingsMenu::CRSettingsMenu`, `cr3gui/src/settings.cpp`). The rows that set something up are named "... settings": "PDF and DjVu settings" (was "PDF and DjVu"), "OPDS catalog settings" (was "OPDS catalogs"; the list it opens keeps that caption), "Reading position sync settings" (the switch inside keeps the name "Reading position sync"), and in Russian and Ukrainian "Dictionary settings" is translated so (was "Словарь", "Словник"). "Open with CoolReader" is "File associations". "Control settings" stands under "Display settings", above the folder of PDF and DjVu (it stood under it). The manuals in three languages name the rows so.
- **"Orientation of the pages" is applied when the settings menu is left** (`PbPageWindow::onCommand`, `MCMD_SETTINGS_APPLY`, `cr3gui/src/pb_pageview.cpp`). The owner: the orientation chosen over the pages did nothing until another menu was opened and closed. The window of the pages took the settings in `reactivated()`, which comes when the settings menu closes; the command that applies the settings comes after it, so the old values were read. The window takes them after that command now; the page number and the status line of the pages follow the settings the same way.
- **The window of the manual is captioned "User manual"** (`V3DocViewWin::showHelpDialog`, `cr3gui/src/mainwnd.cpp`). The owner: the document is the user manual, the caption said "Help". New text, in Russian and Ukrainian.
- **The lists of the font face, the font size and the font weight: rows of the usual height, a sample two rows high, a sentence with every letter in it** (`PbFontPick::show`, `PbFontPick::open`, `cr3gui/src/pb_fontpick.cpp`). The tester: the menu "Font weight" is squashed; later the tester named the cause, the rows of the values are low and a large part of the screen below them is the sample. The rows were one line high and the sample took two fifths of the screen. The rows are now as high as the rows of the other lists of the program (two lines), and the sample takes two rows: its caption and two or three lines of a reading size; a font too high for that (the largest sizes) gets the rows its caption and one line need. The sample was the text of the page being read, and over a page without text (a cover, a page of a PDF shown as a picture) a sentence with every letter of the alphabet; it is that sentence always now, in the language of the interface (the owner: as the font lists of text editors show it, and what the sample holds is known in advance). The Ukrainian sentence is the shorter one of the font viewer of Windows. The manuals in three languages say what the sample is.
- **"Close book" shows the home screen at once, the firmware is told the page behind it** (`pbQuitViaBackground`, `SetSaveStateTimer`, `CRPocketBookDocView::saveOwnFiles`, `tellFirmwarePage`, `cr3gui/src/cr3pocketbook.cpp`). Testers: closing a book is slow at times. The page for the library of the firmware is given through `libbookstate`, whose request waits for the answer for 5000 ms (read in the library of the SDK: `SendRequest` of `REQ_BOOKSTATE`, 25 tries); in two logs of InkPad 4 it took 5024 and 5040 ms and gave nothing, both within ten seconds after a scan of the library was started, and that the scan is the cause is a guess. With "Close book" (a tap zone, the Back key) that wait came before the program ended, so the page stayed on the screen for 5.5 s; with the Home key it was behind the home screen already. "Close book" now goes in three steps. On the screen the program writes its own files (the statistics, the position, the settings, the history: 0.1 to 0.2 s) and asks the firmware to put it to the background (`GoToBackground`, looked up at run time). In the background it makes the power-off cover, when that was not made yet, and gives the page to the firmware. Then it ends. The reader can open the next book only after the home screen is shown, so a copy of the program started for that book finds the files complete, and the leaving copy writes none of them again (`pbQuitStage`; the picture mode: `PbPageWindow::closing`). When the reader taps the same book again before the leaving copy has ended, the firmware puts that copy back on the screen and it stays, as after the Home key. Without `GoToBackground`, or when the firmware sends no `EVT_BACKGROUND` in 1.5 s, the book is closed as before. The log has a line for each step. Not checked on a reader yet.
- **Not changed.** "With the dictionary open a swipe turns the original by half a screen": the dictionary turns the pages as a page turn without it does (`PbPageWindow::turn`); with the leafing "By frames" the frames of a page are spread evenly and the last one ends where the content ends, so a page one and a half screens high gives two frames that share half a screen. The leafing "As a ribbon" moves by a screen without such a repeat.
- The items of the dictionary, of the battery and of the names of the settings rows are in `master` too, as `0.0.7.2-opds-alpha9`; `master` is not built (the owner: the main line is `pdf-djvu`, `master` gets the same changes of the sources). Nothing of this list was checked on a reader.

### A review of the work not committed yet (alpha18)

Everything not committed yet (the remarks of the tester, the position sync, the remarks of the owner) was read anew by another model, at the wish of the owner. What it found and what was changed:

- **The rows of the sync screen without network show the screen again** (`PbKosync::onCommand`, `cr3gui/src/pb_kosync.cpp`). "Check the login", "Register on the server" and "Places not sent yet" told "No network connection" and left the reader in the book, as "Send the place of the book" had done: a row closes the screen before its command is done.
- **The touch contents after a branch is closed** (`CRTocMenu::onTouchEvent`, `cr3gui/src/pb_toc.cpp`). The row chosen kept its number when the rows were made anew; with fewer rows the number could lie past the last one, and the page keys then read a row that is not there (`CRMenu::setCurItem`). The row chosen is that of the chapter read, as when the list is opened.
- **Back from the background** (`pbCloseMenusOverBook`, `main_handler`, `cr3gui/src/cr3pocketbook.cpp`). The windows closed there do not tidy up as their Back key does: the selection of the book is cleared after them (the word chosen for the dictionary stayed marked on the page). Nothing is closed while the firmware connects the network for a window of the program: the catalogs, the update and the sync connect through `pbNetConnect`, which sets `pbNetConnecting` (the sync had such a mark of its own; a catalog whose handler waits for the dialog of the networks could be closed under it). Whether the firmware sends the program to the background for that dialog is not known from a log.
- **The items of the main menu are kept in the settings only when one is changed** (`mainMenuItemsChanged`, `cr3gui/src/settings.cpp`; `V3DocViewWin::applySettings`, `cr3gui/src/mainwnd.cpp`). The settings menu fills its twelve rows with the items of the keymaps when it is made; they were saved by any visit to the settings, after which `[mainMenuItems]` of `keymaps.ini` was read no more and an item put there by hand that is no action of the list was gone. Rows that are those of the keymaps are left out when the settings are applied; a reader that has them saved from the earlier test builds loses them at the next visit to the settings. For that `V3DocViewWin::propsWithView` takes the settings of the program (`cr3.pocketbook.*`) from the settings only: the copy of the view gave back one that the settings had no more.
- **OPDS** (`OpdsBrowser::dropCatalogsWithoutAddress`, `loginRefused`, `cr3gui/src/opds/opdsbrowser.cpp`). Catalogs with no address are dropped before every list of the catalogs, not only by "Back" of the card (in a list shown without reading the settings anew, a tap on such a catalog opened Flibusta). The answer 403 with no login set is told as a refused request, with the hint where a login is set, and does not open the card: a provider or a guard against robots answers 403 too. New text, in Russian and Ukrainian.
- **Sync, small things.** The answers 401 and 403 are one refusal for a place sent by hand as they are for the queue (`PbKosync::pushPlace`, `pullPlace`): the place is not queued, the message tells of the login. One function gives the host of an address, `web::hostOf` (`cr3gui/src/web.cpp`), for the login of a catalog and for the redirects of the sync; there were two.
- **The orientation of the pages of a PDF or a DjVu is that of the program only** (`rotateApply`, `PB_CMD_ROTATE_FOR_PAGES`, `cr3gui/src/cr3pocketbook.cpp`). With `keeporient` 0 or 2 of the firmware a turn was made with `SetGlobalOrientation`, the orientation of the whole reader, and the turn back, posted when the window of the pages goes, is not done when the program ends: the library and the next book would come turned. The turn for the pages and a turn chosen over them use `SetOrientation`. Read from the code; the reader of the owner has `keeporient` 1, where `SetOrientation` was used already.
- **The first page turned in the pages of a file counts** (`PbKosync::pagesOpened`, `cr3gui/src/pb_kosync.cpp`; `PbPageWindow::open`, `cr3gui/src/pb_pageview.cpp`). The window tells the sync its pages as they are turned, so the first turn only gave the page to turn from: a file opened straight into the pages and closed after one page turned sent no place.
- The same in `master` as `0.0.7.2-opds-alpha8`, without the two items of the pages. The logic test of the sync on the PC: 96 checks, none failed. The package was built; it was not put on a reader, and nothing of this list was checked on one.

### The address of the sync server, one switch (alpha17)

- **A setting of the program changed outside the settings menu is kept** (`V3DocViewWin::propsWithView`, `cr3gui/src/mainwnd.cpp`; `CRPocketBookDocView::getNewProps`, `cr3gui/src/cr3pocketbook.cpp`). The owner: the address of the sync server went back to the one of the start, the login and the password stayed. The view keeps a copy of every setting it was given (`LVDocView::propsApply`), and before every settings menu and every setting applied the settings were merged with that copy with the copy winning, so that a font size changed by a gesture is taken; a setting the program writes itself (the sync screen, the cards of the OPDS catalogs) went back to the value the copy had from the start or the last settings menu. The settings of the program (`cr3.pocketbook.*`, which the view never changes) now keep their own values.
- **One switch of the sync, every row of its screen at once** (`PbKosync::showMenu`, `onCommand`, `cr3gui/src/pb_kosync.cpp`). The owner: the screen had a second switch beside the one of the settings, and its rows came only after the login and the switch. The switch is the one of the settings menu; the screen shows the check of the login, the registration, the place sent and taken and the forgetting of the login at once, with a message when the login or the switch is missing. After "Send the place of the book" the screen stays (it went back to the book), after "Get" too unless the book went to the place it got.
- The same in `master` as `0.0.7.2-opds-alpha7`. The package was built and put on the reader of the owner.

### The login of the sync, its name (alpha16)

- **The login and the password of the sync are kept** (`CRPocketBookKeyboardWindow::onCommand`, `cr3gui/src/cr3pocketbook.cpp`). The owner: the fields of the server, the login and the password kept nothing, and twice the next tap opened the contents. The keyboard of the firmware gives its text back by a command that the window under it hands to the screen that asked; the commands of the sync were not among those it hands on, so they were lost, the window stayed, and the next tap closed it and went to the book (the tap zone of the touch contents, `MCMD_TOC_TOUCH` in the log).
- **The name says what is synced** (`pb_kosync.cpp`, `settings.cpp`; `cr3_ru.po`, `cr3_uk.po`; the manuals): "Reading position sync", «Синхронизация позиций чтения», «Синхронізація позицій читання» (the owner).
- The same in `master` as `0.0.7.2-opds-alpha6`. The package was built and put on the reader of the owner.

### Remarks of the owner on alpha14 (alpha15)

- **Over the pages the main menu offers the way to the book only** (`V3DocViewWin::showMainMenu`, `cr3gui/src/mainwnd.cpp`). The owner: the menu over the pages had both "View as the original" and "View as a book". The book window keeps the book made of the file under the pages shown over it, and the first item was offered whenever such a book was in the window; it is offered now only when no pages are shown.
- **Back from the home screen, every window over the book is closed** (`pbCloseMenusOverBook`, `cr3gui/src/cr3pocketbook.cpp`). The owner: a menu opened in the book was open again when the book was entered later. Only the touch menu and the settings menu were closed (a catalog, the dictionary and the lists were kept on purpose); now every window over the book (or over the pages of a PDF or a DjVu) goes, the settings the way the Back key closes them (what was changed is applied), the others as they are (their Back key would open the screen they came from).
- **The messages of the catalogs and of the position sync stay on the screen** (`pbMessageLater`, `cr3gui/src/cr3pocketbook.cpp`; `OpdsBrowser`, `cr3gui/src/opds/opdsbrowser.cpp`; `PbKosync::message`, `cr3gui/src/pb_kosync.cpp`). The owner: opening a catalog that wants a login, "a window appears for a moment and is gone". The message of the firmware was shown and the list drawn over it at once. A message is now shown a moment after the screen the command opens is drawn.
- **A catalog that wants a login opens its card; a new catalog starts as its card** (`OpdsBrowser::openCatalog`, `showCard`, `dropCatalogWithoutAddress`, `OPDS_CMD_CATALOG_ADD`). The owner: adding a catalog asked for the address and the name in two keyboards, and the login could be set only after the card was found through "Edit catalogs". "Add catalog..." opens the card of a new catalog (name, address, login, password); a catalog left without an address is dropped; the address names it while it keeps the name "New catalog". A refused login opens the card of the catalog with the message "set them in its card: Login..., Password...".
- **The bookmark of the title page of a FB2 has no text run together** (`LVDocView::getBookmarkPosText`, `crengine/src/lvdocview.cpp`). The owner, the bookmark list of the book made of the PDF of the client: the second line was "nonfictionJan KlabbersInternational Law". A place in the `description` of a FB2 (the page of its cover or title) took the text of the genre, the authors and the title without spaces; it has no text now (checked on the PC on that book: page 2 empty, the pages of the text as before).
- **"End" of the contents is «Конец» in Russian** (`cr3_ru.po`): it was «Окончание»; the tester asked for «Кінець», which the Ukrainian has.
- The three manuals: "Add catalog..." opens the card, a refused login opens it, «Конец».
- The same in `master` as `0.0.7.2-opds-alpha5`. The package was built and put on the reader of the owner.

### Position sync of KOReader (alpha14)

The sync of `master` (`0.0.7.2-opds-alpha4`: the protocol, the rules and the queue of KOReader, the settings, the actions; see there), with the place of a PDF and of a DjVu in both views.

- **A PDF or a DjVu is known by its file and its page in either view** (`pagePlace`, `pageOfPlace`, `currentBook`, `goToPlace`, `cr3gui/src/pb_kosync.cpp`; `pbPdfBookPlace`, `pbPdfBookGoPage`, `pbPdfBookIsMade`, `cr3gui/src/pb_pdfbook.cpp`; `PbPageWindow::path`, `cr3gui/src/pb_pageview.h`). KOReader reads such a file as pages and sends the page from 1; the server keeps no view. Over the pages the place is the page shown. A book made of the file sends the page of the file its screen begins on (the last page whose anchor `pgN` stands at or above the top of the screen, as the way from the book to the pages takes it) and goes to the anchor of the page it gets; the document is the partial MD5 of the file of the reader, not of the book made of it. So a file read as pages on one device and as a book on another meets at the same page; the book is as exact as a page of the file.
- **The pages shown and closed are a book opened and closed** (`PbKosync::pagesOpened`, `pagesClosing`; `PbPageWindow::open`, `closing`). The way between the views sends and asks nothing (`PbKosync::hold`, around the closing of the window and the loading of the book in `PB_PAGEVIEW_CMD_AS_BOOK`, and the opening of the window in `pbPdfBookToPages`): it is the same reading. The book window under the pages keeps the place of the book it had; when the pages were shown over it after it was opened, its place is not sent when it is closed (the pages sent the newer one when they went).
- The three manuals: the section *Position sync*, with the paragraph on PDF and DjVu. `cr3_ru.po`, `cr3_uk.po`: the strings of the sync.
- A page turned over the pages is a page turned for the sync (`PbPageWindow::turn`, `goToPage` call `PbKosync::pageShown`).
- The fixes of the review of `master` `0.0.7.2-opds-alpha4` are here too (the same `pb_kosync*`, `web.*`, `ota_update.cpp`), and the menu ids of the picture mode and of "Open with" are back under `CR_POCKETBOOK` in `settings.h` (the merge had put them under `POCKETBOOK_PRO`).
- Checked on the PC as `master` (96 checks); the package `cr3-v0.0.8-opds-alpha14-pro5.zip` was built (`build_package.sh v8`, 0 errors) and put on the reader of the owner with the test books (`Books/Test alpha14`).

### Remarks of a tester: the original view, contents, main menu, OPDS login (alpha13)

Ten remarks of a tester; the owner chose the dictionary over the pages by a tap on a word of the text layer (no recognition is needed: a word of the layer has its place on the page) and a login for OPDS. Five remarks are common to both lines (the same in `master` as `0.0.7.2-opds-alpha3`).

- **The main menu over the pages is the one of a book** (`PbPageWindow::onCommand`, `leavesOut`, `canBeBook`, `cr3gui/src/pb_pageview.cpp`; `V3DocViewWin::showMainMenu`, `cr3gui/src/mainwnd.cpp`). A tester: over the pages the key of the main menu opened the list of the view of a page (the same as its icon in the touch menu), while in a book it opens the main menu, and the long press of "Menu" was the only way between the book and the pages: the PB700 Era has no such key. The main menu is that of a book, its first item "View as a book" when the page has text; the items the window of the pages has nothing to act on with (the search, the citations, the recent books...) are left out of it there. The menu of the firmware goes to the book window, as in a book. The list of the view of a page is on its icon only. A new action, "PDF and DjVu: book or original" (`PB_PDF_PAGES` → `PB_CMD_PDF_PAGES`), goes from the book to the pages and back: on a tap zone, a key or in the main menu.
- **The bookmarks of the pages in the list of a book** (`PbPageMarksMenu`, `PbPageMarkItem`, `showMarks`, `markCommand`, `PB_PAGEVIEW_CMD_MARK_GO`, `_SAVE`, `_DELETE`). A tester: the list "looks strange and stands out of the interface"; it was a touch list of the OPDS kind. It is the list of a book (`bmkdlg.cpp`, `CRBookmarkMenu`): the skin "#bookmarks", a place for each bookmark with "Page 12 (7.45%)" and the chapter by the contents of the file, empty places after them, a tap that sets or goes as the mode tells (the bookmark icon: set; the key of the list: go), a long press with the menu "Set, Go to, Delete" of the firmware. Found by the build: the index of an item of that menu is a short, and the commands of the window (68014...) did not fit: the items are 1 to 3. The bookmarks are kept as before.
- **An orientation of the pages of their own** (`PROP_POCKETBOOK_PAGES_ORIENTATION`, `followOrientation`, `closing`, `PB_CMD_ROTATE_FOR_PAGES`, `rotateApply`, `cr3gui/src/cr3pocketbook.cpp`). A tester reads only these files in landscape, their text being too small upright. "PDF and DjVu" > "Orientation of the pages": as the books (the default), 0°, 90°, 180°, 270°. The screen is turned when the pages are shown (also when the setting is changed over them) and turned back to the angle it had when they are left; the orientation of the books is not written. A turn chosen by hand over the pages changes the value of the pages, when they have one.
- **"End" in the contents of the pages** (`PbPageWindow::showContents`), as in the contents of a book; the levels of those contents open and close as in a book (the plain list, below).
- **The dictionary over the pages** (`PbPageDoc::words`, `toBuffer`, `fromBuffer`, `PbPageWord`, `cr3gui/src/pb_pagedoc.cpp`, `pb_pagedoc.h`; `PbPageWindow::collectWords`, `dictWordAt`, `dictWordEdge`, `dictWordMove`, `dictWord`, `dictDrawPage`; `CRPbDictionaryDialog::_pages`, `onPageWord`, `showDictOverPages`, `pbShowDictOverPages`, `cr3gui/src/cr3pocketbook.cpp`). A tester waited for "the dictionaries with the text layer in the view of the original". The words of a page come from the text of MuPDF (PDF) and from the zones "word" of the text layer (DjVu, y going up there), in units of the page; they go to the screen by the frame of the part of the page that shows them (one frame, or the parts of the ribbon). The zone of the dictionary looks up the word under the finger (the nearest one), its icon and its key the first word of the screen; the word is shown inverted on the page, the arrows go to the word beside and to the line above or under, a page turn turns the pages under the window, the window keeps away from the word as over a book. The marks around a word are not looked up. A page without text (a scan): the window opens with the search of a typed word. The search and the citations over the pages tell as before that they are in the book. PC bench: `pagebench words <file> <page> <width> <height> <angle> <out>` draws the boxes of the words over the page; on a PDF upright and turned by 90°, a DjVu upright and a page of a DjVu turned by 3° (a crooked scan) every box lies on its word, and the middle of a box goes back to the page at the same place.
- **The page number in the corner** ("PDF and DjVu" > "Page number in the corner", reported as not seen): the code draws it over the page, under nothing (`drawNumber` after the status line, whose clip the engine gives back). Not reproduced by reading; asked to be looked at on the reader of the owner.
- **Contents of the headings for a book with none** (`CRPocketBookDocView::readContents`, `showContents`, `cr3gui/src/cr3pocketbook.cpp`). A tester sent an EPUB whose `toc.ncx` lists nothing (written so by Calibre): its contents were "Start, Section 1, Section 2..., End", made of the files of the book, numbered in turn. The engine makes contents of the headings of a book (`ldomDocument::buildAlternativeToc`: h1 to h6 and the headings a style marks); they are made when a book has fewer than two entries, once (the engine keeps them in the cache with their mark). The entries of the sections stay for a book without headings. PC bench (`cr3bench`, `BENCH_TOC=1`, a mode added outside the repository): the EPUB of the tester has 268 entries with the titles of its prefaces, parts, chapters and sections; books with contents of their own give the contents they had.
- **"End", the last entry of every contents** (`showContents`). A tester: "always the last entry End with the number of the page"; it was there in the contents made of the sections only. It is added where the list shows the pages: the plain list always, the touch list when "Page numbers in TOC" is on.
- **The levels of the contents open and close** (`PbTocTree`, new `cr3gui/src/pb_toctree.h`; `CRTocMenu`, `CRTocMenuItem`, `cr3gui/src/pb_toc.cpp`; `PbTocList`, `cr3gui/src/pb_toclist.cpp`; `OpdsItem::branch`, `drawBranchMark`, `OpdsMenu::onTouchEvent`, `cr3gui/src/opds/opdsmenu.cpp`). A tester: a contents of many levels ran over ten screens with every level shown; the contents window of the firmware, given up for its crashes on firmware 6.11, showed the first level and opened a branch by a tap on a triangle. Both lists show the first level and the branch of the chapter read; a hollow triangle before an entry with entries under it points right when closed and down when open; a tap on it (and on the indent before it) opens or closes the branch, a tap on the title goes to the chapter. The screen stays where it is. The setting "Contents: levels closed" (display settings, `PROP_POCKETBOOK_TOC_COLLAPSED`, on by default) shows every level when off.
- **The items of the main menu are set in the settings** (`commandOfAction`, `actionOfCommand`, `mainMenuItemsSet`, `PROP_MAIN_MENU_ITEM`, `cr3gui/src/settings.cpp`, `settings.h`; `V3DocViewWin::showMainMenu`, `cr3gui/src/mainwnd.cpp`). A tester: they could be changed only in keymaps.ini. "Control settings" > "Main menu": twelve rows, each an action of the list the tap zones are set from; "(No action)" leaves a row out. While no row is set the menu is the `[mainMenuItems]` of the keymaps, as before; the rows start from it. The list of actions got the items of that menu it did not have (recent books, citations list, manual, key mapping, saving the history and the cache): they can be put on a tap zone too.
- **A login for an OPDS catalog** (`OpdsCatalog::user`, `password`, `useCredentials`, `loginRefused`, `cr3gui/src/opds/opdsbrowser.cpp`; `web::setCredentials`, `applyCredentials`, `lastHttpCode`, `cr3gui/src/web.cpp`). A tester: Librusec gives its files to the users it knows, a library of Calibre may be closed by a password; the answer 401 was told as "Cannot load the catalog. Check Wi-Fi". The card of a catalog has "Login..." and "Password..." (kept in cr3.ini as `...catalog.N.user` and `.password`, as typed, like every setting there; the card shows stars) and "Forget login and password". libcurl answers Basic or Digest, as the server asks, and the login goes only to an address on the host of the catalog (a book or a cover on another server does not get it, nor does a redirect to another host). A refusal (401, 403) of a page or of a book has its own message. PC test (a server with Basic and one with Digest, `web.cpp` built with libcurl of the PC): the catalog and the book come with the right login, 401 without one and with a wrong password, and the same server under another host name got no login. The libcurl of the firmware (7.36) has the options.
- Compiled and linked for the reader (`build_package.sh v8 check`, 0 errors); no package was made.

### Fixed (alpha12): the PDF of the tester, a textbook, as a book

The tester sent the file behind his two remarks of alpha10 that were not reproduced, "no margin at the headings" and "text set to the left edge": a preview of a textbook (42 pages of front matter: contents, prefaces, a table of cases, abbreviations). Translated with `pdf2book` and drawn by the engine on the PC bench (`cr3bench`, 1072 x 1448) it showed both, from causes in the translator. The book had 73 screens, 62 sections and no running title left out; it has 36 screens, 17 sections, 32 running titles left out. The books of all the other test files (18 PDF and DjVu files, the files of the owner among them) are the same to the byte.

- **A heading the library guesses is not a tag of the file** (`Translator::walk`, `cr3gui/src/pb_pdftext.cpp`). With `FZ_STEXT_PARAGRAPH_BREAK` MuPDF marks a line that is underlined or set apart as `FZ_STRUCTURE_H`, with no tag name (`raw` is empty; a tag of the file has its name there). The translator took it for the structure of the file: the page numbers xiii, xv, xix at the foot of the pages and the names of courts in the table of cases came as chapters, each from a screen of its own, and a tagged item is out of reach of the rule of running titles (so the Roman page numbers of alpha10 stayed). A heading or a note without a tag name is read as untagged text now; `classify` tells a heading by its size and weight, as in a file without structure. That was also why all headings stood on one level: the guesses were headings of level 1. Checked with a tagged file made for it (a line of the size of the text that only its `H1` makes a heading): its tag is still followed.
- **A Roman number is a page number when it goes with the pages** (`romanValue`, `romanAtEdge`, `dropRunning`, `cr3gui/src/pb_pdftext.cpp`; `romanOf`, `dropRunning`, `cr3gui/src/pb_djvutext.cpp`). "xiv Preface to the Fourth Edition", "xxiii Table of Cases": a running title is found by repeating with only its digits changing; a Roman number changes its letters, and such a title may stand on a page or two only, so every one of them stayed in the text, often at the end of a paragraph. The next page has the next number: the number less the page is the same on all of them. Two lines at the top or the bottom of pages that are such a number alone are page numbers (the rule of alpha10 asked for any two), and three that begin or end with one. A count of such lines without the pages takes the headings "II", "III" of chapters and lines of the text: the first form of this change, "three lines that begin or end with a Roman number", left out of a test book the lines "...after World War II", "...King Henry IV", "...Louis XIV" at the top of its pages. Found in a review of the change before it went anywhere.
- **A contents page without dots** (`endsWithPageNumber`, `TextRow::numbered`, `markEntries`, `mayBeEntry`, `Item::entry`, `findRows`, `takeText`). "Introduction 3", "Preface to the Fourth Edition xiii": three lines or more starting with a capital were taken for verse, and the style of the reader (`v` in `fb2.css`, `text-align-last: right`) puts a one-line verse to the right edge, so the contents stood at the right. A block whose rows end with a page number for the most part is a list of entries, one paragraph each, ending at its number. On a contents page (five such entries, or five such lines that are most of its paragraphs) a line of its own that ends so is an entry too: the line of a chapter, a block of its own in bold, was a heading in the middle of the contents. An entry is joined to no paragraph and is neither a heading nor a footnote. Not on a page of a list with hanging lines (see below).
- **A list with hanging lines: an entry begins at the margin** (`findRows`, `mendParagraphs`). The table of cases sets the first line of an entry at the margin and the other lines in. The library cuts its blocks at the lines set in, taking them for first lines of paragraphs; the translator began an entry at the margin only after the end of a sentence, and an entry there ends with page numbers: a page of entries came in one paragraph, beginning in the middle of an entry. On such a page (`pageHanging`) a row at the margin begins an entry when the row before ends a sentence, ends with a number, or is short; and the rule "a full line that does not end a sentence goes on in the next paragraph" joins nothing there (what goes on an entry is set in, and `mendParagraphs` joins that as before). The table of cases has its 258 entries a paragraph each.
- **A list of two columns with one row of narrow space** (`findRows`). A block of rows of two pieces is a table without rules, unless it has a usual line of words (a narrow justified column). In the list of abbreviations one row ("UNCTAD United Nations Conference...") had the space too narrow and the 22 other rows of its block came glued in one paragraph. The block is text when its usual lines are a third of its rows of pieces or more. A few rows of the list with the narrow space still stand as paragraphs between the tables.
- **The PC tools were built by scripts that could leave the old tool** (`dev/pdfdjvu/build_pdf2book.sh`, `build_djvu2book.sh`, `build_pagebench.sh`). The compiler was piped into `head -40`; with more than 40 lines of warnings it was killed before it linked, the old tool stayed, and a comparison of books "after the change" was one of the old code with itself. The messages go to a file and the old tool is removed first.
- Compiled and linked for the reader (`build_package.sh v8 check`, 0 errors); no package was made.

### Fixed (alpha11): a file opened straight into the original view was white

- **The page part of the window is laid out when the window is made** (`PbPageWindow::PbPageWindow`, `setupHead`, `cr3gui/src/pb_pageview.cpp`). Seen by the owner on InkPad 4 with alpha10: a scan opened from the library showed a white screen; after a tap in the middle (the touch menu opened and closed) the pages were there and the white screen did not come back. Since alpha10 the page is drawn into the part of the window the status line leaves, and that part was computed in `setRect` and `reactivated` only. A window gets the rectangle of the screen in its constructor and `setRect` is not called when it is shown, so at the first draw the part was empty and nothing was drawn. A file with text went through the book and its menu and came to the pages by `reactivated`, which is why only files opened straight into this view showed it: every scan. The part is laid out in the constructor, before the state of the file is read. The PC bench draws through `PbPageDoc` and has no window: it could not show this. **Lesson: what a window needs before its first draw is set in its constructor; `setRect` comes only with a change of the screen.**
- Compiled and linked for the reader (`build_package.sh v8`, 0 errors) and put on the InkPad 4 of the owner.

### Remarks of a tester on PDF and DjVu: the original view used as a book is (alpha10)

A tester read a PDF in this line. What he reported, and the answers of the owner to what was a choice (2026-11-19): the menu of the original view as in a book; one settings group with one set of values, the associations of PDF and DjVu with those of the other kinds; a file with a text layer is a book and works as an FB2 does, with the dictionary and the citations; the continuous leafing now. A dictionary in the original view was taken up and put off the same day ("the tester asked for the text layer only; later, in the plans").

- **A page number in Roman numerals is a page number** (`romanNumber`, `dropRunning`, `cr3gui/src/pb_pdftext.cpp`, `pb_djvutext.cpp`). Reported: the pages xvi, xx, xxiii of a preface came as headings of chapters, each with an empty page. A line alone at the top or the bottom of a page was left out only when it was a number in digits. A valid Roman number up to 399 (the letters i, v, x, l, c) is one too, when two pages or more have such a line; one in a whole book may be the heading "II". PC: the test file `dev/pdfdjvu/make_roman_pdf.py` (a preface xv to xx, then two chapters), 12 lines left out instead of 6, three headings as before; the books of the twelve other test files are the same byte for byte.
- **His two smaller remarks on a book made of a PDF, no margin at the real headings and a text set to the left edge here and there, are not reproduced**: none of the test files shows them, and his file is not at hand. Asked for the file.
- **The tap zones do what they do in a book** (`PbPageWindow::onTouch`, `onCommand`, `cr3gui/src/pb_pageview.cpp`). Every zone but the page turns opened the list of the window. The command of the zone is posted as it is; the window does it, hands it to the book window or leaves it out.
- **The menu of a book over the pages** (`tmPages`, `tmIcon`, `tmPageCount`, `tmCurPage`, `tmBookmarked`, `tmSectionBounds`, `tmProgress`, `tmChapterName`, `CRPocketBookQuickMenuWindow`, `cr3gui/src/cr3pocketbook.cpp`; `PbPageWindow::isMarked`, `chapterName`, `sectionBounds`, `progressText`). The touch menu read the book view of the engine in eight places; it asks through these functions now, and over a PDF or DjVu the window of the pages answers: the page and the number of pages, the bookmark, the chapters and their names by the contents of the file. So the top row of icons and the page bar at the bottom work as over a book: home, contents, bookmarks (a long tap sets and takes off the bookmark), OPDS, statistics, rotation, settings; a drag of the bar and its number box go to a page.
  - The search gives its place to a new icon, the view of a page (`icon_pageview.png`, `icon_pageview_tap.png` in the six touch skins, drawn in the look of each by a script outside the repository and looked at on a sheet beside their neighbours). It opens the list of what belongs to the view alone: scale, leafing, *Set the frame*, *View as a book*, *Go to page*, *Book info*, *Close the book*. The key of the main menu opens the same list. The contents, the bookmarks and the settings were rows of that list and are icons now.
  - The dictionary, the search and the citations work on text. In the original view their icons and actions tell so in a short message ("Not in the view of the original. A file with text has it when viewed as a book."); a file with text is read as a book, which has all three.
  - The statistics and the catalog were among the commands the window left out; they go to the book window now.
- **The status line** (`PbPageWindow::setupHead`, `layout`, `drawHead`, `_head`, `_pageRc`). The tester: "why not show the status panel, with the title, the clock, the pages, the battery". A view of the engine made for it, with no book, draws the line by the code that draws it over a book: the settings of the status line are handed to it (position, font, clock, title, battery, page number, page count, pages to the end of the chapter, chapter marks), the title is the one the file names or the name of the file, the marks of the chapters come from the contents of the file (the engine takes section bounds from outside, as KOReader gives them). The page is drawn in the rest of the window. The line is drawn when the page is shown, not into the frame prepared ahead, so its clock is the one of the moment. The place in percent is left out.
- **Contents and file information** (`PbPageDoc::info`, `PbPdfDoc::info`, `cr3gui/src/pb_pagedoc.cpp`; `PbPageWindow::toc`, `showContents`, `showInfo`). The contents were a row of the list, shown only for a file that has them; the icon of the menu opens them, and a file without contents says so as a book does. *Book info*: the title and the author the file names (PDF: `fz_lookup_metadata`), the name, the path and the size of the file, the format, the page and the number of pages, the size of the page in millimetres. The contents of a file are read once.
- **One settings group *PDF and DjVu*** (`PROP_POCKETBOOK_PAGES_SCALE`, `_LEAFING`, `_PAGE_NUMBER`, `_TEXT`, `cr3gui/src/cr3pocketbook.h`; `cr3gui/src/settings.cpp`, `pb_pageview.cpp`, `pb_pdfbook.cpp`). The tester: "the settings of PDF and DjVu can be brought into one menu; they are the same, as the way these files are read is". Two groups with the same items had been the owner's word; he took it back. The four items have one value for both kinds (`cr3.pocketbook.pages.*`); a reader that ran a build with a set for each kind keeps what it had chosen for PDF, the values of DjVu are read no more.
  - *Open with CoolReader* of PDF and of DjVu are lines of the group *Open with CoolReader*, with the other kinds of files (they stood in the two groups only). The settings of the associations are those they were.
- **Leafing *As a ribbon*** (`PB_PAGE_LEAF_RIBBON`, `PbPageStrip`, `PbPageDoc::stripOf`, `renderStrip`, `turnedSpan`, `cr3gui/src/pb_pagedoc.cpp`, `pb_pagedoc.h`; `PbPageWindow::drawRibbon`, `ribbonMove`, `stripOfPage`, `ribbonGap`, `cr3gui/src/pb_pageview.cpp`). The tester: "a continuous mode of leafing can be added; a small gap between the pages is enough". The pages stand one under another as wide as the page part of the window, a gap of a sixtieth of its height with a thin gray line between two pages. The screen of a reader does not scroll: a page turn moves the ribbon by a screen less a twentieth, so a line cut by the edge is whole on the next screen, and the end of a page and the beginning of the next one are read from one screen. KOReader has the same view (its scroll mode with a page gap and an overlap), which is what the tester compares with.
  - What is as wide as the window is told by the scale: the page (*Whole page*, *Page width*), its content (*Whole content*, *Content width*, *Automatic*: every page levelled by itself), or what the own frame takes in at its zoom and turn.
  - The library draws a part of a page into a part of the buffer: a screen is one to three such parts. The place is the page at the top of the screen and the row of its strip there; the bookmark, the statistics, the page number and the status line take that page. The next screen is prepared ahead as the next frame is.
  - The part of `framesOf` that finds what the scale takes of the turned page is `turnedSpan` now, shared with `stripOf`. PC (`pagebench`, the frames of every scale and leafing for six pages of six files, with the hashes of the pages drawn): the same as before the change.
  - PC, `pagebench ribbon <file> <first page> <screens> <scale>`, window 1404 x 1872: the strip of a page drawn in parts of uneven sizes against the strip drawn whole. A text PDF: no pixel differs. Scans (a photographed page in a PDF and in a DjVu, a black and white DjVu, the owner's DjVu of 600 dpi): at most 0.2 % of the pixels differ, by 1 or 2 levels of 255 (the scaler rounds a row by where its part begins); the screen has 16 levels. A screen of the ribbon takes 2 to 4.5 ms for a text PDF, 29 to 36 ms for the owner's DjVu of 600 dpi (a page of it 41 ms with *Next page at once*), 132 ms for a photographed page of 12 megapixels in a PDF (174 ms a page): a screen costs no more than a page does. Not measured on a reader.
- **The icon *Reading statistics* of the touch menu on a gray disc** (`cr3gui/data/devices/pb360/skins/pb700fw5/icon_stats.png`, the same in `pb740fw5` and `pbXfw5`). Reported by a tester: "in its usual state the icon stands out of the row: the ground of the bars is white and not gray as everywhere". The three bars were filled with white; the other icons of these skins have the gray of the disc inside their outlines. What is lighter than the disc inside it has the gray of the disc now (1512 pixels of each file). The three other skins draw the icon on white and are as they were. Looked at on a sheet with the neighbouring icons of every skin; not seen on a reader.
- The three manuals: the section *PDF and DjVu* (the zones, the menu and its icons, the status line, the ribbon, the one settings group) and the section *Open with CoolReader*. `cr3_ru.po`, `cr3_uk.po`: the new strings.
- Not done, by the owner's word: the dictionary in the original view (a list of words with the search by the keyboard, no word chosen on the picture of a page). In the plans, `dev/pdfdjvu/STATUS.md`.
- Compiled and linked for the reader (`build_package.sh v8 check`, 0 errors). Nothing of it has run on a reader: the touch menu over the pages, the new icon, the status line, the list of the view, the ribbon on a real screen, the taking over of the settings. The window, the menu and the status line are code the PC does not run.

### Remarks of a tester: the dictionary window and the order of the settings (alpha9)

Common to both lines of versions (the owner): the same changes are in `master` as `0.0.7.2-opds-alpha1`, made by one script in both trees, so that a merge of `master` finds them here already.

- **A page turned back with the dictionary open: the window goes to the top** (`CRPbDictionaryDialog::turnBookPage`, `selectWordOnCurrentPage`, `cr3gui/src/cr3pocketbook.cpp`). Reported by a tester: a page turned back by a swipe is looked at from its end, "to see once more what text it ended with", and the window stood at the bottom and had to be driven away by hand. After a page turn the first word of the new page was selected, whatever the direction, and the window set to *Away from the word* went to the half without it, the bottom. A page turned back (a swipe or a key) gets a word of its end selected now, the one nearest to the bottom right corner, so the window goes to the top; a page that ends in its upper half keeps the window at the bottom, its end being in view anyway. Turned forward, a page is shown as before. A window set to *At the top* or *At the bottom* stays there, and the first word is selected as before.
- **The word list is drawn at the new place of the window** (`CRPbDictionaryView::setRect`, `cr3gui/src/cr3pocketbook.cpp`). Seen by the owner on InkPad 4 with the first build of the change above (`0.0.8-opds-alpha9`): with the list of words open, a page turned back left no window on the screen, and the page turned forward after it only the frame of the window; the window of an article moved as meant. The list draws only the rows that have changed unless it is told to draw its page, and a window that got another place did not tell it. The fault is older than the change: with the window kept away from the word, a page turn moved a window that stood at the top to the bottom, the list open or not; it was rare then and is the usual case now. A window that gets another rectangle makes its list draw the whole page.
- **Font size of the word list** (`PROP_POCKETBOOK_DICT_LIST_FONT`, `cr3gui/src/cr3pocketbook.h`; `CRPbDictionaryMenu::rowFont`, `baseItemHeight`, `reconfigure`, `CRPbDictionaryMenuItem::Draw`, `pbDictListFontScale`, `cr3gui/src/cr3pocketbook.cpp`; `mm_dictListFont`, `cr3gui/src/settings.cpp`, `settings.h`). Asked by the same tester: a setting of the font size and/or of the number of rows of the word list. One setting does both: *Dictionary settings → Font size of the word list*, 70 to 150 % of the size the skin gives the list (`cr3.pocketbook.dict.list.font`, 100 by default). The rows of the list are as high as the font asks and as many as fit into the window, so a smaller font shows more words. At 100 % the fonts of the skin are used as they were. The font of an article is not changed by it.
- **The settings menu in an order** (`CRSettingsMenu::CRSettingsMenu`, `cr3gui/src/settings.cpp`). The tester: the items of the first level are scattered without a rule. They were in the order they had been written in: the styles of the text stood after the control, the groups of PDF and DjVu and *Open with CoolReader* between the dictionary and the control, and *Clear cache* between the styles and the catalogs. The order now: *Font settings*, *Formatting settings*, *Style settings*, *Page settings*, *Display settings*, *PDF view settings*, *DjVu view settings*, *Control settings*, *Dictionary settings*, *OPDS catalogs*, *Reading statistics*, *Open with CoolReader*, *Program update*, *Clear cache*, *Debugging*. That is the text of a book, the screen, the control and the dictionary, the screens of the catalogs and of the statistics, then the program itself. No item is renamed, added or removed, and the items inside the groups stand as they stood.
- The three manuals: the paragraph on the pages of the book turned with the dictionary open, the new setting in the section of the dictionary settings and in the list of the settings of `cr3.ini`, the sections of the settings chapter in the order of the menu. The picture of the settings menu in the manuals shows the former order. `cr3_ru.po`, `cr3_uk.po`: the name of the setting.
- Compiled and linked for the reader (`build_package.sh v8 check`, 0 errors). The package `0.0.8-opds-alpha9` of the line of PDF and DjVu was put on the InkPad 4 of the owner: the window of an article goes to the top after a page turned back and to the bottom after a page turned forward; the fault of the word list was found there and the build with its fix put on the reader after it.

### Changed (alpha8): the automatic scale is the default

- **A PDF or DjVu opened for the first time is shown with every page levelled** (`setIntDef` of `cr3.pocketbook.pdf.scale` and `cr3.pocketbook.djvu.scale`, `cr3gui/src/cr3pocketbook.cpp`; `PbPageWindow::readDefaults`, `loadState`, `cr3gui/src/pb_pageview.cpp`). The owner: the option has to be on from the first start of the program. The default of both settings is *Automatic, every page levelled* (5) instead of *Whole content* (2), and a value that is not one of the scales falls back to it. A reader whose `cr3.ini` holds a scale already keeps it: the program writes the defaults into the settings at its first start, so the former default is there on every reader that ran a build of this line, and it cannot be told from a scale chosen by hand. A file opened before keeps the scale of its state file. The three manuals say which scale is the default. A page of a PDF that has text is not looked at by the levelling (alpha7), so a text PDF read as pages is shown as before.

### Added (alpha7): arrows that shift the frame; the scale that levels every page by itself

- **Four arrows in *Set the frame*** (`ADJ_LEFT`..`ADJ_DONE`, `shiftFrame`, `drawArrow`, `PbPageWindow::adjustButtons`, `drawAdjustPanel`, `adjustTouch`, `cr3gui/src/pb_pageview.cpp`). Reported from InkPad 4: the screen has zoom and turn and no way to move the frame up, down, left or right. There was one, a drag over the page, and nothing on the screen told of it. The panel has three rows of four buttons now; the first row is the arrows. A tap shifts the frame over the page by a twentieth of the width of the screen to the side the arrow shows (the arrow to the right shows what lies further right), with the turn of the page taken into account as the drag does; the drag stays. The arrows are drawn as triangles, so they do not depend on the signs of a font. The three manuals tell of them. Compiled for the reader; not seen on one.
- **The scale *Automatic, every page levelled*** (`PB_PAGE_SCALE_AUTO`, `PbPageDoc::framesOf`, `cr3gui/src/pb_pagedoc.cpp`; `scaleName`, `PbPageWindow::showScaleList`, `readDefaults`, `cr3gui/src/pb_pageview.cpp`; `page_scale_options`, `cr3gui/src/settings.cpp`; `cr3_ru.po`, `cr3_uk.po`, the three manuals). The owner looked at the frames and the numbers of the bench below and said to put it into the reader, as an item of the list of scales, with *Set the frame* switching to the own frame as before. The item stands after *Content width* in the list of the menu of a file and in the settings folders of PDF and DjVu. Every page gets its own angle (within 15 degrees) and the frame of its content as it lies turned; with the leafing *By frames* the content is as wide as the screen and the frames go down it. A page with no tilt found is shown as *Whole content* shows it. *Set the frame* starts from the frame on the screen, the automatic angle with it, and *Done* sets *Own frame*. The value 5 of `cr3.pocketbook.pdf.scale` and `cr3.pocketbook.djvu.scale`; 4 stays the own frame of a file, so the kept states of files hold. The log line of a frame has the time of the levelling and the turn (`levelling 4.1 (turn -0.45)`). Compiled for the reader; not seen on one.
- **Levelling every page by itself: how it is done and what was measured on the PC** (`PbPageDoc::skewOfPicture`, `skewOf`, `levelView`, `pbSkewScore`, `pbSkewLines`, `pbContentOfPictureTurned`, `cr3gui/src/pb_pagedoc.cpp`, `pb_pagedoc.h`; `pagebench level`, `dev/pdfdjvu/pagebench.cpp`; `PB_SAMPLE_ANGLES`, `PB_SAMPLE_SHIFTS`, `dev/pdfdjvu/make_samples.py`). The owner asked whether the way of KOReader can find the place of every page of a crooked scan, and what it costs.
  - **KOReader** (the sources of `koreader/libk2pdfopt` read: `lib/koptimize.c`, `lib/koptcrop.c`, `willuslib/bmp.c`). The tilt is found by `bmp_autostraighten`: for every angle of the range in steps of 0.05 degrees (201 angles for five degrees to both sides) the dark pixels of the whole drawn page are summed along lines of that tilt, up to 400 points a line, and the angle at which the sums differ most is taken; then the whole picture is turned. The margins are found by the dark pixels of the rows and the columns. The code is under AGPL-3, as this line already is with MuPDF, and this part needs neither Tesseract nor Leptonica; but it is called through the settings and the page structures of the library, so `k2pdfoptlib` and `willuslib` would come nearly whole, and as it is it would take seconds a page on a reader. Not linked in.
  - **The same way in this code.** One small picture of the page, 512 pixels wide, serves the tilt and the content. The tilt: the content of the page alone, a first pass of half a degree a step on every second pixel, a second pass of a tenth of a degree around the best, the top of a parabola between the steps; the score is the mean square of the difference between the sums of neighbouring lines. Taken only when the best angle stands eight times above the usual one, does not lie at the limit of the range, and the page has six lines or more; a tilt under 0.15 degrees is none. A page of a PDF that has text is not looked at: it is drawn level by the program that made the file. The content of the levelled page is found on the same picture, its pixels counted into the columns and the rows of the turned one, so the picture is not drawn a second time and the corners of the turned page bring in nothing. The frame is drawn at any angle already, so the turn itself costs what a frame set by hand at an angle costs.
  - **Numbers of the PC bench**, the tilt looked for within 15 degrees. Photographed pages of 12 megapixels made by `make_samples.py` with known angles, each as a PDF of JPEG frames, a DjVu of photo pages and a black and white DjVu: 4 pages turned by 0.6 to 2.2 degrees, 6 by 3 to 14 degrees, 6 turned by 1 to 13 degrees and standing off the middle of the frame to every side. All 48 found; the error is 0.03 degrees or less on 45 of them and 0.08 at the most (a black and white page turned by 7 degrees). The levelled frames were looked at: the text lies level and fills the frame. Time: 5.3 to 6.0 ms a page, 9.5 ms the slowest, of which the arithmetic of the tilt is 1.0 to 1.2 ms; the page itself takes 30 to 200 ms to read and draw there. The files of the owner: his DjVu of 789 pages scanned at 600 dpi has tilts of 0.2 to 0.66 degrees that change from page to page (found on 19 pages of 40, the others level, empty or pictures; 3.5 to 4.0 ms a page); his scanned PDF 0.45 degrees on both pages. No turn on the 18 upright pages of the diagnostic files with tables, pictures and columns, none on 30 slides but one of 0.15 degrees, none on the text PDF. On a reader, which is 30 to 60 times slower, that is 0.15 to 0.35 s a page, once a page, in the pause the next page is prepared in.
  - **What a page costs with the levelling and without it** (`pagebench turns without|with`, a frame of 1404 x 1872, nothing prepared ahead, the mean of three runs, ms a page on the PC): photographed pages of 12 megapixels as a PDF 66.3 and 68.6 (3 % more), as DjVu photo pages 169.5 and 175.0 (3 %), black and white 32.9 and 39.4 (20 %); the DjVu of the owner scanned at 600 dpi 24.6 and 29.0 on forty pages with tilts (18 %), 30.9 and 35.0 on forty others (13 %); his scanned PDF 12.6 and 17.6 (40 %); his slides 26.4 and 28.5 (8 %); his text PDF 4.1 and 4.4 (its pages are not looked at). So 2 to 7 ms a page more, most of it the small picture drawn for the levelling; a frame drawn turned takes about 1 ms more than an upright one. "With" has the content box of the upright page in it as well, which a turned page does not need: the numbers are an upper bound. On a reader, 30 to 60 times slower, that is 0.1 to 0.4 s more for a page that takes 0.4 to 10 s to prepare; it is prepared in the pause, and a page prepared ahead is shown in 5 ms either way. **Two cuts of this bench were wrong before it was right:** `levelView` alone decoded a photographed page small for its picture and the frame decoded it again, at another cost than the usual way (the frames are laid out first now, which tells the document the size to decode at); and two documents of one run shared the pages DjVuLibre keeps decoded for the whole program, so the second way measured got them for nothing (one way a run now). Both showed the levelling as the faster way.
  - **Wrong on the way, found by looking at the frames:** the content of a turned page was first looked for on a second picture of the page drawn turned, whose white corners hid the dark table from the search for the paper, and the frame took in the whole table; a title page and a slide with a picture got tilts that were not there until the lines were counted; the lines were first counted by empty rows between them, and a small picture has none.
  - The part of `contentBox` that looks at the small picture is a function of its own now (`pbContentOfPicture`); the content boxes, the frames and their hashes of ten pages of seven files are those of the committed code.

### Merged from master (alpha6)

`master` of `0.0.7.1-opds-alpha12` is merged into the branch; the entries are in the section of `0.0.7.1-opds` below. For this line it brings: the firmware is told which book the program shows after a book of a catalog or of the list of the recent books is opened (a tap on the book of the start showed the other one); a tap on *Installed version* shows the notes of that version; the update no longer looks for settings in a package; the package spells the folder of the file associations `system/Config`. The package of this line has the file associations of 16 kinds of files, PDF and DjVu among them, as in alpha5.

### Added (alpha5): the file associations of the package have PDF and DjVu

- **The package of this line names CoolReader for PDF and DjVu** (`data/firmware-specific/pro5/system/config/extensions.cfg`). The file associations and the switch of the Applications screen are part of the package and replace those of the reader at every install, the update over the network among them: the change of `0.0.7.1-opds-alpha11`, described in its section below. Here the file has three lines more, `pdf`, `djvu` and `djv`, with CoolReader first and the programs of firmware 6 after it (`eink-reader_with_pdfium.app`, `eink-reader_with_rmsdk.app`, `eink-reader.app`), as on the InkPad 4 of the owner. Checked on the PC as there: 16 lines in the package, and they are on the reader after an update installed over a copy of the device folders.

### Changed (alpha4): after the first run of alpha3 on the reader

The owner read books made of PDF and DjVu files on InkPad 4 and gave three remarks.

- **"View as the original" is the first item of the main menu of a book made of a PDF or a DjVu** (`V3DocViewWin::showMainMenu`, `cr3gui/src/mainwnd.cpp`). It was *Pages of the PDF as they are* in the settings menu, on its second page: "a setting that got lost", beside a setting of the PDF folder that looked like the same thing. Now the two are told apart by where they stand and what they are called: the way between the two views of the open file is in the menus of the file (*View as the original* in the main menu of the book, *View as a book* in the menu of the picture mode, before *Read as a book*), and the settings folders hold only how a file not opened before is shown: *A new file with text* (as a book / as the original; before *A file with text*, pages as they are / as a book), beside *Scale of a new file* and *Leafing of a new file*.
- **A cloud of stray marks instead of a picture** (`Translator::dropNoise`, `cr3gui/src/pb_djvutext.cpp`). A slide of his file shows samples of text in other scripts; the recognition read them as some sixty lines of a quote or a comma each, a quarter as tall as the text, and the book had them as a column of paragraphs of one mark. Five such lines on a page and more (under 0.4 of the height of the text, up to six bytes or fewer than three letters; on such a page any line of marks alone) leave the text layer, and the place is then cut out as a picture, as any place with no text. 75 lines on that file.
- **The zoom buttons of *Set the frame* step by a twentieth**, not by a tenth: a tenth was too coarse to fit a column to the screen.
- **The first book made on the reader** (the log): the diagnostic DjVu of 9 pages took 1.6 s against 85 ms on the PC, 19 times; the text layer 0.12 s, the 5 pages decoded for pictures 1.45 s (0.29 s a page).

### Added (alpha3): a DjVu with a text layer is read as a book

- **The recognised text of a DjVu is written as an FB2 book, which the program opens as any book** (`pbDjvuToBook`, `pbDjvuKind`, `cr3gui/src/pb_djvutext.cpp`, `pb_djvutext.h`; kept, made and switched by the same glue as the book of a PDF, `cr3gui/src/pb_pdfbook.cpp`). The text layer is what a recognition program read from the scans: lines with their places on the page, in some files gathered into paragraphs. Reading it does not decode the pages.
  - **Paragraphs**: the ones of the file when they look like paragraphs (between 1.4 and 14 lines each on the average); else put together from the lines. A line ends its paragraph when the first word of the next one would have fitted after it (true for a ragged right edge as for an even one; the right edge is that of the few lines around, since a page has blocks set in and columns), when the next line begins further right (the first line of a paragraph; not the second line of a paragraph whose first line hangs out), after a gap, at a change of size, before a bullet or a number of a list. Pieces of one row that the file gives as lines of their own (the words of a justified line) make one line. A word cut at the end of a line is put together.
  - **Also**: headings (lines a third taller than the text; a short line set in the middle); verse and listings (`<poem>`: three lines and more where the first word of a line would mostly have fitted on the line before); lines of a contents page (a title, a row of dots, a number: a paragraph each, the dots as one mark); rows whose pieces stand at the same places as those of the row beside (`<table>`); the contents of the file as the sections of the book, the heading with the words of an entry becoming the title of its section; without contents the headings found begin the sections. Running titles and page numbers are left out (the top or the bottom line of three pages and more with only its numbers changing, of the size of the text; or of half of the pages whatever its size). A paragraph cut by the end of a page is joined. The first page is the cover; its text is left out when it has under 400 characters. `pgN` ids as in the book of a PDF.
  - **Pictures**. A page is decoded only when its text block has a place of three line steps and more with no line of the text layer in it, or no text at all. Such a place is looked at on a small picture of the page, and what is drawn there is cut out as a JPEG. The owner looked at the first cut ("many footers and headers ... a lot of rubbish; take them by size and shape, at certain distances from the top and the bottom"): **a picture is taken only inside the text block of the page** (between the usual top and bottom of the text of the file, so not from the margins of the running titles), **at least 12 mm wide and 5 mm high** and taller than 1.2 lines, not a strip (one side over twelve times the other), with at least 1/150 of it drawn; lines from the top of the place to its bottom and across it (frames, rules) are not counted; the place is taken a third of a line inside the lines around it (the boxes of a text layer are not exact and brought pieces of letters); and **a picture that stands at the same place of three pages and more and looks the same there is left out** (compared 8 by 8). On the owner's file of 84 slides: 82 cuts, mostly frames and the ornament at the bottom of every slide, became 20, all of them drawings and screenshots.
  - **A formula set on a line of its own** comes out of the recognition as a row of signs. A short paragraph with a mathematical sign and at most one word of four letters, with the short pieces right above and under it (the parts of a fraction), is cut out of the page as a picture; its text is dropped once the picture is made.
  - **A formula inside a line** that has a root, a sum, a product or an integral sign: from the first word with such a sign to the last one, with the words of a formula around them, the part of the page those words stand on is cut out and stands in the line as a picture (the text keeps a mark in its place; the words are written instead when the picture cannot be made).
  - **A picture beside the text**, which the lines flow around. The text block is cut into bands a line step high; a run of bands with text in three of them and more and 25 mm free at one side over 20 mm of height is looked at from the text to the edge of the page. A picture there is 15 mm each way at least, drawn over a fiftieth of it, and stands clear of the text: what reaches the edge on the side of the text goes on under the text (a table, a frame) and is not cut in two.
  - **A drawing with words in it** (a scheme with labels, a table of marks). Its words are lines of the text layer, so it came out as strips cut between them. A piece that reaches the edge of its place is grown over the lines there, row by row while something is drawn, to the first white band; pieces that meet are one picture; the lines of text inside it leave the text. The lines that run down the whole of the rows at hand (the frame of a slide) are not counted, a line across is passed over, and the growth does not leave the text block by more than a tenth of it. A picture that finds no white band within twelve lines is left as it was.
  - **Tables by the words of a line**: words set apart by 1.3 heights of the line are pieces of a row as the pieces given as lines of their own are. In a file without paragraphs a table is three rows and more, or rows of three cells and more.
  - An ornament is now kept where it stands first and left out after that: a drawing a file really repeats is not lost.
- **Which files**: `pbDjvuKind` looks at ten pages spread over the file; a file with a hundred characters of text on half of them or more is read as a book. A DjVu without a text layer stays in the picture mode. The setting *DjVu view settings → A file with text* (as a book / pages as they are), the item *Read as a book* of the picture mode and *Settings → Pages of the DjVu as they are* work as for a PDF.
- PC tool `dev/pdfdjvu/djvu2book.cpp` (`build_djvu2book.sh`): writes the book and prints what it made and the times by parts; `--kind`; `PB_DJVUTEXT_DUMP=1` prints the items. Checked on the diagnostic file (paragraphs of the file) and two files of the owner (lines only: a report of 11 pages with footnotes, quotations and a contents page; 84 slides): the books are well-formed.
- **Optimisation cycle** (PC, the 84 slides with 37 pages decoded and 20 pictures): 855 ms → 525 ms; the report of 11 pages 55 → 41 ms. The books are the same byte for byte.
  - The page that will be wanted next is being decoded in a thread of the library while the one before it is looked at: waiting for decoded pages 372 → 130 ms.
  - The small picture of a page is drawn only for the rows its places stand in (the level of the paper is taken from the whole page at its coarsest): looking at the pages 263 → 180 ms.
  - Reading the text layer of all 84 pages is 26 ms, the writing 2 ms. What is left is the decoding of the pages that have such a place and the drawing and packing of the pictures (10 ms each).
  - With the pictures beside the text and the drawings with words the same file takes 1065 ms: 83 of its 84 pages are decoded now (every slide has short lines with room beside them) and it has 28 pictures, whole ones. The report of 11 pages takes 46 ms.
  - Under WSL the first DjVu context of a run took 60 ms: the library looks for the program along `PATH`, and the folders of Windows are in it. Measure with a short `PATH`.
- **Dropped by the owner**: a dictionary, a search and citations on the text layer in the picture mode. A file with a text layer is read as a book, where all three work as in any book.

### Changed (alpha3): the book of a PDF, after the owner's remarks on its known limits

- **A formula inside a line of text** that has a root, a sum, a product or an integral sign, or a sign of a font of large signs, is cut out of the page and stands in the line as a picture (`findFormulas`, `takeInline`): from the first sign of a formula to the last one, with the pieces of a formula around them (short, without three letters in a row, with a digit, a bracket or a sign). It is drawn so that the letters of the page come out about as tall as the letters of a book on the screen. A formula of plain signs (`a = b + c`, powers and indexes) stays text with superscripts and subscripts.
- **Pictures by size on paper, shape and place**: at least 12 mm wide and 7 mm high, not a strip, and not something that lies whole in the top or the bottom eleventh of the page (the mark of a publisher, the ornament of a running title). The same for drawings.
- **A contents page is not a table**: a grid found by the table hunt in which a third of the rows have a row of dots is read as text; a line that ends with a row of dots and a number is a paragraph of its own; five dots and more become one mark.
- **A fraction inside a line of text** (`findStacked`). The library gives its numerator and denominator as lines of their own above and under the line, or takes the numerator into the line as raised characters, and gives the rest of the line as a block of its own: the text came out as three paragraphs with a stray "2" between them. Before a page is read its short lines are looked at: one that stands inside the width of a line of words, a little off its row, where that line has no characters of its own row, is a part of a fraction. The parts and what the line has there off its row are cut out as one picture in the line; the rest of the line is joined to the paragraph. The line a fraction stands in has to be a line of words, so a formula set on lines of its own stays one picture.
- **A table without rules that the library gives as one paragraph** (`findRows`): the rows of a block whose pieces stand apart at the same places as those of the row beside begin paragraphs of their own, which the pass for tables without rules then makes a table of. Not in a block that has a usual line of several words: there the pieces are the words of a line spread wide (a narrow justified column).
- **Glossaries and other lists whose first lines hang out to the left.** The owner's book has three of them on its last 13 pages, and they came out with entries of one line merged into the next entry, lines of an entry torn off after a full stop, and three entries of one line as a "poem". A page is such a list when its lines set in from the margin stand under full lines (the first word of the line would not have fitted above), three of them and far more than under short lines; after such a page one is enough. On it a line at the margin after the end of a sentence begins an entry, a paragraph all set in goes on the entry above it whatever that ends with, and lines of an entry each are not verse. Elsewhere a row ends a paragraph when it ends a sentence and the first word of the next row would have fitted after it. Paragraphs of the book 536 → 557; the pages told as lists are 149 to 161 and no other.
- `PB_PDFTEXT_VERSION` 2: the kept books are made anew. The owner's book of 161 pages takes 86 to 89 ms on the PC (84 before these changes: the lines of every page are looked at once more).
- PC tool: `PB_PDFTEXT_LINES=<page>` prints the lines of the blocks of a page as the library gives them and what the page is told to be; `PB_PDFTEXT_NOROWS=1` makes the book without the rows rule, to compare.

### Added (alpha3): a PDF with text is read as a book

- **The text of a PDF is taken out and written as an FB2 book, which the program opens as any book** (`pbPdfToBook`, `pbPdfKind`, `cr3gui/src/pb_pdftext.cpp`, `pb_pdftext.h`; the glue `cr3gui/src/pb_pdfbook.cpp`, `pb_pdfbook.h`; the opening in `cr3gui/src/cr3pocketbook.cpp`). The owner: the text of such a file has to read "as in an ordinary reader", the layout of the original does not matter on a screen of 5 to 8 inches, and tables, pictures and the other visible things have to come over. The book is shown with the fonts, styles and settings of the reader, with hyphenation, the dictionary, citations, bookmarks and the search, because it is a book.
  - **Two passes.** The first reads every page with the text extraction of MuPDF (paragraph breaks, table hunt, the structure tags of a tagged file, the lines and shapes of the page) into items: paragraphs with runs of style, tables, pictures. The second knows the whole file and writes the book.
  - **Taken over**: paragraphs; headings and the contents (the outline of the file when it has one; else headings by the structure tags, by a font larger than the text, by bold, or a short line of the size of the text set off by empty lines with a text after it, which is how the owner's book sets its chapter titles: 21 of them found); bold, italic, monospace, superscript, subscript; tables with rules (the grid of the library, with the spans of cells) and without rules (rows of paragraphs of one line whose pieces stand apart, three rows or more with clear room between the columns); pictures (reduced to the screen, gray, JPEG; a JPEG of the file that is gray or RGB and not much larger than shown goes in as it is); verse and lists set a line to an entry (`<poem>`); code line by line; footnotes (the small paragraphs at the bottom of a page, the first starting with a number or a star) as text after the paragraph their page ends in.
  - **As a picture of that part of the page**: a formula set on lines of its own (a short piece made of mathematical signs, with the short pieces around it: the left side, the numerator, the denominator, the number), and what is drawn with lines and shapes (a chart, a scheme) together with the labels in and right around it. A paragraph in a frame stays text.
  - **Left out**: running titles and page numbers (what stands at the top or the bottom of three pages or more in a font no larger than the text, with only its numbers changing; "Title 12" and "Title" with the number apart are one title), a picture under the text of its page, a picture that is the same on three pages or more.
  - **Put together**: a paragraph cut by the end of a page; the lines of a paragraph the library ends at a short line (a text with a ragged right edge, a glossary with the first line standing out: 588 such breaks in the owner's book), when the next line starts with a small letter or its first word would not have fitted at the end of the line before.
  - **Order**: an item that lies wholly below a later one of the same column goes after it (a file may draw a footnote first).
  - The first element of every page carries the id `pgN`: the way between the book and the page as it is.
- **Which files**: `pbPdfKind` looks at ten pages spread over the file. A page with 150 characters and no picture over most of it is a text page; a file with half of them or more is a text. A file of scans, with a recognised text under the pictures or without, stays in the picture mode.
- **The book is kept** in `system/state/cr3/pages/<name of the file>-<hash>.fb2`, the hash covering the path, the size and the date of the file and the version of the translator (`PB_PDFTEXT_VERSION`); `.src` beside it names the file and its number of pages. Twelve books are kept, the oldest go. A progress bar is shown once the making has taken a second.
- **Between the two views of a file**: *Settings → Pages of the PDF as they are* (shown when the book is one made of a PDF) opens the picture mode at the page the place of the book comes from; the menu of the picture mode has *Read as a book*, which opens the book at that page. The choice is remembered for the file (`mode` in its state file, `PbPageWindow::modeOf`, `setMode`) and goes before the setting *PDF view settings → A file with text* (as a book / pages as they are).
- PC tool `dev/pdfdjvu/pdf2book.cpp` (`build_pdf2book.sh`): writes the book of a file and prints what it made and the times; `--kind` tells text from pictures; `PB_PDFTEXT_DUMP=<page>` prints the items of a page as read and as written. The books of the three text samples and of a file made for the check (a chart drawn with lines, a framed note) are well-formed and are opened by the engine bench.
- **Optimisation cycle** (the owner's book, 161 pages, PC): 464 ms → 84 ms.
  - The page segmentation of the library (`FZ_STEXT_SEGMENT`) took 82 % of the extraction (258 of 303 ms; without each option in turn: table hunt −37 ms, paragraph breaks −11, vectors −55, structure 0, segmentation −213). A file nearly always draws its columns one after another; the books made with and without it differ by one title page. A page is now read without it, and again with it only when its columns come mixed (`columnsMixed`: paragraphs switching sides five times, or six long lines given across both columns). Extraction 258 → 50 ms.
  - A JPEG picture went through decoding, graying and packing again: 8 ms a picture. All 22 pictures of the book go in as they are now: 182 → 3 ms.
  - The work of the translator itself is 5 ms of the 84.

### Added (alpha3): "Open with CoolReader" for every format of the engine

- **A folder *Open with CoolReader* in the settings menu** with a line for each kind of book the engine opens by the name of a file (`crengine/src/bookformats.cpp`): FB2 (with `fb2.zip`, `fb3`), EPUB, MOBI (PRC, AZW, PDB), DOC (DOCX, ODT), RTF, TXT (TCR, PML), HTML (HTM, XHTML, SHTML, MHT and the web extensions the package has always listed), CHM (`cr3gui/src/pb_openwith.cpp`, `pb_openwith.h`, `cr3gui/src/settings.cpp`). The owner liked the item of the PDF and DjVu folders and asked for it for all the formats, so that no file of the reader has to be edited by hand. The code of alpha1 left `pb_pageview.cpp` for a module of its own, built in every PocketBook build.
- **PDF and DjVu are apart**: their item stays in *PDF view settings* and *DjVu view settings* only. The owner: a reader may keep the program of the firmware for them while this one is new at it. Nothing is changed for them until the reader changes the item.
- A group takes the state of its first extension that has a line; an extension neither list knows gets a line only when its kind and icon are known here. The list is written only when a line has changed. The states of all groups are read with one pass at the start.

### Fixed (alpha3): the frame-setting screen did not answer

- **The buttons of *Set the frame* and the drag did nothing** (`PbPageWindow::redrawAfterTouch`, `adjustTouch`, `cr3gui/src/pb_pageview.cpp`). The second run on the reader (alpha2, the pages now shown): the owner could not turn the frame. The log: the screen was drawn once when it opened, then nothing for 17 s. A touch posts no event, and the window manager draws only after an event it has handled; the page turns of the mode post a command, the frame-setting screen changed its frame and marked itself dirty. It now posts an update.

### Changed (alpha3): the picture mode made faster

The second run gave the parts of a frame on the reader: a page of the owner's 600 dpi DjVu 300–800 ms (read 20–480, content box 10–62, frame 250–270), a scanned PDF page 864 ms (read 8, content box 191, frame 665). PC bench, buffer 1404 × 1872 (`dev/pdfdjvu/pagebench.cpp`; the reader is about 55 times slower):

- **A scanned or photographed page of a PDF: a frame 11.2 → 3.4 ms** (`pbBlitGray`, `PbPdfDoc::drawCopy`, `cr3gui/src/pb_pagedoc.cpp`). MuPDF reduces a picture with a filter over all its pixels. The gray copy kept since alpha1 (under twice the size needed) is now drawn into the buffer here, two neighbours mixed, when nothing but the picture decides its pixels: the device follows the clips and draws only inside rectangular clips that hold all of the picture, with no mask, group or pattern open, and with any clip open only when the frame is not turned (the library draws into a layer otherwise and would wipe the picture out).
- **DjVu: another frame of a page 10 ms (a compound page 37 ms, a photograph 19 ms) → 3 ms** (`PbDjvuDoc::ensurePicture`). The decoder scaled the page for every frame. It now draws the page once, at a whole reduction (its fast way), into a kept gray picture; the frames, the small picture of the content box and the steps of setting a frame are taken from it. A page too large to keep whole at the zoom of a frame (13 megapixels) is kept as the part the frame shows with a margin, so a zoomed frame is as sharp as before. The picture made for the content box has the pixels of the frame of the page before, so a page is drawn once (it was drawn twice for a book with wide margins).
- **DjVu: the next page is decoded beside** (`PbPageDoc::hintNext`, `PbDjvuDoc::_deck`): in a thread of the library, on the second core, while the page before it is drawn and read. A page turn with nothing prepared, page read + content box + frame: 600 dpi text page 45.5 → 11.8 ms (35.7 without the page decoded beside), photographed page 147 → 53 ms, black and white 300 dpi 29 → 10 ms.
- `pbBlitGray` draws a gray picture through any affine map; a frame that is not turned mixes two rows of the source once into a row and then two neighbours of it (3.7 → 3.0 ms); a step over two pixels of the source takes the mean of up to 4 × 4 of them (the small picture of the content box). `pbRotateGray` is a call of it.
- A text page of a PDF is as it was (0.5–1.2 ms).

### Fixed (alpha2): the pages of the picture mode were blank

- **Every page of a PDF or DjVu was white on the reader** (`toCanvasDepth`, `PbPageWindow::drawShot`, `PbPageWindow::draw`, `cr3gui/src/pb_pageview.cpp`). The first run of alpha1 on InkPad 4: the files opened, the pages were turned, the log told a page drawn in 97 ms (PDF) and up to 2 s (DjVu, 600 dpi), and the screen stayed white. A page is rendered in 8 bits of gray; the canvas of the screen holds 4 (16 grays, one byte per pixel with the low four bits clear), and `LVGrayDrawBuf::DrawTo` copies nothing between buffers of two different depths: it returns. The window was not run on the PC, where the bench draws into its own buffer. The picture is now brought to the depth of the canvas when it is rendered (the low bits cleared four pixels at a step, so mostly in the frame prepared ahead) and handed to `DrawTo` in that depth; a canvas of 2 bits gets it packed.
- **The log tells where the time of a frame goes**: the page read and decoded, the content box, the rest is the frame (`PbPageDoc::readMs`, `boxMs`). The first run gave one number, 2 s for a page of a 600 dpi DjVu.
- From that run: the list of the firmware `system/config/extensions.cfg` was written as intended (CRLF kept, `cr3-pb.app` added last to `pdf`, `djvu`, `djv`) and the reader offered the program in "Open with"; the state of three files was kept in `system/state/cr3/pages`; the book state of the firmware was saved at the exit. *In the "Open with" list* does not make the reader open the file with this program by a tap, *By default* does: the reader remembers no choice, it takes the first program of the line.

### Added (alpha1): the picture mode of PDF and DjVu

- **A PDF or DjVu file is opened and shown page by page as it is** (`PbPageDoc`, `cr3gui/src/pb_pagedoc.cpp`, `pb_pagedoc.h`; `PbPageWindow`, `cr3gui/src/pb_pageview.cpp`, `pb_pageview.h`; the opening in `cr3gui/src/cr3pocketbook.cpp`). The program opened neither format. PDF is drawn by MuPDF 1.28.6, DjVu by DjVuLibre 3.5.29, behind one interface; the window of the picture mode stands over the book window, which holds no book then. A file inside a zip archive is taken out once into `system/state/cr3/pages` and found there at the next opening; one such file is kept.
  - **A frame**: the part of a page on the screen, given by the point of the page in the middle of the screen, the zoom and the angle. The library draws it straight into an 8-bit gray buffer of the size of the window: no colour picture, no scaling afterwards. MuPDF takes any angle as a matrix; DjVuLibre makes quarter turns itself, a small angle is a bilinear turn in fixed point (`pbRotateGray`) of a frame drawn upright with room for its corners.
  - **Scale**: the whole page; the page width; the whole content; the content width; the own frame. The content is found on a picture of the page 256 pixels wide (`PbPageDoc::contentBox`): the level between dark and light by Otsu, a dark rim tells a page photographed on a table (the paper is found first, then what is on it), a speck is not content. Kept per page.
  - **Leafing**: "next page at once" (a page turn shows the same frame of the next page, as the owner asked for scans with wide margins) or "by frames" (the frames of a page left to right and top to bottom, overlapping by 8 %, the last one ending where the content ends, then the next page).
  - **The frame set by the reader** (*Set the frame*): buttons for the zoom, a turn by 0.5° to level a crooked scan, a turn by 90°, reset, cancel, done; a drag moves the page. The frame and the angle are kept apart for odd and even pages: a photographed book has its margins mirrored.
  - **The next frame is prepared ahead**: 0.4 s after a frame is shown, the next one in the direction of the last page turn is drawn into a second buffer, and a page turn swaps the two (*Display settings → Prepare next page* turns it off). The log tells for every frame whether it was prepared or drawn at the page turn, and the time.
  - The menu of the mode (a tap where the book opens its menu): the contents of the file as the touch list of the book contents, go to a page (the page selector of the firmware), scale, leafing, the frame, a bookmark on the page, the list of bookmarks, the settings, closing. The page number stands in the lower right corner.
  - Remembered for a file (`system/state/cr3/pages/<hash>.state`): the page and the frame, scale, leafing, both own frames and angles, the bookmarks.
- **Two folders of the settings menu: *PDF view settings* and *DjVu view settings*** (`cr3gui/src/settings.cpp`): the scale and the leafing a new file starts with, the page number in the corner. Groups as the other ones: two or three values are switched by a tap in place. No font there: a text taken from such a file will use the common settings.
- **"Open with CoolReader"** in both folders (`pbPageOpenWithState`, `pbPageOpenWithSet`, `cr3gui/src/pb_pageview.cpp`; `V3DocViewWin::applySettings`): no / in the "Open with" list / by default. The reader decides what opens a file by its list `system/config/extensions.cfg` (a line holds the programs of an extension, the first one opens the file by a tap); a package never carries that file, so the owner asked how PDF and DjVu would get to this program: the fork of old needed a separate program run once. The setting changes the lines of `pdf`, or of `djvu` and `djv`, in the list of the user: the line is taken from that list, else from the list the firmware came with, this program is put first, last, or taken out, the other programs and the other lines stay; the list is written as a new file and renamed. The value shown is read from the list at every start, whoever wrote it.
- **The build**: `-D PDFDJVU_DIR=<folder>` of `cr3gui/CMakeLists.txt` takes the two libraries built by `dev/pdfdjvu/build_libs_arm.sh` against the FreeType, zlib and libjpeg of the program, so none of them is in the program twice; `dev/build/build_package.sh` passes it when the libraries are there. The program is linked with `--gc-sections`. Its size: 9.60 MB (5.09 MB without the two libraries); the package 9.7 MB (7.0 MB).
- The strings in Russian and Ukrainian, the section *PDF and DjVu* of the three manuals, `pdf`, `djvu` and `djv` in the template of the file associations, the licence of the line in `README.md`.
- PC bench of the page documents (`dev/pdfdjvu/pagebench.cpp`), a buffer of 1404 × 1872: a text page of a PDF 1–3 ms the first time and 0.4 ms for another frame of it; a photographed page of 12 megapixels 55–155 ms in a PDF and 114 ms in a DjVu, another frame 9–19 ms, turned by 1.5° 21–25 ms; a DjVu page of 4644 × 6719 at 600 dpi 32 ms and 6–11 ms.

### Feasibility (stage 0)

- **MuPDF 1.28.6 and DjVuLibre 3.5.29 build with the toolchain of the reader** (gcc 4.8.1, glibc 2.9) with no patch and no error (`dev/pdfdjvu/build_mupdf.sh`, `build_djvu.sh`). MuPDF needs `-std=gnu99`, and a `getentropy` of the program: glibc 2.9 has none. Stripped ARM probes: 4.06 MB with MuPDF and its own FreeType, zlib and libjpeg, 0.72 MB with DjVuLibre.
- **Times on the PC**, a page drawn 1404 pixels wide (`pdfprobe.c`, `djvuprobe.cpp`): a text page of a PDF 0.3–5 ms and its structured text with the page segmentation, the paragraph breaks and the table hunt 0.3–2.7 ms; a JPEG scan of 3000 × 4000 50–70 ms; a DjVu photo page of that size 130–150 ms, a black and white one 35 ms. A reader is 30 to 50 times slower, so a photographed page takes seconds there and has to be prepared ahead.
- **Diagnostic files** (`dev/pdfdjvu/samples`, made by `make_samples.sh` with MuPDF itself and the encoders of DjVuLibre): a text PDF with every element (headings, lists, verse, code, three kinds of tables, pictures, formulas, footnotes, two columns, running title, contents), the same pages as a DjVu with a text layer, and a book "photographed with a camera" (the page in the middle of the frame, wide margins, turned a little, the spine left and right in turn) as a PDF of JPEG pages, a DjVu of photo pages and a black and white DjVu.

## 0.0.7.1-opds — 2026-11-19

The release: the code of `0.0.7.1-opds-alpha12` with the version and the build date of the release, nothing else changed. Its package spells the folder of the file associations `system/Config`, as the packages since alpha11 do, so a reader with `0.0.7-opds` takes it over the network. Test builds: `0.0.7.1-opds-alpha1` (the next page prepared ahead, the font chosen by a sample), `0.0.7.1-opds-alpha2` (speed review: the start, the cover, the catalog requests, timing in the log), `0.0.7.1-opds-alpha3` (the cover of an EPUB, the memory of the open book), `0.0.7.1-opds-alpha4` (speed of the layout, the list of the fonts kept), `0.0.7.1-opds-alpha5` (the settings written only when changed, the icons of the touch menu kept), `0.0.7.1-opds-alpha6` (back from the home screen to the book), `0.0.7.1-opds-alpha7` (pictures drawn at another size, the hyphenation headers kept), `0.0.7.1-opds-alpha8` (the book drawn on the way back, the index of an XDXF dictionary kept), `0.0.7.1-opds-alpha9` (remarks of a tester), `0.0.7.1-opds-alpha10` (the three font items in *Font settings*), `0.0.7.1-opds-alpha11` (the file associations and the switch of the Applications screen in the package, the download of an update turns Wi-Fi on; published as a pre-release, a reader with `0.0.7-opds` took it over the network), `0.0.7.1-opds-alpha12` (the firmware is told which book the program shows; the notes of the installed version). Both ideas of alpha1 are in [dderugin/pocketbook-coolreader](https://github.com/dderugin/pocketbook-coolreader) 1.0.5 and 1.0.6 (the idle prefetch of a page, the font sample of the settings); they are written anew here, in another way. Installed on InkPad 4 by USB and used by the user; the first runs of alpha2, alpha4 and alpha5 are in the logs quoted below.

### Added

- **The next page is prepared ahead** (`LVDocView::preparePageImage`, `drawLeftOutPageHeader`, `isPageHeaderBandClean`, `LVDocViewImageCache`, `crengine/src/lvdocview.cpp`, `crengine/include/lvdocview.h`; `pbPageShown`, `CRPocketBookWindowManager::preparePage`, `cr3gui/src/cr3pocketbook.cpp`). While a page is read, the image of the next one is drawn in memory, so a page turn only has to show it. On InkPad 4 the text of a page takes 43–50 ms of the time a page turn is handled.
  - The text of the page is drawn ahead, its header is not: the clock, the battery, the page number and the position bar are drawn when the page is shown, so they are those of that moment. A header drawn ahead would show the minute the page before was turned at.
  - It is drawn 0.4 s after the page has gone to the screen, if there was no tap or key press; a tap or a key press starts that pause anew. A reader who leafs through the book gets nothing drawn that is not read: when the page before was on the screen for less than a second, the pause is 1.5 s. The page is the next one in the direction of the last page turn.
  - Nothing is drawn while a menu, the dictionary window or another window is over the book, in the standby mode and while CoolReader is not on the screen. The book is never laid out for it. A change of the selection, of a bookmark or of a citation drops the prepared image, as it drops the image of the page shown.
  - Not prepared, the page is drawn at the page turn as before: in the scroll mode, with two pages on the screen, with a background picture, with the header at the top and a top margin under 4 px (the text area then starts inside the header), and when the text has painted the rows of the header (a header at the bottom, margins of 2 px and the interline space 70 %).
  - The image cache of the view holds three pages instead of two, the one used longest ago is replaced: the page shown and both its neighbours. One more image of a page is kept in memory: 0.2 to 2.6 MB by the screen.
  - *Display settings → Prepare next page* (`cr3.pocketbook.page.prepare`, on by default) turns it off: the timer and the sleep of the device differ from model to model, and only InkPad 4 is at hand.
  - The log (INFO), for a report from another device: a line when the setting is read (`page prepare: on`, the two pauses); a line for every page prepared, with the time it took, the time since the page before was shown and the pause used, or `not prepared:` and the reason (the scroll mode or two pages, a background picture, the top margin, the text in the rows of the header, a window over the book); the line of an event that reached the screen ends with `image ready`, or with `image drawn now: page prepare` and what became of it: turned off in the settings, the timer has not come (with the two times: turned too early, or a timer that does not come on that device), prepared and then dropped.
  - PC bench (`bench-ng/prepare_test.sh`, `BENCH_PREPARE=1` in `bench2.cpp`): runs of pages read forward and back in three places of five books; every page drawn when shown, then every page prepared while the one before it is shown, the clock going on by a minute at every page turn; nine settings (the header at the top, at the bottom, off; the clock; margins 0, 2, 4; the interline space 70 %; the settings of the user). 2970 page turns with 8 bits per pixel at 1404 × 1872, and 12474 more with 2, 3, 4 and 8 bits per pixel and screens from 600 × 800 to 1404 × 1872: every image is the same as that of a page drawn when shown. The engine part of a page turn on the PC: 0.57–0.74 ms drawn when shown, 0.07–0.13 ms prepared ahead.
- **Font face, font size and font weight chosen by a sample** (`PbFontPick`, `cr3gui/src/pb_fontpick.cpp`, `pb_fontpick.h`; `OpdsPanel`, `OpdsItem::panel`, `OpdsItem::font`, `cr3gui/src/opds/opdsmenu.cpp`; `CRSettingsPickItem`, `cr3gui/src/settings.cpp`; `V3DocViewWin::applySetting`, `cr3gui/src/mainwnd.cpp`). The three items of the settings menu open a list with a panel under it: the first lines of the page being read, drawn with the face, the size, the weight and the interline space of the book, one of them being the value tapped in the list.
  - A tap on a value chooses it and changes the sample; the value chosen has the triangle mark, the value of the book the note *in the book*. Leaving the list (*Back to settings*, the arrow of the title, the Back key) sets the value chosen; to leave the book as it is, its value is tapped again. Before, a tap in the list set the value and closed the list, and its look was seen only when the settings menu was closed and the book laid out again. The first build had a button *Apply* under the sample: reported from InkPad 4 as a strange button, a value chosen is expected to be set without one.
  - The item of the settings menu shows the value of the setting at its right, as the former lists did (`CRSettingsPickItem::Draw`: a plain item draws as its value what follows a tab in its label). The first build showed none.
  - The font faces are listed each in its own letters.
  - *Font weight* is an item of the settings menu itself now, after *Default font face* and *Default font size*; it was the first item of *Font settings*. An item of a submenu cannot open a screen and come back to its place.
  - Seen on InkPad 4 by the user, who approved its look; the three manuals describe the lists with the sample and have *Font weight* as a section after the font size.

### Development folder

- **`dev/`: the guide, the build scripts, the PC bench and the sample books are in the repository** (`dev/README.md`, `dev/build/build_package.sh`, `sync.py`, `install_pkg.py`, `check_pkg.py`, `dev/bench/`, `dev/samples/lab.fb2`, `lab.epub`). They lay outside of it, in the folders of one PC; the owner asked for them here, so that the work goes on from another machine without the history of the first. The guide tells where the code is, how a package is built, checked and put on a reader, how a change is measured on the bench, and the rules of the project. The sample books are the generated laboratory books; no book of a reader is there.
- **A build tree for every line of versions** (`build_package.sh <line>`, `updateReleases.sh`). The release script took the sources from the fixed folder `sources/cr3-fork`, so a package went through two trees and two builds. It takes the tree it lies in now, and the build script keeps a tree with its object files for each line (`cr3-line-master`, `cr3-line-v8`): two lines are built side by side without a full rebuild. Checked: the binary of `0.0.7.1-opds-alpha10` built in the new tree is the one of the former way, byte for byte (5 087 892 bytes).

### The book the firmware knows and the notes of the installed version (alpha12)

- **A tap on a book of the home screen showed another book** (`pbTellTaskBook`, `CRPocketBookDocView::openDownloadedBook`, `CRPocketBookDocView::onCommand`, `cr3gui/src/cr3pocketbook.cpp`). Reported from InkPad 4 on alpha11: in a book, a book was downloaded from a catalog and opened; later a tap on the first book on the home screen showed the downloaded one, again and again, until the program was left by *Exit* (the house of the touch menu). The firmware keeps the program alive when the reader goes to the home screen and remembers the book it was started for; a tap on that book brings the running program to the screen as it is. The program had loaded another book since, and nobody had told the firmware. It is told now (`SetSubtaskInfo` of the task, looked up at run time as `AddLastOpen` is) after a book of a catalog is opened and after a book of the list of the recent books is. The log (INFO) has the book the firmware knew before the call and the one it knows after. Compiled for the reader; that the firmware of InkPad 4 takes the new book is to be seen on the reader.
  - *Switch to recent book* (a key action) did not give the new file name to the part of the program that keeps the state of the book for the firmware; it goes the way of the list of the recent books now.
- **A tap on *Installed version* shows what is in that version** (`PbOta::showInstalled`, `PbOta::showCard`, `PB_OTA_CMD_INSTALLED`, `cr3gui/src/ota_update.cpp`, `ota_update.h`). Asked by the owner: the row of the screen *Program update* did nothing at a tap. It opens the card of the installed version, the release notes the reader saw before the download, without the button that installs. The notes are those of the release on GitHub, so the list of the versions is asked for (Wi-Fi is turned on, the list of a run is good for ten minutes). A version that is not published there, a build put on the reader by USB, has none: the screen says "Version ... has no description on GitHub." (`cr3_ru.po`, `cr3_uk.po`).

### Remarks of a tester on 0.0.7-opds, PocketBook 632, second round (alpha11)

- **The download of an update turns Wi-Fi on** (`networkUp`, `PbOta::download`, `PbOta::fetch`, `cr3gui/src/ota_update.cpp`). Reported: *Check for updates* showed the list of versions, and the download ended with "Couldn't download the update package! (Could not resolve host: github.com)"; the tester's guess was that the reader had turned Wi-Fi off in between. It was so: only the request of the list asked the firmware for a connection (`QueryNetwork`, `NetConnect`), the download made a minute later did not. Both do now. A download that still fails to resolve the host or to connect (the firmware tells of a connection that is gone) connects anew and is tried once more. Compiled for the reader; not run on one.
- **Headings of an EPUB in a font with serifs, the text in the font of the settings: not reproduced with the book of the tester.** The book (made by InDesign, three embedded files of PT Serif, every paragraph and every heading styled `font-family: "PT Serif", serif`) on the PC bench, the font of the text Arial: with *Document embedded fonts* on, 975 elements of 976 are drawn with PT Serif (the last is the cover); turned off before the book is opened, turned off in the open book, and with a text font that has no bold face, all of them are drawn with Arial, the headings too. The page with the first heading was drawn both ways and looked at. Asked from the tester: `system/config/cr3/cr3.ini` and a photo of the page.
- **A flickering square around the hourglass shown when a book is opened from the home screen: no change.** The owner has seen it too: an hourglass in a circle over the cover of the home screen, the rectangle around it flickering. The wait icons of four skins (`pb631fw5`, `pb740fw5`, `pb626fw5`, `default`: a palette with transparency of one colour, a palette with 82 levels of it, RGBA) were drawn by the engine on gray buffers of 2, 3, 4 and 8 bits per pixel over a white and over a striped background: the transparent part is transparent in every one. By the code the first wait icon of a start does not go to the screen as a rectangle: the first flush is one of the whole screen, with the start page of the skin under the icon (`CRGUIWindowManager::showWaitIcon`, `CRPocketBookScreen::flush`, `CRPocketBookScreen::update`), and a book opened from its cache shows no icon at all. So an hourglass over the picture of the home screen is drawn before the program has drawn anything, by the firmware, which shows one of its own while it starts a program. Not confirmed on a reader; the way to tell: a book that opens at once shows no icon of the program.

### First install (alpha11)

A reader of the forum copied the folder `system` of the package to a reader that never had CoolReader and found no CoolReader on it. The archives of the builds before this fork (`0.0.6-17-62.2` and older) had the file associations and a switch for the Applications screen inside, and for years everybody has set a reader up by copying such an archive whole, the file associations replaced every time. The package of this fork has had neither since the update over the network. The owner: the package must have both, in every version, and replace them at every install.

- **The package has the file associations and the switch** (`updateReleases.sh`, `dev/build/build_package.sh`; `data/firmware-specific/pro5/system/config/extensions.cfg`, `data/common/applications/Cool Reader Selector.app`). The release script dropped `system/config` from the archive; it keeps it now, and the build script checks that `extensions.cfg` is the only file of it.
  - `system/config/extensions.cfg`. The firmware offers a program for a book only by this file, and CoolReader is no item of the Applications screen, so without the file there is no way to start it. CoolReader is the first program of every line (a tap on a book opens it), the programs of the firmware follow (*Open with* in the menu of a long tap). The file of firmware 5 and 6 named the programs of an older firmware after CoolReader (`fbreader.app`, `AdobeViewer.app`); it names `eink-reader.app`, `eink-reader_with_blink.app`, `eink-reader_with_epub2.app` and `browser.app` now, line for line the file of the archive `0.0.6-17-62.2` and of the InkPad 4 of the owner (firmware 6.11). The package has it with the line ends of Windows, as those archives had.
  - `applications/Cool Reader Selector.app`, the switch of those archives: a tap moves `extensions.cfg` aside (`extensions.bak`), so books open in the programs of the firmware, the next tap puts it back.
- **An update over the network replaces both too** (`data/common/install.sh`). The installer copies `system/config/extensions.cfg` and the switch of the package to the reader, as a copy by hand does: a new version may open more kinds of files. It opens nothing else of `system/config` and nothing of `system/state`.
- **The update does not look for settings in a package any more** (`packageIsGood`, `cr3gui/src/ota_update.cpp`; `ota::forbiddenInPackage` of `cr3gui/src/ota_core.h` removed). The check of a downloaded package refused anything of `system/config` and `system/state` ("The downloaded file is not an update package."). It was put into `0.0.7-opds` without a word with the owner, and it would have kept every reader with that version from the packages that have the file associations. It protected nothing: a package comes only from the releases of this repository and is checked by its size and SHA-256; the installer copies nothing of the settings but the file associations; the build script checks what a package has; and the letters were compared exactly, so a name in another case passed. The owner: remove it. The package is still checked for its size, its SHA-256, the installer, the program and the list of files.
- **The versions `0.0.7-opds` to `0.0.7.1-opds-alpha10`, which have that check, take the package over the network: its folder of the file associations is spelled `system/Config`** (`dev/build/build_package.sh`, `data/common/install.sh`, `dev/build/install_pkg.py`). The old check compares the letters exactly, so `system/Config/extensions.cfg` is no settings to it. The storage of a reader (FAT) and Windows name files without the case of the letters: copied by hand or unpacked by the launcher, the file lands in `system/config`. The installer looks for both spellings (a PC of the tests tells them apart). Seen on the InkPad 4 of the owner, by reading only: `system/Config/extensions.cfg` is the file `system/config/extensions.cfg` there.
- `README.md`: the install is one list of steps for a reader with CoolReader and without it; `dev/README.md` and `data/common/README.TXT` tell of the two files of the package.
- Checked on the PC with the package built (`cr3-v0.0.7.1-opds-alpha11-pro5.zip`, 0 errors); the update over the network not run on a reader yet. The package: 134 names, `system/Config/extensions.cfg` of 13 lines with the line ends of Windows, the switch a script with the line ends of Unix, 115 files in `package.files` as before; the binary has no text of the removed check. The check of the names of `0.0.7-opds`, copied from its tag, takes the package and refuses the same names with the folder spelled `system/config`. The package installed by the launcher of `0.0.7-opds` over a copy of the device folders (`bench-ng/ota/real_package_test.sh`, a file system that tells the two spellings apart): the file associations of the reader are those of the package and lie in `system/config`, the switch is in `applications`, `system/config/cr3/cr3.ini`, the history, the fonts and the book cache of the user are as they were. Not seen on a reader: the first install from the package, the update over the network, the switch on firmware 6.

### Changed (alpha10)

- **The font face, the font size and the font weight are the first three items of *Font settings*** (`CRSettingsMenu::CRSettingsMenu`, `CRSettingsScreenItem::onSelect`, `cr3gui/src/settings.cpp`; `V3DocViewWin::showSettingsMenu`, `cr3gui/src/mainwnd.cpp`; `CRMenu::findMenuOfItem`, `CRMenu::getRootMenu`, `crengine/src/crgui.cpp`). They stood in the settings menu itself, three font items in a row beside the folder of the font settings; the user asked to put them into it. An item of a submenu that opens a screen of its own had no way back to its place: the command that applies the settings is now the one of the top level menu, and the settings are opened again with the submenu of the item over them, at that item; Back there leads to the settings menu at *Font settings*. The three manuals have the three items as the first parts of the section of that submenu.

### Remarks of a tester on 0.0.7-opds, PocketBook 632 (alpha9)

- **The list screens have no row *Back* and have lines between their rows in every skin** (`OpdsMenu::add`, `OpdsMenu::ownSeparator`, `OpdsItem::Draw`, `cr3gui/src/opds/opdsmenu.cpp`; the row counts of `pb_statsview.cpp`, `ota_update.cpp`, `pb_toclist.cpp`, `opds/opdsbrowser.cpp`). Reported: the screens of OPDS, the statistics, the update and the debugging stand out of the menus, without separators and with a button *Back* that doubles the arrow of the caption.
  - A row with the close command of its list and the mark of a way back is no longer added: the arrow at the caption and the Back key do the same. That is the first row of the catalog list, of a catalog, of a book of a catalog and its description, of the statistics, of the list of books, of a report, of the update screen, of the versions, of a version card, of the debugging screen and of the plain contents list. The row it took holds one more row of the content. *Back to the book* at the end of the catalog menu stays: it leaves the catalog, the arrow there goes back to the list.
  - The menu `touch-toc` of the skins `pb618fw5`, `pb631fw5` and `pb700fw5` has a separator of no height (`pb626fw5`, `pb740fw5` and `pbXfw5` take the one of the settings menu), so the rows of the lists had nothing between them there. Where the skin draws no separator a row draws a thin line under itself; the text screens (`setPlainRows`) stay without lines.
- **Settings with two or three values are switched by a tap in *Dictionary settings* and *Control settings*** (`CRSettingsGroupMenu`, `cr3gui/src/settings.cpp`). Both groups were `CRStyleMenu`, which keeps a group of three items from being taken for a setting and switched, and which also opens a list for every item of the group. The new class only opens the group.
- **The text of *Book info* by the screen** (`V3DocViewWin::setDeviceDefaults`, `cr3gui/src/mainwnd.cpp`): `cr3.file.props.font.size` was 26 px on every device and its table is drawn at 80 % of it, 21 px, "hardly readable" on the 300 dpi screen of a PocketBook 632. The default is the short side of the screen / 24 (44 px on 1072 × 1448, 58 px on 1404 × 1872), not less than 26. The former defaults 22 and 26 are in the settings files of the earlier versions and count as not set; a size set by hand in `cr3.ini` is kept.
- **The contents of the manual** (`CRViewDialog::showContentsList`, `onClientTouch`, `onCommand`, `cr3gui/src/viewdlg.cpp`): a tap in the zone where the book opens its menu or its contents (the centre of the screen by default) opens the contents of the manual as the touch list of the book contents; a chapter chosen there is a page of the manual. The commands of that list are taken by the text window: left alone they went down to the book window and turned the book. A text without sections (the book information, the key functions) has no contents and the tap does nothing, as before.
- **A citation selected with a finger where the firmware reports no movement** (`CiteWindow::onPageTouch`, `cr3gui/src/citedlg.cpp`). The selection by a drag from a word to a word is there since 0.0.7-opds; the tester asked for it as for a new thing: the manuals said nothing of it, and a drag was told from a tap only by the movement events of the firmware. The place where the finger is lifted now tells it too. The three manuals describe the drag, the tap on a word and the long tap; the Ukrainian one no longer says that the touch screen does not work in the manual.
- **Headings of an EPUB in the font of the book with its styles off: not reproduced.** PC bench (`BENCH_ELEMFACES`, `exp_elemfaces.sh`): eleven EPUBs, four of them with fonts of their own for the headings; with *Document embedded fonts* off and with *Document embedded styles* off, set before the book is opened and turned off in the open book, every element is drawn with the font of the settings. The book of the tester and his `cr3.ini` are asked for.

### Fixed, removed and speed (alpha8)

- **Back from the home screen: the book is drawn after its menus are closed** (`pbCloseMenusOverBook`, `pbMenusClosedOnReturn`, `main_handler`, `cr3gui/src/cr3pocketbook.cpp`). Reported from InkPad 4 on alpha7: the settings menu was on the screen again when the book was entered. The alpha7 log has the line `Back from the background: 1 menu window(s) over the book closed` and no drawing after it: the menu was closed, but the firmware shows the canvas as the program left it, so the picture of the menu stayed over a program that already was in the book. The page is now drawn and sent to the screen in the same event.
- **No settings item is shown as ruled by the book** (removed: `LVDocView::getPageTextFaces`, `getPageTextBookProps`, `cssOriginProbe`, `CRSettingsPickItem::ruledByBook`, `CRStyleMenu::ruledByBook`, `V3DocViewWin::getBookFontFace`, `getBookTextProps`, the five messages of `cr3_ru.po` and `cr3_uk.po`). The gray items *from the book* of alpha5–alpha7 (the font face, the twelve properties of *Default paragraph formatting*) are gone, and the lock for the other style groups (a title, a citation, a footnote...) written for alpha8 is not there either: to tell it for a group the whole book has to be walked and the cascade asked for every element of the group, and the user took the cost of that on a large book as too high for what it gives. A setting the book overrides is chosen as before and changes nothing in that book.
- **The index of a large XDXF dictionary is kept between the runs** (`XdxfDict::setIndexCacheDir`, `readIndexCache`, `writeIndexCache`, `cr3gui/src/pb_xdxf.cpp`). An XDXF dictionary has no index of its own, and its whole file was read at the first lookup of every run. The keys and the article positions are written to `system/state/cr3/xdxf-<hash of the path>.idx` for a dictionary of 256 KB or more, with the size and the time of the dictionary file; a kept index made for another size or time, cut short or with a position outside the file is not used and is written anew. PC check (`bench-ng/xdxf_test.sh`, a generated dictionary of 16.9 MB, 154 286 keys): 56 ms without the kept index, 0.4 ms with it; every key and 2004 articles are the same; a changed dictionary and a cut index are read the usual way. The log line of the dictionary tells `index from the kept file`.
- **The lines of a text screen stand at even steps** (`OpdsItem::Draw`, `cr3gui/src/opds/opdsmenu.cpp`). A row of a text screen holds two lines, both in the middle of the row, so the text had a wider gap after every second line. Reported from a PocketBook 632 as an empty line between the first and the second date of *Reading days* in the statistics of a book (the first date shares a row with the heading). Each line is now in the middle of its half of the row.
- **The book state of the firmware: looked at, left as it is.** `bsLoad` of `libbookstate` took 5.0 s twice and 14.2 s once on InkPad 4, and each time the book was left about a second after its cache file had been written (a layout after a font change); two saves made without such a write took 0.34–0.36 s. The call is made half a second after the program went to the background, so the wait is behind the home screen. Giving the page to the firmware while the book is read would cost 0.35 s at every page; that was written and taken out again.

### Speed (alpha7)

- **A picture drawn at another size than its own** (`LVImageScaledDrawCallback::OnLineDecoded`, `crengine/src/lvdrawbuf/lvimagescaleddrawcallback.cpp`): the start logo, a cover, an illustration, at 3, 4 and 8 bits per pixel. The rows a line of the picture goes to were searched in the whole row map at every line (the height of the drawing times the height of the picture): they are found once. The test of the clip rectangle is made for a row, not for every pixel. An opaque pixel of a picture that is not dithered takes its gray in place, without the two function calls. A row of such pixels that repeats the line above it (a picture drawn larger than it is) is copied. PC bench (`BENCH_IMAGE`): the logo of 1202 × 1602 on 1404 × 1872 12.7 → 10.9 ms, the same picture on the canvas; every page of the 23 books is the same.
- **The headers of the hyphenation pattern files are kept between the runs** (`HyphSetDictListCacheFile`, `HyphDictionaryList::open`, `crengine/src/hyphman.cpp`). The list of the dictionaries is made at every start, and each of the 45 pattern files was opened for the two lines of its header: 58 ms on InkPad 4. The titles and the language tags are written to `system/state/cr3/hyphlist.cache` with the name, the size and the time of each file; a file found there is not opened. PC bench: the list of the 71 dictionaries and the hyphenation of the test words are the same without the kept list, at the run that writes it and at the run that reads it.

### Fixed (alpha6)

- **Back from the home screen to the book, not to a menu left open over it** (`pbCloseMenusOverBook`, `main_handler`, `cr3gui/src/cr3pocketbook.cpp`). Reported from InkPad 4: "sometimes a menu is open when I enter the book". The alpha5 log shows it: the reader left to the home screen with the settings menu open; the firmware keeps the program alive in the background and shows it as it was left when the same book is opened again. When the program comes back after two seconds or more in the background, the touch menu is closed and the settings menu is closed the way the Back key closes it (what was changed in it is applied). A catalog, the statistics, the dictionary and a list with a font sample stay as they were left.

First run of alpha5 on InkPad 4 (the log of 2026-11-17): the touch menu opens in 28–35 ms after the first time (83–87 ms before), the icons 7–9 ms of it; the list of the font size opens in 151 ms (254–333 ms) and the settings come back from it in 107 ms (281 ms); `not changed, not written` at every close of the settings menu without a change.

### Changed (alpha5)

- **No row *Back to settings* in the lists of the font face, the font size and the font weight** (`PbFontPick::show`, `cr3gui/src/pb_fontpick.cpp`). The arrow at the caption and the Back key leave the list; the row under that arrow did the same and was reported from InkPad 4 as a duplicate. The list has one more value on a screen. The three manuals name the arrow and the key only.

### Speed (alpha5)

Taken from the alpha4 log of an InkPad 4: the time of a tap in the menus is not the drawing of the window (28–60 ms) but what is done around it.

- **The settings and the reading history are written only when they have changed** (`V3DocViewWin::saveSettings`, `saveHistory`, `streamContent`, `cr3gui/src/mainwnd.cpp`). A write is a new file, a sync and a rename: 26 to 200 ms on the device. The settings were written at every close of the settings menu, changed or not, so a tap on *Default font size* in the menu waited 195 ms of its 333 ms for a file that got the same bytes. What is to be written is compared with what the last write put into the file (at the first save of a run, with the file itself); the same bytes are not written.
- **A font chosen in its list is saved once** (`V3DocViewWin::applySetting`, `PbFontPick::onCommand`): the list opened from the settings menu applies the value and leaves the save to that menu, which comes back and saves when it is closed. It was saved at both places: 196 ms of the 281 ms the tap took.
- **The icons of the touch menu are kept as drawn** (`CRPocketBookQuickMenuWindow::DrawTop`, `cr3gui/src/cr3pocketbook.cpp`). Every opening of the menu unpacked the seven pictures of the icons and stretched them with the firmware call: 54–58 ms of the 83–87 ms the menu opens in. The strip of the icons is kept as it was on the canvas, one for a page with a bookmark and one for a page without; the next opening copies it. Another screen size, icon size or skin: drawn anew.
- **The start logo of the skins `pb740fw5` and `pbXfw5` as a grayscale picture** (`cr3_logo_screen.png`, `cr3_logo_screen_landscape.png`): they were RGBA of 1202 × 1602 with every pixel gray and opaque. The same pixels as 8-bit gray: 7.7 KB instead of 47 KB, the drawing of the logo 11.65 → 10.31 ms on the PC bench with the same picture on the canvas (285 ms on InkPad 4 before, shown under the wait icon of a long opening). `BENCH_IMAGE` of `bench2.cpp` times a picture drawn over the whole canvas; by its profile, half of that time is the scaling loop (`LVImageScaledDrawCallback::OnLineDecoded`, `rgbToGray`), 40 % the PNG unpacking.
- Not built for the device and not run there yet: the three changes of the program are firmware-side code the PC bench cannot run.

First run of alpha4 on InkPad 4 (the log of 2026-11-17): the fonts registered from the kept list in 19.8 ms, 153.5 ms from the font files at the start before it; the style sheet applied in 184–196 ms, 335 ms before; a layout of 1160 pages after a font size change 2.70 s, 2.90 s before (−7 %; the PC bench gave −15 %). The book state of the firmware: `bsLoad` of `libbookstate` took 14.2 s for one book 45 s after the reader was disconnected from USB, and 0.16 s for another book two minutes later; `bsSave` 0.2–0.5 s. The wait is inside the firmware call, most likely for its database while the firmware scans the library after USB.

### Speed (alpha4)

Where the time of a layout goes was taken with a sampling profiler written into the PC bench (`BENCH_SAMPLE` of `bench2.cpp`, `sample_report.py`: the call stack every millisecond of processor time, the time by function and by source line). gprof, used before, saw a fifth of the time: its counting of every call slowed the small functions of the document storage five times.

- **The text of a paragraph goes to the formatter in one pass** (`Utf8ToUnicodeBuffer`, `crengine/src/lvstring.cpp`; `ldomNode::getTextBuffer`, `crengine/src/lvtinydom.cpp`; `LFormattedText::AddSourceLineTake`, `crengine/include/lvtextfm.h`; `renderFinalBlock`, `crengine/src/lvrend.cpp`). Every layout takes the text of every text node of the book. It was: a count of the characters of the stored UTF-8, a string object of that size, the decoding into it, and a copy of the string into a buffer of the formatter. Now the text is decoded once, straight into the buffer the formatter keeps. A text with `text-transform` and the legacy rendering mode take the former way.
- **The ancestors of a node are read once for all the selectors** (`cssChainFind`, `LVCssSelectorRule::check`, `LVStyleSheet::apply`, `crengine/src/lvstsheet.cpp`). A style sheet has many selectors with a descendant combinator (`cite p`, `epigraph p`, `body[name="notes"] section p`...). Each of them walked the document from the node to the root, a few reads of the document storage for every step, and most of them only to find that the ancestor is not there: two thirds of the time of the style pass of an FB2. The chain of the ancestors with their element names is read once for the node; a step of a selector is then a compare of two numbers. The sibling combinators and the calls outside of a style sheet walk the document as before.
- **The list of the fonts is kept between the runs** (`SetFontListCacheFile`, `registerFontsFromList`, `registerFontsFromFiles`, `cr3gui/src/cr3main.cpp`; `LVFreeTypeFontManager::RegisterFontFaces`, `GetLastRegisteredFaces`, `crengine/src/lvfont/lvfreetypefontman.cpp`). A start opened every font file of the device with FreeType to learn its faces: 188–194 files, 81–176 ms on InkPad 4. The faces are written to `system/state/cr3/fontlist.cache` with the size and the time of every font file, and the next start registers them from there. Any difference in the set of the files, their order, sizes or times, or another version of the program: the fonts are read from their files and the list is written anew.
- **Timing of the book state of the firmware** (`CRPocketBookProStateSaver::saveState`): each call of `libbookstate` and the associated file are timed. Leaving a book took 5.0 and 5.5 s in that step in the alpha3 log (0.22–0.26 s in the alpha2 log); the log did not tell which call it was.
- PC bench, the settings of the user, the style sheets of the program: a layout after a font size change 63.2 → 53.7 ms (−15 %) for an FB2 of the user of 3.8 MB, 101.5 → 85.0 ms (−16 %) for War and Peace as FB2, 162 → 153 ms (−6 %) as EPUB; the first opening −6 % for the FB2 of the user. Not measured on a device yet. The timing script of the bench (`timeit.sh`) named a style sheet file that is not in the trees since the trees are made by `bench2.sh`: its numbers before 2026-11-17 night were taken without any style sheet.
- The books of the bench: 23 instead of 12. Added the nine books of the reader of the user (eight FB2, one EPUB) and two laboratory books made by `bench-ng/make_lab_books.py`, an FB2 and an EPUB with every element the engine lays out: tables with merged cells and a table in a table, lists of every kind, footnotes, poems, citations, pictures inline, as blocks and floating, the kinds of CSS selectors, `text-transform`, preformatted text, 72 nested blocks, right-to-left text. Every page of the 23 books in two sets of settings is the same before and after the three changes; the pages are the same with the fonts registered from the kept list.

### Cover of an EPUB (alpha3)

- **A picture that is all its part of the book has fills the page** (`isPictureAlone`, `LVFormatter::measureText`, `LVFormatter::processParagraph`, `crengine/src/lvtextfm.cpp`). The cover of an EPUB is an HTML file with one picture. It was laid out as any picture of the text: at its own size, enlarged as the image scaling settings allow, with the first line indent of a paragraph. A cover of 480 × 640 took a part of a screen of 1404 × 1872 in its upper left corner (reported from InkPad 4). A picture that is the only one of its file, with no text in it, is now made as large as the page lets it be, its proportions kept, and centred; room is left for the lines of its title, which stay on its page. Covers as `<img>` and as `<svg><image>` are both found (the second has a space next to the picture in its paragraph). A page with one illustration is treated the same way. FB2 is not touched: its cover has a page of its own.
- PC bench: of 12 books in two sets of settings only the first pages of the EPUBs with such a cover changed (and the pages of one book whose page count changed by one); every page of the FB2 books is the same.

### Speed (alpha3)

- **Memory of the open book by the memory of the device** (`setStorageMaxUncompressedSizeFactor`, `InitDoc`). The engine holds unpacked only as much of a book as a limit lets it, 10 MB in this build, a quarter of it for the text; the rest is read back from the cache file and unpacked when needed. A book of 1160 pages has 2.8 MB of text: every layout read 113 blocks back, 125–180 ms on InkPad 4. The limit is a quarter of the memory of the device now, 10 to 256 MB. It is a ceiling: a book takes what its size needs.
- **The log does not change what the program does** (`pbPerfLog`, the `perf: start` line). The timing line of an event asked the book for its page number, and that laid out a book whose settings had just been changed: with the log on, a font size chosen in its list was applied under the settings menu and the wait icon stayed on the menu. The page number is asked only of a book that is laid out. The start line no longer asks for the bookmarks of the reading history, which made the record of the book and laid the book out too.

First run of alpha2 on InkPad 4 (the log of 2026-11-17): the start to the first page 0.53 s for an EPUB of 244 pages and 1.16 s for an FB2 of 1160 pages on the first run after the install, 1.5–2.0 s before; `window activation and orientation` 4.5 ms, about 320 ms before; a page turn with the page prepared ahead 21 ms to the screen call, 60–90 ms before; a page of a catalog 55–130 ms on the kept connection, 300–650 ms before; the processor at its full 1008 MHz all the time. A layout of 1160 pages: 3.0 s, of it 0.33 s the style sheet, 1.82 s the formatting of the paragraphs and about 1.2 s the rest of the block pass.

### Speed (alpha2)

A review of the whole program for speed. Where the time goes was taken from the logs of an InkPad 4 and from a profile of the engine on the PC bench (gprof, War and Peace as FB2 and as EPUB). The numbers below marked "InkPad 4" are those of the builds before this one; this build has not been run on a device yet.

- **Taps right after the start** (`pbCoverMake`, `pbCoverForStandBy`, `pbCoverArm`, `cr3gui/src/cr3pocketbook.cpp`). The cover of the book for the power-off logo of the firmware was made at the first show of every start, right after the first page: the firmware call `GetBookCover`, the comparison with the saved cover and the save took 0.56–1.76 s on InkPad 4, and a tap made in that time waited. The cover is kept with the key of its book now (`system/state/cr3/bookcover.key`: file, size, time, screen). The same book at the next start: nothing is made, the saved picture is read only when the standby screen needs it. Another book: the cover is made after 3 s without taps and key presses, or when the standby screen needs it, or when the book is closed.
- **One full update of the screen at the start** instead of two: the explicit `FullUpdate()` of the first show is made only when the page has not just gone to the screen with one.
- **Start logo** (`CRPocketBookWindowManager::restoreOrientation`, `showWaitIcon`). The full-screen logo, the background of the wait icon of a book that takes long to open, was decoded and scaled at every start, also for a book opened from its cache, which shows no icon. It is drawn with the first wait icon now. The logs had about 320 ms without a line at that place; whether the logo was all of it is what the new line `window activation and orientation` of the next log tells.
- **Check of the book cache** (`enableCacheFileContentsValidation`). The cache file of a book was read and checked whole at every opening: 67 ms for 3.8 MB on InkPad 4. Every block is checked again when it is read, and a file that was being written is marked in its header, so the whole file is checked only after a run that did not end the proper way (`system/state/cr3/running.mark` is there while the program runs).
- **Checks of the direct copy to the screen and of the canvas shift** (`pbDirectKey`, `pbDirectKnown`, `pbDirectRemember`). The two comparisons with the firmware calls took 130–190 ms each at the first page, at the first page turn and at the first touch menu of every start and after every rotation. A check that passed is kept in the settings (`cr3.pocketbook.direct.checked`) under the firmware version, the canvas size and scanline, the depth of the page buffer and the orientation.
- **Cover page of a book** (`LVGrayDrawBuf::drawRescaledFrom32`, `crengine/src/lvdrawbuf/lvgraydrawbuf.cpp`). The cover was scaled by `DrawRescaled`, which asks the source for every pixel through five virtual calls: 29 ms for a cover of the size of the screen on the PC. The usual case, a 32-bit source and a buffer of one byte per pixel, reads the rows of the source directly, with the same arithmetic.
- **Requests to a catalog** (`WebHandle`, `web::cleanup`, `cr3gui/src/web.cpp`). Every request made its own libcurl handle, so every page of a catalog opened a new connection with a name lookup and a TLS handshake: 0.3–0.65 s on InkPad 4 for a feed of 2 KB. One handle serves all requests now and keeps the connection, the names found and the TLS session. A page is asked for compressed (`Accept-Encoding`); files are not, their progress is counted by their size on the way.
- **Rejected by measurement:** a build of the engine with link-time optimisation gave 1–2 % on the bench (layout 2167 → 2128 ms for 20 runs).

### Timing in the log (alpha2)

Written at the INFO level, that is only while *Settings → Debugging* is on.

- Start: `window activation and orientation` is a stage of its own in the `perf: start` line; `perf: first show:` names the second full update, the system theme, the cover and the standby image; `perf: start logo drawn for the wait icon`; `book cache: the whole file is checked / not checked`.
- Processor: the frequency of the first core when the program starts, after the start (with the governor, the range and the cores online), at the end of a layout and in the line of every event that reached the screen. A device that saves power may run the work at a part of its speed.
- Layout (`ldomDocument::render`): `perf: layout, styles:` (check of the settings, old styles dropped, style sheet applied, render methods, hash) and `perf: layout, blocks:` (final blocks formatted, pages made), each with the blocks of the document read back from the cache file.
- Event line: `engine: N paragraphs formatted in X ms, N pictures drawn in X, N scaled from a buffer in X` (`crengine/include/crperf.h`, `CRPerfScope` in `LFormattedText::Format`, `LVGrayDrawBuf::Draw`, `LVGrayDrawBuf::DrawRescaled`).
- Windows: `perf: window <skin> drawn in X ms` for every window that took 2 ms or more (`CRGUIWindowManager::update`, `updateWindow`).
- Exit: `perf: exit:` with the cover, the statistics, the settings, history and book cache, the book state of the firmware; one more line when the windows are closed.
- Network: `perf: network page|file:` with the moments of the name lookup, the connection, TLS and the first byte, the bytes and whether the kept connection was used; `perf: OPDS feed of N bytes parsed in X ms`.
- Cover: `perf: power-off cover made in X ms`, `perf: saved power-off cover read for the standby screen`.

### Fixed

- **Clock of a page shown again** (`LVDocView::getPageImage`, `pageHeaderStamp`, `LVDocViewImageCache::dropStale`). The image of a page is kept after the page is left, and a page turn back showed it as it was drawn, with the clock of that time. Such an image is drawn again when its clock is not the one of the moment.

## 0.0.7-opds — 2026-11-17

The first release on the new engine. The branch `engine-3.2.59` is merged into `master`: the program is built on CREngine 3.2.59 from here on, and the line of 0.0.6-17-66 on the old engine is not continued. The release is the code of `0.0.7-opds-alpha5` with the release number and one change: the release notes are written in English first, with the sections `## Русский` and `## Українська`, and a Belarusian interface gets the Russian section (`ota::notesForLanguage`, `cr3gui/src/ota_core.h`).

Version numbers after this release: smaller changes get an index after the 7, `0.0.7.1-opds`, `0.0.7.2-opds` …, with the test builds `0.0.7.1-opds-alpha1`, `-alpha2` … before each; the next large step is `0.0.8-opds`. The program compares versions by their numbers from left to right, a missing number being 0, so `0.0.7-opds` < `0.0.7.1-opds-alpha1` < `0.0.7.1-opds` < `0.0.8-opds`.

The engine is CREngine 3.2.59-1 (official CoolReader, `dcc2d4c8`, 2026-07-20) instead of 3.1.2-52 (2014). Test builds: `0.0.6-17-67-opds-alpha1`, `-alpha2` (the font weight setting, the footnote hint in the packaged `fb2.css`), `-alpha3` (the settings review, the settings menus and the loading progress after the first run on InkPad 4), `-alpha4` (a window under the top window drawn over it, the manuals), `-alpha5` (the keyboard as the firmware one, the word list of the dictionary window, the screens of the lists turned with the arrows of the title, the rotation by the G-sensor, the terms of the Ukrainian translation), `-alpha6` (the wait icon of a layout and the input made during it), `-alpha7` (the reading position of a book inside an archive, the screen upside down at the start, the mark of the current chapter in the contents), `-alpha8` (the rotation after CoolReader was in the background, the second round of the speed work), `-alpha9` (the hyphenation dictionaries, the page shift of the touch menu), `-alpha10` (the list of the hyphenation dictionaries at the start), `-alpha11` (the remarks of a tester: "Back" to the settings, the tables of the text windows, their pages turned by a tap, the font of a book that names its own, the mark of the current value, the settings of the first start), `-alpha12` (the pages of a text window turned by the tap zones of the book), `-alpha13` (the text of a citation selected by touch), `-alpha14` (the buttons of the citation window in the skins with nine buttons), `-alpha15` (the list of citations: a new citation, a citation changed, the actions shown by a tap), `-alpha16` (the buttons of the citation window act at a tap, three faults of their steps, one menu item for the citations), `-alpha17` (the program stopped at *Edit citation*), `-alpha18` (the program update over the network). From here the versions are numbered `0.0.7-opds-alpha1`, `-alpha2` …, the release is `0.0.7-opds`: `0.0.7-opds-alpha1` (the screen *Debugging*; the first version published as a pre-release on GitHub and installed by the program update), `-alpha2` (the automatic check for a newer version at every start; not published), `-alpha3` (the card of a version: the install button, headings and lists, swipes, the notes in the language of the interface), `-alpha4` (the firmware library is scanned when the debugging is turned on or off), `-alpha5` (*Details* of the window about a newer version leads to the program update; the log of the previous run is kept).

The engine with its PocketBook port, the bundled libraries and the reliability changes of the frontend are taken from [dderugin/pocketbook-coolreader](https://github.com/dderugin/pocketbook-coolreader) at `8f592d51` (commits `9d969bb7`, `01403eee`, `3ab28e48`, `7a20f240`, `ebecbb7f`, `2c1e56da`, `dc91e9cd`) and two later fixes (`98fef7e0`, `f6a54727`). Not taken: its OTA update, dictionary downloads, settings menus, device table and its private curl.

### Added

- **Screen *Debugging*** (`PbDebug`, `cr3gui/src/pb_debug.cpp`, `pb_debug.h`; `CRSettingsMenu`, `cr3gui/src/settings.cpp`). The log of the program was turned on by a `crlog.ini` made on a computer in `system/share/cr3`, and turned off by deleting it there. *Settings → Debugging* does it on the device. Not run on a device.
  - *Debugging: On / Off*. On: `crlog.ini` is written (the log file `/mnt/ext1/cr3log.txt`, every line written at once) and the log starts at once, the way the program starts it (`InitCREngineLog`). Off: the log is stopped, `crlog.ini` and the log file are deleted.
  - *Log level: Info / Error*, kept in `cr3.pocketbook.log.level`; a log that is being written changes its level at once.
  - Turning the debugging on or off starts the scan of the firmware library (`pbRequestLibraryScan`, the same scan as after an OPDS download), so the library shows the new log file and no longer shows the deleted one. In `0.0.7-opds-alpha1` … `-alpha3` the library did not see the log file until the next scan of the firmware (`-alpha4`).
  - The log of the previous run is kept as `cr3log.prev.txt` (`InitCREngineLog`, `cr3gui/src/cr3main.cpp`, since `-alpha5`): the log file is started anew at every start of the program, so the lines of a fault were lost when the program was started again, and an update restarts it by itself. Turning the debugging off deletes that file too.
  - While the log is on, a row shows the log file and its size. A `crlog.ini` with the level `OFF` counts as off.
- **Program update over the network** (`PbOta`, `cr3gui/src/ota_update.cpp`, `ota_update.h`; `cr3gui/src/ota_core.h`; `web::request`, `cr3gui/src/web.cpp`; `data/common/install.sh`; `data/common/system/bin/cr3-pb.app`; `thirdparty/cjson`). The update code of the original port downloaded a build of the original repository and would have replaced this program with it, so its menu item was hidden. It is written anew for the releases of this repository on GitHub. Run on the PC only (see the last item); not run on a device.
  - *Settings → Program update* opens a screen, on devices with Wi-Fi. *Check for updates* asks GitHub now and turns Wi-Fi on when needed. *Choose a version* lists the versions: any of them can be installed, an older one or the installed one again too. *Check automatically* (on by default): at every start of the program, only when Wi-Fi is connected already (once a day at most in `0.0.6-17-67-opds-alpha18` and `0.0.7-opds-alpha1`: a version published after the check of the day was not offered until the next day, which looked like an update that does not work); a newer version is announced by a window with *Details* and *Not now*, and a version answered with *Not now* is not announced again. *Test versions*: alpha and beta versions (pre-releases of GitHub) are offered too; on by default in a test build.
  - The card of a version (`PbOta::showCard`; `OpdsItem::button`, `InfoLine::center`, `OpdsMenu::setSwipeTurnsScreens`, `cr3gui/src/opds/opdsmenu.cpp`; `ota::notesForLanguage`, `ota::parseNotes`). The first screen has a button, a dark bar with *Download and install* (*Install again*, *Go back to this version*), a grey line with the date, the size and how the version relates to the installed one, then the release notes; the next screens have the notes only. A heading of the notes is bold with a line above it, a list item has a bullet and its next lines start under its text. The screens are turned by a horizontal swipe or by the arrows of the title. The download starts only after a question with *Yes* / *No*. In `0.0.6-17-67-opds-alpha18` and `0.0.7-opds-alpha1` the card was rows of one plain font with the install row repeated on every screen: reported from InkPad 4 as "it looks like text, like rubbish on the screen", and the screens could not be turned by a finger.
  - *Details* of the window about a newer version leads to the program update as if it were opened from the settings (`PbOta::openOfferedCard`, `PB_OTA_CMD_OFFERED`, since `-alpha5`): the card is opened by a posted command, as a tap in the list of versions opens it, and leaves to the screen *Program update*. Reported from InkPad 4 with `0.0.7-opds-alpha3`: the card opened by *Details* straight over the book left to the book when *Download and install* was tapped, and nothing was downloaded; the same button of a card opened from the settings worked. The cause is not found in the code; the two ways now share their code and their state, and the log (INFO) has a line at every step of this way. Not run on a device.
  - The release notes are shown in the language of the interface. They are written in Russian; a section under the heading `## English` (`## Українська`) is the same text in that language. The notes of a release are written in English first, with the sections `## Русский` and `## Українська` (since `0.0.7-opds`). The Russian, Ukrainian and Belarusian interface gets the text before the first such heading, unless the notes have a section of its own language; any other language gets the English section. Notes without such sections are shown whole. Before, the English text followed the Russian one on the card.
  - The result of a check and the reason of a failed request are lines of the screen, not message windows. Seen on InkPad 4 (firmware 6.11) with the first build: `Message()` holds the program for its whole time, and the list drawn right after it never appeared, the screen kept the page of the book; the program gets the screen back (`EVT_ACTIVATE`) only after its handler returns. For the same reason what follows an answer in a question window (the card after *Details*, the download after *Yes*) is started by a timer half a second later.
  - Releases are read from `api.github.com/repos/pozhydaiev7/pocketbook-coolreader-opds/releases` with cJSON 1.7.18. A release is offered when its tag is a version (`v0.0.7-opds-alpha1`), it is not a draft and it has the package `*-pro5.zip`. Versions are compared by their numbers and then by the stage (alpha < beta < rc < release) with its number. Versions older than `0.0.6-17-67-opds-alpha18`, the first one with this update, are not offered: a device that got one could not be updated over the network again.
  - Before the download: the battery is at 20 % or charging, the free space is five sizes of the package. The package goes to `/mnt/ext1/latest.zip.part` and gets the name `latest.zip`, which the launcher installs, only after the checks: the size and the SHA-256 that GitHub lists, and the contents (the installer, the program, the list of files; nothing for `system/config` and `system/state`). A download that was cut off is deleted; before, it would have stayed as `latest.zip` and the launcher would have tried to install it.
  - The certificate of the server is checked with the root certificates of the firmware when they are found; when that check is refused, the request is made again without it, as the OPDS catalogs are read; the log (INFO) says which way a request went. On InkPad 4 (firmware 6.11) the check is accepted with `/ebrmain/share/ssl/certs/ca-certificates.crt`.
  - The installer no longer deletes `system/share/cr3`. It checks that the package was unpacked whole by its list of files (`system/share/cr3/package.files`, new, made by `updateReleases.sh`), moves the installed version aside (`system/share/cr3.old`), puts the new one in its place and moves the files of the user into it: the book cache, the fonts and every file the old package did not bring (`crlog.ini`, own skins). `system/config` and `system/state` (settings, history, statistics) are never opened. Files of the program itself are replaced: own styles and key maps belong to `system/config/cr3`.
  - The launcher brings the previous version back when the new one stops within 10 seconds without having shown its first screen (exit codes 1 and 2, "no book" and "the book cannot be opened", do not count), and removes the kept version after the new one has shown its first screen. A failed update is reported at the next start, and its version is not announced by the automatic check again.
  - `0.0.6-17-67-opds-alpha18` itself is installed by hand: the versions before it have no working update. The package now has `install.sh` and `package.version` in its root.
  - No menu item: `cr3.pocketbook.ota.url` in `cr3.ini` gives another address of the list of releases, for tests.
  - Run on the PC: the core without firmware calls (`bench-ng/ota/ota_test.sh`: the order of versions, the saved answer of GitHub with the releases 63 … 65, a made-up list with test versions and drafts, the release notes, SHA-256 against known values and against the package of release 65) and the installer with the launcher on a copy of the device folders (`bench-ng/ota/install_test.sh`: a good update, a version that does not start, a cut package, a package without its list or without one of its files, the exit code 2, a plain start, the restart mark).

### Fixed

- **Program stopped at *Edit citation*** (`CRCitesMenu::handleContextMenu`, `CRBookmarkMenu::handleContextMenu`, `cr3gui/src/bmkdlg.cpp`; `CRRecentBooksMenu::handleContextMenu`, `cr3gui/src/recentdlg.cpp`). Seen on InkPad 4 with `-alpha16`: `cr_sigaction(11)` in the log 70 ms after the citation window was opened for editing. The handler of the popup menu posts the chosen command, runs it and then resets the touch state through the window manager of the list. *Go to citation* and *Edit citation* close the list, which is deleted while the command runs, so the window manager was read from a deleted object. With *Go to* the freed memory was not used again in time; *Edit citation* opens and draws a window right there. The window manager is taken before the command is run. The handlers of the bookmark list and of the list of recent books had the same code (also in 0.0.6-17-66) and are changed the same way. The cause is taken from the log and the code; not run on a device. The log (INFO) now has a line before and after an action of the citation menu and a line when a citation is opened for editing.
- **Steps of the citation window by a paragraph and by a sentence** (`CiteSelection::shrinkUp`, `shrinkDown`, `phraseStep`, `cr3gui/src/citecore.h`; `CiteWindow::onCommand`, `cr3gui/src/citedlg.cpp`). Reported from InkPad 4 as "the buttons do nothing" and seen in its log. Also in 0.0.6-17-66.
  - *A−* with the Up arrow (the last paragraph leaves the selection) was refused when the selection started inside a paragraph, as the one the window opens with and any one made by touch do: the start was compared with the element of the previous paragraph, and a position inside an element is after it. The refused step moved the end to the end of its text node instead.
  - *C−* with the Up arrow on a whole paragraph of an EPUB removed one character. A text node there often ends with a space or a line break, and the position after it is the start of an empty sentence for the engine. A step by a sentence that passes only spaces and punctuation is now repeated, up to three times, until a word is passed.
  - *C−* with the Down arrow on a short selection (one word chosen by a long tap) moved the start behind the end: nothing was highlighted any more, the next steps moved the start further, and such a citation was saved. A step that would leave no text is refused, and a selection without text is not saved.
  - Run on the PC bench (`bench-ng/cite_edit_test.sh`): every button from a whole paragraph, from two paragraphs and from one word, on an EPUB and an FB2; each step either changes the text or is refused with the selection kept. Not run on a device.
- **Buttons of the citation window in the skins with nine buttons** (`CiteToolBar::roleOf`, `CiteWindow::onCommand`, `cr3gui/src/citedlg.cpp`). The skins `pb618fw5`, `pb631fw5`, `pb700fw5`, `pb740fw5` and `pbXfw5` list the nine buttons in the `[cite-toolbar]` section of their `keymaps.ini`, each with a command. The window took the role of a button by its id, which is its place only for the default buttons of `pb62x` and `pb626fw5`; the listed buttons have the ids 1 … 9, so every button had the role of its right neighbour. The command of *A*, *A+*, *A−*, *C+*, *C−* (`MCMD_SELECT`) was not handled at all. Reported from InkPad 4 and seen in its log: the five buttons did nothing, the Down arrow always moved the selection to the next paragraph, and the Up arrow saved the citation and closed the window. Since 0.0.6-17-63, in 0.0.6-17-66 too.
  - The role of a listed button is taken from its command (cancel, save, the two arrows; the buttons with `MCMD_SELECT` are *A*, *A+*, *A−*, *C+*, *C−* in their order), so the order of the buttons in a skin does not matter. The default buttons keep their roles by place.
  - `MCMD_SELECT` chooses the action the arrows apply, as a tap on a default button does.
  - After an arrow is tapped, the button of the chosen action is the current one again and stays highlighted.
  - The paragraph and sentence steps themselves were run on the PC bench with both engines (`bench-ng/cite_test.sh`) and work in this engine. The window is not run on a device yet.
- **"Back" from the reading statistics and the OPDS catalogs went to the book, not to the settings they were opened from** (`CRSettingsScreenItem`, `cr3gui/src/settings.cpp`; `PbStatsView::open`, `cr3gui/src/pb_statsview.cpp`; `OpdsBrowser::openCatalogs`, `cr3gui/src/opds/opdsbrowser.cpp`; `V3DocViewWin::showSettingsMenu`, `cr3gui/src/mainwnd.cpp`; `CRMenu::showItem`, `crengine/src/crgui.cpp`). An item of the settings menu closed the menu and posted its command, the screen was opened over the book. The two items now apply the settings changed in the menu and post the command with the parameter 1; the screen keeps that it was opened from the settings, its first row reads *Back to settings*, and its close command (the row, the Back key) opens the settings menu again at the page of the item, with the item selected. Inside an OPDS catalog *Back to the book* leaves to the book as before. Opened from the touch menu both screens work as before. Not run on a device.
- **Tables of the text windows: *Key functions*, *Book information*** (`def_view_css`, `CRViewDialog::showKeymapDialog`, `cr3gui/src/viewdlg.cpp`; `addPropLine`, `addInfoSection`, `V3DocViewWin::showAboutDialog`, `cr3gui/src/mainwnd.cpp`). The old engine drew a frame around every cell itself and gave the columns equal widths. CREngine 3.2 draws the borders the stylesheet asks for and sizes the columns by their text; the stylesheet of the windows asked for none, so the rows ran together and the columns changed their place from page to page. The stylesheet now sets the look: the table takes the whole width, the rows are separated by a thin line, the header row and the captions of the groups have a grey background; the columns are 40 % / 60 % in *Key functions* and 34 % / 66 % in *Book information*, where the names of the values are grey and are not hyphenated. Drawn on the PC bench to pictures (`bench-ng/dialogs`) with both engines, 1072 and 1404 px wide, font sizes 26 … 64. Not run on a device.
- **Pages of a text window could be turned only with the arrows of the title** (`CRViewDialog::onClientTouch`, `cr3gui/src/viewdlg.cpp`): the manual, *Key functions*, *Book information*. They are turned by the settings of the book window (*Control settings*): a tap or a long tap in a tap zone whose action is a page turn (one page or ten, the first or the last page) does the same in a text window, the zones being the same parts of the window; a zone with any other action (dictionary, menus, bookmarks, a link) does nothing there; a horizontal swipe turns the page if *Page turn swipes* is on. `-alpha11` had a fixed rule instead (back in the left third, forward in the rest). The window of the book and the dictionary window have their own handling and are not changed. Also in 0.0.6-17-66. Not run on a device.
- **Mark of the current value moved with the pages of a list** (`CRMenu::onCommand`, `cursorFollowsPage`, `crengine/src/crgui.cpp`, `crengine/include/crgui.h`). In a list of the values of a setting (the font faces) the selected row is the current value. When the list was turned, the selection went to the same row of the next page, as a cursor moved by keys does, and every page had a mark at a face that was not the current one. On a device with a touch screen (`CRMenu::setCursorFollowsPage`, set at the start by `QueryTouchpanel()`) the selection of such a list stays where it is: the mark is seen only on the page of the current value. Lists without a current value, and devices without a touch screen, work as before. Also in 0.0.6-17-66. Not run on a device.
- **Settings of the first start** (`V3DocViewWin::setDeviceDefaults`, `cr3gui/src/mainwnd.cpp`). With no saved value the engine took the font size at 2/3 of the list of sizes, 125 for the list 16…300 of this program, and two pages in the landscape orientation. The text size is now 1/28 of the shorter side of the screen (38 for 1072 × 1448, 50 for 1404 × 1872), and the landscape page is one. Saved settings are not changed. Also in 0.0.6-17-66.
- **List of the font sizes** (`DECL_DEF_CR_FONT_SIZES`, `cr3gui/src/settings.h`): after 200 it went on with 110 … 145 for the second time instead of 205 … 245.
- **Hyphenation dictionaries of 45 languages were not accepted** (`data/common/system/share/cr3/hyph/*.pattern`, `cr3gui/data/hyph/Greek.pattern`). CREngine 3.2 takes a `.pattern` file only with `title`, `lang`, `lefthyphenmin` and `righthyphenmin` in its `<HyphenationDescription>` tag; the files of the package had none ("Invalid/incomplete hyphenation dictionary" in the log, 26 dictionaries in the list instead of 71), and each of them was still read whole at every start. The `.pdb` dictionaries (Russian, Ukrainian, English and 20 more) were not affected.
  - Nine languages are in the CoolReader repository in the new format (`cr3gui/data/hyph` at `dcc2d4c8`): Dutch, Greek (modern, monotonic; the old file had the patterns of Ancient Greek), Bengali, Gujarati, Marathi, Panjabi, Tamil, Telugu, Pinyin. Their files are taken, under the file names of the package: the settings keep a dictionary by its file name.
  - The other 36 files got the tag with the title, the language tag and the limits of the TeX hyph-utf8 project, the source of these patterns (`hyphenmins` in the header of `hyph-<code>.tex`). The word boundary of a pattern, written `.` as in TeX, is the space both engines look for: such patterns matched nothing before, in 0.0.6-17-66 too.
  - `Esperanto.pattern`, `Norwegian.pattern` and `Indonesian.pattern` are in UTF-8 now (ISO 8859-3 and Windows-1252 before). The Esperanto file gave this engine 2939 patterns for its 2870 and wrong hyphenation (*bibl-i-ot-eko*); its letters written `^c`, `^g`, `^h`, `^j`, `^s`, `^u` are the letters themselves.
  - Checked on the PC bench (`bench-ng/hyph.sh`): with the old files the engine accepts 26 dictionaries and loads 3 of the 48 tested; with the new ones 71, and each of the 48 hyphenates with its own patterns. Two or three words of every language against 0.0.6-17-66: 28 of the 45 languages the same; 17 differ, by the limits (*raa-ma-tu-kogu* for *raa-ma-tu-ko-gu* in Estonian, right limit 3) or by the patterns that work now (Dutch *wa-ter-staats-in-ge-ni-eur* as the pattern file itself gives it, 0.0.6-17-66 has *wa-ter-staat-s-in-ge-ni-eur*; Serbian *раз-го-вор* for *ра-зго-вор*; Esperanto *uni-ver-si-ta-to* for *uni-ver-si-t-ato*). Not run on a device.
- **The dictionary chosen was not the one that hyphenated** (`alanDictionaryLangTag`, `HyphDictionaryList::open`, `crengine/src/hyphman.cpp`). This engine hyphenates with the first dictionary of the list that has the language tag of the chosen one, and the tag of a `.pdb` dictionary was the first two letters of its file name. With *Russian_EnUS* chosen the plain *Russian* hyphenated, so the English words of a Russian text were left whole; with *English_US* the British dictionary; with *Romanian* the dictionary *Roman*; one of *Polish* / *Portuguese* and of *Slovak* / *Slovenian* stood for both. Every `.pdb` dictionary has a tag of its own now. On the bench each of the 48 dictionaries tested is the one used when it is chosen, and *Russian_EnUS*, *Ukrain* and *English_US* give the hyphenation of 0.0.6-17-66. A dictionary of a language with its real code (`de` for German, where the tag was `Ge`) also turns on what the engine does for that language, its quotation marks among them.
- **Screen not following the device, and a broken landscape page, after CoolReader was in the background** (`CRPocketBookDocView::onUserEvent`, `syncCanvas`, `main_handler`, `cr3gui/src/cr3pocketbook.cpp`). Seen in the log of a device with `0.0.6-17-66-opds-beta7`, the code is the same here. The touch menu was opened in landscape, CoolReader went to the background for 7 s (its state was saved), and after that:
  - the G-sensor was not read any more. The polling is a weak timer that sets itself again each time it comes, and it did not come after the background. The screen did not follow the device until the end of the session: a portrait page was right only after a tap (with the sensor on the firmware turns the screen over, 0 ↔ 180, itself and sends nothing), landscape only when chosen by hand;
  - the firmware gave a portrait screen while the windows stayed laid out for landscape: the left part of the page with noise below it and the taps of a square, for 20 s, until an orientation was chosen by hand.

  Now, at every tap and key press and when CoolReader is shown or comes to the foreground, the windows are laid out for the screen the firmware gives (its size, or its orientation alone), and a polling timer that has not come for 6 s is started again. In the foreground again, the orientation the book was read in is set first. Made by that log; not run on a device.
- **Reading position of a book inside an archive** (`LVDocView::loadDocumentInt`, `loadDocumentWithHistory`, `adoptArchiveHistoryRecord`, `crengine/src/lvdocview.cpp`; `CRFileHistRecord::convertBookmarks`, `crengine/src/hist.cpp`). A book in a `.fb2.zip` opened at its beginning, though 0.0.6-17-66 had a reading position for it; 0.0.6-17-66, started again, still opened it at the old place. The history finds a book by its file name and size. For a book inside an archive 0.0.6-17-66 and older wrote the size of the book; this engine wrote the size of the archive, did not find the record and made a second one. A book that is not in an archive, and an EPUB, were found.
  - The size of the book is the key again.
  - A record made by `-alpha1` … `-alpha6` (the size of the archive) and the record of the older version become one. The one with the position further in the book is kept, as the record of an alpha started from the first page; of two equal ones, the one read later.
  - The pointers of the older engine are converted for such a book too. Its record is known only when the archive is opened, so a `.zip` with a record of the older engine under its name is parsed in the tree of the old version first, then again in the current one.
  - A bookmark whose pointer is not found in the book stays as it is and the rest is converted. Before, one such bookmark stopped the book from opening ("Cannot migrate reading positions").
  - Checked on the PC bench with both engines (`bench-ng/hist.sh`, `adopt.sh`): 0.0.6-17-66 saves a position in the middle of a `.fb2.zip`, a `.fb2` and an `.epub`, this engine opens each at the same text; both orders of two records give one record with the further position. Not run on a device.
- **Book upside down, or a page turned, right after the start** (`CRPocketBookDocView::onGSensorTimer`, `cr3gui/src/cr3pocketbook.cpp`). The first reading of the G-sensor after the start was taken for a turn of the device. With the sensor off the firmware gives the orientation it saw last: the screen was turned to it and stayed so until the first tap, when the device woke up and the next reading came; with a *Rotate* mode that turns pages by tilt a page was turned instead. The log of the device it was seen on: `G-sensor: enabled 0, firmware orientation 2`, then `the device is turned -1 -> 2` and `page turn by tilt: next page`. The first reading now only sets the position of the device when the sensor is off or the mode turns pages by tilt; with the sensor on, in the modes 360 and 180, the screen follows it as before. Made by that log; not run on a device.
- **Layout of the open book without a sign of work** (`V3DocViewWin::OnRenderStart`, `layoutWorkStarted`, `layoutProgress`, `OnRenderEnd`, `cr3gui/src/mainwnd.cpp`; `LVDocView::Render`, `crengine/src/lvdocview.cpp`). After a change of the font, its size, the spacing or the margins, and after a rotation, the book is laid out again; a big book takes many seconds, the screen stayed as it was, and the taps made meanwhile all worked when the layout was over. Checked on InkPad 4:
  - the wait icon is drawn when the engine starts to lay the book out again, if the last layout of this book took 0.7 s or more, or, before the first one, the book has 150 pages or more. A shorter layout gets no icon: drawing it would take longer than the layout;
  - a layout that started without the icon and goes on for 2 s gets it then. There is no progress gauge: redrawn during the layout it made the screen blink (tried in the first `-alpha6` build);
  - taps and key presses made during a layout with the icon, or one of 0.5 s and longer, are dropped (`pbStaleInput`, `main_handler`, `cr3gui/src/cr3pocketbook.cpp`): the firmware gives them when the layout is over, and those that come within half a second after the event that made the layout are not acted on, up to their release. The power key is not dropped;
  - `LVDocViewCallback` has `OnRenderStart()` and `OnRenderEnd()`, called by `LVDocView::Render()` around the check and the layout;
  - the log (INFO) has the time and the page count of every layout and the number of the dropped events.
- **A window under the top window was drawn over it** (`CRGUIWindowManager::update`, `updateWindow`, `crengine/src/crgui.cpp`): `lvRect::isRectInside()` of CREngine 3.2 accepts an empty rectangle, so the cover box of the window stack was never set, and every window marked for redrawing was drawn, covered or not. A tap in *Check dictionaries…* also marks the dictionary list under it (the count in *Selected dictionaries (N)*): that list was drawn over the checklist, with the one changed row of the checklist on top. The two tests treat an empty rectangle as the old engine did.
  - Looked for other changes of this kind between the engines: `lvtypes.h` has none; `LVPtrVector::remove()` now refuses an index equal to the count (the calls of the frontend are guarded); `lvstring.cpp`, compared function by function, differs in `atoi` overflow and `lStr_cmp` of null strings only.
- **Keyboard of CoolReader** (`cr3gui/src/pb_keyboard.cpp`): the keys were smaller than the keys of the firmware keyboard (13 in a row) and some letters had other places; Shift did not give the capital Ukrainian letters І, Ї, Є, Ґ and the Russian Ё. The layouts are the touch layouts of the firmware keyboard now, 11 keys in a row, with the capital letters listed on the Shift page; the page of digits and signs is gone, they are in the layouts.
- **Letter case of Cyrillic outside the Russian alphabet** (`lStr_uppercase`, `lStr_lowercase`, `lStr_capitalize`, `crengine/src/lvstring.cpp`): the engine built without utf8proc changed the case of а–я only. U+0400–U+040F / U+0450–U+045F (Ё, Є, І, Ї, Ў and others) and the pairs of U+048A–U+04BF, U+04D0–U+052F (Ґ and others) are added: a word of the book with such a capital letter is looked up in the dictionaries in lower case, the search in the book ignores the case of these letters.
- **Word list of the dictionary window** (`CRPbDictionaryMenu::fittingPageItems`, `getMaxItemSize`, `CRPbDictionaryView::draw`, `cr3gui/src/cr3pocketbook.cpp`): the list had at least the `min-item-count` rows of the skin, whether they fitted or not. In `pb700fw5` (9 rows, a window of 38% of the screen) the last row went out of the window: cut by the book page, drawn over a line of the book, or left there after the list was closed. The list has the rows that fit, they share the height of the window, and the window is drawn clipped to its rectangle.
- **Skin `pb700fw5`:** the dictionary window and its word list have the bottom line of the frame, as in `pb740fw5`.
- **Screens of the contents list, the OPDS catalog and the reading statistics** (`OpdsMenu::setScreens`, `drawTitleBar`, `isScrollEnabled`, `cr3gui/src/opds/opdsmenu.cpp`): a long list had a row at the bottom with *Back*, the page number and *Next*, while the title showed "1 / 1". The screens are turned with the arrows of the title now and the screen number is between them, as in the other menus; the bottom row and the empty rows above it are gone, a screen holds one more row. The catalog menu, which the middle of that row opened, is the second row of a catalog list (*Catalog menu*). A catalog that gives its list in parts counts one more screen while it has a next part.
- **Rotation by the G-sensor** (`cr3gui/src/cr3pocketbook.cpp`), reported from a device whose firmware sends `EVT_ORIENTATION`; the firmware of InkPad 4 does not, there the sensor is read on a timer. Not checked on that device:
  - an orientation chosen by hand jumped back in a second: the timer compared the screen with the position of the device all the time. The screen follows the device when the device is turned (`onGSensorTimer`, `_gsReported`); with *Rotate* = 360 an `EVT_ORIENTATION` that repeats the last one is not followed (`onOrientationEvent`). Seen on InkPad 4 (firmware 6.11): after an orientation is chosen by hand the screen stays in it and does not follow the device any more, the choice turns the auto orientation off; *Page orientation* has no item to turn it on again;
  - a turn to landscape by `EVT_ORIENTATION` waited for a tap: its 0.4 s pause was a weak timer, which does not run while the device sleeps. It is a hard timer (`onAutoRotation`);
  - a landscape page over noise on a portrait screen: the windows were laid out for the swapped size without asking the firmware. The orientation and the size are taken from the firmware after `SetOrientation` (`reconfigureToCanvas`), and the windows follow a canvas the firmware changed by itself (`syncCanvas`);
  - *Rotate* = 180 and the page turn by tilt did nothing where the firmware sends no events: the timer read the sensor only with *Rotate* = 360. It reads it in every mode and passes a turn of the device to `onAutoRotation`. The "FAST" tilt modes work as the "slow" ones where `ReadGSensor` gives no raw values (firmware 6.x);
  - the log (INFO) has a line for every turn of the device, every orientation chosen by hand and every page turned by tilt.
- **Ukrainian translation:** the strings of the fork follow the terms of the existing translation (*типовий*, *каталогу*, *торкніться*, *вкажіть*, *міжбуквений інтервал*, *за днями*); the same in the Ukrainian manual. *Catalog menu* is «Меню каталога» / «Меню каталогу»: it is a row of the list now.
- **Manual of an unlisted language:** the default path had `share/c3`, so a device language without a manual got "No manual"; the English manual is opened now (`InitDoc`, `cr3gui/src/cr3pocketbook.cpp`).
- **Settings menus** (`crengine/src/crgui.cpp`, `crengine/include/crgui.h`): the window framework that came with the engine carried dderugin's changes of the settings menus: a wide Back button drawn by the code and filled when pressed, a title as high as a row, a button that kept its pressed state. With our skins the Back button of a list was black and taps went to other rows (the checklist of the dictionaries). The menus work as in 0.0.6-17-66 again.
- **Loading progress over the wait icon:** the new engine reports every layout, so a rotation or a font size change showed the progress bar of the book loading with the wait icon. The progress is shown only while a book is loaded (`V3DocViewWin::OnFormatStart`, `OnFormatProgress`, `OnFormatEnd`).

### Changed

- **Buttons *A*, *A+*, *A−*, *C+*, *C−* of the citation window act at a tap** (`CiteWindow::onButtonTapped`, `cr3gui/src/citedlg.cpp`; `CiteSelection::selectWholeParagraphs`, `cr3gui/src/citecore.h`). A tap on one of them only chose the action for the arrows, and nothing changed on the page until an arrow was tapped. Now the tap also does the action once, at the end of the selection: *A+* adds the next paragraph, *A−* removes the last one, *C+* adds the next sentence, *C−* removes the last one; *A* makes the selection whole paragraphs (after a word was chosen by touch), or, if it is whole paragraphs already, selects the next paragraph. The arrows work as before: they move a bound of the selection in their direction with the action of the button tapped last. Not run on a device.
- **One item for the citations in the main menu** (`V3DocViewWin::showMainMenu`, `cr3gui/src/mainwnd.cpp`). The list *Citations* has the row of a new citation, so a main menu that has the list does not show *Cite selection dialog* as a second item. It is left out by the program, the `[mainMenuItems]` sections of the keymap files are not changed: every device has its own file and users have theirs. The command `MCMD_CITE` still works from a key and from a tap zone.
- **List of citations: a new citation, a citation changed, the actions shown by a tap** (`CRCitesMenu`, `cr3gui/src/bmkdlg.cpp`; `CiteWindow::startEditing`, `close`, `activate_cite`, `cr3gui/src/citedlg.cpp`, `citedlg.h`; `CiteSelection::setRange`, `cr3gui/src/citecore.h`; `LVDocView::updateRangeBookmark`, `setHiddenBookmark`, `crengine/src/lvdocview.cpp`). In the list *Citations* a tap went to the citation; a citation could be deleted only from a menu shown by a long tap, which nothing on the screen tells about; it could not be changed; and a new citation could be started from the list only while the book had none. Reported from InkPad 4: a citation saved by mistake could be neither deleted nor changed.
  - The first row of the list is always *Cite selection dialog* (the row of a new citation).
  - On a device with a touch screen a tap on a citation shows its actions: *Go to citation*, *Edit citation*, *Delete citation*. A long tap shows the same menu. On a device without a touch screen OK goes to the citation and a long press of OK shows the menu, as before.
  - *Edit citation* opens the citation window at the page of the citation with its text selected. The selection is changed there as that of a new citation (touch, buttons); *save* changes the citation in place, with its type, comment and place in the list, *cancel* leaves it as it was. The highlight of the edited citation in the text is hidden while the window is open, so that the selection alone shows what will be saved.
  - A citation window opened from the list (a new citation or an edited one) returns to the list when it is closed, and the page that was open before is restored. Opened from the main menu or by a key it closes to the book as before.
  - A deleted citation is saved to the history at once. Before, it was back after a failure of the program.
  - `CRCitesMenu::goToCitePage` took the selected row instead of the row it was given (the number keys 1 … 9 went to the citation under the cursor).
  - Not run on a device.
- **Text of a citation selected by touch** (`CiteWindow::onTouch`, `onTouchEvent`, `onPageTouch`, `dragSelectionTo`, `toPagePoint`, `cr3gui/src/citedlg.cpp`; `CiteSelection::wordAt`, `selectWords`, `moveBoundTo`, `cr3gui/src/citecore.h`). The citation window selected text only by the buttons of its toolbar, a paragraph or a sentence at a time; a touch on the page went to the book under the window and turned its page. The page above the toolbar belongs to the window now:
  - a drag from a word to a word selects the text between them, both words included; the selection follows the finger and is redrawn at most every 0.4 s;
  - a tap on a word moves a bound of the selection to it: a word before the selection becomes its first word, a word inside or after it its last word;
  - a long tap on a word selects that word alone;
  - the buttons work as before, on the selection made either way. A selection that goes on to the next page is still made with them (*A+*, *C+*).

  A word is the text between two spaces, with its punctuation. The page is drawn squeezed above the toolbar, and a touch point is converted to the point of the page. Also in 0.0.6-17-66, not changed there. Not run on a device.
- **Font of a book that names its own: the switch *Book fonts*** (`LVCssDeclaration::parse`, `LVStyleSheet::parse`, `crengine/src/lvstsheet.cpp`; `LVImportStylesheetParser::ParseUtf8`, `ldomDocument::applyDocumentStyleSheet`, `crengine/src/lvtinydom.cpp`; `setNodeStyle`, `crengine/src/lvrend.cpp`). Reported with an EPUB: the font face chosen in the settings changed nothing in the text. The log of the device shows why: the stylesheet of the book names `PT Serif`, and the firmware has a font of that name. *Document embedded fonts* turned off only kept the font files of the book from being loaded; the family named in its styles still won over the chosen face. Turned off, the switch now also drops `font-family` of the styles of the book (its stylesheets, `<style>`, `style=` attributes, the stylesheet inside an FB2), so the text is drawn with the chosen face; a declaration of the monospace family is kept. The stylesheets of the program are not touched. The Russian and Ukrainian names of the switch are *Шрифты книги* / *Шрифти книги*. It is on by default, as before: a book looks as its publisher made it. Also in 0.0.6-17-66, not changed there.
  - On the PC bench (`bench-ng/a11_step3.sh`, `a11_step5.sh`): in a test EPUB the paragraphs that name Arial by a class and by a `style=` attribute are drawn with the chosen face when the switch is off. Of the 9 test EPUBs the 5 that name fonts get other pages with it off (*War and Peace* from Flibusta 2418 → 2501 pages), the 4 that name none, and an FB2, stay the same bit for bit. With the switch on, the 931 pages of the 12 books are the same as before the change. Not run on a device.
- **Speed, second round.** PC bench `bench-ng/bench2.sh` with both engines and 11 real books: FB2 and EPUB from Flibusta, a Standard Ebooks edition, IDPF samples, Project Gutenberg; the stock settings, and font size 48 with tracking −10, weight 500, interline 85. 931 pages are the same bit for bit before and after. Not run on a device.
  - **Font loading** (`LVFreeTypeFontManager::GetFont`, `crengine/src/lvfont/lvfreetypefontman.cpp`): the table of the languages a typeface supports was built at the first load of every typeface, asking the font for every character of every language of the fontconfig data. Nothing in this program reads it, and `checkFontLangCompat()` fills it itself when asked. A device log has 210, 221 and 197 ms after the first load of Arial, DejaVu Sans and Noto Sans Arabic UI at the start (of the 688 ms of the stage "window and settings"), and 239 ms for Liberation Sans when the settings menu was opened. On the PC the first view takes 0.3 ms instead of 5.0.
  - **Style sheets of an EPUB** (`ldomDocument::getStyleSheetFileText`, `LVImportStylesheetParser`, `crengine/src/lvtinydom.cpp`): the text of a CSS file is read from the archive once for a book. It was read, unpacked and converted for every fragment that links it (393 times for one of the books) and again at every layout.
  - **Index of a node among its siblings** (`ldomNode::getChildIndex`): the search starts at the child found last. CSS rules with `+` and `:first-child` ask for the index of every node, and the search took k steps for the k-th child.
  - **Text of a node** (`ldomTextStorageChunk::getText32`): decoded from the storage without a copy of the stored bytes. `Utf8CharCount(str, len)` does not read the byte after the text.
  - On the PC: parsing of an EPUB 289 → 210 ms, 240 → 155 ms and 70 → 27 ms (*War and Peace* from Flibusta, its Standard Ebooks edition, an IDPF sample); layout after a font size change 238 → 162 ms and 208 → 147 ms for the same two books. FB2 changes little.
  - Against 0.0.6-17-66 on the same books: parsing was 10–60 % slower and is now equal or faster; pages are drawn as fast or faster; the layout of big books is still 10–35 % slower (the Bible of Project Gutenberg 86 ms, here 109), spread over the text formatter with no single place to fix.
- **List of the hyphenation dictionaries at the start** (`readPatternFileHeader`, `HyphDictionaryList::open`, `crengine/src/hyphman.cpp`): the title and the language tag of a `.pattern` file are read from its `<HyphenationDescription>` tag without the XML parser, in parts of 8 KB up to the end of the tag. The parser stopped at the first pattern, but before that `LVXMLParser::CheckFormat()` read a large part of every file to guess its encoding and checked it as UTF-8. With `-alpha9` on InkPad 4 the list of 45 pattern files took 162 ms of the start. On the PC 2.32 → 0.65 ms; the list (71 dictionaries: every id, title and tag) and the hyphenation of the test words are the same. A file whose tag is not found in its first 256 KB, has other characters than ASCII or lacks an attribute goes to the parser as before. Not run on a device.
- **Touch menu, the check of the direct page shift** (`CRPocketBookScreen::shiftCanvasUp`): it has failed on every device so far ("the firmware calls give other bytes"), and the log did not say where. The log has the number of differing bytes and rows and the first place. The rows the menu fills right after the shift are not compared any more. With that log from InkPad 4 (`-alpha8`): 278540 bytes differ, each by its low half only (`bb` for `b2`, `ff` for `f6`). The firmware calls go through a bitmap of the 16 grey levels of the screen and give every byte with its high half repeated; the place of every pixel is the same. A byte that differs this way counts as equal (`-alpha9`). A firmware that rounds another way fails the check as before and keeps its own calls. The shift took 90–140 ms of the 132–220 ms the menu needs to open. With `-alpha9` on InkPad 4 the check passes in portrait and in landscape ("canvas shift on", about 425000 bytes equal by the level only): the shift takes 4–6.5 ms and the menu opens in 45–56 ms. The first opening after a start and after every rotation makes the check with the firmware calls and takes 130–195 ms.
- **Contents:** the chapter of the open page is marked by a filled triangle instead of `>`, in the list (`PbTocList`, `OpdsItem::mark`, `drawRowMark`, `cr3gui/src/opds/opdsmenu.cpp`) and in the touch contents (`CRTocMenuItem`, `cr3gui/src/pb_toc.cpp`).
- **Manuals** (`data/common/system/share/cr3/manual`, `cr3gui/data/manual`): the Russian and Ukrainian manuals follow the current menus (font weight, hinting, letter spacing in justified lines, TOC page numbers, G-sensor, clear cache, reading menu icons) and describe the OPDS catalogs, the reading statistics, StarDict and XDXF dictionaries, *Selected dictionaries*, the dictionary settings and the search keyboard. `cr3-manual-en.fb2` is new: the same manual in English, without screenshots. `cr3gui/data/manual/cr3-manual-ru.fb2` was the manual of 2011; it is the packaged one now.
- **Translations:** Russian and Ukrainian texts of the two warnings about a failed save.
- **Engine:** `crengine/` is CREngine 3.2.59-1 with the PocketBook port of dderugin (`crengine/POCKETBOOK-PORT.txt`, `crengine/UPSTREAM.json`): the retained `crgui`/`crskin` window framework and `src/pocketbook_compat.cpp`. HarfBuzz, FriBidi, libunibreak, Zstd, NanoSVG and utf8proc are off (`crengine/include/crsetup.h`).
  - New in the engine against 3.1.2: the block layout of CSS (tables, floats, borders, margins), DOCX, ODT and FB3 books, footnotes at the bottom of the page by a CSS hint, hyphenation patterns by language.
  - The cache files of books made by the old engine are not used: a book is laid out again when it is opened for the first time. Reading positions and bookmarks are converted by the engine.
- **Build:** the pro5 target (`SDK_481`, gcc 4.8.1) builds the engine with `-std=gnu++11`. One binary for firmware 5 and 6, as before.
  - `tools/toolchain-arm-obreey-linux-gnueabi-pocketbook.cmake` takes the SDK path from its own folder and sets `CMAKE_SYSTEM_PROCESSOR`: libjpeg-turbo is built as a separate CMake project.
  - The pro4, pro2 and 360 targets of `make.sh` are not supported with this engine: their compilers have no C++11.
- **Bundled libraries** (`thirdparty/`, `tools/dependencies.cmake`): FreeType 2.15.0, libjpeg-turbo 3.2.0, libpng 1.6.59, zlib 1.3.2, private and static; `qimagescale` for the image scaler of the engine. FreeType is built without bzip2, HarfBuzz and Brotli. zlib of the firmware is not needed any more (`libz.so.1` is not in the list of the libraries of the binary).
  - libcurl of the firmware is still used. A private curl would need the OpenSSL of one firmware generation and would not start on the other.
- **Frontend strings:** `lString16`, `lChar16`, `L""` are `lString32`, `lChar32`, `U""`, as in the engine (47 files of `cr3gui/src`). Battery state, links, cover drawing, anti-aliasing and document loading calls follow the new engine.
- **Settings and reading history** are written through a temporary file and renamed, with a `.bak` copy of the previous file (`LVWriteFileAtomic`). A failed write shows one warning. The font size changed by a gesture is saved in the settings.
- **Clear cache** command: the cache is cleared by the engine (`ldomDocCache::clear()`), the cache file of the open book included. The new engine does not tell the frontend the cache folder and the file of the open book.
- **Font weight** (*Font settings*) is one item with the weights 300 to 900 (`font.face.base.weight` of the engine; 400 is *Normal*, 700 is *Bold*) instead of *Normal/Bold* and *Font embolding*. The old engine widened the strokes by a number of pixels, the new one by the weight.
  - Saved settings are converted once when they are loaded (`V3DocViewWin::convertFontWeight`): *Bold* gives 700, an embolding of e/8 px at the font size s gives 400 + e·800/s, the nearest weight of the menu is taken. An embolding of 0.75 at the size 48 becomes 500.
  - The saved `font.embolding` and `font.face.weight.embolden` stay in `cr3.ini` for the builds with the old engine.
- **Speed of the new engine**, checked on the PC bench (`C:\Temp\cr3-opds-build\bench-ng`): 720 pages of three books in four configurations are the same bit for bit before and after these changes.
  - **Page buffer copy** (`LVGrayDrawBuf::DrawTo`): the row copy of 0.0.6-17-66 and the full-copy shortcut. 3000 page drawings with their copies: 5255 ms before, 2173 ms after.
  - **Glyph cache:** found by a hash of the character code (`USE_GLYPHCACHE_HASHTABLE`), 2 MB (`GLYPH_CACHE_SIZE`); the list fixes of the global cache.
  - **Skin caches:** 64 images and 32 items, as in 0.0.6-17-66.
  - **Book parsing:** `ldomNode::initNodeStyle()` searched every element among the children of its parent for a debug message. The test is made in a debug build only: parsing and layout of a chapter of 6000 paragraphs 1606 ms for 30 runs before, 1372 ms after.
  - **Text drawing:** the glyph index of a character is looked up only for kerning.
  - Not needed in this engine, it has them: the cache of formatted paragraphs (256), the fix of the character flags in `measureText`, the early skip of blocks outside of the page in `DrawDocument`.
  - Tried and taken back: writing fully transparent and fully opaque glyph pixels without arithmetic in `blendBitmap_grayTo8bpp`. 2391 ms against 2137 ms on the PC, and gcc 4.8.1 makes NEON code of the original loop only.
- **Page margins** up to 350 px are kept (`LVDocView::propsUpdateDefaults`).
- **Settings review:** every item of the settings menus was compared with what the new engine reads. The engine did not read these PocketBook settings; they are connected again (`crengine/src/lvdocview.cpp`):
  - **Tracking** (`crengine.font.tracking`): a space after every character, in 1/1000 of the font height, added to the letter spacing of the text style (`LVRendSetFontTracking`, `crengine/src/lvrend.cpp`), so the text formatter measures, breaks, justifies and draws with it. It is a part of the hash of the layout settings of a cache file.
  - **Fallback font face:** it goes first in the list of the fallback fonts of the engine (`crengine.font.fallback.faces`).
  - **Font weight of the status line**, **Time format**, **Pages to the end of the chapter** and **Battery percent**: the page header follows them at once.
  - **Font hinting:** *Light* is removed from the menu; a saved *Light* becomes *Autohinting*, which works in the light mode in this engine.
  - **Interline space** 70% and 75%, **full screen update** every 9 and every 20 to 50 pages: the engine reset these values of the menu to the defaults.
  - **Space expanding percent** has no counterpart in the engine. The item is *Letter spacing in justified lines* now (`crengine.format.max.added.letter.spacing.percent`, 0 to 20%): the most the engine may add between the letters of a justified line instead of widening the spaces.
  - The defaults the old engine set for the PocketBook settings (standby, swipes, pinch zoom, system theme, touch TOC) are set again.
  - Checked and left as they are: font face, size, gamma, anti-aliasing, kerning, floating punctuation, space condensing, margins, pages in landscape, embedded styles and fonts, footnotes, preformatted text, image scaling, bookmark highlight, status line items, hyphenation, the style settings.

## 0.0.6-17-66-opds (not released)

Not released on its own: these changes, made on the old engine, are a part of 0.0.7-opds.

Speed review. Test builds: `0.0.6-17-66-opds-perf0` (stage timing only), `-beta1` (timing and the changes outside of the engine) `-beta2` (the engine changes), `-beta3` (the direct copy to the screen) and `-beta4` (all changes below).

Measured on InkPad 4 (743G), median of the page turns in the log: 145 ms with `-beta2` (text 43, `Stretch()` 88), 65 ms with `-beta3` (text 43, copy to the canvas 7.5).

The engine changes were checked on a PC: the engine was built for Linux before and after them, and 720 pages of three books in four configurations came out the same bit for bit, together with the position found for a tap and the text of the page.

### Changed

- **Skin caches** (`crengine/src/crskin.cpp`): 64 images and 32 skin items instead of 8. The touch menu draws 9 icons, so with 8 places every icon was read from the skin archive and decoded from PNG again each time the menu opened.
- **Reading statistics** are counted when the page has gone to the screen (`CRPocketBookScreen::flush`), not before it: the word count and the write to `cr3stats.txt` no longer delay the page. The records are the same.
- **Document buffers:** `DOC_BUFFER_SIZE` of the pro5 build is `0xA00000` (10 MB, the default of the engine) instead of 4 MB, so fewer chunks of a big book are packed and unpacked while it is read. Cache files stay compatible.
- **Glyph cache** of the pro5 build is 2 MB instead of 128 KB (`crengine/include/crsetup.h`).
- **Log:** without `crlog.ini` no log is created (it was written to `/dev/null` at the INFO level). `crengine.log.level` is read in any letter case.
- A tap looks for the text node under the finger only for the dictionary, a link and a long tap.
- The standby timer asks for the touch panel once, not on every event.
- **Page buffer copy** (`LVGrayDrawBuf::DrawTo`, `crengine/src/lvdrawbuf.cpp`): a row of a byte-per-pixel buffer is copied at once inside the clip rectangle. It was a loop with two clip tests for every pixel, run over the whole page twice at every page turn.
- **Text drawing** (`LVFreeTypeFace::DrawTextString`, `crengine/src/lvfntman.cpp`): the glyph index is looked up only when kerning is on; the second lookup of the glyph cache, whose result was thrown away, is removed.
- **Glyph cache of a font** (`LVFontLocalGlyphCache`): 256 short lists chosen by the character code instead of one list of all glyphs.
- **Page drawing** (`DrawDocument`, `crengine/src/lvrend.cpp`): a block outside of the page is skipped before its font and style are asked for. A chapter of thousands of paragraphs has them all as children of one block.
- **Cache of formatted paragraphs:** 128 instead of 32 (`crengine/src/lvtinydom.cpp`).
- **Glyph metrics** (`LVFreeTypeFace::getGlyphInfo`): the result is kept by the character code. The layout of italic text asked for the metrics of the same glyphs at every line start and end, and each request loaded and hinted the glyph again. The layout of a book with italics is about a third faster on the PC bench.
- **Page to the screen** (`CRPocketBookScreen::draw`, `cr3gui/src/cr3pocketbook.cpp`): the rows of the page are written to the screen canvas of the firmware directly, instead of the firmware call `Stretch()`. On InkPad 4 that call took 88 ms of the 145 ms a page turn is processed, twice the time of drawing the text.
  - The direct way is taken only when the canvas has one byte per pixel and the size of the page, and only after it has given the same bytes as `Stretch()` twice on this canvas. A canvas of another kind (a color screen, another firmware, an orientation the firmware turns itself) or one different byte leaves `Stretch()`, as before.
  - `cr3.pocketbook.direct.blit=0` in `cr3.ini` turns the direct way off.
  - The touch menu moves the page up on the canvas the same way, after one check against `BitmapFromScreen()` + `DrawBitmap()`, which took 90 ms of the 135 ms the menu needs to open.
  - The last pixel column of the screen is drawn now: `Draw4Bits()` left it black on a screen of an even width.
- **Background writing of the cache file** of a new book: slices of 150 ms with pauses of 450 ms instead of 500 and 1500. The share of time is the same, a tap waits a third of the former time at most.

### Fixed

- **A book downloaded from a catalog was missing on the home screen** right after exit, until the library was visited. The firmware adds a book to its list of the last opened books (`system/state/lastopen.txt`) only when it starts the reader for that book. CoolReader calls `AddLastOpen` and `FlushLastOpen` now when it opens a downloaded book itself (looked up at run time).
- `LVFreeTypeFace::measureText` wrote the flags of all characters after the fit point to one cell of the output array. No caller reads those cells today, so nothing changes on the screen.

### Added

- **Stage timing in the log** (`perf:` lines of the INFO level, written only with `crlog.ini`):
  - one line per event that reached the screen: page draw, statistics, battery, buffer compare, copy to the screen, screen update call;
  - the stages of the start: fonts, skin, settings, history, book;
  - book parsing and layout, every slice of the background cache writing;
  - the touch menu.

## 0.0.6-17-65-opds — 2026-11-10

Tested on InkPad 4 (743G) with firmware 6.11.1683, as the beta builds `0.0.6-17-65-opds-beta1` to `-beta7`.

### Added

- **StarDict dictionaries,** read by CoolReader itself (`cr3gui/src/pb_stardict.cpp`):
  - files: `.ifo`, `.idx` or `.idx.gz`, `.dict` or `.dict.dz` (dictzip with random access), `.syn`;
  - word forms from `.syn`: *домами* finds *дом*;
  - articles in plain text, HTML, Pango and XDXF markup, with bold, italic and colors kept;
  - a word that is not in the dictionary opens the list of the nearest words, as with `.dic`;
  - dictionaries are looked for in `system/dictionaries` (internal storage and SD card) and in its subfolders, at most 200;
  - an index is loaded on the first lookup and stays in memory until exit.
- **XDXF dictionaries** (`cr3gui/src/pb_xdxf.cpp`): plain `.xdxf` files of the XDXF 1 (visual) and XDXF 2 (logical) formats, in the same folders as the StarDict ones.
  - The dictionary name comes from `<full_name>`, `<full_title>` or `<title>`, otherwise from the file name (from the folder name for `dict.xdxf`).
  - Every `<k>` of an article is a key of it; a key with `<opt>` is found with and without the optional part.
  - The index is built on the first lookup and stays in memory; articles are read from the file when shown.
- **One list of dictionaries** for all kinds (`cr3gui/src/pb_dict.cpp`). StarDict and XDXF dictionaries have their type after the name, the PocketBook `.dic` ones have no mark. The chosen dictionary is saved as `dic:<name>`, `sd:<path>` or `xd:<path>`; a plain name saved by older versions still works.
- **Selected dictionaries:** the first row of the list of dictionaries.
  - A tap on a word and the search look the word up in several dictionaries of any kind.
  - The dictionaries are checked under *Check dictionaries…*, up to 5. With none checked, nothing is looked up and the window says that no dictionary is selected.
  - The articles of different dictionaries are separated by a line (`hr` in `dict.css`); each has a small subtitle with the dictionary name. A word found through a word form also names the dictionary word.
  - When no dictionary has the word, the list of the nearest words comes from the dictionary whose nearest word shares the longest beginning with it.
- **Reading statistics** (`cr3gui/src/pb_stats.cpp`, `pb_statsview.cpp`), opened from the new chart icon of the touch quick menu (pb740fw5, pb631fw5, pb626fw5) or from *Settings → Reading statistics*:
  - every page shown for 5 seconds or longer is written to `system/state/cr3/cr3stats.txt`, at most 2 minutes per page; standby and exit stop the clock;
  - book report: reading started and finished, reading days, pages read of the total, total time, estimated time to finish, average time per page and per day, time of each reading day;
  - period reports for today, this week, this month, this year, all time or dates typed in: pages and words with averages, books read and read to the end, total time, time by days and by books;
  - all books with their reading time.
- **Keyboard of CoolReader for the dictionary search** (`cr3gui/src/pb_keyboard.cpp`), used instead of the firmware keyboard on touch devices:
  - English, Russian and Ukrainian layouts (the layout key switches them, the last one is remembered); the keys are placed as on the firmware keyboard (`EN.kbd`, `RU.kbd`, `UA.kbd`): 5 rows of 11 keys, the digits in the first row, the signs and capital letters on the Shift page;
  - Shift for one character, space, backspace, cancel and OK; the word of the dictionary window is selected in the field and the first letter replaces it;
  - it follows the night mode of CoolReader; the firmware keyboard keeps its colors;
  - devices without a touch screen keep the firmware keyboard, whatever the setting says.
- **Dictionary settings** (*Settings → Dictionary settings*):
  - *Dictionary window*: away from the selected word, at the top or at the bottom (moved here from the display settings);
  - *Word search*: *With nearest words* (as before: a word that is not in the dictionary opens the list of the nearest words) or *Exact* (only the article of the word itself, in any letter case or through a StarDict word form; otherwise "word not found");
  - *Search keyboard*: the keyboard of CoolReader with the night mode or the firmware keyboard; shown on touch devices only.
- **Several OPDS catalogs** (*Settings → OPDS catalogs*):
  - Flibusta is always the first catalog: it cannot be renamed or deleted, its address can be changed (a mirror);
  - other catalogs are added with an address and a name, then renamed, readdressed or deleted on their card;
  - one catalog can be the default one: the catalog icon of the touch menu opens it, without a default catalog the icon shows the list;
  - *Other catalog…* in the catalog menu switches catalogs;
  - the catalogs are kept by number, `cr3.pocketbook.opds.catalog.<N>.name` / `.url` (0 is Flibusta) and `cr3.pocketbook.opds.default`; a catalog address set in an earlier version becomes a catalog of the list, or the Flibusta address when it is a Flibusta mirror.
- **Auto rotation by the G-sensor** for *Control settings → Rotate → 360°*. Firmware 6.11 sends no orientation events to CoolReader, so it asks for the orientation while the book is on the screen (twice a second on firmware 6.x, once a second from the raw sensor values): when the reader stands on a side edge (lying on one's side), the page turns by 90 degrees. Only CoolReader is rotated, the system orientation stays as it is.
  - Firmware 6.x: the orientation of the firmware (`GetGSensorOrientation`, looked up in `libinkview` at start; `ReadGSensor` returns -1 there). If the firmware sensor is off, CoolReader turns it on while it runs and off again at exit.
  - Earlier firmware: the raw sensor values (`ReadGSensor`).
  - Polling stops when the firmware sends orientation events itself.
- **Page numbers in the touch TOC:** *Display settings → Page numbers in TOC*. The classic *Chapter ……… 98* look, without separator lines between the rows.
- **Article pages in the dictionary window:**
  - a vertical swipe turns the page of the article or of the word list;
  - the title shows the page, for example *1/4*, when the article is longer than the window.
- **Ukrainian translation** of the interface and of the manual.
- **More FW5 touch skins** in the package: pb618fw5 (758×1024), pb700fw5 (1264×1680) and pbXfw5 (1404×1872, smaller fonts than pb740fw5). The pb626fw5 and pb631fw5 skins are replaced with their newer versions (pb631fw5 is now drawn for 1072×1448, with the nine-button cite toolbar). All of them have what pb740fw5 got in this version:
  - the catalog and statistics icons of the touch menu, drawn in the style of the skin (gray circle, plain, or black circle or square when pressed);
  - the `touch-toc-dots` menu for the TOC with page numbers and the plain lists;
  - dictionary window and word list titles tall enough for the larger toolbar buttons.
- **Default skin by screen size** when none is chosen: pb740fw5 from 1872 px, pb700fw5 from 1680 px, pb631fw5 above 1024 px, pb626fw5 above 800 px. pb618fw5 also uses the touch quick menu and the touch TOC.

### Changed

- **Old TOC mode** (*Use new TOC menu* off) is a plain touch list of chapters with indents and page numbers, which works with every skin. The firmware contents window used before crashes on firmware 6.11.
- **Rotate** is *360°* by default for new settings.
- **OPDS book description:** no separator lines between its rows.
- **Statistics screens:** the labels and the values are drawn in one font on one baseline (labels in gray); the report has no separator lines between rows, sections start with a line; the chart icon has the gray circle of the other icons of the row (pb740fw5, pb631fw5).
- **Navigation of the catalog and statistics screens:** the arrow at the caption and the Back key go one level up (from the catalog start page and the statistics menu, back to the book); the first row of every screen names where it goes back to; *Close catalog* is now *Back to the book*.
- **Dictionary window:**
  - its place is a setting, *Dictionary settings → Dictionary window*: away from the selected word (as before), at the top or at the bottom;
  - a vertical swipe no longer selects a word under the finger, so the window does not jump to the other half of the screen;
  - it follows the night mode (inverted display);
  - page keys and a horizontal swipe over the text turn the book page, the dictionary stays open;
  - the toolbar buttons are 1.5 times the image size, with taller titles in the FW5 touch skins;
  - a pressed button is drawn inverted until the finger is lifted, and the key cursor is not shown after a touch;
  - the word list shows no HTML tags or character entities;
  - `<br>` and `<font color>` in `.dic` articles are kept as line breaks and colors;
  - Lingvo DSL stress marks left in converted `.dic` articles (`прибл[']и[/']зно`, also with the apostrophe written as `&#x27;`) are removed from the article and the word list.
- **OPDS catalog:** its full-screen touch lists moved to `cr3gui/src/opds/opdsmenu.cpp` to be shared with the statistics screens and the contents. The unused `readingStats` stub is removed.
- **Package:** no `system/config` folder, so file associations on the device are kept.
- **Build:** `CMAKE_POLICY_DEFAULT_CMP0065=NEW` in `make.sh`. With CMake 3.4 and later the old policy linked the binary with `-rdynamic`; its exported symbols replaced those of `libinkview`, and the reader crashed at start. `gettext` is listed in the build dependencies.

### Fixed

- The old TOC mode crashed the reader on firmware 6.11.
- A dictionary chosen in the list of dictionaries was not applied when more than one dictionary was installed.
- Word list rows kept pointers into the firmware dictionary memory; they now keep copies.

### Known limits

- Firmware 6.11 keeps its own dictionaries in `/mnt/secure`, out of reach of other applications, and no longer has `OpenDictionaryView`. CoolReader reads `.dic` files from `system/dictionaries`, StarDict and XDXF dictionaries.
- The firmware on-screen keyboard (search in the book, OPDS, devices without a touch screen) keeps its colors in the night mode of CoolReader.
- XDXF dictionaries are read only as plain `.xdxf` files, not compressed.

## 0.0.6-17-64-opds — 2026-11-02

### Fixed

- **Crash on opening the catalog with skins without a touch TOC** (`default`, `pb62x`). The catalog used the `touch-toc` menu skin, which only the FW5 touch skins have. It now takes the first of `touch-toc`, `settings` and `main` that the current skin defines.
- **Book description flashed and disappeared.** It was a firmware dialog that the reader page repainted over as soon as the catalog closed. The description is now a catalog screen.

### Added

- **Book description screen:**
  - title and author in bold;
  - the book data with bold labels: genres from the catalog, and the *Year*, *Format*, *Language*, *Size*, *Series* lines that Flibusta appends;
  - the description in paragraphs.

  A tap returns to the book screen.
- **Downloaded books appear in the PocketBook library at once.** After a download the reader starts the firmware scanner (`/ebrmain/bin/scanner.app`) the way [inkshelf](https://github.com/N-Combinator/inkshelf) does it:
  - from a detached supervisor process that outlives the reader;
  - the scanner is stopped when it reports *Scan finished*, or after two minutes.

  Firmware without the scanner lists the book after its next scan, as before. `BookPreparing`/`BookReady` did not add the file on InkPad 4 with firmware 6.11.1683.
- **Genres** (`category`) in the OPDS parser.

## 0.0.6-17-63-opds — 2026-10-26

Based on blchinezu/pocketbook-coolreader 0.0.6-17-62.1.

### Added

- **OPDS catalog browser** (`cr3gui/src/opds`). Default catalog: Flibusta.
  - Opened from the touch quick menu icon or from *Settings → OPDS catalog*.
  - Catalog sections, search, two-line book lists with a pager row (*Back*, page number with the catalog menu, *Next*).
  - Next catalog pages are loaded on demand.
  - Book screen: description, *Download and open* in every format CoolReader reads (FB2.ZIP preferred), links to related books.
  - Books are downloaded with libcurl into `/mnt/ext1/Books/Flibusta`, checked (HTML error pages are rejected) and opened at once. The position of the current book is saved first.
  - Wi-Fi is connected on demand through the firmware.
  - The on-screen keyboard is opened from a placeholder window, so the reader stays in front after input.
- **Settings:**
  - *OPDS catalog* and *OPDS catalog address* (`cr3.pocketbook.opds.url`);
  - the download folder (`cr3.pocketbook.opds.dir`), set in `cr3.ini`.
- **Catalog icon** in the touch menu of the pb740fw5, pb631fw5 and pb626fw5 skins.
- **pb740fw5 skin** for 1404×1872 screens (from the 0.0.6-17-62.2 community build).
- **Cite toolbar:**
  - *Up* / *Down* buttons in skins with nine cite buttons;
  - all buttons work by touch.
- Page margin value 350.
- Host-side parser test with saved Flibusta feeds (`cr3gui/src/opds/test`).

### Changed

- **Firmware 6.11 support:**
  - libpng and libjpeg are linked statically from `thirdparty/` and are not exported (`-Wl,--exclude-libs,ALL`);
  - freetype is built without bzip2, png and harfbuzz;
  - the binary no longer needs `libpng12.so.0`, `libjpeg.so.8` or `libbz2.so.1.0`.
- **Launcher:**
  - exports `GLIBC_TUNABLES=glibc.rtld.execstack=2` for the 6.11 executable-stack restriction;
  - a syntax error in its crash-detection block is fixed.
- **Touch skins.** The touch quick menu and the new TOC are enabled for the FW5+ skins pb740fw5, pb700fw5, pbXfw5 and pb617fw5, in addition to pb626fw5 and pb631fw5.
- **High-density screens** (long side ≥ 1400 px): settings menu fonts, the touch menu page counter and the battery icon are scaled by 1.5.
- **Dictionary:**
  - touch selection picks the tapped entry;
  - the number of lines fits the window;
  - the exact-match lookup is disabled.
- **Network requests** (`web.cpp`):
  - connect and transfer timeouts;
  - HTTP status and curl errors are logged;
  - no signals are used.
- **Data files** from the community build: `keymaps.ini` (pro5), `dict.css` and the Russian manual.
- The *OTA update* settings item is hidden. It would replace this build with the upstream release.
- Russian translation of all new strings.
