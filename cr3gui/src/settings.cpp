
// C++ Implementation: settings
//
// Description:
//
//
// Author: Vadim Lopatin <vadim.lopatin@coolreader.org>, (C) 2008
//
// Copyright: See COPYING file that comes with this distribution
//
//

#include "settings.h"
#include <vector>
#include <crgui.h>
#include "viewdlg.h"
#include "mainwnd.h"
//#include "fsmenu.h"
#ifdef CR_POCKETBOOK
#include "cr3pocketbook.h"
#include "pb_openwith.h"
#include "pb_notes.h"
#include "pb_filemgr.h"
#include "pb_paper.h"
#include "pb_color.h"
#include "pb_fontpick.h"
#include "fsmenu.h"
#include "pb_wifitransfer.h"
#ifdef CR3_PAGEDOC
#include "pb_pdfbook.h"
#endif
#endif
#include <inkview.h>
#ifdef POCKETBOOK_PRO
#include <inkplatform.h>
#include "ota_update.h"
#include "pb_keyboard.h"
#include "pb_kosync.h"
#endif

#include <cri18n.h>

#define CR3_ACTION_NONE "NONE"
#define CR3_ACTION_EXIT "EXIT"
#define CR3_ACTION_PAGE_DOWN "PAGE_DOWN"
#define CR3_ACTION_PAGE_DOWN_10 "PAGE_DOWN_10"
#define CR3_ACTION_PAGE_UP "PAGE_UP"
#define CR3_ACTION_PAGE_UP_10 "PAGE_UP_10"
// to the beginning of the next chapter and of the one before (a key had these actions, a tap
// zone had not; dderugin/pocketbook-coolreader has them for the zones since its commit a6d1d240)
#define CR3_ACTION_NEXT_CHAPTER "NEXT_CHAPTER"
#define CR3_ACTION_PREV_CHAPTER "PREV_CHAPTER"
#define CR3_ACTION_ZOOM_IN "ZOOM_IN"
#define CR3_ACTION_ZOOM_OUT "ZOOM_OUT"
#define CR3_ACTION_BOOKMARKS "BOOKMARKS"
#define CR3_ACTION_MAIN_MENU "MAIN_MENU"
#define CR3_ACTION_ABOUT "ABOUT"
#define CR3_ACTION_SEARCH "SEARCH"
#define CR3_ACTION_DICT "DICT"
#define CR3_ACTION_SETTINGS "SETTINGS"
#define CR3_ACTION_GO_PAGE "GO_PAGE"
#define CR3_ACTION_GO_LINK "GO_LINK"
#define CR3_ACTION_GO_FIRST "GO_FIRST"
#define CR3_ACTION_GO_LAST "GO_LAST"
#define CR3_ACTION_CITES "CITES"
#define CR3_ACTION_QUICK_MENU "QUICK_MENU"
#define CR3_ACTION_PB_MAIN_MENU "PB_MAIN_MENU"
#define CR3_ACTION_PB_CONTENTS "PB_CONTENTS"
#define CR3_ACTION_FONT_SIZE "FONT_SIZE"
#define CR3_ACTION_PB_FRONT_LIGHT "PB_FRONT_LIGHT"
#define CR3_ACTION_PB_FULL_UPDATE "PB_FULL_UPDATE"
#define CR3_ACTION_PB_INVERT_DISPLAY "PB_INVERT_DISPLAY"
#define CR3_ACTION_PB_STATUS_LINE "PB_STATUS_LINE"
#define CR3_ACTION_PB_SET_BOOKMARK "PB_SET_BOOKMARK"
#define CR3_ACTION_PB_UNSET_BOOKMARK "PB_UNSET_BOOKMARK"
#define CR3_ACTION_PB_ENTER_STANDBY "PB_ENTER_STANDBY"
#ifdef POCKETBOOK_PRO
#define CR3_ACTION_PB_TASK_MANAGER "PB_TASK_MANAGER"
#ifndef POCKETBOOK_PRO_PRO2
#define CR3_ACTION_PB_SYSTEM_PANEL "PB_SYSTEM_PANEL"
#endif
#define CR3_ACTION_PB_LOCK_DEVICE "PB_LOCK_DEVICE"
#define CR3_ACTION_PB_OTA_UPDATE "PB_OTA_UPDATE"
#define CR3_ACTION_PB_OTA_UPDATE_DEV "PB_OTA_UPDATE_DEV"
#define CR3_ACTION_PB_CLEAR_CACHE "PB_CLEAR_CACHE"
// the position sync of KOReader: the place of the open book sent, taken (pb_kosync.h)
#define CR3_ACTION_PB_KOSYNC_PUSH "PB_KOSYNC_PUSH"
#define CR3_ACTION_PB_KOSYNC_PULL "PB_KOSYNC_PULL"
#ifdef POCKETBOOK_PRO_FW5
#define CR3_ACTION_PB_OPEN_SYSTEM_PANEL "PB_OPEN_SYSTEM_PANEL"
#define CR3_ACTION_PB_FRONT_LIGHT_TOGGLE "PB_FRONT_LIGHT_TOGGLE"
#endif
#endif
// the items of the main menu of the keymaps that were no action of the list: with them every
// item of the main menu can be chosen in its settings (and put on a tap zone)
#define CR3_ACTION_RECENT_BOOKS "RECENT_BOOKS"
#define CR3_ACTION_CITES_LIST "CITES_LIST"
#define CR3_ACTION_ALL_CITES "ALL_CITES"
#define CR3_ACTION_HELP "HELP"
#define CR3_ACTION_HELP_KEYS "HELP_KEYS"
#define CR3_ACTION_SAVE_HISTORY "SAVE_HISTORY"
#define CR3_ACTION_SAVE_TO_CACHE "SAVE_TO_CACHE"
#define CR3_ACTION_PB_PDF_PAGES "PB_PDF_PAGES"
#define CR3_ACTION_PB_PAGE_VIEW "PB_PAGE_VIEW"
#define CR3_ACTION_PB_PAGE_PICTURE "PB_PAGE_PICTURE"
#define CR3_ACTION_PB_FILE_MANAGER "PB_FILE_MANAGER"

extern lString32 pbSkinFileName;
extern bool useDeveloperFeatures;

typedef struct {
    const char * action_id;
    const int commandId;
    const int commandParam;
} action_def_t;

static const action_def_t availableActions[] = {
    { CR3_ACTION_NONE, 0, 0 },
    { CR3_ACTION_EXIT, MCMD_QUIT, 0 },
    { CR3_ACTION_PAGE_DOWN, DCMD_PAGEDOWN, 1 },
    { CR3_ACTION_PAGE_DOWN_10, DCMD_PAGEDOWN, 10 },
    { CR3_ACTION_PAGE_UP, DCMD_PAGEUP, 1 },
    { CR3_ACTION_PAGE_UP_10, DCMD_PAGEUP, 10 },
    { CR3_ACTION_NEXT_CHAPTER, DCMD_MOVE_BY_CHAPTER, 1 },
    { CR3_ACTION_PREV_CHAPTER, DCMD_MOVE_BY_CHAPTER, -1 },
    { CR3_ACTION_ZOOM_IN, DCMD_ZOOM_IN, 0 },
    { CR3_ACTION_ZOOM_OUT, DCMD_ZOOM_OUT, 0 },
    { CR3_ACTION_BOOKMARKS, MCMD_BOOKMARK_LIST, 0 },
    { CR3_ACTION_MAIN_MENU, MCMD_MAIN_MENU, 0 },
    { CR3_ACTION_ABOUT, MCMD_ABOUT, 0 },
    { CR3_ACTION_SEARCH, MCMD_SEARCH, 0 },
    { CR3_ACTION_DICT, MCMD_DICT, 0 },
    { CR3_ACTION_SETTINGS, MCMD_SETTINGS, 0 },
    { CR3_ACTION_GO_PAGE, MCMD_GO_PAGE, 0 },
    { CR3_ACTION_GO_LINK, MCMD_GO_LINK, 0 },
    { CR3_ACTION_GO_FIRST, DCMD_BEGIN, 0 },
    { CR3_ACTION_GO_LAST, DCMD_END, 0 },
    { CR3_ACTION_CITES, MCMD_CITE, 0 },
    { CR3_ACTION_FONT_SIZE, MCMD_SETTINGS_FONTSIZE, 0 },
    { CR3_ACTION_RECENT_BOOKS, MCMD_RECENT_BOOK_LIST, 0 },
    { CR3_ACTION_HELP, MCMD_HELP, 0 },
    { CR3_ACTION_HELP_KEYS, MCMD_HELP_KEYS, 0 },
    { CR3_ACTION_SAVE_HISTORY, DCMD_SAVE_HISTORY, 0 },
    { CR3_ACTION_SAVE_TO_CACHE, DCMD_SAVE_TO_CACHE, 0 },
#ifdef CR_POCKETBOOK
    { CR3_ACTION_CITES_LIST, MCMD_CITES_LIST, 0 },
    { CR3_ACTION_ALL_CITES, PB_CMD_ALL_QUOTES, 0 },
#ifdef CR3_PAGEDOC
    // a PDF or a DjVu: from the book to its pages and back (a tester: the long press of "Menu"
    // was the only way, and the PB700 Era has no such key)
    { CR3_ACTION_PB_PDF_PAGES, PB_CMD_PDF_PAGES, 0 },
    { CR3_ACTION_PB_PAGE_VIEW, PB_CMD_PAGE_VIEW, 0 },
    { CR3_ACTION_PB_PAGE_PICTURE, PB_CMD_PAGE_PICTURE, 0 },
#endif
    { CR3_ACTION_PB_FILE_MANAGER, PB_CMD_FILE_MANAGER, 0 },
    { CR3_ACTION_QUICK_MENU, PB_QUICK_MENU, 0 },
    { CR3_ACTION_PB_MAIN_MENU, PB_CMD_MAIN_MENU, 0 },
    { CR3_ACTION_PB_CONTENTS, PB_CMD_CONTENTS, 0 },
    { CR3_ACTION_PB_FRONT_LIGHT, PB_CMD_FRONT_LIGHT, 0 },
    { CR3_ACTION_PB_FULL_UPDATE, PB_CMD_FULL_UPDATE, 0 },
    { CR3_ACTION_PB_INVERT_DISPLAY, PB_CMD_INVERT_DISPLAY, 0 },
    { CR3_ACTION_PB_STATUS_LINE, PB_CMD_STATUS_LINE, 0 },
    { CR3_ACTION_PB_SET_BOOKMARK, PB_CMD_SET_BOOKMARK, 0 },
    { CR3_ACTION_PB_UNSET_BOOKMARK, PB_CMD_UNSET_BOOKMARK, 0 },
    { CR3_ACTION_PB_ENTER_STANDBY, PB_CMD_ENTER_STANDBY, 0 },
    #ifdef POCKETBOOK_PRO
    { CR3_ACTION_PB_TASK_MANAGER, PB_CMD_TASK_MANAGER, 0 },
    #ifndef POCKETBOOK_PRO_PRO2
    { CR3_ACTION_PB_SYSTEM_PANEL, PB_CMD_SYSTEM_PANEL, 0 },
    #endif
    { CR3_ACTION_PB_LOCK_DEVICE, PB_CMD_LOCK_DEVICE, 0 },
    #if PB_OTA_ENABLED
    { CR3_ACTION_PB_OTA_UPDATE, PB_CMD_OTA_UPDATE, 0 },
    #endif
    { CR3_ACTION_PB_KOSYNC_PUSH, PB_CMD_KOSYNC_PUSH, 0 },
    { CR3_ACTION_PB_KOSYNC_PULL, PB_CMD_KOSYNC_PULL, 0 },
    // { CR3_ACTION_PB_OTA_UPDATE_DEV, PB_CMD_OTA_UPDATE_DEV, 0 },
    #ifdef POCKETBOOK_PRO_FW5
    { CR3_ACTION_PB_OPEN_SYSTEM_PANEL, PB_CMD_OPEN_SYSTEM_PANEL, 0 },
    { CR3_ACTION_PB_FRONT_LIGHT_TOGGLE, PB_CMD_FRONT_LIGHT_TOGGLE, 0 },
    #endif
    #endif
#endif
    { NULL, 0, 0 }
};

static const char* default_actions_short[] = {
    CR3_ACTION_GO_LINK, CR3_ACTION_DICT, CR3_ACTION_NONE,
    CR3_ACTION_PAGE_UP, CR3_ACTION_QUICK_MENU, CR3_ACTION_PAGE_DOWN,
    CR3_ACTION_CITES, CR3_ACTION_BOOKMARKS, CR3_ACTION_NONE
};

static const char* default_actions_long[] = {
    CR3_ACTION_NONE, CR3_ACTION_NONE, CR3_ACTION_NONE,
    CR3_ACTION_PAGE_UP_10, CR3_ACTION_MAIN_MENU, CR3_ACTION_PAGE_DOWN_10,
    CR3_ACTION_NONE, CR3_ACTION_NONE, CR3_ACTION_NONE
};

class CRControlsMenu;
class CRControlsMenuItem : public CRMenuItem
{
private:
    int _key;
    int _flags;
    int _command;
    int _params;
    CRControlsMenu * _controlsMenu;
    lString32 _settingKey;
    int _defCommand;
    int _defParams;
public:
    bool getCommand( int & cmd, int & params )
    {
        lString32 v = _menu->getProps()->getStringDef(LCSTR(_settingKey), "");
        cmd = _defCommand;
        params = _defParams;
        return splitIntegerList( v, lString32(","), cmd, params );
   }
    /// submenu for options dialog support
    virtual lString32 getSubmenuValue()
    {
        int cmd;
        int params;
        bool isSet = getCommand( cmd, params );
        if(isSet) {
            lString32 res = Utf8ToUnicode(lString8(getCommandName( cmd, params )));
            // TODO: use default flag
            return res;
        }
        return lString32::empty_str;
    }
    /// called on item selection
    virtual int onSelect();
    CRControlsMenuItem( CRControlsMenu * menu, int id, int key, int flags, const CRGUIAccelerator * defAcc );
    virtual void Draw( LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected );
};

class CRControlsMenu : public CRFullScreenMenu
{
    lString32 _accelTableId;
    CRGUIAcceleratorTableRef _baseAccs;
    CRGUIAcceleratorTableRef _overrideCommands;
    lString32 _settingKey;
public:
    CRPropRef getProps() { return _props; }
    lString32 getSettingKey( int key, int flags )
    {
        lString32 res = _settingKey;
        if ( key!=0 )
            res << "." << fmt::decimal(key) << "." << fmt::decimal(flags);
        return res;
    }
    lString32 getSettingLabel( int key, int flags )
    {
        return lString32(getKeyName(key, flags));
    }
    CRMenu * createCommandsMenu(int key, int flags)
    {
        lString32 label = getSettingLabel( key, flags ) + " - " + lString32(_("choose command"));
        lString32 keyid = getSettingKey( key, flags );
        CRMenu * menu = new CRMenu(_wm, this, _id, label, LVImageSourceRef(), LVFontRef(), LVFontRef(), _props, LCSTR(keyid), 8);
        for ( int i=0; i<_overrideCommands->length(); i++ ) {
            const CRGUIAccelerator * acc = _overrideCommands->get(i);
            lString32 cmdLabel = lString32( getCommandName(acc->commandId, acc->commandParam) );
            lString32 cmdValue = lString32::itoa(acc->commandId) << "," << lString32::itoa(acc->commandParam);
            CRMenuItem * item = new CRMenuItem( menu, i, cmdLabel, LVImageSourceRef(), LVFontRef(), cmdValue.c_str());
            menu->addItem(item);
        }
        menu->setAccelerators( getAccelerators() );
        menu->setSkinName(lString32("#settings"));
        menu->setValueFont(_valueFont);
        menu->setFullscreen(true);
        menu->reconfigure( 0 );
        return menu;
    }
    CRControlsMenu(CRMenu * baseMenu, int id, CRPropRef props, lString32 accelTableId, int numItems, lvRect & rc)
    : CRFullScreenMenu( baseMenu->getWindowManager(), id, lString32(_("Controls")), numItems, rc )
    {
        _menu = baseMenu;
        _props = props;
        _baseAccs = _wm->getAccTables().get( accelTableId );
        if (_baseAccs.isNull()) {
            CRLog::error("CRControlsMenu: No accelerators %s", LCSTR(_accelTableId) );
        }
        _accelTableId = accelTableId;
        CRGUIAcceleratorTableRef _overrideKeys = _wm->getAccTables().get( accelTableId + "-override-keys" );
        if ( _overrideKeys.isNull() ) {
            CRLog::error("CRControlsMenu: No table of allowed keys for override accelerators %s", LCSTR(_accelTableId) );
            return;
        }
        _overrideCommands = _wm->getAccTables().get( accelTableId + "-override-commands" );
        if ( _overrideCommands.isNull() ) {
            CRLog::error("CRControlsMenu: No table of allowed commands to override accelerators %s", LCSTR(_accelTableId) );
            return;
        }
        _settingKey = lString32("keymap.") + _accelTableId;
        for ( int i=0; i<_overrideKeys->length(); i++ ) {
            const CRGUIAccelerator * acc = _overrideKeys->get(i);
            CRControlsMenuItem * item = new CRControlsMenuItem(this, i, acc->keyCode, acc->keyFlags,
                         _baseAccs->findKeyAccelerator( acc->keyCode, acc->keyFlags ) );
            addItem(item);
        }
    }

