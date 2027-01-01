// CoolReader for PocketBook: the photographs of a page of a PDF or a DjVu in the night mode.
//
// The night mode shows such a page as its negative: print is black on white. A photograph or a drawing as a negative is no
// use (the owner: "the photo of the author is inverted"), it stays as it is, as the pictures of a book do. A picture that is
// the page itself, a scan, is told from a photograph by its pixels: paper is light and of one tone, with print on it.
// (A photograph printed on a page that is scanned goes with the page: there is nothing in the file to find it by.)
//
// No window and no engine here.
#ifndef PB_PHOTOS_H
#define PB_PHOTOS_H

#include <stddef.h>
#include <algorithm>
#include <vector>

/// A part of a drawn frame: pixels from (x0, y0) up to (x1, y1), which are not in it.
struct PbPixelRect {
    int x0, y0, x1, y1;
    PbPixelRect() : x0(0), y0(0), x1(0), y1(0) { }
    PbPixelRect(int a, int b, int c, int d) : x0(a), y0(b), x1(c), y1(d) { }
    int width() const { return x1 - x0; }
    int height() const { return y1 - y0; }
    bool empty() const { return x1 <= x0 || y1 <= y0; }
    double area() const { return empty() ? 0.0 : (double)width() * height(); }
};

/// One photograph is often cut into strips or tiles, each a picture of its own: those that touch and make a
/// rectangle together are one.
inline void pbJoinPictures(std::vector<PbPixelRect> & list)
{
    const int slack = 3;
    for (bool again = true; again;) {
        again = false;
        for (size_t i = 0; i < list.size(); i++)
            for (size_t k = i + 1; k < list.size();) {
                const PbPixelRect & a = list[i], & b = list[k];
                const bool touch = a.x0 <= b.x1 + slack && b.x0 <= a.x1 + slack && a.y0 <= b.y1 + slack && b.y0 <= a.y1 + slack;
                const PbPixelRect both(std::min(a.x0, b.x0), std::min(a.y0, b.y0), std::max(a.x1, b.x1), std::max(a.y1, b.y1));
                if (touch && both.area() <= (a.area() + b.area()) * 1.03 + slack * (both.width() + both.height())) {
                    list[i] = both;
                    list.erase(list.begin() + k);
                    again = true;
                } else {
                    k++;
                }
            }
    }
}

/// True for a part of a frame that is paper with print on it, or empty paper; false for a photograph. px: gray, or R, G, B
/// (comps 3).
inline bool pbIsPaper(const unsigned char * px, int stride, int comps, const PbPixelRect & rc)
{
    if (rc.empty())
        return true;
    const int side = std::max(12, std::max(rc.width(), rc.height()) / 28);
    const int step = std::max(1, side / 16);
    std::vector<int> light;             // the tone of the ground of every light block ...
    std::vector<bool> ink;              // ... and whether there is something dark on it
    std::vector<int> tones;
    int blocks = 0;
    for (int by = rc.y0; by < rc.y1; by += side)
        for (int bx = rc.x0; bx < rc.x1; bx += side) {
            tones.clear();
            for (int y = by; y < std::min(by + side, rc.y1); y += step)
                for (int x = bx; x < std::min(bx + side, rc.x1); x += step) {
                    const unsigned char * p = px + (size_t)y * stride + (size_t)x * comps;
                    tones.push_back(comps == 3 ? (p[0] * 77 + p[1] * 150 + p[2] * 29) >> 8 : p[0]);
                }
            blocks++;
            std::vector<int>::iterator at = tones.begin() + (tones.size() - 1) * 85 / 100;
            std::nth_element(tones.begin(), at, tones.end());
            const int ground = *at;
            if (ground < 110)
                continue;
            int dark = 0;
            for (size_t i = 0; i < tones.size(); i++)
                dark += tones[i] < ground - 70;
            light.push_back(ground);
            // (more than a half: the edge of something dark, not a line of print)
            ink.push_back(dark * 50 >= (int)tones.size() && dark * 2 <= (int)tones.size());
        }
    if (light.empty())
        return false;
    std::vector<int> sorted(light);
    std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
    const int tone = sorted[sorted.size() / 2];
    int even = 0, printed = 0;
    for (size_t i = 0; i < light.size(); i++)
        if (light[i] >= tone - 28 && light[i] <= tone + 28) {
            even++;
            printed += ink[i];
        }
    // empty paper, or a drawing with little on it
    if (even * 10 >= blocks * 9)
        return true;
    // a page on a dark table, or with the black edges of a scanner: the light part is of one tone and has print on it
    return even * 4 >= blocks && even * 10 >= (int)light.size() * 7 && printed * 100 >= even * 15;
}

