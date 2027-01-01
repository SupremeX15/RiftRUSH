// RIFT RUSH - entry point and command-line handling.
#include "Game.h"
#include "SelfTest.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {

void printUsage() {
    std::printf(
        "RIFT RUSH - a two-reality endless runner\n"
        "\n"
        "Usage: RiftRush.exe [options]\n"
        "\n"
        "  (no options)          Launch the game normally.\n"
        "  --self-test           Run headless logic / fairness / save tests and exit.\n"
        "  --verbose             With --self-test: print every check.\n"
        "  --autoplay            Bot plays the game unattended (soak test).\n"
        "  --run-seconds N       Length of the autoplay soak in seconds (default 25).\n"
        "  --god                 Invulnerable runner (QA / screenshots).\n"
        "  --tour                Scripted screenshot tour of every screen; exits when done.\n"
        "  --tutorial-test       Bot clears the first-run guided tutorial without invulnerability; exit 0 = pass.\n"
        "  --shot-dir PATH       Where --tour writes PNGs (default: docs\\screenshots).\n"
        "  --save-dir PATH       Use an alternate profile folder instead of %%APPDATA%%\\RiftRush.\n"
        "  --seed N              Seed for deterministic autoplay / tour runs.\n"
        "  --uncapped            Disable FPS cap / VSync (performance measurement).\n"
        "  --help                Show this help.\n");
}

} // namespace

int main(int argc, char** argv) {
    rr::LaunchOptions opt;
    bool verboseTest = false;

    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        auto nextValue = [&]() -> const char* {
            if (i + 1 < argc) return argv[++i];
            std::fprintf(stderr, "Missing value for %s\n", arg);
            return nullptr;
        };
        if (std::strcmp(arg, "--help") == 0 || std::strcmp(arg, "-h") == 0) {
            printUsage();
            return 0;
        } else if (std::strcmp(arg, "--self-test") == 0) {
            opt.selfTestOnly = true;
        } else if (std::strcmp(arg, "--verbose") == 0) {
            verboseTest = true;
        } else if (std::strcmp(arg, "--autoplay") == 0) {
            opt.autoplay = true;
        } else if (std::strcmp(arg, "--tour") == 0) {
            opt.tour = true;
        } else if (std::strcmp(arg, "--tutorial-test") == 0) {
            opt.tutorialTest = true;
        } else if (std::strcmp(arg, "--god") == 0) {
            opt.god = true;
        } else if (std::strcmp(arg, "--uncapped") == 0) {
            opt.uncapped = true;
        } else if (std::strcmp(arg, "--run-seconds") == 0) {
            const char* v = nextValue();
            if (!v) return 2;
            opt.runSeconds = static_cast<float>(std::atof(v));
            if (opt.runSeconds < 1.0f) opt.runSeconds = 1.0f;
        } else if (std::strcmp(arg, "--seed") == 0) {
            const char* v = nextValue();
            if (!v) return 2;
            opt.seed = static_cast<unsigned int>(std::strtoul(v, nullptr, 10));
        } else if (std::strcmp(arg, "--shot-dir") == 0) {
            const char* v = nextValue();
            if (!v) return 2;
            opt.shotDir = v;
        } else if (std::strcmp(arg, "--save-dir") == 0) {
            const char* v = nextValue();
            if (!v) return 2;
            opt.saveDir = v;
        } else {
            std::fprintf(stderr, "Unknown option: %s\n\n", arg);
            printUsage();
            return 2;
        }
    }

    if (opt.selfTestOnly) {
        const int failures = rr::RunSelfTests(verboseTest);
        std::printf("\nSelf-test result: %s (%d failure%s)\n", failures == 0 ? "PASS" : "FAIL", failures,
                    failures == 1 ? "" : "s");
        return failures == 0 ? 0 : 1;
    }

    if (opt.tour && opt.shotDir.empty()) opt.shotDir = "docs/screenshots";

    std::srand(opt.seed);
    rr::Game game;
    return game.run(opt);
}
