#pragma once

#include "runtime.hpp"
#include "window.hpp"
#include "scenes/loading_scene.hpp"

auto main() -> int {
    constexpr rlge::WindowConfig cfg{
        .width = 1600,
        .height = 900,
        .fps = 144,
        .title = "SC4 Puzzle Piece Viewer",
        .resizable = true,
        .fullscreenKey = rlge::KeyCode::F11,
        .debugKey = rlge::KeyCode::F12
    };
    rlge::Runtime runtime(cfg);

    viewer::PuzzlePieceApplication app(runtime);

    // Type-safe input bindings (keyboard, mouse, gamepad supported)
    runtime.input().bind(rlge::Action::MoveLeft, rlge::KeyCode::A);
    runtime.input().bind(rlge::Action::MoveRight, rlge::KeyCode::D);
    runtime.input().bind(rlge::Action::Jump, rlge::KeyCode::Space);

    // Mouse and gamepad bindings
    runtime.input().bindMouse(rlge::Action::Fire, rlge::MouseButton::Left);
    runtime.input().bindGamepad(rlge::Action::Jump, 0, rlge::GamepadButton::A);

    app.start();
    runtime.run();
}