    virtual bool onCommand( int command, int params )
    {
        switch ( command ) {
        case mm_Controls:
            return true;
        default:
            return CRMenu::onCommand( command, params );
        }
    }
};

/// called on item selection
int CRControlsMenuItem::onSelect()
{
    CRMenu * menu = _controlsMenu->createCommandsMenu(_key, _flags);
    _menu->getWindowManager()->activateWindow(menu);
    return 1;
}

// An item of the settings menu that opens a screen (the OPDS catalogs, the reading statistics)
// the user comes back from to the settings. The settings changed in the menu are applied first
// (the command of the menu itself), then the command of the item goes with the parameter 1:
// "opened from the settings", so that "Back" on that screen opens the settings again.
// The item may stand in a submenu of the settings (the font items of "Font settings"): the
// command that applies the settings is the one of the top level menu, and the settings are
// opened again at the submenu of the item (V3DocViewWin::showSettingsMenu).
class CRSettingsScreenItem : public CRMenuItem
{
public:
    CRSettingsScreenItem( CRMenu * menu, int id, const char * label )
    : CRMenuItem( menu, id, label, LVImageSourceRef(), LVFontRef() )
    {
    }
    /// called on item selection
    virtual int onSelect()
    {
        _menu->getWindowManager()->postCommand( _menu->getRootMenu()->getId(), 0 );
        _menu->closeAllMenu( getId(), 1 );
        return 1;
    }
};

#ifdef CR_POCKETBOOK
// Such an item for a setting chosen on a screen of its own (the font face, the font size and the
// font weight, chosen by a sample: pb_fontpick.h). The value of the setting is shown in the menu
// as the value of any other item is.
class CRSettingsPickItem : public CRSettingsScreenItem
{
    CRPropRef _props;
    lString8 _propName;
    bool _weight;
public:
    CRSettingsPickItem( CRMenu * menu, int id, const char * label, const char * imageId, CRPropRef props,
                        const char * propName, bool weight = false )
    : CRSettingsScreenItem( menu, id, label ), _props( props ), _propName( propName ), _weight( weight )
    {
        _imageId = lString32( imageId );
    }
    virtual lString32 getSubmenuValue()
    {
        lString32 value = _props->getStringDef( _propName.c_str(), "" );
        if ( _weight ) {
            // the names of the item "Font weight"
            if ( value == "400" )
                return lString32( _("Normal") );
            if ( value == "700" )
                return lString32( _("Bold") );
        }
        return value;
    }
    /// An item that is not a submenu draws as its value what follows a tab in its label
    /// (CRMenuItem::Draw): the value of the setting is put there while the item is drawn.
    virtual void Draw( LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected )
    {
        lString32 label = _label;
        lString32 value = getSubmenuValue();
        if ( !value.empty() )
            _label = label + cs32("\t") + value;
        CRSettingsScreenItem::Draw( buf, rc, skin, valueSkin, selected );
        _label = label;
    }
};

// The background of the pages, chosen on such a screen (pb_paperpick.h): its value is the name of the picture.
class CRSettingsPaperItem : public CRSettingsPickItem
{
    CRPropRef _all;
public:
    CRSettingsPaperItem( CRMenu * menu, int id, const char * label, const char * imageId, CRPropRef props )
    : CRSettingsPickItem( menu, id, label, imageId, props, PROP_BACKGROUND_IMAGE ), _all( props )
    {
    }
    virtual lString32 getSubmenuValue()
    {
        return pbPaperLabel( _all->getStringDef( PROP_BACKGROUND_IMAGE, "" ) );
    }
};
// The color of the text (pb_fontpick.h), its value is the name of the color.
class CRSettingsColorItem : public CRSettingsPickItem
{
    CRPropRef _all;
public:
    CRSettingsColorItem( CRMenu * menu, int id, const char * label, const char * imageId, CRPropRef props )
    : CRSettingsPickItem( menu, id, label, imageId, props, PROP_FONT_COLOR ), _all( props )
    {
    }
    virtual lString32 getSubmenuValue()
    {
        return PbFontPick::colorLabel( _all );
    }
};
#endif

class CRActionsMenu : public CRFullScreenMenu
{
public:
    CRActionsMenu(CRMenu * baseMenu, CRPropRef props, lvRect &rc)
    : CRFullScreenMenu( baseMenu->getWindowManager(), 0, lString32(), 8, rc )
    {
        _menu = baseMenu;
        _props = props;
    }
    void setPropertyName(lString32 propertyName)
    {
        _propName = propertyName;
    }
};

class CRTapZoneSettings : public CRFullScreenMenu
{
private:
    const char *_propertyName;
    int x0,x1,x2,x3;
protected:
    CRPropRef _props;
    CRActionsMenu *_actionsMenu;
    virtual void drawClient();
    const char * getActionName(int index);
    int getActionIndex(const char *actionId);
    lString32 getActionNameForTapZone(int tapZone);
    void drawTapZonesRow(LVDrawBuf & buf, CRRectSkinRef clientSkin, int row,
                         int rowStart, int rowEnd);
public:
    CRTapZoneSettings(CRMenu * parentMenu, int id, const lString32 & label, CRPropRef props,
                      const char *propName, lvRect & rc) :
        CRFullScreenMenu( parentMenu->getWindowManager(), id,  label, 1, rc ),
        _propertyName(propName), _props(props)
    {
        setSkinName(lString32("#tapSettings"));
        setAccelerators(parentMenu->getAccelerators());
        // (no item of the settings menu: it is told that it stands in the same window)
        if (parentMenu->isPanel())
            setPanel(false);
        _actionsMenu = new CRActionsMenu(this, _props, rc);
        for ( int i=0; availableActions[i].action_id; i++ ) {

            #ifdef CR_POCKETBOOK
            if( strcmp(availableActions[i].action_id, CR3_ACTION_PB_FRONT_LIGHT) == 0 &&
                !isFrontLightSupported() )
                continue;
            #ifdef POCKETBOOK_PRO
            if( strcmp(availableActions[i].action_id, CR3_ACTION_PB_TASK_MANAGER) == 0 &&
                !isTaskManagerSupported() )
                continue;
            #endif
            #endif

            lString8 label( getActionName(i) );
            lString8 propertyValue( availableActions[i].action_id);
            _actionsMenu->addItem( new CRMenuItem(_actionsMenu, i,
                                                  label.c_str(),
                                                  LVImageSourceRef(), LVFontRef(),
                                                  Utf8ToUnicode( propertyValue ).c_str()) );
        }
        _actionsMenu->setAccelerators( parentMenu->getAccelerators() );
        _actionsMenu->setSkinName(lString32("#settings"));
        _actionsMenu->reconfigure( 0 );
    }

    virtual bool onCommand( int command, int params)
    {
        switch (command) {
        case MCMD_CANCEL:
            closeMenu( 0 );
            return true;
        case MCMD_PREV_PAGE:
        case MCMD_OK:
            doCloseMenu(getId(), false, params);
            return true;
        case MCMD_NEXT_ITEM:
        case MCMD_PREV_ITEM:
        case MCMD_NEXT_PAGE:
            return true;
        }
        return CRMenu::onCommand( command, params );
    }

    virtual bool onClientTouch(lvPoint &pt, CRGUITouchEventType evType)
    {
        bool ret = false;
        int selectedZone = getTapZone(pt.x, pt.y, _props);
        if (CRTOUCH_UP == evType || CRTOUCH_DOWN_LONG == evType) {
            _actionsMenu->setPropertyName( lString32(_propertyName).appendDecimal(selectedZone));
            _actionsMenu->setLabel( getLabel() );
            _wm->activateWindow(_actionsMenu);
            ret = true;
        }
        return ret;
    }
};

class CRTapZoneSettingsMenuItem : public CRMenu
{
private:
    const char *_propName;
public:
    CRTapZoneSettingsMenuItem(CRMenu * parentMenu, CRPropRef props, const char * label, const char * propName)
        : CRMenu(parentMenu->getWindowManager(), parentMenu, mm_touchScreenZones, label, LVImageSourceRef(), LVFontRef(), LVFontRef()),
          _propName(propName)
    {
        _props = props;
    }
    int onSelect()
    {
        CRTapZoneSettings *menu = new CRTapZoneSettings(_menu, mm_touchScreenZones, getLabel(), _props,
                                                        _propName, _rect );
        _wm->activateWindow(menu);
        return 1;
    }
};

const char * CRTapZoneSettings::getActionName(int index)
{
    const char * name;
    if ( index == 0 )
        name = _("(No action)");
    else
        name = getCommandName( availableActions[index].commandId,
                              availableActions[index].commandParam );
    return name;
}

int CRTapZoneSettings::getActionIndex(const char *actionId)
{
    lString32 id(actionId);
    int ret = 0;
    for ( int i=0; availableActions[i].action_id; i++ ) {
        if ( id == availableActions[i].action_id ) {
            ret = i;
            break;
        }
    }
    return ret;
}

lString32 CRTapZoneSettings::getActionNameForTapZone(int tapZone)
{
    lString32 value = _props->getStringDef(lString8(_propertyName).appendDecimal(tapZone).c_str(),
                                           CR3_ACTION_NONE);
    return lString32(getActionName(getActionIndex(LCSTR(value))));

}

void CRTapZoneSettings::drawTapZonesRow(LVDrawBuf & buf, CRRectSkinRef clientSkin,
                                        int row, int rowStart, int rowEnd)
{
    int startZone = row * 3 + 1;
    if ( x1 > x0 ) {
        lvRect tapRc(x0,rowStart,x1,rowEnd);
        clientSkin->drawText(buf, tapRc,
                             getActionNameForTapZone(startZone));
    }
    if ( x2 > x1 ) {
        lvRect tapRc(x1,rowStart,x2,rowEnd);
        clientSkin->drawText(buf, tapRc,
                             getActionNameForTapZone(startZone + 1));
    }
    if ( x2 < x3 ) {
        lvRect tapRc(x2,rowStart,x3,rowEnd);
        clientSkin->drawText(buf, tapRc,
                             getActionNameForTapZone(startZone + 2));
    }
}

void CRTapZoneSettings::drawClient()
{
    lvRect rc;
    if ( !_pageUpdate || !getClientRect( rc ) )
        return;

    LVDrawBuf & buf = *_wm->getScreen()->getCanvas();
    CRMenuSkinRef skin = getSkin();
    CRRectSkinRef clientSkin = skin->getClientSkin();

    lUInt32 cl = 0x000000;
    if ( !clientSkin.isNull() ) {
        clientSkin->draw( buf, rc );
        cl = clientSkin->getTextColor();
        x0 = rc.left;
        x1 = x0 + rc.width() * _props->getIntDef(PROP_TAP_ZONE_WIDTH_1, 33) / 100;
        x2 = x1 + rc.width() * _props->getIntDef(PROP_TAP_ZONE_WIDTH_2, 33) / 100;
        // (the window does not begin in the corner of the screen)
        x3 = rc.right;
        int y = rc.top;
        int y1 = y + rc.height() * _props->getIntDef(PROP_TAP_ZONE_HEIGHT_1, 33) / 100;
        int y2 = y1 + rc.height() * _props->getIntDef(PROP_TAP_ZONE_HEIGHT_2, 33) / 100;
        if ( x1 > x0 && x1 < rc.right )
            buf.FillRect(x1, rc.top, x1+1, rc.bottom, cl);
        if ( x2 > x1 && x2 < rc.right )
            buf.FillRect(x2, rc.top, x2+1, rc.bottom, cl);
        if ( y1 > y ) {
            if ( y1 < rc.bottom )
                buf.FillRect(rc.left, y1, rc.right, y1+1, cl);
            drawTapZonesRow(buf, clientSkin, 0, y, y1);
        }
        if ( y2 > y1 ) {
            if ( y2 < rc.bottom )
                buf.FillRect(rc.left, y2, rc.right, y2+1, cl);
            drawTapZonesRow(buf, clientSkin, 1, y1, y2);
        }
        if (y2 < rc.bottom) {
            drawTapZonesRow(buf, clientSkin, 2, y2, rc.bottom);
        }
    } else {
        buf.FillRect(rc, 0xFFFFFF);
    }
    if (!_controlsCreated)
        addControl(new CRClientControl(this, rc));
}

void initTapDefaultActions(CRPropRef props)
{

    for( unsigned i=0; i < sizeof(default_actions_short)/sizeof(default_actions_short[0]); i++ ) {
        lString8 property(PROP_TAP_ZONE_ACTION);
        property.appendDecimal(i + 1);
        props->setStringDef(property.c_str(), default_actions_short[i]);
    }
    for( unsigned i=0; i < sizeof(default_actions_long)/sizeof(default_actions_long[0]); i++ ) {
        lString8 property(PROP_TAP_ZONE_ACTION_LONG);
        property.appendDecimal(i + 1);
        props->setStringDef(property.c_str(), default_actions_long[i]);
    }
}

bool commandOfAction(const lString32 & actionId, int & command, int & param)
{
    command = param = 0;
    for ( int i=0; availableActions[i].action_id; i++ ) {
        if ( actionId == availableActions[i].action_id ) {
            command = availableActions[i].commandId;
            param = availableActions[i].commandParam;
            return true;
        }
    }
    return false;
}

bool mainMenuItemsSet(CRPropRef props)
{
    for ( int n = 1; n <= MAIN_MENU_ITEM_COUNT; n++ )
        if ( props->hasProperty( lString8(PROP_MAIN_MENU_ITEM).appendDecimal(n).c_str() ) )
            return true;
    return false;
}

const char * actionOfCommand(int command, int param)
{
    for ( int i=1; availableActions[i].action_id; i++ )
        if ( availableActions[i].commandId == command && availableActions[i].commandParam == param )
            return availableActions[i].action_id;
    return NULL;
}

// The items of the main menu as the keymaps give them ([mainMenuItems]), by the names of their
// actions: MAIN_MENU_ITEM_COUNT of them, "NONE" after the last one. An item of the keymaps that is
// no action of the list has no name and is not among them.
static void mainMenuItemsOfKeymap(CRGUIWindowManager * wm, std::vector<lString32> & items)
{
    items.clear();
    CRGUIAcceleratorTableRef keymap = wm->getAccTables().get(lString32("mainMenuItems"));
    for ( int i=0; !keymap.isNull() && i < keymap->length() && (int)items.size() < MAIN_MENU_ITEM_COUNT; i++ ) {
        const char * action = actionOfCommand( keymap->get(i)->commandId, keymap->get(i)->commandParam );
        if ( action )
            items.push_back( lString32(action) );
    }
    while ( (int)items.size() < MAIN_MENU_ITEM_COUNT )
        items.push_back( lString32(CR3_ACTION_NONE) );
}

