#pragma once

// REQ-282, REQ-342
// The outline of the selected robot or metro car: it is drawn once more into a
// depth mask, and a line round the mask goes over the finished picture. The
// thing itself keeps its colours and size. Needs a current OpenGL context.

#include <span>

#include <glad/gl.h>

#include "Camera.hpp"
#include "Mesh.hpp"
#include "MeshInstanceRenderer.hpp"
#include "RenderQueue.hpp"
#include "Shader.hpp"

namespace mechapunk {

// How wide the line is, in pixels, in a window `height` pixels high.
[[nodiscard]] float OutlinePixels(int height);

class SelectionOutline {
public:
    SelectionOutline();
    ~SelectionOutline();
    SelectionOutline(const SelectionOutline&) = delete;
    SelectionOutline& operator=(const SelectionOutline&) = delete;

    // Draws into the window, which stays bound. `sceneDepth` is the picture's
    // depth, as large as the window.
    void Draw(std::span<const InstanceGroupCommand> crowds, std::span<const MeshRenderCommand> meshes,
              const Camera& camera, GLuint sceneDepth, int width, int height);

private:
    void Resize(int width, int height);

    Shader maskShader_{MaterialUse::None};
    Shader lineShader_;
    MeshShaderBindings maskBindings_;
    MeshInstanceRenderer renderer_;
    GLuint framebuffer_{};
    GLuint mask_{};
    GLuint corners_{};  // A vertex array without attributes.
    int width_{};
    int height_{};
};

}  // namespace mechapunk
