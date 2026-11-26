// Built only into ACGC_PROFILE_GENERATE binaries. The frontend ends the game with a signal, which
// skips the profile runtime's exit handler, so a training run sets ACGC_PROFILE_SECONDS and the
// profile is written here before the process exits.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>
#include <unistd.h>

extern "C" int __llvm_profile_write_file(void);

namespace {

struct ProfileDump {
    ProfileDump() {
        const char* value = std::getenv("ACGC_PROFILE_SECONDS");
        const int seconds = value != nullptr ? std::atoi(value) : 0;
        if (seconds <= 0) {
            return;
        }
        std::thread([seconds] {
            std::this_thread::sleep_for(std::chrono::seconds(seconds));
            const int result = __llvm_profile_write_file();
            std::fprintf(stderr, "profile written after %d s (%d)\n", seconds, result);
            _exit(result == 0 ? 0 : 1);
        }).detach();
    }
};

ProfileDump s_dump;

} // namespace
