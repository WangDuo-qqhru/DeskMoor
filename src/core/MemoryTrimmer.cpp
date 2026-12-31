#include "MemoryTrimmer.h"

#include <windows.h>
#include <malloc.h>

#include <QPixmapCache>

namespace deskmoor {

void MemoryTrimmer::trimWorkingSet() {
    QPixmapCache::clear();
    _heapmin();
    SetProcessWorkingSetSizeEx(
        GetCurrentProcess(),
        static_cast<SIZE_T>(-1),
        static_cast<SIZE_T>(-1),
        0);
}

}  // namespace deskmoor
