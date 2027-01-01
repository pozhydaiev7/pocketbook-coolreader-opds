//
// C++ Interface: settings
//
// Description:
//
//
// Author: Vadim Lopatin <vadim.lopatin@coolreader.org>, (C) 2008
//
// Copyright: See COPYING file that comes with this distribution
//
//

#ifndef CR3_SETTINGS_H_INCLUDED
#define CR3_SETTINGS_H_INCLUDED

#include <crgui.h>
#include "fsmenu.h"

#ifdef CR_POCKETBOOK
// Scales a UI size for high-density screens (long side >= 1400 px, e.g. PB740/PB743G): x1.5.
int pbScaledSize(int size);
#define MENU_FONT_SIZE pbScaledSize(28)
#define MENU_FONT_FACE_SIZE pbScaledSize(36)
#define VALUE_FONT_SIZE pbScaledSize(24)
#else
#define MENU_FONT_SIZE 28
#define MENU_FONT_FACE_SIZE 36
#define VALUE_FONT_SIZE 24
#endif

#define PROP_KEYMAP_FILE "app.keymap.file"
#define PROP_SKIN_FILE "app.skin.file"

extern bool forcePartialBwUpdates;

typedef struct {
    const char * translate_default;
    const char * value;
} item_def_t;

#define SETTINGS_MENU_COMMANDS_START 300
enum MainMenuItems_t {
    mm_Settings = SETTINGS_MENU_COMMANDS_START,
    mm_FontFace,
    mm_FontFallbackFace,
    mm_MenuFontSize,
    mm_MenuFontStyle,
    mm_FontSize,
    mm_FontAntiAliasing,
    mm_FontHinting,
    mm_FontGamma,
    mm_InterlineSpace,
    mm_Orientation,
    mm_EmbeddedStyles,
    mm_EmbeddedFonts,
    mm_Inverse,
    mm_StatusMenu,
    mm_HighlightBookmarks,
    mm_StatusLine,
    mm_TimeFormat,
    mm_ShowTime,
    mm_ShowTitle,
    mm_ShowBattery,
    mm_ShowBatteryPercent,
    mm_ShowPosPercent,
    mm_ShowPageCount,
    mm_ShowPageNumber,
    mm_ShowPublisherPages,
    mm_BookmarkIcons,
    mm_SpaceCondensing,
    mm_SpaceExpanding,
    mm_Footnotes,
    mm_NotesWindow,
    mm_SetTime,
    mm_Kerning,
    mm_Embolding,
    mm_Tracking,
    mm_LandscapePages,
    mm_PreformattedText,
    mm_PageMargins,
    mm_PageMarginTop,
    mm_PageMarginLeft,
    mm_PageMarginRight,
    mm_PageMarginBottom,
    mm_Hyphenation,
    mm_Controls,
    mm_Embolden,
    mm_FastUpdates,
    mm_TurboUpdateMode,
    mm_FloatingPunctuation
#ifdef CR_POCKETBOOK
    ,mm_rotateMode,
    mm_rotateAngle,
    mm_grayBufferMode
#endif /* CR_POCKETBOOK*/
    ,mm_ImageScaling = 350,
    mm_blockImagesZoominMode,
    mm_blockImagesZoominScale,
    mm_inlineImagesZoominMode,
    mm_inlineImagesZoominScale,
    mm_fontGamma,
    mm_touchScreenZones,
    mm_ShowPagesTillChapterEnd,
    mm_showChapterMarks,
    mm_StatusFontEmbolden,
    mm_Skin,
    mm_TapZoneSize,
    mm_Standby,
    mm_CtrlPageTurnSwipes,
    mm_CtrlRtlPageTurn,
    mm_CtrlFrontLightSwipes,
    mm_CtrlPinchZoom,
#ifdef POCKETBOOK_PRO
    mm_useNewTouchTOC,
    mm_tocPageNumbers,
    mm_dictPosition,
    mm_dictKeyboard,
    mm_dictExact,
    mm_dictListFont,
    mm_dictArticleFont,
#endif
    mm_TouchTOC,
#ifdef CR_POCKETBOOK
    mm_pagePrepare,
    mm_colorScreen,
    mm_tocCollapsed,
    mm_mainMenuItems,
    // "PDF view settings" and "DjVu view settings": the picture mode (pb_pageview.h)
    mm_pagesScale,
    mm_pagesLeafing,
    mm_pagesPageNumber,
    mm_pagesText,
    mm_pagesOrientation,
    mm_pagesLastLine,
    mm_menuWindow,
    // "Open with CoolReader": + PbOpenWithGroup (pb_openwith.h), ten kinds of files
    mm_openWith,
    mm_openWithLast = mm_openWith + 15,
    // "File manager settings" (pb_filemgr.h)
    mm_fmSimple,
    mm_fmCovers,
    mm_fmCoverSize,
    mm_fmScan,
    mm_fmSort,
    mm_fmSortDesc,
    mm_fmHideEmpty,
    mm_fmHidden,
    mm_fmAllFiles,
    mm_fmStart,
    // "Wi-Fi transfer settings" (pb_wifitransfer.h)
    mm_wtPort,
    mm_wtIdle,
#endif
#ifdef POCKETBOOK_PRO
    mm_kosyncEnabled,
#endif
    mm_Last
};


