#include "acgc/overlay_settings.hpp"

#include "acgc/second_screen.hpp"
#include "acgc/settings.hpp"

#include <atomic>

#ifdef ACGC_STARLET
// The ABI of integrations/aurora/starlet_backend/backend.hpp in Starlet.
extern "C" {
typedef struct aurora_starlet_option {
    const char* page_key;
    const char* page_label;
    int type;
    const char* key;
    const char* label;
    const char* help;
    int default_value;
    const char* const* choices;
    unsigned choice_count;
    int (*on_change)(int value, void* user);
    void* user;
} aurora_starlet_option;
int aurora_starlet_overlay_option(const aurora_starlet_option* option);
}
#endif

namespace acgc {
namespace {

std::atomic<int> s_frameRate{kFrameRateAuto};
// -1 when the menu has no change to hand over.
std::atomic<int> s_fastText{-1};
std::atomic<int> s_instantText{-1};
std::atomic<int> s_soloNookingtons{-1};
std::atomic<int> s_noResetti{-1};

#ifdef ACGC_STARLET
constexpr int kToggle = 0;
constexpr int kChoice = 1;

int store(int value, void* target) {
    static_cast<std::atomic<int>*>(target)->store(value);
    return 0;
}

void add(int type, const char* key, const char* label, const char* help, int defaultValue, void* target,
         const char* const* choices = nullptr, unsigned choiceCount = 0, int (*onChange)(int, void*) = store) {
    const aurora_starlet_option option{"game",       "Game",  type,        key,      label, help,
                                       defaultValue, choices, choiceCount, onChange, target};
    aurora_starlet_overlay_option(&option);
}
#endif

} // namespace

void register_overlay_settings() {
#ifdef ACGC_STARLET
    static const char* const frameRates[] = {"Auto", "60", "30"};
    const auto& enhancements = settings().enhancements;
    // A new key, because the old frame_rate stored 1 for 30, which is 60 here.
    add(kChoice, "frame_rate_mode", "Frame rate",
        "Auto draws 30 when 60 does not fit. The game always runs at full speed.", kFrameRateAuto, &s_frameRate,
        frameRates, 3);
    add(kToggle, "fast_text", "Always fast text", "Show all dialogue at fast speed, as if B were pressed.",
        enhancements.fastText.get() ? 1 : 0, &s_fastText);
    add(kToggle, "instant_text", "Hold L for instant text", "Holding L shows the rest of the current page at once.",
        enhancements.instantText.get() ? 1 : 0, &s_instantText);
    add(kToggle, "solo_nookingtons", "Solo Nookington's", "Nookington's can open without a visitor from another town.",
        enhancements.disableShopVisitorRequirement.get() ? 1 : 0, &s_soloNookingtons);
    add(kToggle, "no_resetti", "No Resetti", "Mr. Resetti stays away after you quit without saving.",
        enhancements.disableResetti.get() ? 1 : 0, &s_noResetti);
    if (second_screen::detected()) {
        add(kToggle, "town_map", "Town map", "Show the town map, date and Bells on the second screen.", 1, nullptr,
            nullptr, 0, second_screen::set_enabled);
    }
#endif
}

void apply_overlay_settings() {
    auto& enhancements = settings().enhancements;
    if (const int value = s_fastText.exchange(-1); value >= 0) {
        enhancements.fastText.set(value != 0);
    }
    if (const int value = s_instantText.exchange(-1); value >= 0) {
        enhancements.instantText.set(value != 0);
    }
    if (const int value = s_soloNookingtons.exchange(-1); value >= 0) {
        enhancements.disableShopVisitorRequirement.set(value != 0);
    }
    if (const int value = s_noResetti.exchange(-1); value >= 0) {
        enhancements.disableResetti.set(value != 0);
    }
}

int frame_rate_setting() { return s_frameRate.load(std::memory_order_relaxed); }

} // namespace acgc