CRPropRef mainMenuItemsChanged(CRGUIWindowManager * wm, CRPropRef props)
{
    if ( !mainMenuItemsSet(props) )
        return props;
    std::vector<lString32> items;
    mainMenuItemsOfKeymap( wm, items );
    for ( int n = 1; n <= MAIN_MENU_ITEM_COUNT; n++ )
        if ( props->getStringDef( lString8(PROP_MAIN_MENU_ITEM).appendDecimal(n).c_str(), "" ) != items[n - 1] )
            return props;
    // as the keymaps have them: the settings keep no item, and the menu is that of the keymaps
    const size_t prefix = strlen(PROP_MAIN_MENU_ITEM);
    CRPropRef kept = LVCreatePropsContainer();
    for ( int i = 0; i < props->getCount(); i++ )
        if ( strncmp( props->getName(i), PROP_MAIN_MENU_ITEM, prefix ) != 0 )
            kept->setString( props->getName(i), props->getValue(i) );
    return kept;
}

void getCommandForTapZone(int tapZone, CRPropRef props, bool longTap, int &command, int &param)
{
    lString8 property;
    if ( longTap ) {
        property = PROP_TAP_ZONE_ACTION_LONG;
    } else {
        property = PROP_TAP_ZONE_ACTION;
    }
    property.appendDecimal(tapZone);
    lString32 value = props->getStringDef(property.c_str(), CR3_ACTION_NONE);
    command = param = 0;
    for ( int i=0; availableActions[i].action_id; i++ ) {
        if ( value == availableActions[i].action_id ) {
            command = availableActions[i].commandId;
            param = availableActions[i].commandParam;
            break;
        }
    }
}

CRControlsMenuItem::CRControlsMenuItem( CRControlsMenu * menu, int id, int key, int flags, const CRGUIAccelerator * defAcc )
: CRMenuItem(menu, id, getKeyName(key, flags), LVImageSourceRef(), LVFontRef() ), _key( key ), _flags(flags)
{
    _defCommand = _defParams = 0;
    if ( defAcc ) {
        _defCommand = defAcc->commandId;
        _defParams = defAcc->commandParam;
    }
    _controlsMenu = menu;
    _settingKey = menu->getSettingKey( key, flags );
}

void CRControlsMenuItem::Draw( LVDrawBuf & buf, lvRect & rc, CRRectSkinRef skin, CRRectSkinRef valueSkin, bool selected )
{
    // lvRect itemBorders = skin->getBorderWidths();
    skin->draw( buf, rc );
    buf.SetTextColor( skin->getTextColor() );
    buf.SetBackgroundColor( skin->getBackgroundColor() );
    lvRect textRect = rc;
    // lvRect borders = skin->getBorderWidths();
    //textRect.shrinkBy(borders);
    skin->drawText(buf, textRect, _label);
    lString32 s = getSubmenuValue();
    if ( s.empty() )
        s = lString32(_("[Command is not assigned]"));
    //_menu->getValueFont()->DrawTextString( &buf, rc.right - w - 8, rc.top + hh/2 - _menu->getValueFont()->getHeight()/2, s.c_str(), s.length(), U'?', NULL, false, 0 );
    valueSkin->drawText(buf, textRect, s);
}

bool CRSettingsMenu::onCommand( int command, int params )
{
    switch ( command ) {
    case mm_Controls:
        {
        }
        return true;
    default:
        return CRMenu::onCommand( command, params );
    }
}

#if CR_INTERNAL_PAGE_ORIENTATION==1 || defined(CR_POCKETBOOK)
CRMenu * CRSettingsMenu::createOrientationMenu( CRGUIWindowManager * wm, CRMenu * mainMenu, CRPropRef props )
{
    item_def_t page_orientations[] = {
        {_("0` (Portrait)"), "0"},
        {_("90 `"), "1"},
        {_("180 `"), "2"},
        {_("270 `"), "3"},
        {NULL, NULL},
    };

    LVFontRef valueFont( fontMan->GetFont( VALUE_FONT_SIZE, 400, true, css_ff_sans_serif, lString8("Arial")) );
#ifdef CR_POCKETBOOK
    const char * propName = PROP_POCKETBOOK_ORIENTATION;
#else
    const char * propName = PROP_ROTATE_ANGLE;
#endif
    CRMenu * orientationMenu = new CRMenu(wm, mainMenu, mm_Orientation,
            lString32(_("Page orientation")), "cr3_option_orientation", LVFontRef(),
                                          valueFont, props,  propName);
    if(NULL == mainMenu) {
        orientationMenu->setItemIcon( wm->getSkin()->getImage( U"cr3_option_orientation" ));
    }
    addMenuItems( orientationMenu, wm->getAccTables().get("menu"), page_orientations );
    orientationMenu->reconfigure( 0 );

    return orientationMenu;
}
#endif

DECL_DEF_CR_FONT_SIZES;
static int cr_status_font_sizes[MAX_STATUS_FONT_SIZE - MIN_STATUS_FONT_SIZE + 1];

class FontSizeMenu : public CRMenu
{
public:
    FontSizeMenu(  CRGUIWindowManager * wm, CRMenu * parentMenu, LVFontRef valueFont, const char *imageId,
                 CRPropRef props, const char * propName  )
    : CRMenu( wm, parentMenu, mm_FontSize,
              _("Default font size"), imageId, LVFontRef(), valueFont, props, propName, 10 )
    {
        _fullscreen = true;
    }

    /// submenu for options dialog support
    virtual lString32 getSubmenuValue()
    { 
        return getProps()->getStringDef( UnicodeToUtf8(getPropName()).c_str(), "32" );
    }
};

class OnDemandFontMenuItem : public CRMenuItem
{
    int _size;
    int _weight;
    bool _italic;
    css_font_family_t _family;
    lString8 _typeface;
    lString8 _deftypeface;
    public:
    OnDemandFontMenuItem( CRMenu * menu, int id, lString32 label, LVImageSourceRef image, const lChar32 * propValue,
                          int size, int weight, bool italic, css_font_family_t family, lString8 typeface, lString8 deftypeface )
    : CRMenuItem(menu, id, LCSTR(label), image, LVFontRef(), propValue)
    , _size(size), _weight(weight), _italic(italic), _family(family), _typeface(typeface), _deftypeface(deftypeface)
    {
    }
    /// item label font
    virtual LVFontRef getFont()
    {
        if ( _defFont.isNull() ) {
            CRLog::trace("Creating font %s[%d] on demand", _typeface.c_str(), _size);
            _defFont = fontMan->GetFont( _size, _weight, _italic, _family, _typeface);
            LVFont::glyph_info_t glyph;
            if ( !_defFont->getGlyphInfo('A', &glyph) ) {
                _defFont = fontMan->GetFont( _size, _weight, _italic, _family, _deftypeface);
            }
        }
        return _defFont;
    }
};

CRMenu * CRSettingsMenu::createFontSizeMenu( CRGUIWindowManager * wm, CRMenu * mainMenu, int *fontSizes,
                                            unsigned sizesCount, const char *imageId, CRPropRef props,
                                            const char * propName )
{
    lString32Collection list;
    fontMan->getFaceList( list );
    lString8 fontFace = UnicodeToUtf8(props->getStringDef( PROP_FONT_FACE, UnicodeToUtf8(list[0]).c_str() ));
    CRMenuSkinRef skin = wm->getSkin()->getMenuSkin(U"#settings");
    LVFontRef valueFont = skin->getValueSkin()->getFont();
    CRMenu * fontSizeMenu;
    fontSizeMenu = new FontSizeMenu(wm, mainMenu, valueFont, imageId, props, propName );
    for ( unsigned i=0; i<sizesCount; i++ ) {
        char defvalue[400];
        sprintf( defvalue, "%d %s", fontSizes[i], _("The quick brown fox jumps over lazy dog") );
        fontSizeMenu->addItem( new OnDemandFontMenuItem( fontSizeMenu, 0,
                        lString32(defvalue),
                        LVImageSourceRef(), lString32::itoa(fontSizes[i]).c_str(),
                        fontSizes[i], 400, false, css_ff_sans_serif, fontFace, UnicodeToUtf8(skin->getItemSkin()->getFontFace())) );
    }
    fontSizeMenu->setAccelerators( wm->getAccTables().get("menu") );
    //fontSizeMenu->setAccelerators( _menuAccelerators );
    fontSizeMenu->setSkinName(lString32("#settings"));
    //fontSizeMenu->setSkinName(lString32("#main"));
    fontSizeMenu->reconfigure( 0 );
    if(NULL != mainMenu) {
        mainMenu->addItem(fontSizeMenu);
    } else {
        fontSizeMenu->setItemIcon(wm->getSkin()->getImage( lString32(imageId) ));
    }
    return fontSizeMenu;
}

void CRSettingsMenu::addMenuItems( CRMenu * menu, CRGUIAcceleratorTableRef menuAccelerators,
                                  item_def_t values[] )
{
    for ( int i=0; values[i].translate_default; i++)
        menu->addItem( new CRMenuItem( menu, i,
            lString32(values[i].translate_default),
            LVImageSourceRef(),
            LVFontRef(), Utf8ToUnicode(lString8(values[i].value)).c_str() ) );
    menu->setAccelerators( menuAccelerators );
    menu->setSkinName(lString32("#settings"));
    menu->reconfigure( 0 );
}

// A group of settings: a submenu of the settings menu with three items or fewer. A plain CRMenu
// of that size is taken for a setting with two or three values and switched by a tap instead of
// opened; this one is always opened. Its own items stay with CRMenu::onItemSelect(): an item
// with two or three values is switched in place by a tap, as everywhere in the settings menu.
// CRStyleMenu, used for such groups before, opens a list for every item (reported for
// "Dictionary settings": "it goes into a submenu nearly always").
class CRSettingsGroupMenu : public CRMenu
{
public:
    CRSettingsGroupMenu( CRGUIWindowManager * wm, CRMenu * parentMenu, int id, const char * label, const char * imageId,
                         LVFontRef valueFont, CRPropRef props )
        : CRMenu(wm, parentMenu, id, label, imageId, LVFontRef(), valueFont, props, NULL)
    {
    }

    int onSelect()
    {
        if (isSubmenu()) {
            _wm->activateWindow( (CRMenu *)this );
            return 1;
        }
        return 0;
    }
};

//This is to avoid toggleSubmenuValue() when number of items <= 3 in CRMenu,
//because it doesn't work well when style value is empty (inherited)
class CRStyleMenu : public CRMenu
{
public:
    CRStyleMenu( CRGUIWindowManager * wm, CRMenu * parentMenu, int id, const char * label, const char * imageId, LVFontRef valueFont,
                CRPropRef props, const char * propName=NULL)
        : CRMenu(wm, parentMenu, id, label, imageId, LVFontRef(), valueFont, props, propName)
    {
    }

    int onSelect()
    {
        if (isSubmenu()) {
            // show menu
            _wm->activateWindow( (CRMenu *)this );
            return 1;
        }
        return 0;
    }

#if 0
    void toggleSubmenuValue()
    {
        if ( !isSubmenu() || _propName.empty() || _props.isNull() )
            return;
        lString32 value = getProps()->getStringDef(
                                   UnicodeToUtf8(getPropName()).c_str(), "");
        for ( int i=0; i<_items.length(); i++ ) {
            if ( value==(_items[i]->getPropValue()) ) {
                int n = (i + 1) % _items.length();
                getProps()->setString(UnicodeToUtf8(getPropName()).c_str(), _items[n]->getPropValue() );
                return;
            }
        }
    }
#endif

    bool onItemSelect(int itemId, int param = 0 )
    {
        if (itemId < 0 || itemId >= _items.length()) {
                CRLog::error( "CRMenu::onItemSelect() - invalid selection: %d", itemId);
                return true;
        }

        CRMenuItem * item = _items[itemId];

        if (item->onSelect() > 0)
            return true;

        if (item->isSubmenu()) {
            // show menu
            _wm->activateWindow( (CRMenu *)item );
        } else {
            if ( !getPropName().empty() ) {
                // set property
                _props->setString( UnicodeToUtf8(getPropName()).c_str(), item->getPropValue() );
                doCloseMenu(getId());
            } else
                // command menu item
                doCloseMenu(item->getId(), true, param);
        }
        return true;
    }
};

class CRSkinSelectMenu : public CRMenu
{
public:
    CRSkinSelectMenu( CRGUIWindowManager * wm, CRMenu * parentMenu, int id, const char * label, LVFontRef valueFont, CRPropRef props)
        : CRMenu(wm, parentMenu, id, label, LVImageSourceRef(), LVFontRef(), valueFont, props, PROP_SKIN_FILE)
    {
    }

    int onSelect()
    {
        if (isSubmenu()) {
            // show menu
            _wm->activateWindow( (CRMenu *)this );
            return 1;
        }
        return 0;
    }

    bool onItemSelect(int itemId, int param = 0 )
    {
        if (itemId < 0 || itemId >= _items.length()) {
                CRLog::error( "CRMenu::onItemSelect() - invalid selection: %d", itemId);
                return true;
        }

        CRMenuItem * item = _items[itemId];

        if (item->onSelect() > 0)
            return true;

        if (item->isSubmenu()) {
            // show menu
            _wm->activateWindow( (CRMenu *)item );
        } else {
            // set property
            if (_wm->setSkin(item->getPropValue()))
                _props->setString( UnicodeToUtf8(getPropName()).c_str(), item->getPropValue() );
            doCloseMenu(getId());
        }
        return true;
    }
};

/// a font in the list of the fonts: in its own letters, of the size of the menus
static int menuFaceSize()
{
#ifdef CR_POCKETBOOK
    if ( pbMenuFontSize() > 0 )
        return pbMenuFontSize();
#endif
    return MENU_FONT_FACE_SIZE;
}

#ifdef CR_POCKETBOOK
/// One of the settings of the font of the menus. What is chosen is seen at once: the menus are laid out again.
class CRMenuFontMenu : public CRMenu
{
public:
    CRMenuFontMenu( CRGUIWindowManager * wm, CRMenu * parent, int id, const char * label, const char * imageId, LVFontRef valueFont,
                    CRPropRef props, const char * propName )
        : CRMenu( wm, parent, id, label, imageId, LVFontRef(), valueFont, props, propName ) { }
    virtual bool onItemSelect( int row, int params = 0 )
    {
        if ( row < 0 || row >= _items.length() )
            return true;
        CRMenu * root = getRootMenu();
        CRMenu::onItemSelect( row, params );
        pbApplyMenuFont( _wm, getProps() );
        root->reconfigure( 0 );
        _menu->showItem( getId() );
        _menu->drawWhole();
        _menu->setDirty();
        return true;
    }
};
#endif

CRMenu * CRSettingsMenu::createFontFaceMenuItem( CRMenu * mainMenu, LVFontRef valueFont, int id,
                                                const char * label, const char * imageId, const char * propName)
{
    CRMenu * fontFaceMenu = new CRMenu(_wm, mainMenu, id, label, imageId, LVFontRef(), valueFont,
                                       props, propName );
    fontFaceMenu->setSkinName(lString32("#settings"));
    CRLog::trace("getting font face list");
    lString32Collection list;
    fontMan->getFaceList( list );
    CRLog::trace("faces found: %d", list.length());
    lString8 defFont = UnicodeToUtf8(getSkin()->getItemSkin()->getFontFace());
    for ( int i=0; i<(int)list.length(); i++ ) {
        fontFaceMenu->addItem( new OnDemandFontMenuItem( fontFaceMenu, i,
                                                        list[i], LVImageSourceRef(), list[i].c_str(),
                                                        menuFaceSize(), 400,
                                                        false, css_ff_sans_serif, UnicodeToUtf8(list[i]), defFont) );
    }
    fontFaceMenu->setFullscreen( true );
    fontFaceMenu->setAccelerators( _menuAccelerators );
    fontFaceMenu->reconfigure( 0 );
    mainMenu->addItem(fontFaceMenu);
    return fontFaceMenu;
}