// the limits of the status line font size (they were in the engine before CREngine 3.2)
enum { MIN_STATUS_FONT_SIZE = 8, MAX_STATUS_FONT_SIZE = 100 };

#define DECL_DEF_CR_FONT_SIZES static int cr_font_sizes[] = \
{                           16,  17,  18,  19,  20,  \
   21,  22,  23,  24,  25,  26,  27,  28,  29,  30,  \
   31,  32,  33,  34,  35,  36,  37,  38,  39,  40,  \
   41,  42,  43,  44,  45,  46,  47,  48,  49,  50,  \
   51,  52,  53,  54,  55,  56,  57,  58,  59,  60,  \
   61,  62,  63,  64,  65,  66,  67,  68,  69,  70,  \
   71,  72,  73,  74,  75,  76,  77,  78,  79,  80,  \
   81,  82,  83,  84,  85,  86,  87,  88,  89,  90,  \
   91,  92,  93,  94,  95,  96,  97,  98,  99, 100,  \
  101, 102, 103, 104, 105, 106, 107, 108, 109, 110,  \
  111, 112, 113, 114, 115, 116, 117, 118, 119, 120,  \
  121, 122, 123, 124, 125, 126, 127, 128, 129, 130,  \
  131, 132, 133, 134, 135, 136, 137, 138, 139, 140,  \
  141, 142, 143, 144, 145, 146, 147, 148, 149, 150,  \
  155, 160, 165, 170, 175, 180, 185, 190, 195, 200,  \
  205, 210, 215, 220, 225, 230, 235, 240, 245, 250, 255,  \
  260, 265, 270, 275, 280, 285, 290, 295, 300        \
}


class CRSettingsMenu : public CRFullScreenMenu
{
    protected:
        CRPropRef props;
        CRGUIAcceleratorTableRef _menuAccelerators;
        static void addMenuItems( CRMenu * menu, CRGUIAcceleratorTableRef menuAccelerators,
                                 item_def_t values[] );

        lString32 getStatusText();
    public:
        static CRMenu * createFontSizeMenu( CRGUIWindowManager * wm, CRMenu * mainMenu, int *fontSizes,
                                           unsigned sizesCount, const char *imageId, CRPropRef props,
                                           const char * propName );
#if CR_INTERNAL_PAGE_ORIENTATION==1 || defined(CR_POCKETBOOK)
        static CRMenu * createOrientationMenu( CRGUIWindowManager * wm, CRMenu * mainMenu, CRPropRef props );
#endif

        CRSettingsMenu( CRGUIWindowManager * wm, CRPropRef props, int id, LVFontRef font,
                       CRGUIAcceleratorTableRef menuAccelerators, lvRect & rc );
        virtual bool onCommand( int command, int params );
        virtual ~CRSettingsMenu()
        {
            forcePartialBwUpdates = false;
            CRLog::trace("Calling fontMan->gc() on Settings menu destroy");
            fontMan->gc();
            CRLog::trace("Done fontMan->gc() on Settings menu destroy");
        }
    private:
        CRMenu * createStyleMenuItem(CRMenu * menu, LVFontRef valueFont, const char * label,
                                     const char * imageId, lString8 property, item_def_t values[]);
        CRMenu * createSettingsMenuItem(CRMenu * menu, int id, const char * label, const char *imageId,
                                        LVFontRef valueFont, const char * propName, item_def_t values[]);
        CRMenu * createFontFaceMenuItem( CRMenu * mainMenu, LVFontRef valueFont, int id, const char * label,
                                        const char * imageId, const char * propName);
#ifdef CR_POCKETBOOK
        void createMenuFontItems( CRMenu * menu, LVFontRef valueFont );
#endif
        void createStyleMenuItems( CRMenu * menu, LVFontRef valueFont, const char * prefix );
        int _menuItemId;
};

void initTapDefaultActions(CRPropRef props);
void getCommandForTapZone(int tapZone, CRPropRef props, bool longTap, int &command, int &param);
/// The command of an action of the list of the tap zones ("PAGE_DOWN", "DICT"...); false and 0 when
/// there is no such action.
bool commandOfAction(const lString32 & actionId, int & command, int & param);
/// The action of a command, NULL when no action of the list gives it.
const char * actionOfCommand(int command, int param);

// The items of the main menu chosen in the settings: the action of item N (from 1) in
// PROP_MAIN_MENU_ITEM "N", "NONE" for an empty row. While no item is set the menu is the
// [mainMenuItems] of the keymaps, as before; the settings start from it.
#define PROP_MAIN_MENU_ITEM "cr3.pocketbook.mainmenu.item."
#define MAIN_MENU_ITEM_COUNT 12
/// True when the items of the main menu are set in the settings.
bool mainMenuItemsSet(CRPropRef props);
/// The settings to apply: props themselves when their items of the main menu differ from those of
/// the keymaps or there are none, else a copy without the items. The settings menu fills its rows
/// with the items of the keymaps; kept as they are, they would end the reading of [mainMenuItems]
/// (an item added there by hand that is no action of the list would be gone) after any visit to
/// the settings.
CRPropRef mainMenuItemsChanged(CRGUIWindowManager * wm, CRPropRef props);

#endif //CR3_SETTINGS_H_INCLUDED
