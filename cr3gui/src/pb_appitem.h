/*
 * The item "CoolReader" of the Applications screen (applications/CoolReader.app): its title and its
 * icon.
 *
 * Firmware 6 lists the programs of that screen in system/config/desktop/view.json; a program of the
 * user has an entry "U_<name of the .app file>" in its object "applications", with the keys path,
 * title, icon and focused_icon, and is named in the list "apps" of a group of the screen
 * ("view" / "groups"; seen on InkPad 4, firmware 6.8, the file of version 8). Without the entry
 * the item is there all the same, with the icon the firmware gives every program it does not know.
 *
 * The program puts its entry in at its start when the file is there and reads as JSON, and leaves
 * the file alone otherwise (firmware 5 has no such file). Nothing else of the file changes.
 *
 * No part of the engine is used here, so a PC check builds this file alone with
 * -DPB_APPITEM_PC_TEST and cJSON.
 */
#ifndef PB_APPITEM_H_INCLUDED
#define PB_APPITEM_H_INCLUDED

/// What pbAppItemSetIn / pbAppItemRemoveIn did.
enum PbAppItem {
    PB_APP_ITEM_NO_FILE = 0,    ///< no such file: nothing to do
    PB_APP_ITEM_UNCHANGED,      ///< the entry is as it should be (or not there, for the removal)
    PB_APP_ITEM_WRITTEN,        ///< the file was written with the entry put in or taken out
    PB_APP_ITEM_FAILED          ///< the file is not JSON of the known form, or could not be written
};

/// The entry of the program put in the file viewFile, with the icons of the paths given.
int pbAppItemSetIn(const char * viewFile, const char * appPath, const char * title, const char * icon,
                   const char * focusedIcon);
/// The entry of the program taken out of the file.
int pbAppItemRemoveIn(const char * viewFile);

/// The same for the file of the reader: the entry of applications/CoolReader.app.
int pbAppItemSet();
int pbAppItemRemove();

#endif // PB_APPITEM_H_INCLUDED
