// The menu of a long tap, see pb_popup.h.
#include "mainwnd.h"
#include "fsmenu.h"
#include "pb_popup.h"

namespace {

class PopupMenu : public CRFullScreenMenu
{
    void (*_chosen)(int);
public:
    PopupMenu(CRGUIWindowManager * wm, CRMenu * parent, const lString32 & caption, lvRect & rc, void (*chosen)(int))
        : CRFullScreenMenu(wm, 0, caption, 12, rc), _chosen(chosen)
    {
        _menu = parent;
        setSkinName(lString32("#main"));
        setAccelerators(wm->getAccTables().get(lString32("menu")));
    }
    void addRow(const imenu & row)
    {
        const int type = row.type & ITEM_TYPEMASK;
        const char * text = row.text != NULL ? row.text : "";
        if (type == ITEM_SUBMENU && row.submenu != NULL) {
            lvRect rc = _wm->getScreen()->getRect();
            PopupMenu * sub = new PopupMenu(_wm, this, Utf8ToUnicode(lString8(text)), rc, NULL);
            for (const imenu * s = row.submenu; s->type != 0; s++)
                sub->addRow(*s);
            addItem(sub);
        } else if (type == ITEM_INACTIVE) {
            addItem(new CRInactiveMenuItem(this, row.index, text));
        } else if (type == ITEM_ACTIVE) {
            addItem(new CRMenuItem(this, row.index, text, LVImageSourceRef(), LVFontRef()));
        }
    }
    virtual bool leavesAlone() { return true; }
    // the cross is the way out; a submenu has the way back to its menu too
    virtual bool hasBackArrow() { return _menu != NULL; }
    virtual int getDefaultSelectionIndex() { return hasCursor() && _items.length() > 0 ? 0 : -1; }
    virtual void closeMenu(int command, int params = 0)
    {
        if (_menu != NULL)
            CRFullScreenMenu::closeMenu(command, params);
        else
            answer(-1);
    }
protected:
    virtual bool onItemSelect(int row, int params = 0)
    {
        (void)params;
        if (row < 0 || row >= _items.length() || _items[row]->onSelect() > 0)
            return true;
        if (_items[row]->isSubmenu())
            _wm->activateWindow(static_cast<CRMenu *>(_items[row]));
        else
            static_cast<PopupMenu *>(getRootMenu())->answer(_items[row]->getId());
        return true;
    }
private:
    // the menu is deleted here
    void answer(int index)
    {
        void (*chosen)(int) = _chosen;
        _chosen = NULL;
        CRLog::info("menu of a long tap: %d", index);
        destroyMenu();
        if (chosen != NULL)
            chosen(index);
    }
};

} // namespace

void pbPopup(CRGUIWindowManager * wm, const imenu * items, int first, const lString32 & caption, void (*chosen)(int))
{
    if (wm == NULL || items == NULL)
        return;
    lvRect rc = wm->getScreen()->getRect();
    PopupMenu * menu = new PopupMenu(wm, NULL, caption, rc, chosen);
    for (const imenu * i = items; i->type != 0; i++)
        if (i->index == first)
            menu->addRow(*i);
    for (const imenu * i = items; i->type != 0; i++)
        if (i->index != first)
            menu->addRow(*i);
    menu->setFullscreen(true);
    menu->reconfigure(0);
    // as high as its rows, in the middle of the screen
    menu->setPanel(true);
    wm->activateWindow(menu);
    // (a timer may have asked for it: nothing draws the windows after one)
    wm->update(false);
}
