// dlopen smoke test: load the built plugin, confirm getName() and the full
// menu (getFuncsArray) without needing the Notepad++ host. Does not call setInfo
// (no live host), so it exercises packaging + menu wiring only.
//
// Usage: loader <path to NppChineseConverter.dylib>

#include "NppPluginInterfaceMac.h"
#include <dlfcn.h>
#include <cstdio>

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s <dylib>\n", argv[0]); return 2; }
    void *h = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!h) { printf("dlopen FAIL: %s\n", dlerror()); return 1; }

    auto pGetName = (const char *(*)())dlsym(h, "getName");
    auto pGetFuncs = (FuncItem * (*)(int *)) dlsym(h, "getFuncsArray");
    if (!pGetName || !pGetFuncs) { printf("dlsym FAIL\n"); return 1; }

    printf("getName: '%s'\n", pGetName());
    int n = 0;
    FuncItem *f = pGetFuncs(&n);
    printf("nbFunc: %d\n", n);
    for (int i = 0; i < n; ++i)
        printf("  [%2d] '%s'%s\n", i, f[i]._itemName, f[i]._pFunc ? "" : "   <separator>");
    return 0;
}
