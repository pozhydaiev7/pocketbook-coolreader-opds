// The look of the file manager drawn on a PC with the drawing of the program (pb_fmdraw.h): the rows are
// laid out here as in pb_filemgr.cpp, the pictures, the strip and the buttons are the real ones.
//   draw_test <fonts folder> <out.pgm> <0 covers | 1 one line | 2 dense> [width height]
#include <crengine.h>
#include "pb_fmdraw.h"

namespace opdsui {
int textWidth(LVFontRef font, const lString32 & text) { return font->getTextWidth(text.c_str(), text.length()); }
lString32 fitText(LVFontRef font, const lString32 & text, int maxWidth)
{
    lString32 t = text;
    while (!t.empty() && textWidth(font, t) > maxWidth)
        t = t.substr(0, t.length() - 1);
    return t;
}
}

struct Row { const char * name, * info, * picture, * kind; bool mark, marked, cover; };

int main(int argc, char ** argv)
{
    if (argc < 4)
        return 2;
    const int view = atoi(argv[3]), W = argc > 5 ? atoi(argv[4]) : 1404, H = argc > 5 ? atoi(argv[5]) : 1872;
    InitFontManager(lString8());
    fontMan->RegisterFont(lString8(argv[1]) + "/arial.ttf");
    fontMan->RegisterFont(lString8(argv[1]) + "/arialbd.ttf");
    struct Px { int large; int operator()(int v) const { return large ? v * 3 / 2 : v; } } px = { H >= 1400 };
    LVFontRef title = fontMan->GetFont(px(view == 2 ? 21 : 26), 600, false, css_ff_sans_serif, lString8("Arial"));
    LVFontRef sub = fontMan->GetFont(px(view == 2 ? 17 : 22), 400, false, css_ff_sans_serif, lString8("Arial"));
    LVFontRef tiny = fontMan->GetFont(px(view == 2 ? 17 : 19), 400, false, css_ff_sans_serif, lString8("Arial"));
    static const Row rows[] = {
        { "Первый экран", "Избранные папки, память, сетевые папки", PIC_HOME, "", false, false, false },
        { "Стругацкие", "Книг: 14, папок: 2", PIC_FOLDER, "", true, false, false },
        { "Фантастика зарубежная", "Книг: 120, папок: 9", PIC_FOLDER, "", true, true, false },
        { "Нейромант", "Уильям Гибсон", NULL, "EPUB", true, false, false },
        { "Солярис", "Станислав Лем", NULL, "FB2", true, true, true },
        { "You and English", "Маккарти", NULL, "PDF", true, false, false },
        { "обложка.jpg", "JPG, 1,2 МБ", PIC_FILE, "JPG", true, true, false },
        { "Внутренняя память", "Свободно 11,4 ГБ", PIC_STORAGE, "", false, false, false },
        { "Избранное", "/mnt/ext1/Books", PIC_STAR, "", false, false, false },
        { "Домашний сервер", "192.168.0.10/books", PIC_SERVER, "", false, false, false },
        { "Последние книги", "Книг: 33", PIC_RECENT, "", false, false, false },
        { "Добавить сетевую папку", "FTP, WebDAV, SMB", PIC_PLUS, "", false, false, false } };
    LVGrayDrawBuf buf(W, H, 8);
    buf.FillRect(0, 0, W, H, 0xFFFFFF);
    buf.SetTextColor(0);
    const int head = px(64), strip = px(48), bar = px(68), pad = sub->getHeight() / 3;
    buf.FillRect(0, head - 2, W, head, 0);
    const lString32 caption = Utf8ToUnicode(lString8("1: Books"));
    title->DrawTextString(&buf, px(60), (head - title->getHeight()) / 2, caption.c_str(), caption.length(), '?', NULL, false, 0);
    const int text = title->getHeight() + 2 * (sub->getHeight() / 8 + sub->getHeight()) + sub->getHeight() / 8 + tiny->getHeight();
    const int cover = view == 0 ? text * 4 / 3 : 0;
    const int asked = view == 0 ? cover + 2 * pad : view == 1 ? title->getHeight() + 2 * pad + sub->getHeight() / 2 : title->getHeight() * 9 / 5;
    const int area = H - head - bar, count = area / asked, high = area / count;
    printf("view %d: %d rows, %d pixels each\n", view, count, high);
    for (int i = 0; i < count; i++) {
        const Row & r = rows[i % 12];
        lvRect rc(0, head + i * high, W - strip, head + (i + 1) * high);
        buf.FillRect(rc.left + pad, rc.bottom - 1, rc.right - pad, rc.bottom, 0x808080);
        int x = rc.left + pad;
        const lString32 kind = Utf8ToUnicode(lString8(r.kind)), name = Utf8ToUnicode(lString8(r.name)), info = Utf8ToUnicode(lString8(r.info));
        if (view == 0) {
            const lvRect box(x, rc.top + (high - cover) / 2, x + cover * 2 / 3, rc.top + (high + cover) / 2);
            if (r.cover)
                buf.FillRect(box.left, box.top, box.right, box.bottom, 0x505050);
            else if (r.picture == NULL || *r.kind)
                fmDrawPlate(buf, box, kind, r.picture == NULL, tiny, 0, 0xFFFFFF);
            else
                picDraw(buf, box, r.picture, picSize(box), 0, 0xFFFFFF);
            if (r.marked) {
                const int size = box.width() / 2;
                fmDrawMarkOnCover(buf, lvRect(box.left, box.top, box.left + size, box.top + size));
            }
            x = box.right + pad * 2;
            title->DrawTextString(&buf, x, rc.top + high / 2 - title->getHeight(), name.c_str(), name.length(), '?', NULL, false, 0);
            sub->DrawTextString(&buf, x, rc.top + high / 2 + pad / 2, info.c_str(), info.length(), '?', NULL, false, 0);
            continue;
        }
        if (r.mark) {
            const int size = title->getHeight() * 3 / 4, top = rc.top + (high - size) / 2;
            fmDrawMark(buf, lvRect(x, top, x + size, top + size), r.marked, 0, 0xFFFFFF);
            x += size + pad * 2;
        }
        if (r.picture != NULL) {
            const int size = title->getHeight();
            const lvRect box(x, rc.top + (high - size) / 2, x + size, rc.top + (high + size) / 2);
            if (*r.kind)
                fmDrawPlate(buf, box, kind, false, tiny, 0, 0xFFFFFF);
            else
                picDraw(buf, box, r.picture, picSize(box), 0, 0xFFFFFF);
            x += size + pad;
        }
        title->DrawTextString(&buf, x, rc.top + (high - title->getHeight()) / 2, name.c_str(), name.length(), '?', NULL, false, 0);
    }
    const lvRect side(W - strip, head, W, H - bar);
    fmDrawStrip(buf, side, side.bottom - strip * 3 / 2, title, lString32("2"), true);
    static const char * const pictures[] = { PIC_COPY, PIC_FOLDER_MOVE, PIC_DELETE, PIC_ALL, PIC_NONE };
    const char * words[] = { "Копировать", "Переместить", "Удалить", "Все", "Снять: 3" };
    lString32 labels[5];
    lvRect rects[5];
    for (int i = 0; i < 5; i++)
        labels[i] = Utf8ToUnicode(lString8(words[i]));
    fmDrawBar(buf, lvRect(0, H - bar, W, H), tiny, pictures, labels, 5, rects);
    FILE * f = fopen(argv[2], "wb");
    if (f == NULL)
        return 1;
    fprintf(f, "P5 %d %d 255\n", W, H);
    for (int y = 0; y < H; y++)
        fwrite(buf.GetScanLine(y), 1, W, f);
    fclose(f);
    return 0;
}
