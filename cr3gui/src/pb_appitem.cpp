/*
 * The item "CoolReader" of the Applications screen: its entry in the list of the firmware. See
 * pb_appitem.h.
 */
#include "pb_appitem.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <unistd.h>

#include <cJSON.h>

#ifndef PB_APPITEM_PC_TEST
#include <crlog.h>
#define AI_INFO(...) CRLog::info(__VA_ARGS__)
#define AI_ERROR(...) CRLog::error(__VA_ARGS__)
#else
#define AI_INFO(...) (void)0
#define AI_ERROR(...) (void)0
#endif

namespace {

// the name of the entry: "U_" and the name of the .app file of the Applications screen
const char * const ENTRY = "U_CoolReader";

bool readFile(const char * path, std::string & text)
{
    FILE * f = fopen(path, "rb");
    if (f == NULL)
        return false;
    char block[4096];
    size_t got;
    while ((got = fread(block, 1, sizeof(block), f)) > 0)
        text.append(block, got);
    fclose(f);
    return true;
}

/// The file written whole under another name first, then given its name: a file cut short would
/// leave the firmware without its list of programs.
bool writeFile(const char * path, const char * text)
{
    const std::string temp = std::string(path) + ".cr3tmp";
    FILE * f = fopen(temp.c_str(), "wb");
    if (f == NULL)
        return false;
    const size_t n = strlen(text);
    bool ok = fwrite(text, 1, n, f) == n && fputs("\n", f) >= 0;
    ok = fclose(f) == 0 && ok;
    if (!ok || rename(temp.c_str(), path) != 0) {
        unlink(temp.c_str());
        return false;
    }
    return true;
}

/// The list "apps" of the first group of the Applications screen; NULL when the file has none.
cJSON * firstGroupApps(cJSON * root)
{
    cJSON * view = cJSON_GetObjectItemCaseSensitive(root, "view");
    cJSON * groups = cJSON_GetObjectItemCaseSensitive(view, "groups");
    cJSON * group = cJSON_IsArray(groups) ? cJSON_GetArrayItem(groups, 0) : NULL;
    cJSON * apps = cJSON_GetObjectItemCaseSensitive(group, "apps");
    return cJSON_IsArray(apps) ? apps : NULL;
}

/// The place of the entry in a list "apps"; -1: not there.
int placeIn(cJSON * apps, const char * name)
{
    int at = 0;
    for (cJSON * item = apps ? apps->child : NULL; item != NULL; item = item->next, at++)
        if (cJSON_IsString(item) && strcmp(item->valuestring, name) == 0)
            return at;
    return -1;
}

/// The file read as JSON with its object "applications"; NULL with result set when it is not.
cJSON * openView(const char * viewFile, cJSON * & apps, int & result)
{
    apps = NULL;
    std::string text;
    if (!readFile(viewFile, text)) {
        result = PB_APP_ITEM_NO_FILE;
        return NULL;
    }
    cJSON * root = cJSON_ParseWithOpts(text.c_str(), NULL, 1);
    if (root != NULL)
        apps = cJSON_GetObjectItemCaseSensitive(root, "applications");
    if (root == NULL || !cJSON_IsObject(apps)) {
        AI_ERROR("item of the Applications screen: %s is not of the known form, left as it is", viewFile);
        cJSON_Delete(root);
        apps = NULL;
        result = PB_APP_ITEM_FAILED;
        return NULL;
    }
    return root;
}

int save(cJSON * root, const char * viewFile, const char * what)
{
    char * text = cJSON_Print(root);
    const bool ok = text != NULL && writeFile(viewFile, text);
    free(text);
    if (!ok) {
        AI_ERROR("item of the Applications screen: %s could not be written", viewFile);
        return PB_APP_ITEM_FAILED;
    }
    AI_INFO("item of the Applications screen: %s %s", what, viewFile);
    return PB_APP_ITEM_WRITTEN;
}

} // namespace

