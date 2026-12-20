// Colab can expose a cgroup path above the mount root. The bundled .NET
// runtime crashes while resolving that path. Only replace these two reads.
#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *remap(const char *path) {
    const char *file = NULL;
    if (path && !strcmp(path, "/proc/self/cgroup"))
        file = getenv("OPENUI_CGROUP_FILE");
    else if (path && !strcmp(path, "/proc/self/mountinfo"))
        file = getenv("OPENUI_MOUNTINFO_FILE");
    return file ? file : path;
}

typedef FILE *(*open_fn)(const char *, const char *);

FILE *fopen(const char *path, const char *mode) {
    open_fn next = dlsym(RTLD_NEXT, "fopen");
    return next(remap(path), mode);
}

FILE *fopen64(const char *path, const char *mode) {
    open_fn next = dlsym(RTLD_NEXT, "fopen64");
    return next(remap(path), mode);
}