/// The largest picture of a frame that is the page itself, a scan or a cover: more than a half of it. Empty when there is none.
inline PbPixelRect pbPagePicture(const std::vector<PbPixelRect> & joined, double pagePixels)
{
    PbPixelRect best;
    for (size_t i = 0; i < joined.size(); i++)
        if (joined[i].area() > pagePixels * 0.5 && joined[i].area() > best.area())
            best = joined[i];
    return best;
}

/// The pictures of a frame that stay as they are at night, as rectangles that do not overlap (each is inverted once).
/// pagePixels: the area of the whole page. The pictures may go beyond the edges of the buffer. pageIsPaper: what the picture
/// that is the page is. It is found out by the whole page (PbPageDoc::photosOf), not here: a part of an enlarged photograph,
/// a wall or the sky, is light and even as paper is.
inline void pbPhotosOf(const unsigned char * px, int width, int height, int stride, int comps,
                       std::vector<PbPixelRect> pictures, double pagePixels, bool pageIsPaper, std::vector<PbPixelRect> & photos)
{
    photos.clear();
    // (a page of hundreds of small pictures: icons, letters; nothing to look at one by one)
    if (pictures.size() > 200)
        return;
    pbJoinPictures(pictures);
    // First the pictures that are the page, a scan or a cover: more than a half of it. What lies on scanned paper is a piece
    // of the scan (print and ground are often kept apart) unless it is a photograph.
    std::vector<PbPixelRect> papers, kept;
    for (int pass = 0; pass < 2; pass++)
        for (size_t i = 0; i < pictures.size(); i++) {
            const bool page = pictures[i].area() > pagePixels * 0.5;
            if (page != (pass == 0))
                continue;
            const PbPixelRect & all = pictures[i];
            const PbPixelRect rc(std::max(all.x0, 0), std::max(all.y0, 0), std::min(all.x1, width), std::min(all.y1, height));
            if (rc.empty())
                continue;
            bool look = page;
            for (size_t k = 0; !look && k < papers.size(); k++)
                look = rc.x0 < papers[k].x1 && papers[k].x0 < rc.x1 && rc.y0 < papers[k].y1 && papers[k].y0 < rc.y1;
            if (look && (page ? pageIsPaper : pbIsPaper(px, stride, comps, rc)))
                papers.push_back(rc);
            else if (all.width() >= 24 && all.height() >= 24 && all.width() * 20 >= width)
                kept.push_back(rc);
        }
    for (size_t i = 0; i < kept.size(); i++) {
        // what the photographs taken before leave of it
        std::vector<PbPixelRect> parts(1, kept[i]);
        const size_t before = photos.size();
        for (size_t k = 0; k < before; k++) {
            const PbPixelRect o = photos[k];
            std::vector<PbPixelRect> left;
            for (size_t n = 0; n < parts.size(); n++) {
                const PbPixelRect p = parts[n];
                const int y0 = std::max(p.y0, o.y0), y1 = std::min(p.y1, o.y1);
                if (y0 >= y1 || p.x0 >= o.x1 || o.x0 >= p.x1) {
                    left.push_back(p);
                    continue;
                }
                const PbPixelRect around[4] = { PbPixelRect(p.x0, p.y0, p.x1, y0), PbPixelRect(p.x0, y1, p.x1, p.y1),
                                                PbPixelRect(p.x0, y0, o.x0, y1), PbPixelRect(o.x1, y0, p.x1, y1) };
                for (int j = 0; j < 4; j++)
                    if (!around[j].empty())
                        left.push_back(around[j]);
            }
            parts.swap(left);
        }
        photos.insert(photos.end(), parts.begin(), parts.end());
    }
}

#endif
