#pragma once

// REQ-285
// The window shader changed so that the panes of real and simple buildings can
// be compared.

#include <memory>

#include "Buildings.hpp"
#include "Shader.hpp"

namespace mechapunk::trial {

// Draws the game's window panes with the light's colour alone until destroyed,
// as FacadeLook::Compare does simple buildings'.
class WindowPictures {
public:
    explicit WindowPictures(RenderAssets& assets);
    ~WindowPictures();
    WindowPictures(const WindowPictures&) = delete;
    WindowPictures& operator=(const WindowPictures&) = delete;

private:
    RenderAssets& assets_;
    std::shared_ptr<Shader> before_;
};

// Whether the G-buffer's metallic and roughness are those of a pane drawn by
// WindowPictures.
[[nodiscard]] bool IsPane(float metallic, float roughness);

}  // namespace mechapunk::trial
