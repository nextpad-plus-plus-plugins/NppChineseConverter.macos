// Engine + dictionary validation harness for the macOS NppChineseConverter port.
// Exercises the SAME OpenCC call the plugin uses:
//   opencc::SimpleConverter(configName, std::vector<std::string>{ resDir })
// over all 12 shipped modes, plus a few known-exact conversions.
//
// Usage: harness <resources/opencc dir>

#include "opencc.h"

#include <cstdio>
#include <string>
#include <vector>

struct ModeCheck {
    const char *config; // base name (without .json)
    const char *in;     // sample input
    const char *expect; // expected output, or nullptr = just require non-empty + no throw
};

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s <resources/opencc dir>\n", argv[0]);
        return 2;
    }
    const std::string resDir = argv[1];

    // 汉字 = U+6C49 U+5B57 (simplified) ; 漢字 = U+6F22 U+5B57 (traditional)
    const ModeCheck checks[] = {
        {"s2t", "汉字", "漢字"},
        {"s2tw", "汉字", nullptr},
        {"s2hk", "汉字", nullptr},
        {"s2twp", "内存", nullptr}, // phrase-level (Taiwan): expect non-empty
        {"t2s", "漢字", "汉字"},
        {"t2tw", "漢字", nullptr},
        {"t2hk", "漢字", nullptr},
        {"tw2s", "漢字", nullptr},
        {"tw2t", "漢字", nullptr},
        {"tw2sp", "記憶體", nullptr},
        {"hk2s", "漢字", nullptr},
        {"hk2t", "漢字", nullptr},
    };
    const int n = (int)(sizeof(checks) / sizeof(checks[0]));

    int pass = 0, fail = 0;
    for (int i = 0; i < n; ++i) {
        const ModeCheck &c = checks[i];
        std::string cfg = std::string(c.config) + ".json";
        try {
            opencc::SimpleConverter conv(cfg, std::vector<std::string>{resDir});
            std::string out = conv.Convert(std::string(c.in));
            bool ok = !out.empty();
            if (c.expect) ok = ok && (out == c.expect);
            printf("  [%-6s] %-8s -> %-8s %s\n", ok ? "PASS" : "FAIL", c.in, out.c_str(),
                   c.expect ? (std::string("(want ") + c.expect + ")").c_str() : "");
            ok ? ++pass : ++fail;
        } catch (const std::exception &e) {
            printf("  [FAIL  ] %-8s -> EXCEPTION: %s\n", c.in, e.what());
            ++fail;
        }
    }
    printf("=== %d/%d passed ===\n", pass, n);
    return fail == 0 ? 0 : 1;
}