#ifdef CR_POCKETBOOK
void CRSettingsMenu::createMenuFontItems( CRMenu * menu, LVFontRef valueFont )
{
    const lString8 face = UnicodeToUtf8( getSkin()->getItemSkin()->getFontFace() );
    props->setStringDef( PROP_POCKETBOOK_MENU_FONT_SIZE, "0" );
    props->setStringDef( PROP_POCKETBOOK_MENU_FONT_STYLE, "0" );

    int least = 0, usual = 0, most = 0;
    pbMenuFontRange( _wm, least, usual, most );
    // a size out of the limits (the settings of another reader) is shown as it is in use
    const int set = props->getIntDef( PROP_POCKETBOOK_MENU_FONT_SIZE, 0 );
    if ( set > 0 )
        props->setInt( PROP_POCKETBOOK_MENU_FONT_SIZE, set < least ? least : set > most ? most : set );

    // The value in use is the one marked, by its number, the usual one too (the owner: "Default" did not tell which
    // it is); in the settings it is kept as "the usual one", every menu has its own of the skin then.
    const lString32 usualMark = lString32(_("$1 (default)"));
    if ( props->getIntDef( PROP_POCKETBOOK_MENU_FONT_SIZE, 0 ) == usual )
        props->setString( PROP_POCKETBOOK_MENU_FONT_SIZE, "0" );

    CRMenu * sizes = new CRMenuFontMenu( _wm, menu, mm_MenuFontSize, _("Menu font size"), "cr3_option_font_size", valueFont, props,
                                         PROP_POCKETBOOK_MENU_FONT_SIZE );
    const int own = props->getIntDef( PROP_POCKETBOOK_MENU_FONT_SIZE, 0 );
    for ( int size = least; size <= most; size++ ) {
        // by two from 30 on; the ends, the usual one and the one in use always
        if ( size > 30 && size % 2 != 0 && size != most && size != usual && size != own )
            continue;
        const lString32 number = lString32::itoa( size );
        lString32 label = size == usual ? usualMark : number;
        label.replaceParam( 1, number );
        sizes->addItem( new OnDemandFontMenuItem( sizes, size, label, LVImageSourceRef(), size == usual ? U"0" : number.c_str(), size, 400, false,
                                                  css_ff_sans_serif, face, face ) );
    }

    CRMenu * styles = new CRMenuFontMenu( _wm, menu, mm_MenuFontStyle, _("Menu font style"), "cr3_option_font_weight", valueFont, props,
                                          PROP_POCKETBOOK_MENU_FONT_STYLE );
    const char * const names[4] = { _("Normal"), _("Bold"), _("Italic"), _("Bold italic") };
    for ( int i=0; i<4; i++ ) {
        lString32 label = i == 0 ? usualMark : lString32(names[i]);
        label.replaceParam( 1, lString32(names[i]) );
        styles->addItem( new OnDemandFontMenuItem( styles, i, label, LVImageSourceRef(), lString32::itoa( i ).c_str(), menuFaceSize(),
                                                   ( i & 1 ) ? 700 : 400, ( i & 2 ) != 0, css_ff_sans_serif, face, face ) );
    }

    CRMenu * const all[2] = { sizes, styles };
    for ( int i=0; i<2; i++ ) {
        all[i]->setSkinName( lString32("#settings") );
        all[i]->setFullscreen( true );
        all[i]->setAccelerators( _menuAccelerators );
        all[i]->reconfigure( 0 );
        menu->addItem( all[i] );
    }
}
#endif

CRMenu * CRSettingsMenu::createStyleMenuItem(CRMenu * menu, LVFontRef valueFont, const char * label,
                                             const char * imageId, lString8 property, item_def_t values[])
{
    CRMenu * menuItem;
    menuItem = new CRStyleMenu(_wm, menu, _menuItemId++,
                               label, imageId, valueFont, props,  property.c_str());
    addMenuItems(menuItem, _menuAccelerators, values);
    menu->addItem( menuItem );
    return menuItem;
}

void CRSettingsMenu::createStyleMenuItems(CRMenu * menu, LVFontRef valueFont, const char *prefix )
{
    item_def_t css_align_options[] = {
        {"-", ""}, // inherited
        {_("Justify"), "text-align: justify"},
        {C_("CSS", "Left"), "text-align: left"},
        {_("Center"), "text-align: center"},
        {C_("CSS", "Right"), "text-align: right"},
        {NULL, NULL}
    };

    item_def_t ident_options[] = {
        {"-", ""}, // inherited
        {_("No indent"), "text-indent: 0em"},
        {_("Small indent"), "text-indent: 1.2em"},
        {_("Big indent"), "text-indent: 2em"},
        {_("Small outdent"), "text-indent: -1.2em"},
        {_("Big outdent"), "text-indent: -2em"},
        {NULL, NULL}
    };

    item_def_t font_face_options[] = {
        {"-", ""}, // inherited
        {_("[Default sans-serif font]"), "font-family: sans-serif"},
        {_("[Default serif font]"), "font-family: serif"},
        {_("[Default monospace font]"), "font-family: \"Courier New\", \"Courier\", monospace"},
        {NULL, NULL}
    };

    item_def_t font_size_options[] = {
        {"-", ""}, // inherited
        {_("Bigger (105%)"), "font-size: 105%"},
        {_("Bigger (110%)"), "font-size: 110%"},
        {_("Bigger (115%)"), "font-size: 115%"},
        {_("Bigger (120%)"), "font-size: 120%"},
        {_("Bigger (150%)"), "font-size: 150%"},
        {_("Smaller (95%)"), "font-size: 95%"},
        {_("Smaller (90%)"), "font-size: 90%"},
        {_("Smaller (85%)"), "font-size: 85%"},
        {_("Smaller (80%)"), "font-size: 80%"},
        {_("Smaller (70%)"), "font-size: 70%"},
        {_("Smaller (60%)"), "font-size: 60%"},
        {NULL, NULL}
    };

    item_def_t font_weight_options[] = {
        {"-", ""}, // inherited
        {_("Normal"), "font-weight: normal"},
        {_("Bold"), "font-weight: bold"},
        {_("Bolder"), "font-weight: bolder"},
        {_("Lighter"), "font-weight: lighter"},
        {NULL, NULL}
    };

    item_def_t font_style_options[] = {
        {"-", ""}, // inherited
        {_("Normal"), "font-style: normal"},
        {_("Italic"), "font-style: italic"},
        {NULL, NULL}
    };

    item_def_t line_height_options[] = {
        {"-", ""}, // inherited
        {"75%", "line-height: 75%"},
        {"80%", "line-height: 80%"},
        {"85%", "line-height: 85%"},
        {"90%", "line-height: 90%"},
        {"95%", "line-height: 95%"},
        {"100%", "line-height: 100%"},
        {"105%", "line-height: 105%"},
        {"110%", "line-height: 110%"},
        {"115%", "line-height: 115%"},
        {"120%", "line-height: 120%"},
        {"130%", "line-height: 130%"},
        {"140%", "line-height: 140%"},
        {"150%", "line-height: 150%"},
        {NULL, NULL}
    };

    item_def_t font_letter_spacing[] = {
        {"-", ""}, // inherited
        {"0px", "letter-spacing: 0px"},
        {"1px", "letter-spacing: 1px"},
        {"2px", "letter-spacing: 2px"},
        {"3px", "letter-spacing: 3px"},
        {"4px", "letter-spacing: 4px"},
        {"5px", "letter-spacing: 5px"},
        {NULL, NULL}
    };

    item_def_t text_decoration_options[] = {
        {"-", ""}, // inherited
        {_("None"), "text-decoration: none"},
        {_("Underline"), "text-decoration: underline"},
        {_("Line through"), "text-decoration: line-through"},
        {_("Overline"), "text-decoration: overline"},
        {NULL, NULL}
    };

    item_def_t vertical_align_options[] = {
        {"-", ""}, // inherited
        {_("Baseline"), "vertical-align: baseline"},
        {_("Subscript"), "vertical-align: sub"},
        {_("Superscript"), "vertical-align: super"},
        {NULL, NULL}
    };

    item_def_t font_color_options[] = {
        {"-", ""}, // inherited
        {_("Black"), "color: black"},
        {_("Gray"), "color: gray"},
        {_("White"), "color: white"},
        {NULL, NULL}
    };

    item_def_t background_color_options[] = {
        {"-", ""}, // inherited
        {_("Black"), "background-color: black"},
        {_("Gray"), "background-color: gray"},
        {_("White"), "background-color: white"},
        {NULL, NULL}
    };

    item_def_t margin_top_options[] = {
        {"-", ""}, // inherited
        {"0", "margin-top: 0em"},
        {_("0.2 of line height"), "margin-top: 0.2em"},
        {_("0.3 of line height"), "margin-top: 0.3em"},
        {_("0.5 of line height"), "margin-top: 0.5em"},
        {_("1 line height"), "margin-top: 1em"},
        {_("2 of line height"), "margin-top: 2em"},
        {NULL, NULL}
    };

    item_def_t margin_bottom_options[] = {
        {"-", ""}, // inherited
        {"0", "margin-bottom: 0em"},
        {_("0.2 of line height"), "margin-bottom: 0.2em"},
        {_("0.3 of line height"), "margin-bottom: 0.3em"},
        {_("0.5 of line height"), "margin-bottom: 0.5em"},
        {_("1 line height"), "margin-bottom: 1em"},
        {_("2 of line height"), "margin-bottom: 2em"},
        {NULL, NULL}
    };

    item_def_t margin_left_options[] = {
        {"-", ""}, // inherited
        {"0", "margin-left: 0em"},
        {_("0.5 of line height"), "margin-left: 0.5em"},
        {_("1 line height"), "margin-left: 1em"},
        {_("1.5 of line height"), "margin-left: 1.5em"},
        {_("2 of line height"), "margin-left: 2em"},
        {_("4 of line height"), "margin-left: 4em"},
        {_("5% of line width"), "margin-left: 5%"},
        {_("10% of line width"), "margin-left: 10%"},
        {_("15% of line width"), "margin-left: 15%"},
        {_("20% of line width"), "margin-left: 20%"},
        {_("30% of line width"), "margin-left: 30%"},
        {NULL, NULL}
    };

    item_def_t margin_right_options[] = {
        {"-", ""}, // inherited
        {"0", "margin-right: 0em"},
        {_("0.5 of line height"), "margin-right: 0.5em"},
        {_("1 line height"), "margin-right: 1em"},
        {_("1.5 of line height"), "margin-right: 1.5em"},
        {_("2 of line height"), "margin-right: 2em"},
        {_("4 of line height"), "margin-right: 4em"},
        {_("5% of line width"), "margin-right: 5%"},
        {_("10% of line width"), "margin-right: 10%"},
        {_("15% of line width"), "margin-right: 15%"},
        {_("20% of line width"), "margin-right: 20%"},
        {_("30% of line width"), "margin-right: 30%"},
        {NULL, NULL}
    };
    createStyleMenuItem(menu, valueFont, _("Text alignment"), "cr3_style_text_align",
                    lString8(prefix) + ".align", css_align_options);
    createStyleMenuItem(menu, valueFont, _("First line indent"), "cr3_style_text_indent",
                    lString8(prefix) + ".text-indent", ident_options);

    CRMenu * menuItem = createStyleMenuItem(menu, valueFont, _("Font face"), "cr3_style_font_face",
                                        lString8(prefix) + ".font-face", font_face_options);
    lString32Collection list;
    fontMan->getFaceList( list );
    lString8 defFont = UnicodeToUtf8(getSkin()->getItemSkin()->getFontFace());

    for ( int i=0; i<(int)list.length(); i++ ) {
        lString32 fontFamily = lString32("font-family: ") + list[i];
        menuItem->addItem( new OnDemandFontMenuItem( menuItem, i,
                                                    list[i], LVImageSourceRef(), fontFamily.c_str(),
                                                    MENU_FONT_FACE_SIZE, 400,
                                                    false, css_ff_sans_serif, UnicodeToUtf8(list[i]), defFont) );
    }

    createStyleMenuItem(menu, valueFont, _("Font size"), "cr3_style_font_size",
                    lString8(prefix) + ".font-size", font_size_options);
    createStyleMenuItem(menu, valueFont, _("Font weight"), "cr3_style_font_weight",
                    lString8(prefix) + ".font-weight", font_weight_options);
    createStyleMenuItem(menu, valueFont, _("Font style"), "cr3_style_font_style",
                    lString8(prefix) + ".font-style", font_style_options);
    createStyleMenuItem(menu, valueFont, _("Interline space"), "cr3_style_line_height",
                    lString8(prefix) + ".line-height", line_height_options);
    createStyleMenuItem(menu, valueFont, _("Letter spacing"), "cr3_style_letter_spacing",
                    lString8(prefix) + ".letter-spacing", font_letter_spacing);
    createStyleMenuItem(menu, valueFont, _("Text decoration"), "cr3_style_text_decor",
                    lString8(prefix) + ".text-decoration", text_decoration_options);
    createStyleMenuItem(menu, valueFont, _("Text vertical alignment"), "cr3_style_text_valign",
                    lString8(prefix) + ".vertical-align", vertical_align_options);
    createStyleMenuItem(menu, valueFont, _("Text color"), "cr3_style_text_color",
                    lString8(prefix) + ".color", font_color_options);
    createStyleMenuItem(menu, valueFont, _("Background color"), "cr3_style_back_color",
                    lString8(prefix) + ".background-color", background_color_options);
    createStyleMenuItem(menu, valueFont, _("Margin before"), "cr3_style_margin_before",
                    lString8(prefix) + ".margin-top", margin_top_options);
    createStyleMenuItem(menu, valueFont, _("Margin after"), "cr3_style_margin_after",
                    lString8(prefix) + ".margin-bottom", margin_bottom_options);
    createStyleMenuItem(menu, valueFont, _("Margin left"), "cr3_style_margin_left",
                    lString8(prefix) + ".margin-left",  margin_left_options);
    createStyleMenuItem(menu, valueFont, _("Margin right"), "cr3_style_margin_right",
                    lString8(prefix) + ".margin-right", margin_right_options);
}

CRMenu * CRSettingsMenu::createSettingsMenuItem(CRMenu * menu, int id, const char * label, const char *imageId,
                                                LVFontRef valueFont, const char * propName, item_def_t values[])
{
    CRMenu * menuItem;
    menuItem = new CRMenu(_wm, menu, id, label,
                          imageId, LVFontRef(), valueFont, props, propName);
    addMenuItems(menuItem, _menuAccelerators, values);
    menu->addItem( menuItem );
    return menuItem;
}

