/*
 * A watch of the registers d8-d15 over a call of the firmware. See pb_vfpguard.h.
 */
#include "pb_vfpguard.h"
#include <stdio.h>
#include <string.h>
#include <crengine.h>

// lines with the values for one place; later changes of the place are only counted
#define PB_VFP_TOLD 3

#ifdef PB_VFP_RESERVED

namespace {

inline void vfpRead(unsigned long long * to)
{
    __asm__ __volatile__("vstmia %0, {d8-d15}" : : "r"(to) : "memory");
}

// (no register is named as changed: the compiler does not use them in this file, pb_vfp_reserve.h)
inline void vfpWrite(const unsigned long long * from)
{
    __asm__ __volatile__("vldmia %0, {d8-d15}" : : "r"(from) : "memory");
}

struct Place {
    const char * what;
    unsigned calls;
    unsigned changed;
    unsigned mask;      // bit i: d(8 + i) has been changed at least once
    unsigned told;
};

const int MAX_PLACES = 24;
Place places[MAX_PLACES];
int placeCount = 0;
bool reported = false;

Place * placeOf(const char * what)
{
    for (int i = 0; i < placeCount; i++)
        if (places[i].what == what || strcmp(places[i].what, what) == 0)
            return &places[i];
    if (placeCount >= MAX_PLACES)
        return NULL;
    Place & p = places[placeCount++];
    p.what = what;
    p.calls = p.changed = p.mask = p.told = 0;
    return &p;
}

// "d8, d10" for the bits of a mask
void registerNames(unsigned mask, char * to, size_t size)
{
    size_t at = 0;
    to[0] = 0;
    for (int i = 0; i < 8 && at + 8 < size; i++)
        if (mask & (1u << i))
            at += snprintf(to + at, size - at, "%sd%d", at > 0 ? ", " : "", 8 + i);
}

} // namespace

PbVfpGuard::PbVfpGuard(const char * what, int detail) : _what(what), _detail(detail)
{
    vfpRead(_saved);
}

PbVfpGuard::~PbVfpGuard()
{
    unsigned long long now[8];
    vfpRead(now);
    unsigned mask = 0;
    for (int i = 0; i < 8; i++)
        if (now[i] != _saved[i])
            mask |= 1u << i;
    Place * p = placeOf(_what);
    if (p != NULL)
        p->calls++;
    if (mask == 0)
        return;
    vfpWrite(_saved);
    if (p != NULL) {
        p->changed++;
        p->mask |= mask;
        if (p->told >= PB_VFP_TOLD)
            return;
        p->told++;
    }
    char values[512];
    size_t at = 0;
    values[0] = 0;
    for (int i = 0; i < 8 && at + 64 < sizeof(values); i++)
        if (mask & (1u << i))
            at += snprintf(values + at, sizeof(values) - at, "%sd%d %016llx -> %016llx", at > 0 ? ", " : "", 8 + i,
                           _saved[i], now[i]);
    char detail[32];
    detail[0] = 0;
    if (_detail >= 0)
        snprintf(detail, sizeof(detail), " %d", _detail);
    CRLog::info("registers: changed by %s%s: %s; put back", _what, detail, values);
}

void pbVfpReport()
{
    if (reported)
        return;
    reported = true;
    CRLog::info("registers: d8-d15 are kept out of the code of the program; the watched places of this run:");
    for (int i = 0; i < placeCount; i++) {
        const Place & p = places[i];
        char names[64];
        registerNames(p.mask, names, sizeof(names));
        if (p.changed == 0)
            CRLog::info("registers:   %s: %u calls, no register changed", p.what, p.calls);
        else
            CRLog::info("registers:   %s: %u calls, %u of them changed %s", p.what, p.calls, p.changed, names);
    }
}

#else   // the registers are not kept out of the code: nothing is watched

PbVfpGuard::PbVfpGuard(const char * what, int detail) : _what(what), _detail(detail)
{
    memset(_saved, 0, sizeof(_saved));
}

PbVfpGuard::~PbVfpGuard()
{
}

void pbVfpReport()
{
}

#endif
