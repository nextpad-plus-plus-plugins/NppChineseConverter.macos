// Headless integration test for all 12 Chinese Converter menu items.
//
// dlopens the REAL plugin dylib, wires a mock Scintilla into NppData, then
// invokes each menu item's actual callback (funcItem._pFunc) — exercising the
// exact host code path: NPPM_GETCURRENTSCINTILLA -> SCI_GETSELECTIONS ->
// GETSELECTIONNSTART/NEND -> GETTEXTRANGEFULL -> SETTARGETRANGE -> REPLACETARGET,
// including multi-selection and empty-selection. Asserts the converted buffer
// equals the (human/harness-verified) expected output and flows in the right
// direction.
//
// Usage: menu_test <dylib path> (resources must sit at <dylib dir>/resources/opencc)

#include "NppPluginInterfaceMac.h"
#include "Scintilla.h"

#include <dlfcn.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

struct MockSci {
    std::string buf;
    std::vector<std::pair<long, long>> sels; // byte ranges
    long tStart = 0, tEnd = 0;
};
static MockSci g_mock;

static intptr_t mockSend(uintptr_t h, uint32_t msg, uintptr_t w, intptr_t l) {
    if (msg == NPPM_GETCURRENTSCINTILLA) { *(int *)l = 0; return 0; } // -> main view
    MockSci *m = reinterpret_cast<MockSci *>(h);
    switch (msg) {
    case SCI_GETSELECTIONS:      return (intptr_t)m->sels.size();
    case SCI_GETSELECTIONNSTART: return m->sels[w].first;
    case SCI_GETSELECTIONNEND:   return m->sels[w].second;
    case SCI_GETTEXTRANGEFULL: {
        Sci_TextRangeFull *tr = reinterpret_cast<Sci_TextRangeFull *>(l);
        long a = (long)tr->chrg.cpMin, b = (long)tr->chrg.cpMax;
        memcpy(tr->lpstrText, m->buf.data() + a, (size_t)(b - a));
        tr->lpstrText[b - a] = '\0';
        return b - a;
    }
    case SCI_SETTARGETRANGE: m->tStart = (long)w; m->tEnd = (long)l; return 0;
    case SCI_REPLACETARGET: {
        const char *t = reinterpret_cast<const char *>(l);
        m->buf.replace((size_t)m->tStart, (size_t)(m->tEnd - m->tStart), std::string(t, (size_t)w));
        return (intptr_t)w;
    }
    case SCI_BEGINUNDOACTION:
    case SCI_ENDUNDOACTION: return 0;
    default: return 0;
    }
}

static bool has(const std::string &hay, const std::string &needle) {
    return !needle.empty() && hay.find(needle) != std::string::npos;
}

int main(int argc, char **argv) {
    if (argc < 2) { fprintf(stderr, "usage: %s <dylib>\n", argv[0]); return 2; }
    void *lib = dlopen(argv[1], RTLD_NOW | RTLD_LOCAL);
    if (!lib) { printf("dlopen FAIL: %s\n", dlerror()); return 1; }
    auto pSetInfo = (void (*)(NppData))dlsym(lib, "setInfo");
    auto pGetFuncs = (FuncItem * (*)(int *)) dlsym(lib, "getFuncsArray");
    if (!pSetInfo || !pGetFuncs) { printf("dlsym FAIL\n"); return 1; }

    NppData nd;
    nd._nppHandle = (uintptr_t)1;
    nd._scintillaMainHandle = (uintptr_t)&g_mock;
    nd._scintillaSecondHandle = 0;
    nd._sendMessage = mockSend;
    pSetInfo(nd);

    int n = 0;
    FuncItem *f = pGetFuncs(&n);

    auto runWhole = [&](int idx, const std::string &in) -> std::string {
        g_mock.buf = in;
        g_mock.sels = {{0, (long)in.size()}};
        g_mock.tStart = g_mock.tEnd = 0;
        f[idx]._pFunc();
        return g_mock.buf;
    };

    struct T { int idx; const char *name; const char *in; const char *expect; const char *mustNot; };
    const T tests[] = {
        {0,  "s2t   簡->繁",      "汉字", "漢字", "汉"},
        {1,  "s2tw  簡->台正體",  "汉字", "漢字", "汉"},
        {2,  "s2hk  簡->港繁",    "汉字", "漢字", "汉"},
        {3,  "s2twp 簡->台(含詞)", "鼠标", "滑鼠", "标"},
        {4,  "t2s   繁->簡",      "漢字", "汉字", "漢"},
        {5,  "t2tw  繁->台正體",  "漢字", "漢字", "汉"},
        {6,  "t2hk  繁->港繁",    "漢字", "漢字", "汉"},
        {7,  "tw2s  台->簡",      "漢字", "汉字", "漢"},
        {8,  "tw2t  台->繁",      "漢字", "漢字", "汉"},
        {9,  "tw2sp 台->簡(含詞)", "滑鼠", "鼠标", "滑"},
        {10, "hk2s  港->簡",      "漢字", "汉字", "漢"},
        {11, "hk2t  港->繁",      "漢字", "漢字", "汉"},
    };
    const int nt = (int)(sizeof(tests) / sizeof(tests[0]));

    int pass = 0, fail = 0;
    printf("menu items reported: %d (expect 14 = 12 modes + separator + reload)\n\n", n);
    for (int i = 0; i < nt; ++i) {
        const T &t = tests[i];
        std::string got = runWhole(t.idx, t.in);
        bool exact = (got == t.expect);
        bool dir = !has(got, t.mustNot); // wrong-direction guard
        bool ok = exact && dir;
        printf("  [%-4s] [%2d] %-18s %-6s -> %-6s (want %-6s)%s\n",
               ok ? "PASS" : "FAIL", t.idx, t.name, t.in, got.c_str(), t.expect,
               dir ? "" : "  <WRONG DIRECTION>");
        ok ? ++pass : ++fail;
    }

    // Multi-selection: convert the two 汉字 spans, leave the middle "AB" alone.
    {
        std::string in = "汉字AB汉字"; // bytes: [0,6)=汉字 [6,8)=AB [8,14)=汉字
        g_mock.buf = in;
        g_mock.sels = {{0, 6}, {8, 14}};
        g_mock.tStart = g_mock.tEnd = 0;
        f[0]._pFunc(); // s2t
        std::string want = "漢字AB漢字";
        bool ok = (g_mock.buf == want);
        printf("  [%-4s] multi-selection (s2t)  %s -> %s (want %s)\n",
               ok ? "PASS" : "FAIL", in.c_str(), g_mock.buf.c_str(), want.c_str());
        ok ? ++pass : ++fail;
    }

    // Empty selection: must be a silent no-op (no change, no crash).
    {
        std::string in = "汉字";
        g_mock.buf = in;
        g_mock.sels = {{3, 3}}; // empty range
        g_mock.tStart = g_mock.tEnd = 0;
        f[0]._pFunc(); // s2t
        bool ok = (g_mock.buf == in);
        printf("  [%-4s] empty-selection no-op   %s -> %s (unchanged)\n",
               ok ? "PASS" : "FAIL", in.c_str(), g_mock.buf.c_str());
        ok ? ++pass : ++fail;
    }

    printf("\n=== %d passed, %d failed ===\n", pass, fail);
    return fail == 0 ? 0 : 1;
}
