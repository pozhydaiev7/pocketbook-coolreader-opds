/*
 * The locks of MuPDF, for every context of the program.
 *
 * Two contexts made apart share nothing, and each is used by one thread at a time, so they want no locks but for one place: the
 * JPEG 2000 pictures (load-jpx.c) keep the context they are decoded for in a variable of the whole program, guarded by the lock
 * of FreeType. Without it two threads that decode such pictures take the context of one another, or none, and the program falls.
 */
#ifndef PB_MUPDFLOCKS_H_INCLUDED
#define PB_MUPDFLOCKS_H_INCLUDED

#include <pthread.h>
#include <mupdf/fitz.h>

inline pthread_mutex_t & pbMupdfMutex()
{
    static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    return mutex;
}

inline void pbMupdfLock(void *, int lock)
{
    // (the two others guard what belongs to one context)
    if (lock == FZ_LOCK_FREETYPE)
        pthread_mutex_lock(&pbMupdfMutex());
}

inline void pbMupdfUnlock(void *, int lock)
{
    if (lock == FZ_LOCK_FREETYPE)
        pthread_mutex_unlock(&pbMupdfMutex());
}

/// For fz_new_context(), which takes a copy.
inline fz_locks_context * pbMupdfLocks()
{
    static fz_locks_context locks = { NULL, pbMupdfLock, pbMupdfUnlock };
    return &locks;
}

#endif // PB_MUPDFLOCKS_H_INCLUDED
