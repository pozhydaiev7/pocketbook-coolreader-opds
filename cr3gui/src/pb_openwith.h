/*
 * "Open with CoolReader": which files the reader offers this program for, and which it opens
 * with it by a tap.
 *
 * The reader decides that by its list system/config/extensions.cfg; a line is
 *     fb2:@FB2_file:1:first.app,second.app:ICON_FB2
 * The programs are those of the menu "Open with" of a file; the first one opens the file by a
 * tap. The firmware remembers no choice made in "Open with". The list of the user holds the lines
 * that differ from the list the firmware came with. A package does not carry it (up to 0.0.8.7 it
 * did, and the list of the package replaced that of the reader with the lines of other programs).
 *
 * The first start of the program on a reader puts it first for every kind of file it opens, once:
 * a file marks that it was done, and what the user chooses afterwards stays. "Reset" takes the
 * program out of every line, so that the reader is as it was before the program.
 *
 * The settings show what the list says (read at every start, whoever wrote it) and change the
 * lines of a group of extensions: this program is put first, last, or taken out; the other
 * programs of the lines and the other lines stay as they are.
 */
#ifndef PB_OPENWITH_H_INCLUDED
#define PB_OPENWITH_H_INCLUDED

enum PbOpenWith {
    PB_OPEN_WITH_NONE = 0,   ///< this program is not offered for the files
    PB_OPEN_WITH_LISTED,     ///< it is in "Open with", another program opens the files by a tap
    PB_OPEN_WITH_DEFAULT     ///< it opens the files by a tap
};

/// The kinds of files the program opens, each with its extensions (pb_openwith.cpp).
enum PbOpenWithGroup {
    PB_OPEN_GROUP_FB2 = 0,
    PB_OPEN_GROUP_EPUB,
    PB_OPEN_GROUP_MOBI,
    PB_OPEN_GROUP_DOC,
    PB_OPEN_GROUP_RTF,
    PB_OPEN_GROUP_TXT,
    PB_OPEN_GROUP_HTML,
    PB_OPEN_GROUP_CHM,
    PB_OPEN_GROUP_PDF,
    PB_OPEN_GROUP_DJVU,
    PB_OPEN_GROUP_COUNT
};

/// The property a group is shown by in the settings ("cr3.pocketbook.openwith.fb2" ...; PDF and
/// DjVu keep the names they had in their own folders).
const char * pbOpenWithProp(int group);
/// The name of a group for the settings and the log: "FB2", "MOBI, PRC, AZW" ...
const char * pbOpenWithName(int group);

/// What the lists say now for every group: PbOpenWith. The state of a group is that of its first
/// extension that has a line.
void pbOpenWithStatesOf(const char * userList, const char * firmwareList, int states[PB_OPEN_GROUP_COUNT]);
/// Changes the lines of the group in the list of the user. An extension neither list knows gets a
/// line only when the kind of the file and its icon are known here. The list is written as a new
/// file and renamed, and only when a line has changed. False when it could not be written.
bool pbOpenWithSetIn(const char * userList, const char * firmwareList, int group, int state);

/// What the first start did (pbOpenWithFirstStartIn).
enum PbOpenFirstStart {
    PB_OPEN_FIRST_DONE_BEFORE = 0,  ///< the marker is there: nothing is looked at
    PB_OPEN_FIRST_KEPT,             ///< the list (or the one the switch moved aside) names the program: left as it is
    PB_OPEN_FIRST_SET,              ///< the program was put first for all its kinds of files
    PB_OPEN_FIRST_FAILED            ///< the list or the marker could not be written; tried at the next start
};

/// The first start of the program on a reader, told by the marker file not being there. A list
/// that names the program (a reader set up by a package up to 0.0.8.7), or such a list moved
/// aside by the switch of the Applications screen (backupList), is the choice of the user and
/// stays. Otherwise the program is put first in the lines of all its groups.
int pbOpenWithFirstStartIn(const char * userList, const char * backupList, const char * firmwareList,
                           const char * marker);
/// Takes the program out of every line of the list of the user. A line with no program left and
/// a line that says what the list of the firmware says go; a list with no line left is removed.
/// The lines of other programs stay. False when the list could not be written.
bool pbOpenWithResetIn(const char * userList, const char * firmwareList);

/// The same for the lists of the reader.
void pbOpenWithStates(int states[PB_OPEN_GROUP_COUNT]);
bool pbOpenWithSet(int group, int state);
int pbOpenWithFirstStart();
bool pbOpenWithReset();
/// Tells the firmware that the list has changed, so that it reads it again without a restart.
void pbOpenWithNotify();

#endif // PB_OPENWITH_H_INCLUDED
