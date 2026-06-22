// NppChineseConverter — macOS port
// Original Windows plugin: "Chinese Converter" by lkk9898969 (OpenCC-based), GPLv3.
//
// Converts the current selection(s) between Simplified / Traditional Chinese
// using OpenCC. All 12 OpenCC conversion modes are exposed as plugin menu items
// (the Windows plugin exposed only 4). OpenCC is statically linked (Option A);
// the dictionaries ship as plain files in resources/opencc/ next to this dylib
// (Option 1). No custom UI — menu items + NSAlert, matching the original.

#include "NppPluginInterfaceMac.h"
#include "Scintilla.h"
#import <Cocoa/Cocoa.h>

#include <dlfcn.h>
#include <cstring>
#include <exception>
#include <memory>
#include <string>
#include <vector>

#include "opencc.h" // umbrella header -> opencc::SimpleConverter

static const char *PLUGIN_NAME = "Chinese Converter";

namespace {

struct ModeDef {
    const char *label;  // Plugins-menu text (UTF-8), from the original enum comments
    const char *config; // OpenCC config base name shipped in resources/opencc/
};

// The 12 OpenCC conversion modes, in the original enum order.
const ModeDef kModes[] = {
    {"簡體到繁體", "s2t"},             // SC2TC
    {"簡體到台灣正體", "s2tw"},        // SC2TW
    {"簡體到香港繁體", "s2hk"},        // SC2HK
    {"簡體到台灣正體(含用詞)", "s2twp"}, // S2TWP
    {"繁體到簡體", "t2s"},             // TC2SC
    {"繁體到台灣正體", "t2tw"},        // TC2TW
    {"繁體到香港繁體", "t2hk"},        // TC2HK
    {"台灣正體到簡體", "tw2s"},        // TW2SC
    {"台灣正體到繁體", "tw2t"},        // TW2TC
    {"台灣正體到簡體(含用詞)", "tw2sp"}, // TW2SP
    {"香港繁體到簡體", "hk2s"},        // HK2SC
    {"香港繁體到繁體", "hk2t"},        // HK2TC
};
const int kNumModes = (int)(sizeof(kModes) / sizeof(kModes[0]));

NppData nppData;
FuncItem *gFuncItems = nullptr;
std::vector<std::shared_ptr<opencc::SimpleConverter>> gConverters; // lazily filled
std::string gResDir; // resolved once in setInfo()

// Directory holding the bundled OpenCC configs + .ocd2 dicts. Resolved from
// this dylib's own path (works regardless of where the plugin is installed):
//   <dylib dir>/resources/opencc
std::string resourceDir() {
    Dl_info info;
    if (dladdr((const void *)&resourceDir, &info) && info.dli_fname) {
        std::string p(info.dli_fname);
        size_t slash = p.find_last_of('/');
        std::string dir = (slash == std::string::npos) ? std::string(".") : p.substr(0, slash);
        return dir + "/resources/opencc";
    }
    return "resources/opencc";
}

NppHandle curScintilla() {
    int which = -1;
    nppData._sendMessage(nppData._nppHandle, NPPM_GETCURRENTSCINTILLA, 0, (intptr_t)&which);
    if (which == -1) return 0;
    return (which == 0) ? nppData._scintillaMainHandle : nppData._scintillaSecondHandle;
}

intptr_t sci(NppHandle h, uint32_t msg, uintptr_t w = 0, intptr_t l = 0) {
    return nppData._sendMessage(h, msg, w, l);
}

void showAlert(NSString *title, NSString *info, NSAlertStyle style) {
    NSAlert *a = [[NSAlert alloc] init];
    a.alertStyle = style;
    a.messageText = title;
    if (info) a.informativeText = info;
    [a addButtonWithTitle:@"OK"];
    [a runModal];
}

// Convert every (non-empty) selection in place, iterating last->first so earlier
// ranges keep their positions. Grouped into a single undo step.
void translateAll(NppHandle h, opencc::SimpleConverter *conv) {
    intptr_t numSel = sci(h, SCI_GETSELECTIONS);
    if (numSel <= 0) return;

    sci(h, SCI_BEGINUNDOACTION);
    for (intptr_t i = numSel - 1; i >= 0; --i) {
        Sci_Position startPos = (Sci_Position)sci(h, SCI_GETSELECTIONNSTART, (uintptr_t)i);
        Sci_Position endPos = (Sci_Position)sci(h, SCI_GETSELECTIONNEND, (uintptr_t)i);
        if (startPos == endPos) continue; // empty selection -> skip (Windows parity)

        Sci_Position length = endPos - startPos;
        std::string selectedText((size_t)length, '\0');
        Sci_TextRangeFull trf{};
        trf.chrg.cpMin = startPos;
        trf.chrg.cpMax = endPos;
        trf.lpstrText = selectedText.data(); // C++11+: contiguous storage
        sci(h, SCI_GETTEXTRANGEFULL, 0, (intptr_t)&trf);

        std::string converted = conv->Convert(selectedText);
        sci(h, SCI_SETTARGETRANGE, (uintptr_t)startPos, (intptr_t)endPos);
        sci(h, SCI_REPLACETARGET, (uintptr_t)converted.length(), (intptr_t)converted.c_str());
    }
    sci(h, SCI_ENDUNDOACTION);
}

void doConvert(int idx) {
    @autoreleasepool {
        NppHandle h = curScintilla();
        if (!h) {
            showAlert(@"Error", @"No active Scintilla control.", NSAlertStyleCritical);
            return;
        }
        try {
            if (!gConverters[idx]) {
                std::string cfg = std::string(kModes[idx].config) + ".json";
                gConverters[idx] = std::make_shared<opencc::SimpleConverter>(
                    cfg, std::vector<std::string>{gResDir});
            }
            translateAll(h, gConverters[idx].get());
        } catch (const std::exception &e) {
            showAlert(@"Error", [NSString stringWithUTF8String:e.what()], NSAlertStyleCritical);
        }
    }
}

// Reload: drop cached converters so the dictionaries are re-read on next use.
void reloadConfigs() {
    @autoreleasepool {
        for (auto &c : gConverters) c.reset();
        showAlert(@"成功", @"重新載入成功。", NSAlertStyleInformational);
    }
}

// PFUNCPLUGINCMD takes no argument, so one trampoline per mode.
#define CONV_TRAMPOLINE(n) void cmd_##n() { doConvert(n); }
CONV_TRAMPOLINE(0)  CONV_TRAMPOLINE(1)  CONV_TRAMPOLINE(2)  CONV_TRAMPOLINE(3)
CONV_TRAMPOLINE(4)  CONV_TRAMPOLINE(5)  CONV_TRAMPOLINE(6)  CONV_TRAMPOLINE(7)
CONV_TRAMPOLINE(8)  CONV_TRAMPOLINE(9)  CONV_TRAMPOLINE(10) CONV_TRAMPOLINE(11)
#undef CONV_TRAMPOLINE

PFUNCPLUGINCMD kCmdFns[] = {
    cmd_0, cmd_1, cmd_2,  cmd_3,  cmd_4,  cmd_5,
    cmd_6, cmd_7, cmd_8,  cmd_9,  cmd_10, cmd_11,
};

} // namespace

