#ifndef PERFETTO_CATEGORIES_H
#define PERFETTO_CATEGORIES_H

#ifdef __has_include
#if __has_include("perfetto.h")
#include "perfetto.h"
#define PERFETTO_AVAILABLE 1
#else
#define PERFETTO_AVAILABLE 0
#endif
#else
#define PERFETTO_AVAILABLE 0
#endif

#if PERFETTO_AVAILABLE
PERFETTO_DEFINE_CATEGORIES(
    perfetto::Category("arm.fastmodels"),
    perfetto::Category("arm.fastmodels.inst"),
    perfetto::Category("arm.fastmodels.mem"),
    perfetto::Category("arm.fastmodels.interrupt"),
    perfetto::Category("arm.fastmodels.counter")
);
#endif // PERFETTO_AVAILABLE

#endif // PERFETTO_CATEGORIES_H