int pbAppItemSetIn(const char * viewFile, const char * appPath, const char * title, const char * icon,
                   const char * focusedIcon)
{
    int result = PB_APP_ITEM_UNCHANGED;
    cJSON * apps = NULL;
    cJSON * root = openView(viewFile, apps, result);
    if (root == NULL)
        return result;
    cJSON * entry = cJSON_CreateObject();
    cJSON_AddStringToObject(entry, "path", appPath);
    cJSON_AddStringToObject(entry, "title", title);
    cJSON_AddStringToObject(entry, "icon", icon);
    cJSON_AddStringToObject(entry, "focused_icon", focusedIcon);
    cJSON * old = cJSON_GetObjectItemCaseSensitive(apps, ENTRY);
    // the entry is named in a group of the screen too (the first one), as the programs that have
    // their icons shown do it; a file without groups gets the entry alone
    cJSON * groupApps = firstGroupApps(root);
    const bool listed = groupApps == NULL || placeIn(groupApps, ENTRY) >= 0;
    if (old != NULL && cJSON_Compare(old, entry, 1) && listed) {
        cJSON_Delete(entry);
        cJSON_Delete(root);
        return PB_APP_ITEM_UNCHANGED;
    }
    if (old != NULL)
        cJSON_ReplaceItemInObjectCaseSensitive(apps, ENTRY, entry);
    else
        cJSON_AddItemToObject(apps, ENTRY, entry);
    if (!listed)
        cJSON_AddItemToArray(groupApps, cJSON_CreateString(ENTRY));
    result = save(root, viewFile, "the entry of the program is put in");
    cJSON_Delete(root);
    return result;
}

int pbAppItemRemoveIn(const char * viewFile)
{
    int result = PB_APP_ITEM_UNCHANGED;
    cJSON * apps = NULL;
    cJSON * root = openView(viewFile, apps, result);
    if (root == NULL)
        return result;
    bool changed = false;
    if (cJSON_GetObjectItemCaseSensitive(apps, ENTRY) != NULL) {
        cJSON_DeleteItemFromObjectCaseSensitive(apps, ENTRY);
        changed = true;
    }
    // out of every group of the screen that names it
    cJSON * groups = cJSON_GetObjectItemCaseSensitive(cJSON_GetObjectItemCaseSensitive(root, "view"), "groups");
    for (cJSON * group = cJSON_IsArray(groups) ? groups->child : NULL; group != NULL; group = group->next) {
        cJSON * groupApps = cJSON_GetObjectItemCaseSensitive(group, "apps");
        int at;
        while (cJSON_IsArray(groupApps) && (at = placeIn(groupApps, ENTRY)) >= 0) {
            cJSON_DeleteItemFromArray(groupApps, at);
            changed = true;
        }
    }
    if (!changed) {
        cJSON_Delete(root);
        return PB_APP_ITEM_UNCHANGED;
    }
    result = save(root, viewFile, "the entry of the program is taken out of");
    cJSON_Delete(root);
    return result;
}

#ifndef PB_APPITEM_PC_TEST
#define PB_VIEW_FILE "/mnt/ext1/system/config/desktop/view.json"

int pbAppItemSet()
{
    // the item was removed from the Applications screen: no entry for it either
    if (access("/mnt/ext1/applications/CoolReader.app", F_OK) != 0)
        return pbAppItemRemoveIn(PB_VIEW_FILE);
    // whole paths and plain strings: the form the entries seen working on firmware 6.8 have
    // (KOReader and Taranis, by their guides); the form the file describes in its own comment,
    // { "path": "applications/..." }, left the icon of the firmware on InkPad 4 (0.0.9.0 alpha1)
    return pbAppItemSetIn(PB_VIEW_FILE, "/mnt/ext1/applications/CoolReader.app", "CoolReader",
                          "/mnt/ext1/applications/icons/coolreader.bmp",
                          "/mnt/ext1/applications/icons/coolreader_f.bmp");
}

int pbAppItemRemove()
{
    return pbAppItemRemoveIn(PB_VIEW_FILE);
}
#endif
