#include "acgc/controller_defaults.hpp"

#include "acgc/input_profiles.hpp"

#include <cstdlib>
#include <cstring>
#include <vector>

namespace acgc::input {

void register_handheld_controller_defaults() {
    // The GameCube L is both the left trigger and the left shoulder: handhelds print L1 on the
    // shoulder, and the trigger axis keeps the digital click Aurora derives from it only while L
    // has no binding of its own.
    {
        const auto& pad = aurora::pad::controls();
        using aurora::binding::PhysicalInput;
        std::vector<aurora::binding::Binding> left;
        left.push_back({
            .input = { .control = PhysicalInput::GamepadButton{ SDL_GAMEPAD_BUTTON_LEFT_SHOULDER } },
            .target = pad.l,
        });
        left.push_back({
            .input = { .control = PhysicalInput::GamepadAxis{ SDL_GAMEPAD_AXIS_LEFT_TRIGGER,
                           PhysicalInput::GamepadAxis::Direction::Positive } },
            .target = pad.l,
            .threshold = 31151.f / 32767.f,
        });
        aurora::pad::set_default_controller_bindings(std::move(left));
    }

    // PortMaster's SDL mappings are positional and these handhelds print the Nintendo layout, so the
    // button labelled A reports SDL EAST. muOS' label-based "retro" mode reports it as SOUTH; the
    // launcher sets NOOKERY_FACE_BUTTONS=positional there. Saved profiles keep their own bindings.
    const char* layout = std::getenv("NOOKERY_FACE_BUTTONS");
    if (layout != nullptr && std::strcmp(layout, "positional") == 0) {
        return;
    }
    const auto& c = aurora::pad::controls();
    const struct { aurora::binding::ControlId control; SDL_GamepadButton button; } face[]{
        { c.a, SDL_GAMEPAD_BUTTON_EAST },
        { c.b, SDL_GAMEPAD_BUTTON_SOUTH },
        { c.x, SDL_GAMEPAD_BUTTON_NORTH },
        { c.y, SDL_GAMEPAD_BUTTON_WEST },
    };
    std::vector<aurora::binding::Binding> pad;
    for (const auto& entry : face) {
        pad.push_back({
            .input = { .control = aurora::binding::PhysicalInput::GamepadButton{ entry.button } },
            .target = entry.control,
        });
    }
    aurora::pad::set_default_controller_bindings(std::move(pad));
}

} // namespace acgc::input