// ── Plugin exports ───────────────────────────────────────────────────────────

extern "C" NPP_EXPORT void setInfo(NppData data) {
    nppData = data;
    gResDir = resourceDir();
    gConverters.assign(kNumModes, nullptr);
}

extern "C" NPP_EXPORT const char *getName() { return PLUGIN_NAME; }

extern "C" NPP_EXPORT FuncItem *getFuncsArray(int *nbF) {
    const int total = kNumModes + 2; // 12 modes + separator + reload
    *nbF = total;
    gFuncItems = new FuncItem[total];
    memset(gFuncItems, 0, sizeof(FuncItem) * total);

    int i = 0;
    for (; i < kNumModes; ++i) {
        strncpy(gFuncItems[i]._itemName, kModes[i].label, NPP_MENU_ITEM_SIZE - 1);
        gFuncItems[i]._pFunc = kCmdFns[i];
        gFuncItems[i]._init2Check = false;
        gFuncItems[i]._pShKey = nullptr;
    }

    // separator
    strncpy(gFuncItems[i]._itemName, "-", NPP_MENU_ITEM_SIZE - 1);
    gFuncItems[i]._pFunc = nullptr;
    i++;

    // reload
    strncpy(gFuncItems[i]._itemName, "重新載入翻譯設定", NPP_MENU_ITEM_SIZE - 1);
    gFuncItems[i]._pFunc = reloadConfigs;
    gFuncItems[i]._init2Check = false;
    gFuncItems[i]._pShKey = nullptr;

    return gFuncItems;
}

extern "C" NPP_EXPORT void beNotified(SCNotification *notifyCode) { (void)notifyCode; }

extern "C" NPP_EXPORT intptr_t messageProc(uint32_t Message, uintptr_t wParam, intptr_t lParam) {
    (void)Message; (void)wParam; (void)lParam;
    return 1;
}