CRSettingsMenu::CRSettingsMenu( CRGUIWindowManager * wm, CRPropRef newProps, int id, LVFontRef font, CRGUIAcceleratorTableRef menuAccelerators, lvRect &rc )
: CRFullScreenMenu( wm, id, lString32(_("Settings")), 8, rc ),
  props( newProps ),
  _menuAccelerators( menuAccelerators ), _menuItemId(mm_Last)
{
    if( isTouchFw5Skin() &&
        props->getIntDef(PROP_FONT_ANTIALIASING, 2) == 0
        )
        forcePartialBwUpdates = true;

    setSkinName(lString32("#settings"));

    _fullscreen = true;

    item_def_t antialiasing_modes[] = {
        {_("On for all fonts"), "2"},
        {_("On for big fonts only"), "1"},
        {_("Off"), "0"},
        {NULL, NULL},
    };

    item_def_t on_off_option[] = {
        {_("On"), "1"},
        {_("Off"), "0"},
        {NULL, NULL},
    };

    item_def_t rtl_page_turn[] = {
        {_("Next page on the left"), "1"},
        {_("Next page on the right"), "0"},
        {NULL, NULL},
    };

    item_def_t time_format_option[] = {
        {_("AM/PM"), "1"},
        {_("24h"), "0"},
        {NULL, NULL},
    };

    item_def_t highlight_bookmark[] = {
        {_("None"), "0"},
        {_("Solid"), "1"},
        {_("Underline"), "2"},
        {NULL, NULL},
    };

    item_def_t space_condensing_percent[] = {
        {"25%", "25"},
        {"30%", "30"},
        {"35%", "35"},
        {"40%", "40"},
        {"45%", "45"},
        {"50%", "50"},
        {"55%", "55"},
        {"60%", "60"},
        {"65%", "65"},
        {"70%", "70"},
        {"75%", "75"},
        {"80%", "80"},
        {"85%", "85"},
        {"90%", "90"},
        {"95%", "95"},
        {"100%", "100"},
        {NULL, NULL}
    };

    // In a justified line the engine may add space between the letters instead of making the
    // spaces between the words too wide: the most it may add, in percent of the font size.
    // (The old engine had a limit for the width of a space instead, "Space expanding percent".)
    item_def_t added_letter_spacing_percent[] = {
        {"0%", "0"},
        {"1%", "1"},
        {"2%", "2"},
        {"3%", "3"},
        {"4%", "4"},
        {"5%", "5"},
        {"7%", "7"},
        {"10%", "10"},
        {"15%", "15"},
        {"20%", "20"},
        {NULL, NULL}
    };

    item_def_t tracking[] = {
        {"-50",  "-50"},
        {"-40",  "-40"},
        {"-30",  "-30"},
        {"-25",  "-25"},
        {"-20",  "-20"},
        {"-15",  "-15"},
        {"-10",  "-10"},
        {"-5",   "-5"},
        {"0",    "0"},
        {"5",    "5"},
        {"10" ,  "10"},
        {"15" ,  "15"},
        {"20" ,  "20"},
        {"25" ,  "25"},
        {"30" ,  "30"},
        {"35" ,  "35"},
        {"40" ,  "40"},
        {"45" ,  "45"},
        {"50" ,  "50"},
        {"60" ,  "60"},
        {"70" ,  "70"},
        {"80" ,  "80"},
        {"90" ,  "90"},
        {"100",  "100"},
        {"125",  "125"},
        {"150",  "150"},
        {"175",  "175"},
        {"200",  "200"},
        {"250",  "250"},
        {NULL, NULL}
    };


    item_def_t inverse_mode[] = {
        {_("Normal"), "0"},
        {_("Inverse"), "1"},
        {NULL, NULL},
    };

    // the status line font: normal or bold
    item_def_t embolden_mode[] = {
        {_("Normal"), "0"},
        {_("Bold"), "1"},
        {NULL, NULL},
    };

    // the base font weight of the engine: 400 is the regular face of the font, 700 its bold
    // face; the weights between them are made by thickening the outlines of the glyphs
    item_def_t font_weights[] = {
        {"300", "300"},
        {_("Normal"), "400"},
        {"425", "425"},
        {"450", "450"},
        {"475", "475"},
        {"500", "500"},
        {"525", "525"},
        {"550", "550"},
        {"600", "600"},
        {"650", "650"},
        {_("Bold"), "700"},
        {"800", "800"},
        {"900", "900"},
        {NULL, NULL},
    };

    item_def_t landscape_pages[] = {
        {_("One"), "1"},
        {_("Two"), "2"},
        {NULL, NULL},
    };

    item_def_t status_line[] = {
        {_("Top"), "0"},
        {_("Bottom"), "1"},
        {_("Off"), "2"},
        {NULL, NULL},
    };

    item_def_t interline_spaces[] = {
        {_("70%"), "70"},
        {_("75%"), "75"},
        {_("80%"), "80"},
        {_("85%"), "85"},
        {_("90%"), "90"},
        {_("95%"), "95"},
        {_("100%"), "100"},
        {_("105%"), "105"},
        {_("110%"), "110"},
        {_("115%"), "115"},
        {_("120%"), "120"},
        {_("125%"), "125"},
        {_("130%"), "130"},
        {_("135%"), "135"},
        {_("140%"), "140"},
        {_("145%"), "145"},
        {_("150%"), "150"},
        {_("160%"), "160"},
        {_("180%"), "180"},
        {_("200%"), "200"},
        {NULL, NULL},
    };

    item_def_t page_margins[] = {
    /*#if BIG_PAGE_MARGINS==1
        //static int def_margin[] = { 8, 0, 5, 10, 20, 30, 50, 60 };
        {"0", "0"},
        {"1", "1"},
        {"2", "2"},
        {"3", "3"},
        {"4", "4"},
        {"5", "5"},
        {"8", "8"},
        {"10", "10"},
        {"12", "12"},
        {"14", "14"},
        {"16", "16"},
        {"20", "20"},
        {"22", "22"},
        {"24", "24"},
        {"26", "26"},
        {"30", "30"},
        {"40", "40"},
        {"50", "50"},
        {"60", "60"},
        {"80", "80"},
        {"100", "100"},
        {"130", "130"},
        {"200", "200"},
        {"300", "300"},
    #else*/
        {"0", "0"},
        {"1", "1"},
        {"2", "2"},
        {"3", "3"},
        {"4", "4"},
        {"5", "5"},
        {"6", "6"},
        {"7", "7"},
        {"8", "8"},
        {"9", "9"},
        {"10", "10"},
        {"11", "11"},
        {"12", "12"},
        {"13", "13"},
        {"14", "14"},
        {"15", "15"},
        {"16", "16"},
        {"17", "17"},
        {"18", "18"},
        {"19", "19"},
        {"20", "20"},
        {"25", "25"},
        {"30", "30"},
        {"35", "35"},
        {"40", "40"},
        {"45", "45"},
        {"50", "50"},
        {"60", "60"},
        {"70", "70"},
        {"80", "80"},
        {"90", "90"},
        {"100", "100"},
        {"110", "110"},
        {"120", "120"},
        {"130", "130"},
        {"140", "140"},
        {"150", "150"},
        {"160", "160"},
        {"170", "170"},
        {"180", "180"},
        {"190", "190"},
        {"200", "200"},
        {"250", "250"},
        {"300", "300"},
        {"350", "350"},
    // #endif
        {NULL, NULL},
    };
#if ENABLE_UPDATE_MODE_SETTING==1
    item_def_t screen_update_options[] = {
        {_("Always use fast updates"), "0"},
        {_("Don't use fast updates"), "1"},
        {_("Full updates every 2 pages"), "2"},
        {_("Full updates every 3 pages"), "3"},
        {_("Full updates every 4 pages"), "4"},
        {_("Full updates every 5 pages"), "5"},
        {_("Full updates every 6 pages"), "6"},
        {_("Full updates every 7 pages"), "7"},
        {_("Full updates every 8 pages"), "8"},
        {_("Full updates every 9 pages"), "9"},
        {_("Full updates every 10 pages"), "10"},
        {_("Full updates every 14 pages"), "14"},
        {_("Full updates every 20 pages"), "20"},
        {_("Full updates every 25 pages"), "25"},
        {_("Full updates every 30 pages"), "30"},
        {_("Full updates every 35 pages"), "35"},
        {_("Full updates every 40 pages"), "40"},
        {_("Full updates every 45 pages"), "45"},
        {_("Full updates every 50 pages"), "50"},
        {NULL, NULL},
    };
#endif
    item_def_t turbo_update_options[] = {
        {_("Turbo mode disabled"), "0"},
        {_("Turbo mode enabled"), "1"},
        {NULL, NULL},
    };
    item_def_t standby[] = {
        {_("Off"), "0"},
        {_("1 minute"), "1"},
        {_("2 minutes"), "2"},
        {_("3 minutes"), "3"},
        {_("4 minutes"), "4"},
        {_("5 minutes"), "5"},
        {_("6 minutes"), "6"},
        {_("7 minutes"), "7"},
        {_("8 minutes"), "8"},
        {_("9 minutes"), "9"},
        {_("10 minutes"), "10"},
        {_("15 minutes"), "15"},
        {_("20 minutes"), "20"},
        {_("25 minutes"), "25"},
        {_("30 minutes"), "30"},
        {_("35 minutes"), "35"},
        {_("40 minutes"), "40"},
        {_("45 minutes"), "45"},
        {_("50 minutes"), "50"},
        {_("55 minutes"), "55"},
        {_("1 hour"), "60"},
        {_("2 hours"), "120"},
        {NULL, NULL},
    };
    #ifdef POCKETBOOK_PRO_FW5
    item_def_t front_light_swipes[] = {
        {_("Off"), "0"},
        {_("Fixed"), "1"},
        {_("Dynamic"), "2"},
        {NULL, NULL},
    };
    #endif
#ifdef CR_POCKETBOOK
    item_def_t rotate_mode_options[] = {
        {"360°", "0"},
        {"180°", "1"},
        {_("180+slow next page"), "2"},
        {_("180+slow prev/next page"), "3"},
        {_("180+FAST next page"), "4"},
        {_("180+FAST prev/next page"), "5"},
        {_("180+FAST next/prev page"), "6"},
        {NULL, NULL}
    };
    item_def_t dict_position_options[] = {
        {_("Away from the word"), "0"},
        {_("At the top"), "1"},
        {_("At the bottom"), "2"},
        {NULL, NULL}
    };
    item_def_t dict_keyboard_options[] = {
        {_("CoolReader, with night mode"), "0"},
        {_("Firmware"), "1"},
        {NULL, NULL}
    };
    item_def_t dict_exact_options[] = {
        {_("With nearest words"), "0"},
        {_("Exact"), "1"},
        {NULL, NULL}
    };
    // percent of the font size the word list and the article of the dictionary window have by
    // themselves (a tester asked for more values: "there is room on the screen")
    item_def_t dict_list_font_options[] = {
        {"50%", "50"},
        {"60%", "60"},
        {"70%", "70"},
        {"80%", "80"},
        {"90%", "90"},
        {"100%", "100"},
        {"110%", "110"},
        {"125%", "125"},
        {"150%", "150"},
        {"175%", "175"},
        {"200%", "200"},
        {NULL, NULL}
    };
#ifdef CR3_PAGEDOC
    // the picture mode of PDF and DjVu: the values are PbPageScale and PbPageLeafing (pb_pageview.h)
    item_def_t page_scale_options[] = {
        {_("Whole page"), "0"},
        {_("Page width"), "1"},
        {_("Whole content"), "2"},
        {_("Content width"), "3"},
        {_("Automatic, every page levelled"), "5"},     // PB_PAGE_SCALE_AUTO; 4 is the own frame of a file
        {NULL, NULL}
    };
    item_def_t page_leafing_options[] = {
        {_("Next page at once"), "0"},
        {_("By frames"), "1"},
        {_("As a ribbon"), "2"},
        {NULL, NULL}
    };
    item_def_t menu_window_options[] = {
        {_("Over the page"), "1"},
        {_("On the whole screen"), "0"},
        {NULL, NULL}
    };
    item_def_t page_number_options[] = {
        {_("Off"), "0"},
        {_("On"), "1"},
        {NULL, NULL}
    };
    // PROP_POCKETBOOK_PAGES_ORIENTATION: the angles named as in "Page orientation"
    item_def_t page_orientation_options[] = {
        {_("As the books"), "-1"},
        {_("0` (Portrait)"), "0"},
        {_("90 `"), "1"},
        {_("180 `"), "2"},
        {_("270 `"), "3"},
        {NULL, NULL}
    };
    // PROP_POCKETBOOK_PAGES_TEXT
    item_def_t pdf_text_options[] = {
        {_("As the original"), "0"},
        {_("As a book"), "1"},
        {NULL, NULL}
    };
#endif
#ifdef CR_POCKETBOOK
    // PbOpenWith (pb_openwith.h)
    item_def_t open_with_options[] = {
        {_("No"), "0"},
        {_("In the Open with list"), "1"},
        {_("By default"), "2"},
        {NULL, NULL}
    };
    // the file manager (pb_filemgr.h)
    item_def_t fm_view_options[] = {
        {_("With covers"), "0"},
        {_("One line"), "1"},
        {_("Compact"), "2"},
        {NULL, NULL}
    };
    item_def_t fm_cover_size_options[] = {
        {_("Small"), "0"},
        {_("Medium"), "1"},
        {_("Large"), "2"},
        {NULL, NULL}
    };
    item_def_t fm_sort_options[] = {
        {_("File name"), "0"},
        {_("Author, then title"), "1"},
        {_("Title, then author"), "2"},
        {_("Date"), "3"},
        {_("Size"), "4"},
        {NULL, NULL}
    };
    item_def_t fm_sort_desc_options[] = {
        {_("Ascending"), "0"},
        {_("Descending"), "1"},
        {NULL, NULL}
    };
    item_def_t fm_start_options[] = {
        {_("Where I left the program"), "0"},
        {_("The book read last"), "1"},
        {_("The file manager"), "2"},
        {_("Recent books"), "3"},
        {_("The folder of the book read last"), "4"},
        {NULL, NULL}
    };
    item_def_t wt_port_options[] = {
        {"8080", "8080"},
        {"8000", "8000"},
        {"8888", "8888"},
        {"80", "80"},
        {NULL, NULL}
    };
    item_def_t wt_idle_options[] = {
        {_("5 minutes"), "5"},
        {_("10 minutes"), "10"},
        {_("20 minutes"), "20"},
        {_("30 minutes"), "30"},
        {_("Never"), "0"},
        {NULL, NULL}
    };
#endif
    item_def_t rotate_angle_options[] = {
        {"20°", "0"},
        {"25°", "1"},
        {"30°", "2"},
        {"35°", "3"},
        {"40°", "4"},
        {"45°", "5"},
        {"50°", "6"},
        {"55°", "7"},
        {"60°", "8"},
        {"65°", "9"},
        {"70°", "10"},
        {NULL, NULL}
    };
    item_def_t gray_buffer_bpp[] = {
        {_("Auto"), "0"},
        {_("2 BPP"), "2"},
        {_("3 BPP"), "3"},
        {_("4 BPP"), "4"},
        {_("8 BPP"), "8"},
        {NULL, NULL}
    };
#endif

    item_def_t image_scaling_modes[] = {
        {_("Disabled (1:1)"), "0"},
        {_("Integer scale"), "1"},
        {_("Arbitrary scale"), "2"},
        {NULL, NULL}
    };

    item_def_t image_scaling_factors[] = {
        {_("Auto"), "0"},
        {_("*1"), "1"},
        {_("*2"), "2"},
        {_("*3"), "3"},
        {NULL, NULL}
    };

    item_def_t font_gammas[] = {
        {"0.3",  "0.3"},
        {"0.35", "0.35"},
        {"0.4",  "0.4"},
        {"0.45", "0.45"},
        {"0.5",  "0.5"},
        {"0.55", "0.55"},
        {"0.6",  "0.6"},
        {"0.65", "0.65"},
        {"0.7",  "0.7"},
        {"0.75", "0.75"},
        {"0.8",  "0.8"},
        {"0.85", "0.85"},
        {"0.9",  "0.9"},
        {"0.95", "0.95"},
        {"1.0",  "1.0"},
        {"1.05", "1.05"},
        {"1.1",  "1.1"},
        {"1.15", "1.15"},
        {"1.2",  "1.2"},
        {"1.25", "1.25"},
        {"1.3",  "1.3"},
        {"1.35", "1.35"},
        {"1.4",  "1.4"},
        {"1.45", "1.45"},
        {"1.5",  "1.5"},
        {"1.55", "1.55"},
        {"1.6",  "1.6"},
        {"1.65", "1.65"},
        {"1.7",  "1.7"},
        {"1.75", "1.75"},
        {"1.8",  "1.8"},
        {"1.85", "1.85"},
        {"1.9",  "1.9"},
        {"1.95", "1.95"},
        {"2.0",  "2.0"},
        {"2.5",  "2.5"},
        {"3.0",  "3.0"},
        {"4.0",  "4.0"},
        {"5.0",  "5.0"},
        {"7.0",  "7.0"},
        {"11.0", "11.0"},
        {NULL, NULL}
    };

    item_def_t font_hinting[] = {
        {_("No hinting"), "0"},
        {_("Use bytecode"), "1"},
        {_("Autohinting"), "2"},
        {NULL, NULL}
    };

    item_def_t css_styles[] = {
        {_("Default paragraph formatting"), "styles.def"},
        {C_("CSS", "Title"), "styles.title"},
        {_("Subtitle"), "styles.subtitle"},
        {_("Preformatted text / code"), "styles.pre"},
        {_("Link"), "styles.link"},
        {_("Cite"), "styles.cite"},
        {_("Epigraph"), "styles.epigraph"},
        {_("Poem"), "styles.poem"},
        {_("Text / Cite / Epigraph author"), "styles.text-author"},
        {_("Footnote"), "styles.footnote"},
        {_("Footnote link"), "styles.footnote-link"},
        {_("Footnote title"), "styles.footnote-title"},
        {_("Annotation"), "styles.annotation"},
        {NULL, NULL}
    };

    const char * css_style_icons[] = {
        "cr3_option_styles_default",
        "cr3_option_styles_title",
        "cr3_option_styles_subtitile",
        "cr3_option_styles_pre",
        "cr3_option_styles_link",
        "cr3_option_styles_cite",
        "cr3_option_styles_epigraph",
        "cr3_option_styles_poem",
        "cr3_option_styles_author",
        "cr3_option_styles_footnote",
        "cr3_option_styles_footnote_link",
        "cr3_option_styles_footnote_title",
        "cr3_option_styles_annotation",
    };

    item_def_t tap_zone_sizes[] = {
        {"20%",  "20"},
        {"25%",  "25"},
        {"30%",  "30"},
        {"33%",  "33"},
        {"40%",  "40"},
        {"50%",  "50"},
        {"60%",  "60"},
        {NULL, NULL}
    };

    CRLog::trace("showSettingsMenu() - %d property values found", props->getCount() );

    setSkinName(lString32("#settings"));
    //setSkinName(lString32(U"#main"));

    LVFontRef valueFont( fontMan->GetFont( VALUE_FONT_SIZE, 400, true, css_ff_sans_serif, lString8("Arial")) );
    CRMenu * mainMenu = this;
    mainMenu->setAccelerators( _menuAccelerators );

#ifndef CR_POCKETBOOK
    createFontFaceMenuItem(mainMenu, valueFont, mm_FontFace, _("Default font face"),
                           "cr3_option_font_face", PROP_FONT_FACE);
    createFontSizeMenu( _wm, mainMenu, cr_font_sizes, sizeof(cr_font_sizes)/sizeof(int),
                       "cr3_option_font_size", props, PROP_FONT_SIZE);
#endif

    // The order of the settings menu (a tester found the list scattered: the fonts and the formatting
    // at the top, the styles nearly at the end, the cache between the dictionary and the catalogs):
    // the text of a book (font, formatting, styles, page), the screen and the view of PDF and DjVu,
    // the control and the dictionary, the screens of the catalogs and of the statistics, then the
    // program itself (what it opens, its update, its cache, debugging).
    CRMenu * fontSettingsMenu = new CRMenu( _wm, mainMenu, _menuItemId++, _("Font settings"),
                                           "cr3_option_font_settings", LVFontRef(), valueFont, CRPropRef());
    fontSettingsMenu->setSkinName(lString32("#settings"));
    fontSettingsMenu->setAccelerators( _menuAccelerators );

#ifdef CR_POCKETBOOK
    // The face, the size and the weight of the font are chosen by a sample on a screen of their
    // own (pb_fontpick.h). They are the first three items of "Font settings": they stood in the
    // settings menu itself, three font items in a row beside the folder of the font settings,
    // and the user asked to put them into it. The screen of an item comes back to this submenu
    // (CRSettingsScreenItem, V3DocViewWin::showSettingsMenu).
    fontSettingsMenu->addItem( new CRSettingsPickItem( fontSettingsMenu, PB_CMD_FONT_FACE, _("Default font face"),
                                                       "cr3_option_font_face", props, PROP_FONT_FACE ) );
    fontSettingsMenu->addItem( new CRSettingsPickItem( fontSettingsMenu, PB_CMD_FONT_SIZE, _("Default font size"),
                                                       "cr3_option_font_size", props, PROP_FONT_SIZE ) );
    fontSettingsMenu->addItem( new CRSettingsPickItem( fontSettingsMenu, PB_CMD_FONT_WEIGHT, _("Font weight"),
                                                       "cr3_option_font_weight", props, PROP_FONT_BASE_WEIGHT, true ) );
    // (the owner: on a gray screen the item is there, gray and doing nothing)
    if ( pbColorScreenFound() )
        fontSettingsMenu->addItem( new CRSettingsColorItem( fontSettingsMenu, PB_CMD_FONT_COLOR, _("Font color"), "cr3_option_font_face", props ) );
    else
        fontSettingsMenu->addItem( new CRInactiveMenuItem( fontSettingsMenu, PB_CMD_FONT_COLOR,
            ( lString8( _("Font color") ) + "\t" + _("for a color screen only") ).c_str() ) );
#else
    createSettingsMenuItem(fontSettingsMenu, mm_Embolden, _("Font weight"), "cr3_option_font_weight",
                           valueFont, PROP_FONT_BASE_WEIGHT, font_weights);
#endif
    createSettingsMenuItem(fontSettingsMenu, mm_FontAntiAliasing, _("Font antialiasing"),
                           "cr3_option_font_antialiasing", valueFont,
                           PROP_FONT_ANTIALIASING, antialiasing_modes);
    createSettingsMenuItem(fontSettingsMenu, mm_FontHinting, _("Font hinting"), "cr3_option_font_hinting",
                           valueFont, PROP_FONT_HINTING, font_hinting);
    createSettingsMenuItem(fontSettingsMenu, mm_Kerning, _("Font kerning"), "cr3_option_font_kerning",
                           valueFont, PROP_FONT_KERNING_ENABLED, on_off_option);
    // The font embolding of the old engine is the Font weight item above now
    // (V3DocViewWin::convertFontWeight converts the saved value).
    createSettingsMenuItem(fontSettingsMenu, mm_Tracking, _("Tracking"), "cr3_option_font_tracking",
                           valueFont, PROP_FONT_TRACKING, tracking);
    createSettingsMenuItem(fontSettingsMenu, mm_fontGamma, _("Font Gamma"), "cr3_option_font_gamma",
                           valueFont, PROP_FONT_GAMMA, font_gammas);
    createSettingsMenuItem(fontSettingsMenu, mm_EmbeddedFonts, _("Document embedded fonts"),
                           "cr3_option_embedded_fonts", valueFont, PROP_EMBEDDED_FONTS, on_off_option);

    createFontFaceMenuItem(fontSettingsMenu, valueFont, mm_FontFallbackFace, _("Fallback font face"),
                           "cr3_option_font_fallback_face", PROP_FALLBACK_FONT_FACE);

#ifdef CR_POCKETBOOK
    createMenuFontItems( fontSettingsMenu, valueFont );
#endif

    fontSettingsMenu->reconfigure( 0 );
    mainMenu->addItem( fontSettingsMenu );

    CRMenu * formatSettingsMenu = new CRMenu( _wm, mainMenu, _menuItemId++, _("Formatting settings"),
                                             "cr3_option_format", LVFontRef(), valueFont, CRPropRef());
    formatSettingsMenu->setSkinName(lString32("#settings"));
    formatSettingsMenu->setAccelerators( _menuAccelerators );

    createSettingsMenuItem(formatSettingsMenu, mm_InterlineSpace, _("Interline space"),
                           "cr3_option_format_interline_space", valueFont,
                           PROP_INTERLINE_SPACE, interline_spaces);

    //====== Hyphenation ==========
    if ( HyphMan::getDictList() ) {
        // strings from CREngine - just to catch by gettext tools
        _("[No Hyphenation]");
        _("[Algorythmic Hyphenation]");
        CRMenu * hyphMenu = new CRMenu(_wm, formatSettingsMenu, mm_Hyphenation,
                                       _("Hyphenation"), "cr3_option_hyph",
                                       LVFontRef(), valueFont, props, PROP_HYPHENATION_DICT );
        for ( int i=0; i<HyphMan::getDictList()->length(); i++ ) {
            HyphDictionary * item = HyphMan::getDictList()->get( i );
            hyphMenu->addItem( new CRMenuItem( hyphMenu, i,
                                              item->getTitle(),
                                              LVImageSourceRef(),
                                              LVFontRef(), item->getId().c_str() ) );
        }
        hyphMenu->setAccelerators( _menuAccelerators );
        hyphMenu->setSkinName(lString32("#settings"));
        hyphMenu->reconfigure( 0 );
        formatSettingsMenu->addItem( hyphMenu );
    }
    createSettingsMenuItem(formatSettingsMenu, mm_PreformattedText, _("Preformatted text"),
                           "cr3_option_format_pre", valueFont, PROP_TXT_OPTION_PREFORMATTED,
                           on_off_option);
    createSettingsMenuItem(formatSettingsMenu, mm_SpaceCondensing, _("Space condensing percent"),
                           "cr3_option_format_space_condens", valueFont,
                           PROP_FORMAT_MIN_SPACE_CONDENSING_PERCENT, space_condensing_percent);
    createSettingsMenuItem(formatSettingsMenu, mm_SpaceExpanding, _("Letter spacing in justified lines"),
                           "cr3_option_format_space_expand", valueFont,
                           PROP_FORMAT_MAX_ADDED_LETTER_SPACING_PERCENT, added_letter_spacing_percent);
    createSettingsMenuItem(formatSettingsMenu, mm_FloatingPunctuation, _("Floating punctuation"),
                           "cr3_option_format_floating_punct",
                           valueFont, PROP_FLOATING_PUNCTUATION, on_off_option);

    //====== Image scaling ==============
    CRMenu * scalingMenu = new CRMenu(_wm, formatSettingsMenu, mm_ImageScaling,
                                      _("Image scaling"), "cr3_option_scaling", LVFontRef(),
                                      valueFont, CRPropRef() );
    scalingMenu->setAccelerators( _menuAccelerators );
    scalingMenu->setSkinName(lString32("#settings"));

    createSettingsMenuItem(scalingMenu, mm_blockImagesZoominMode, _("Block image scaling mode"),
                           "cr3_option_scaling_block_mode", valueFont,
                           PROP_IMG_SCALING_ZOOMIN_BLOCK_MODE, image_scaling_modes);
    createSettingsMenuItem(scalingMenu, mm_blockImagesZoominScale, _("Block image max zoom"),
                           "cr3_option_scaling_block_max_zoom", valueFont,
                           PROP_IMG_SCALING_ZOOMIN_BLOCK_SCALE, image_scaling_factors);
    createSettingsMenuItem(scalingMenu, mm_inlineImagesZoominMode, _("Inline image scaling mode"),
                           "cr3_option_scaling_inline_mode", valueFont,
                           PROP_IMG_SCALING_ZOOMIN_INLINE_MODE, image_scaling_modes);
    createSettingsMenuItem(scalingMenu, mm_inlineImagesZoominScale, _("Inline image max zoom"),
                           "cr3_option_scaling_inline_max_zoom", valueFont,
                           PROP_IMG_SCALING_ZOOMIN_INLINE_SCALE, image_scaling_factors);

    scalingMenu->reconfigure( 0 );
    formatSettingsMenu->addItem( scalingMenu );
    formatSettingsMenu->reconfigure( 0 );
    mainMenu->addItem( formatSettingsMenu );

    CRMenu * stylesMenu = new CRMenu(_wm, mainMenu, _menuItemId++,
                                     _("Style settings"),
                                     "cr3_option_styles", LVFontRef(), valueFont, CRPropRef() );
    stylesMenu->setAccelerators( _menuAccelerators );
    stylesMenu->setSkinName(lString32("#settings"));

    createSettingsMenuItem(stylesMenu, mm_EmbeddedStyles, _("Document embedded styles"),
                           "cr3_option_styles_embedded",
                           valueFont, PROP_EMBEDDED_STYLES, on_off_option);
    for ( int i=0; css_styles[i].translate_default; i++) {
        CRMenu * styleMenu = new CRMenu(_wm, stylesMenu, _menuItemId++,
                                        lString32(css_styles[i].translate_default),
                                        css_style_icons[i], LVFontRef(), valueFont, CRPropRef() );
        styleMenu->setAccelerators( _menuAccelerators );
        styleMenu->setSkinName(lString32("#settings"));
        createStyleMenuItems(styleMenu, valueFont, css_styles[i].value );
        styleMenu->reconfigure( 0 );
        stylesMenu->addItem( styleMenu );
    }
    stylesMenu->reconfigure( 0 );
    mainMenu->addItem( stylesMenu );

    CRMenu * pageSettingsMenu = new CRMenu( _wm, mainMenu, _menuItemId++, _("Page settings"),
                                           "cr3_option_page", LVFontRef(), valueFont, CRPropRef());
    pageSettingsMenu->setSkinName(lString32("#settings"));
    pageSettingsMenu->setAccelerators( _menuAccelerators );

    createSettingsMenuItem(pageSettingsMenu, mm_StatusLine, _("Status line"),
                           "cr3_option_page_status", valueFont, PROP_STATUS_LINE, status_line);

    //====== Status line settings ========
    CRMenu * statusMenu = new CRMenu(_wm, pageSettingsMenu, mm_StatusMenu,
                                     _("Status line settings"), "cr3_option_status",
                                     LVFontRef(), valueFont, CRPropRef() );
    statusMenu->setAccelerators( _menuAccelerators );
    statusMenu->setSkinName(lString32(U"#settings"));

    createFontFaceMenuItem(statusMenu, valueFont, _menuItemId++, _("Font face"),
                           "cr3_option_status_font_face", PROP_STATUS_FONT_FACE);

    unsigned sizesCount = sizeof(cr_status_font_sizes)/sizeof(cr_status_font_sizes[0]);
    for(unsigned i = 0; i < sizesCount; i++) {
        cr_status_font_sizes[i] = MIN_STATUS_FONT_SIZE + i;
    }
    createFontSizeMenu( _wm, statusMenu, cr_status_font_sizes, sizesCount, "cr3_option_status_font_size",
                       props, PROP_STATUS_FONT_SIZE);
    createSettingsMenuItem(statusMenu, mm_StatusFontEmbolden, _("Font weight"),
                           "cr3_option_status_font_weight", valueFont, PROP_STATUS_FONT_EMBOLDEN,
                           embolden_mode);
    createSettingsMenuItem(statusMenu, mm_TimeFormat, _("Time format"),
                           "cr3_option_status_time_format", valueFont, PROP_TIME_FORMAT, time_format_option);
    createSettingsMenuItem(statusMenu, mm_ShowTime, _("Show time"),
                           "cr3_option_status_show_time", valueFont, PROP_SHOW_TIME, on_off_option);
    createSettingsMenuItem(statusMenu, mm_ShowTitle, _("Show title"),
                           "cr3_option_status_show_title", valueFont, PROP_SHOW_TITLE, on_off_option);
    createSettingsMenuItem(statusMenu, mm_ShowBattery, _("Show battery"),
                           "cr3_option_status_show_battery", valueFont, PROP_SHOW_BATTERY, on_off_option);
    createSettingsMenuItem(statusMenu, mm_ShowBatteryPercent, _("Show battery percent"),
                           "cr3_option_status_battery_percent", valueFont, PROP_SHOW_BATTERY_PERCENT,
                           on_off_option);
    createSettingsMenuItem(statusMenu, mm_ShowPosPercent, _("Show position percent"),
                           "cr3_option_status_pos_percent", valueFont, PROP_SHOW_POS_PERCENT, on_off_option);
    createSettingsMenuItem(statusMenu, mm_ShowPageCount, _("Show page count"),
                           "cr3_option_status_page_count", valueFont, PROP_SHOW_PAGE_COUNT, on_off_option);
    createSettingsMenuItem(statusMenu, mm_ShowPagesTillChapterEnd, _("Show page count till chapter end"),
                           "cr3_option_status_chapter_end", valueFont, PROP_SHOW_CHAPTER_PAGES_REMAIN,
                           on_off_option);
    createSettingsMenuItem(statusMenu, mm_ShowPageNumber, _("Show page number"),
                           "cr3_option_status_page_number", valueFont, PROP_SHOW_PAGE_NUMBER, on_off_option);
    createSettingsMenuItem(statusMenu, mm_ShowPublisherPages, _("Page numbers of the paper book (EPUB)"),
                           "cr3_option_status_page_number", valueFont, PROP_SHOW_PUBLISHER_PAGES, on_off_option);
    createSettingsMenuItem(statusMenu, mm_showChapterMarks, _("Show chapter marks"),
                           "cr3_option_status_chapter_marks", valueFont, PROP_STATUS_CHAPTER_MARKS,
                           on_off_option);
    statusMenu->reconfigure( 0 );
    pageSettingsMenu->addItem( statusMenu );
    //====== End of Status line  ========

    //====== Margins ==============
    CRMenu * marginsMenu = new CRMenu(_wm, pageSettingsMenu, mm_PageMargins,
                                      _("Page margins"), "cr3_option_margins",
                                      LVFontRef(), valueFont, CRPropRef() );
    marginsMenu->setAccelerators( _menuAccelerators );
    marginsMenu->setSkinName(lString32("#settings"));

    createSettingsMenuItem(marginsMenu, mm_PageMarginTop, _("Top margin"),
                           "cr3_option_margins_top", valueFont, PROP_PAGE_MARGIN_TOP, page_margins);
    createSettingsMenuItem(marginsMenu, mm_PageMarginBottom, _("Bottom margin"),
                           "cr3_option_margins_bottom", valueFont, PROP_PAGE_MARGIN_BOTTOM, page_margins);
    createSettingsMenuItem(marginsMenu, mm_PageMarginLeft, _("Left margin"),
                           "cr3_option_margins_left", valueFont, PROP_PAGE_MARGIN_LEFT, page_margins);
    createSettingsMenuItem(marginsMenu, mm_PageMarginRight, _("Right margin"),
                           "cr3_option_margins_right", valueFont, PROP_PAGE_MARGIN_RIGHT, page_margins);
    marginsMenu->reconfigure( 0 );
    pageSettingsMenu->addItem( marginsMenu );
    //====== End of Margins ==============
    createSettingsMenuItem(pageSettingsMenu, mm_Footnotes, _("Footnotes at page bottom"),
                           "cr3_option_page_footnotes", valueFont, PROP_FOOTNOTES, on_off_option);
#ifdef POCKETBOOK_PRO
    item_def_t notes_window_options[] = {
        {_("By a tap"), "1"},
        {_("By a long tap"), "2"},
        {_("Off"), "0"},
        {NULL, NULL}
    };
    createSettingsMenuItem(pageSettingsMenu, mm_NotesWindow, _("Footnotes over the page"),
                           "cr3_option_page_footnotes", valueFont, PROP_POCKETBOOK_NOTES_WINDOW, notes_window_options);
#endif

    pageSettingsMenu->reconfigure( 0 );
    mainMenu->addItem( pageSettingsMenu );

    CRMenu * displaySettingsMenu = new CRMenu( _wm, mainMenu, _menuItemId++, _("Display settings"),
                                              "cr3_option_display", LVFontRef(), valueFont, CRPropRef());
    displaySettingsMenu->setSkinName(lString32("#settings"));
    displaySettingsMenu->setAccelerators( _menuAccelerators );

#if CR_INTERNAL_PAGE_ORIENTATION==1 || defined(CR_POCKETBOOK)
    CRMenu * orientationMenu = createOrientationMenu(_wm, displaySettingsMenu, props);
    displaySettingsMenu->addItem( orientationMenu );
#endif
    createSettingsMenuItem(displaySettingsMenu, mm_LandscapePages, _("Landscape pages"),
                           "cr3_option_display_landscape", valueFont, PROP_LANDSCAPE_PAGES, landscape_pages);
    createSettingsMenuItem(displaySettingsMenu, mm_Inverse, _("Inverse display"),
                           "cr3_option_display_inverse", valueFont, PROP_DISPLAY_INVERSE, inverse_mode);
#ifdef CR_POCKETBOOK
    // (the owner: to read on old paper, as in CoolReader for Android; four or eight levels of gray are too few for it)
    if ( _wm->getScreen()->getCanvas()->GetBitsPerPixel() >= 4 )
        displaySettingsMenu->addItem( new CRSettingsPaperItem( displaySettingsMenu, PB_CMD_PAPER, _("Page background"),
                                                           "cr3_option_display", props ) );
#endif
#if 0
    createSettingsMenuItem(displaySettingsMenu, mm_BookmarkIcons, _("Show bookmark icons"),
                           "cr3_option_display_bm_icons", valueFont, PROP_BOOKMARK_ICONS, bookmark_icons);
#endif
    createSettingsMenuItem(displaySettingsMenu, mm_HighlightBookmarks, _("Highlight bookmarks"),
                           "cr3_option_display_bm_highlight", valueFont, PROP_HIGHLIGHT_COMMENT_BOOKMARKS,
                           highlight_bookmark);
#if ENABLE_UPDATE_MODE_SETTING==1
    createSettingsMenuItem(displaySettingsMenu, mm_FastUpdates, _("Display update mode"),
                           "cr3_option_display_update_mode", valueFont, PROP_DISPLAY_FULL_UPDATE_INTERVAL,
                           screen_update_options);
#endif


    //====== Display Settings > Standby Settings ========
    if( (QueryTouchpanel() != 0) ) {
        createSettingsMenuItem(displaySettingsMenu, mm_Standby, _("Standby"),
                               "cr3_option_display_standby", valueFont, PROP_DISPLAY_STANDBY, standby);
    }
    //====== Display Settings > Standby Settings ========


    if ( _wm->getScreen()->getTurboUpdateSupported() ) {
        createSettingsMenuItem(displaySettingsMenu, mm_TurboUpdateMode, _("Turbo update mode"),
                               "cr3_option_display_turbo", valueFont, PROP_DISPLAY_TURBO_UPDATE_MODE,
                               turbo_update_options);
    }
#ifdef CR_POCKETBOOK
    // The next page is drawn while the page shown is read, so that a page turn only shows it
    // (pbPageShown in cr3pocketbook.cpp). With the items about the speed of the screen.
    createSettingsMenuItem(displaySettingsMenu, mm_pagePrepare, _("Prepare next page"),
                           "cr3_option_display_page_prepare", valueFont, PROP_POCKETBOOK_PAGE_PREPARE,
                           on_off_option);
    createSettingsMenuItem(displaySettingsMenu, mm_grayBufferMode, _("Gray buffer depth (needs restart)"),
                           "cr3_option_display_buffer_depth", valueFont, PROP_POCKETBOOK_GRAYBUFFER_BPP,
                           gray_buffer_bpp);
    // A colour screen (pb_color.h): the row is there only on a reader that has one. With the
    // colour on, the buffers are 32 bits of colour and the depth above is not used.
    if (pbColorScreenFound())
        createSettingsMenuItem(displaySettingsMenu, mm_colorScreen, _("Color on a color screen (needs restart)"),
                               "cr3_option_display_buffer_depth", valueFont, PROP_POCKETBOOK_COLOR,
                               on_off_option);
#endif
#ifdef POCKETBOOK_PRO
    if( canUseNewTouchToc() ) {
        createSettingsMenuItem(displaySettingsMenu, mm_useNewTouchTOC, _("Use new TOC menu"),
                               "cr3_option_use_new_touch_toc", valueFont, PROP_USE_NEW_TOUCH_TOC,
                               on_off_option);
        createSettingsMenuItem(displaySettingsMenu, mm_tocPageNumbers, _("Page numbers in TOC"),
                               "cr3_option_toc_page_numbers", valueFont, PROP_TOC_PAGE_NUMBERS,
                               on_off_option);
    }
#endif
#ifdef CR_POCKETBOOK
    if( pbLargeScreen() )
        createSettingsMenuItem(displaySettingsMenu, mm_menuWindow, _("Menu and settings"),
                               "cr3_option_display", valueFont, PROP_POCKETBOOK_MENU_WINDOW, menu_window_options);
    // both lists of the contents, the touch one and the plain one: the first level and the
    // branch of the page read, or every level (pb_toctree.h)
    createSettingsMenuItem(displaySettingsMenu, mm_tocCollapsed, _("Contents: levels closed"),
                           "cr3_option_toc_page_numbers", valueFont, PROP_POCKETBOOK_TOC_COLLAPSED,
                           on_off_option);
#endif
    CRSkinList &skins = wm->getSkinList();
    if (skins.length() > 1) {
        CRSkinSelectMenu * skinsMenu = new CRSkinSelectMenu(_wm, displaySettingsMenu, mm_Skin,
                                       _("Skin"), valueFont, props);
        for ( int i=0; i<skins.length(); i++ ) {
            CRSkinListItem * item = skins.get( i );
            skinsMenu->addItem( new CRMenuItem( skinsMenu, i,
                                              item->getTitle(),
                                              LVImageSourceRef(),
                                              LVFontRef(), item->getId().c_str() ) );
        }
        skinsMenu->setAccelerators( _menuAccelerators );
        skinsMenu->setSkinName(lString32("#settings"));
        skinsMenu->reconfigure( 0 );
        displaySettingsMenu->addItem( skinsMenu );
    }
    displaySettingsMenu->reconfigure( 0 );
    mainMenu->addItem( displaySettingsMenu );

    // a group: opened by a tap; its items with two or three values are switched in place
    CRMenu * controlSettingsMenu = new CRSettingsGroupMenu( _wm, mainMenu, _menuItemId++, _("Control settings"),
                                                           "cr3_option_controls", valueFont, CRPropRef());
    controlSettingsMenu->setSkinName(lString32("#settings"));
    controlSettingsMenu->setAccelerators( _menuAccelerators );
#ifdef CR_POCKETBOOK
    if (isGSensorSupported()) {
        createSettingsMenuItem(controlSettingsMenu, mm_rotateMode, _("Rotate"),
                               "cr3_option_control_rotate", valueFont, PROP_POCKETBOOK_ROTATE_MODE,
                               rotate_mode_options);
        createSettingsMenuItem(controlSettingsMenu, mm_rotateAngle, _("Page turn angle"),
                               "cr3_option_control_turn", valueFont, PROP_POCKETBOOK_ROTATE_ANGLE,
                               rotate_angle_options);
    }
#endif
#ifndef CR_POCKETBOOK
    CRControlsMenu * controlsMenu =
            new CRControlsMenu(controlSettingsMenu, mm_Controls, props, lString32("main"), 8, _rect);
    controlsMenu->setAccelerators( _menuAccelerators );
    controlsMenu->setSkinName(lString32("#settings"));
    controlsMenu->setValueFont(valueFont);
    controlsMenu->reconfigure( 0 );
    controlSettingsMenu->addItem( controlsMenu );
#endif
    if (getWindowManager()->getScreen()->isTouchSupported()) {
        CRTapZoneSettingsMenuItem * touchMenu = new CRTapZoneSettingsMenuItem(controlSettingsMenu, props,
                                                                              _("Tap action"), PROP_TAP_ZONE_ACTION);
        controlSettingsMenu->addItem(touchMenu);
        touchMenu = new CRTapZoneSettingsMenuItem(controlSettingsMenu, props, _("Long tap action"),
                                                  PROP_TAP_ZONE_ACTION_LONG);
        controlSettingsMenu->addItem(touchMenu);

        createSettingsMenuItem(controlSettingsMenu, mm_TapZoneSize, _("Height of the upper tap zone"),
                               "cr3_option_tap_zone_upper_height", valueFont, PROP_TAP_ZONE_HEIGHT_1,
                               tap_zone_sizes);
        createSettingsMenuItem(controlSettingsMenu, mm_TapZoneSize, _("Height of the middle tap zone"),
                               "cr3_option_tap_zone_mid_height", valueFont, PROP_TAP_ZONE_HEIGHT_2,
                               tap_zone_sizes);
        createSettingsMenuItem(controlSettingsMenu, mm_TapZoneSize, _("Width of the left tap zone"),
                               "cr3_option_tap_zone_left_width", valueFont, PROP_TAP_ZONE_WIDTH_1,
                               tap_zone_sizes);
        createSettingsMenuItem(controlSettingsMenu, mm_TapZoneSize, _("Width of the middle tap zone"),
                               "cr3_option_tap_zone_mid_width", valueFont, PROP_TAP_ZONE_WIDTH_2,
                               tap_zone_sizes);

        createSettingsMenuItem(controlSettingsMenu, mm_CtrlPageTurnSwipes, _("Page Turn Swipes"),
                               "cr3_option_ctrl_page_turn_swipes", valueFont, PROP_CTRL_PAGE_TURN_SWIPES, on_off_option);
        createSettingsMenuItem(controlSettingsMenu, mm_CtrlRtlPageTurn, _("Right-to-left books"),
                               "cr3_option_ctrl_rtl_page_turn", valueFont, PROP_CTRL_RTL_PAGE_TURN, rtl_page_turn);
        #ifdef POCKETBOOK_PRO_FW5
        createSettingsMenuItem(controlSettingsMenu, mm_CtrlFrontLightSwipes, _("Front Light Swipes"),
                               "cr3_option_ctrl_front_light_swipes", valueFont, PROP_CTRL_FRONT_LIGHT_SWIPES, front_light_swipes);
        #endif
        #if defined(POCKETBOOK_PRO) && !defined(POCKETBOOK_PRO_PRO2)
        createSettingsMenuItem(controlSettingsMenu, mm_CtrlPinchZoom, _("Pinch zoom"),
                               "cr3_option_ctrl_pinch_zoom", valueFont, PROP_CTRL_PINCH_ZOOM, on_off_option);
        #endif
    }
#ifdef CR_POCKETBOOK
    // The items of the main menu, each chosen from the actions the tap zones are chosen from (a
    // tester: they could be changed only in keymaps.ini, by hand). The rows start as the menu is:
    // from [mainMenuItems] of the keymaps; "(No action)" leaves a row out. Rows left as they
    // started are not kept when the settings are applied (mainMenuItemsChanged): the menu stays
    // that of the keymaps until an item is changed here.
    if ( !mainMenuItemsSet(props) ) {
        std::vector<lString32> items;
        mainMenuItemsOfKeymap( _wm, items );
        for ( int n = 1; n <= MAIN_MENU_ITEM_COUNT; n++ )
            props->setString( lString8(PROP_MAIN_MENU_ITEM).appendDecimal(n).c_str(), items[n - 1] );
    }
    std::vector<item_def_t> actionChoices;
    for ( int i=0; availableActions[i].action_id; i++ ) {
        if( strcmp(availableActions[i].action_id, CR3_ACTION_PB_FRONT_LIGHT) == 0 && !isFrontLightSupported() )
            continue;
        #ifdef POCKETBOOK_PRO
        if( strcmp(availableActions[i].action_id, CR3_ACTION_PB_TASK_MANAGER) == 0 && !isTaskManagerSupported() )
            continue;
        #endif
        item_def_t choice;
        choice.translate_default = i == 0 ? _("(No action)")
                                          : getCommandName( availableActions[i].commandId, availableActions[i].commandParam );
        choice.value = availableActions[i].action_id;
        actionChoices.push_back( choice );
    }
    item_def_t end = { NULL, NULL };
    actionChoices.push_back( end );
    CRMenu * mainMenuSettings = new CRSettingsGroupMenu( _wm, controlSettingsMenu, mm_mainMenuItems, _("Main menu"),
                                                        "cr3_option_controls", valueFont, CRPropRef() );
    mainMenuSettings->setSkinName( lString32("#settings") );
    mainMenuSettings->setAccelerators( _menuAccelerators );
    for ( int n = 1; n <= MAIN_MENU_ITEM_COUNT; n++ ) {
        lString8 label( _("Item") );
        label << " ";
        label.appendDecimal(n);
        createSettingsMenuItem( mainMenuSettings, mm_mainMenuItems, label.c_str(), "cr3_option_controls", valueFont,
                                lString8(PROP_MAIN_MENU_ITEM).appendDecimal(n).c_str(), &actionChoices[0] );
    }
    mainMenuSettings->reconfigure( 0 );
    controlSettingsMenu->addItem( mainMenuSettings );
#endif

    // "Control settings" stands with the other folders named "... settings", under "Display
    // settings" and above the folder of PDF and DjVu (the owner: the settings of those files are a
    // thing apart; the folder stood between the two).
    if ( !controlSettingsMenu->getItems().empty()) {
        controlSettingsMenu->reconfigure( 0 );
        mainMenu->addItem( controlSettingsMenu );
    } else {
        delete controlSettingsMenu;
        controlSettingsMenu = NULL;
    }

    {
        // "File manager settings": every setting of the manager is here, and only here; under
        // "Control settings", on the first screen of the settings (the owner)
        CRMenu * fmMenu = new CRSettingsGroupMenu( _wm, mainMenu, _menuItemId++, _("File manager settings"),
                                                  "cr3_option_pages", valueFont, CRPropRef());
        fmMenu->setSkinName(lString32("#settings"));
        fmMenu->setAccelerators( _menuAccelerators );
        createSettingsMenuItem( fmMenu, mm_fmSimple, _("View of the list"), "cr3_option_pages", valueFont,
                                PROP_FM_SIMPLE, fm_view_options );
        createSettingsMenuItem( fmMenu, mm_fmCovers, _("Covers of the books"), "cr3_option_pages", valueFont,
                                PROP_FM_COVERS, on_off_option );
        createSettingsMenuItem( fmMenu, mm_fmCoverSize, _("Size of the covers"), "cr3_option_pages", valueFont,
                                PROP_FM_COVER_SIZE, fm_cover_size_options );
        createSettingsMenuItem( fmMenu, mm_fmScan, _("Titles and authors from the books"), "cr3_option_pages",
                                valueFont, PROP_FM_SCAN, on_off_option );
        createSettingsMenuItem( fmMenu, mm_fmSort, _("Sort the books by"), "cr3_option_pages", valueFont,
                                PROP_FM_SORT, fm_sort_options );
        createSettingsMenuItem( fmMenu, mm_fmSortDesc, _("Sort order"), "cr3_option_pages", valueFont,
                                PROP_FM_SORT_DESC, fm_sort_desc_options );
        createSettingsMenuItem( fmMenu, mm_fmHideEmpty, _("Hide folders without books"), "cr3_option_pages",
                                valueFont, PROP_FM_HIDE_EMPTY, on_off_option );
        createSettingsMenuItem( fmMenu, mm_fmHidden, _("Show hidden folders"), "cr3_option_pages", valueFont,
                                PROP_FM_HIDDEN, on_off_option );
        createSettingsMenuItem( fmMenu, mm_fmAllFiles, _("Show all files, not only books"), "cr3_option_pages", valueFont,
                                PROP_FM_ALL_FILES, on_off_option );
        createSettingsMenuItem( fmMenu, mm_fmStart, _("Start from the Applications screen"), "cr3_option_pages",
                                valueFont, PROP_FM_START, fm_start_options );
        // the list of the favourite folders: a tap takes one out (they are added by a long tap
        // on a folder in the manager)
        fmMenu->addItem( new CRSettingsScreenItem( fmMenu, PB_FM_CMD_FAVORITES_EDIT, _("Favourite folders") ) );
        // where the books of the network folders are downloaded to (typed on the keyboard)
        fmMenu->addItem( new CRSettingsScreenItem( fmMenu, PB_FM_CMD_DOWNLOAD_DIR, _("Folder for the downloaded books") ) );
        fmMenu->reconfigure( 0 );
        mainMenu->addItem( fmMenu );
    }

    {
        // "Wi-Fi transfer settings": the books sent from a phone or a computer to the reader; the
        // transfer starts from here (the owner: it belongs to the settings, not to the manager)
        CRMenu * wtMenu = new CRSettingsGroupMenu( _wm, mainMenu, _menuItemId++, _("Wi-Fi transfer settings"),
                                                  "cr3_option_pages", valueFont, CRPropRef());
        wtMenu->setSkinName(lString32("#settings"));
        wtMenu->setAccelerators( _menuAccelerators );
        wtMenu->addItem( new CRSettingsScreenItem( wtMenu, PB_WT_CMD_START, _("Start the Wi-Fi transfer") ) );
        wtMenu->addItem( new CRSettingsScreenItem( wtMenu, PB_WT_CMD_FOLDER, _("Folder for the books sent over Wi-Fi") ) );
        createSettingsMenuItem( wtMenu, mm_wtPort, _("Port"), "cr3_option_pages", valueFont, PROP_WT_PORT,
                                wt_port_options );
        createSettingsMenuItem( wtMenu, mm_wtIdle, _("Stop without files after"), "cr3_option_pages", valueFont,
                                PROP_WT_IDLE, wt_idle_options );
        wtMenu->reconfigure( 0 );
        mainMenu->addItem( wtMenu );
    }

#ifdef CR3_PAGEDOC
    // One group for the picture mode of PDF and DjVu files, with one set of values (the owner,
    // after a tester: "the settings are the same, as the way these files are read is"; they were
    // two groups with the same items). It holds what is special to these files, mostly to books
    // of pictures; a text taken from such a file is shown with the common font and style settings,
    // so there is no font here. An item with two or three values is switched by a tap in place, as
    // in the other groups. Whether the reader opens these files with this program stands in "File
    // associations", with the other kinds of files.
    {
        CRMenu * pageMenu = new CRSettingsGroupMenu( _wm, mainMenu, _menuItemId++, _("PDF and DjVu settings"),
                                                    "cr3_option_pages", valueFont, CRPropRef());
        pageMenu->setSkinName(lString32("#settings"));
        pageMenu->setAccelerators( _menuAccelerators );
        // a PDF with text, a DjVu with a text layer: how a file not opened before is shown, as a
        // book or as its pages. The choice made for a file ("View as the original" in the main
        // menu of the book, "View as a book" in the menu of the picture mode) goes before it.
        createSettingsMenuItem(pageMenu, mm_pagesText, _("A new file with text"),
                               "cr3_option_pages", valueFont, PROP_POCKETBOOK_PAGES_TEXT, pdf_text_options);
        // The scale and the leafing of every file, the open one too: the same two values the list
        // of a file shows and changes (pb_pagecommon.h). They were "of a new file", each file
        // keeping its own, and a tester took the item for the leafing of the pages on the screen.
        createSettingsMenuItem(pageMenu, mm_pagesScale, _("Scale"),
                               "cr3_option_pages", valueFont, PROP_POCKETBOOK_PAGES_SCALE, page_scale_options);
        createSettingsMenuItem(pageMenu, mm_pagesLeafing, _("Leafing"),
                               "cr3_option_pages", valueFont, PROP_POCKETBOOK_PAGES_LEAFING, page_leafing_options);
        // (the two leafings whose screens overlap; "next page at once" repeats nothing)
        createSettingsMenuItem(pageMenu, mm_pagesLastLine, _("Line where the last screen ended"),
                               "cr3_option_pages", valueFont, PROP_POCKETBOOK_PAGES_LAST_LINE,
                               page_number_options);
        // the screen turned for the pages of these files only (a tester reads them in landscape,
        // the books upright)
        createSettingsMenuItem(pageMenu, mm_pagesOrientation, _("Orientation of the pages"),
                               "cr3_option_pages", valueFont, PROP_POCKETBOOK_PAGES_ORIENTATION,
                               page_orientation_options);
        pageMenu->reconfigure( 0 );
        mainMenu->addItem( pageMenu );
    }
#endif

#ifdef POCKETBOOK_PRO
    //====== Dictionary settings ========
    CRMenu * dictSettingsMenu = new CRSettingsGroupMenu( _wm, mainMenu, _menuItemId++, _("Dictionary settings"),
                                                        "cr3_option_dict_settings", valueFont, CRPropRef());
    dictSettingsMenu->setSkinName(lString32("#settings"));
    dictSettingsMenu->setAccelerators( _menuAccelerators );
    createSettingsMenuItem(dictSettingsMenu, mm_dictPosition, _("Dictionary window"),
                           "cr3_option_dict_position", valueFont, PROP_POCKETBOOK_DICT_POSITION,
                           dict_position_options);
    createSettingsMenuItem(dictSettingsMenu, mm_dictExact, _("Word search"),
                           "cr3_option_dict_exact", valueFont, PROP_POCKETBOOK_DICT_EXACT,
                           dict_exact_options);
    // asked by a tester: the font of the list, and with it the number of its rows
    createSettingsMenuItem(dictSettingsMenu, mm_dictListFont, _("Font size of the word list"),
                           "cr3_option_dict_list_font", valueFont, PROP_POCKETBOOK_DICT_LIST_FONT,
                           dict_list_font_options);
    // and the font of the article by itself: it is read, not tapped, and may be smaller
    createSettingsMenuItem(dictSettingsMenu, mm_dictArticleFont, _("Font size of the article"),
                           "cr3_option_dict_article_font", valueFont, PROP_POCKETBOOK_DICT_ARTICLE_FONT,
                           dict_list_font_options);
    // without a touch screen only the firmware keyboard can be used: no choice is offered
    if (pbKeyboardUsable())
        createSettingsMenuItem(dictSettingsMenu, mm_dictKeyboard, _("Search keyboard"),
                               "cr3_option_dict_keyboard", valueFont, PROP_POCKETBOOK_DICT_KEYBOARD,
                               dict_keyboard_options);
    dictSettingsMenu->reconfigure( 0 );
    mainMenu->addItem( dictSettingsMenu );
#endif
    /*
        SetTimeMenuItem * setTime = new SetTimeMenuItem( mainMenu, mm_SetTime, _wm->translateString("VIEWER_MENU_SET_TIME", "Set time"),
                LVImageSourceRef(), menuFont, U"bla" );
        mainMenu->addItem( setTime );
*/

    // OPDS CATALOGS: the list to choose a catalog from (the touch menu icon opens the default one).
    // The rows of the settings menu that set something up are named "... settings" (the owner);
    // the list itself keeps its caption "OPDS catalogs".
    mainMenu->addItem( new CRSettingsScreenItem( mainMenu, PB_CMD_OPDS_CATALOGS, _("OPDS catalog settings") ) );

    // POSITION SYNC of KOReader: the switch, and the screen of the server and of the login (pb_kosync.h)
    #ifdef POCKETBOOK_PRO
    if( isNetworkSupported() ) {
        CRMenu * syncMenu = new CRSettingsGroupMenu( _wm, mainMenu, _menuItemId++, _("Reading position sync settings"),
                                                     "cr3_option_controls", valueFont, CRPropRef() );
        syncMenu->setAccelerators( _menuAccelerators );
        syncMenu->setSkinName(lString32("#settings"));
        createSettingsMenuItem( syncMenu, mm_kosyncEnabled, _("Reading position sync"), "cr3_option_controls", valueFont,
                                PROP_KOSYNC_ENABLED, on_off_option );
        syncMenu->addItem( new CRSettingsScreenItem( syncMenu, PB_CMD_KOSYNC, _("Server and login...") ) );
        syncMenu->reconfigure( 0 );
        mainMenu->addItem( syncMenu );
    }
    #endif


    // READING STATISTICS
    mainMenu->addItem( new CRSettingsScreenItem( mainMenu, PB_CMD_READING_STATS, _("Reading statistics") ) );

#ifdef CR_POCKETBOOK
    {
        // "File associations" (was "Open with CoolReader"; the owner: the usual name of what ties
        // the kinds of files to a program): a line for every kind of book the engine opens. The value is
        // what the list of the reader says (pb_openwith.h); the list is changed when the settings
        // are applied (V3DocViewWin::applySettings). PDF and DjVu are lines of it like the others
        // (they stood in their own groups only; the owner, after a tester: "it would be logical
        // to put the associations of PDF and DjVu into the common menu"), in a build that reads
        // such files.
        CRMenu * openMenu = new CRSettingsGroupMenu( _wm, mainMenu, _menuItemId++, _("File associations"),
                                                    "cr3_option_pages", valueFont, CRPropRef());
        openMenu->setSkinName(lString32("#settings"));
        openMenu->setAccelerators( _menuAccelerators );
        for ( int g = 0; g < PB_OPEN_GROUP_COUNT; g++ ) {
#ifndef CR3_PAGEDOC
            if ( g == PB_OPEN_GROUP_PDF || g == PB_OPEN_GROUP_DJVU )
                continue;
#endif
            createSettingsMenuItem(openMenu, mm_openWith + g, pbOpenWithName(g), "cr3_option_pages", valueFont,
                                   pbOpenWithProp(g), open_with_options);
        }
        // takes the program out of every line, after a question (PB_CMD_OPENWITH_RESET)
        openMenu->addItem( new CRSettingsScreenItem( openMenu, PB_CMD_OPENWITH_RESET, _("Reset the file associations") ) );
        openMenu->reconfigure( 0 );
        mainMenu->addItem( openMenu );
    }
#endif

    // PROGRAM UPDATE: the screen that checks the releases of the repository (ota_update.h)
    #ifdef POCKETBOOK_PRO
    if( PbOta::supported() ) {
        mainMenu->addItem( new CRSettingsScreenItem( mainMenu, PB_CMD_OTA_UPDATE, _("Program update") ) );
    }
    #endif

    // CLEAR CACHE
    if( ldomDocCache::enabled() ) {
        mainMenu->addItem( new CRMenuItem( mainMenu, PB_CMD_CLEAR_CACHE,
                _("Clear cache"),
                LVImageSourceRef(),
                LVFontRef() ) );
    }

    // DEBUGGING: the screen that turns the log of the program on and off (pb_debug.h)
    mainMenu->addItem( new CRSettingsScreenItem( mainMenu, PB_CMD_DEBUG, _("Debugging") ) );

    reconfigure(0);

    if( forcePartialBwUpdates )
        SetWeakTimer("FullUpdate", FullUpdate, 150);
}

/// use to override status text
lString32 CRSettingsMenu::getStatusText()
{
    /// find key by command
    int applyKey = 0;
    int applyFlags = 0;
    int cancelKey = 0;
    int cancelFlags = 0;
    if ( !_acceleratorTable->findCommandKey( MCMD_OK, 0, applyKey, applyFlags )
        || !_acceleratorTable->findCommandKey( MCMD_CANCEL, 0, cancelKey, cancelFlags ) )
        return _statusText;
    lString32 pattern(_("Press $1 to change option\n$2 to apply, $3 to cancel"));
#ifdef CR_POCKETBOOK
	pattern.replaceParam(1, getCommandKeyName(MCMD_SELECT) );
#else
    pattern.replaceParam(1, getItemNumberKeysName());
#endif
    pattern.replaceParam(2, getCommandKeyName(MCMD_OK) );
    pattern.replaceParam(3, getCommandKeyName(MCMD_CANCEL) );
    return pattern;
}
