// REQ-282
// See SelectionOutline.hpp.

#include "SelectionOutline.hpp"

#include <algorithm>

#include <glm/gtc/type_ptr.hpp>

namespace mechapunk {
namespace {

// White, the game's colour of the selected (kSelected).
constexpr glm::vec3 kOutlineColor{1.0F};
// How much nearer than the robot the ground beside its feet may be: 0.6 m.
constexpr float kSlack = 0.03F;

}  // namespace

float OutlinePixels(int height) {
    return std::max(2.0F, static_cast<float>(height) / 450.0F);
}

SelectionOutline::SelectionOutline() {
    maskShader_.AddShader(ReadShaderSource("shaders/shadowDepth.vsh"), ShaderType::Vertex);
    maskShader_.AddShader(ReadShaderSource("shaders/shadowDepth.fsh"), ShaderType::Fragment);
    maskShader_.Link();
    maskBindings_ = MeshShaderBindings::FromShader(maskShader_);
    lineShader_.AddShader(ReadShaderSource("shaders/Outline.vsh"), ShaderType::Vertex);
    lineShader_.AddShader(ReadShaderSource("shaders/Outline.fsh"), ShaderType::Fragment);
    lineShader_.Link();
    glCreateFramebuffers(1, &framebuffer_);
    glNamedFramebufferDrawBuffer(framebuffer_, GL_NONE);
    glNamedFramebufferReadBuffer(framebuffer_, GL_NONE);
    glCreateVertexArrays(1, &corners_);
}

SelectionOutline::~SelectionOutline() {
    glDeleteVertexArrays(1, &corners_);
    glDeleteTextures(1, &mask_);
    glDeleteFramebuffers(1, &framebuffer_);
}

void SelectionOutline::Resize(int width, int height) {
    if (width == width_ && height == height_) {
        return;
    }
    width_ = width;
    height_ = height;
    glDeleteTextures(1, &mask_);
    glCreateTextures(GL_TEXTURE_2D, 1, &mask_);
    glTextureStorage2D(mask_, 1, GL_DEPTH_COMPONENT32F, width, height);
    glTextureParameteri(mask_, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTextureParameteri(mask_, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glNamedFramebufferTexture(framebuffer_, GL_DEPTH_ATTACHMENT, mask_, 0);
}

void SelectionOutline::Draw(std::span<const InstanceGroupCommand> crowds, std::span<const MeshRenderCommand> meshes,
                            const Camera& camera, GLuint sceneDepth, int width, int height) {
    if ((crowds.empty() && meshes.empty()) || width <= 0 || height <= 0) {
        return;
    }
    Resize(width, height);
    const glm::mat4 viewProjection = camera.GetViewProjectionMatrix();
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer_);
    glViewport(0, 0, width, height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glClear(GL_DEPTH_BUFFER_BIT);
    maskShader_.Use();
    glUniformMatrix4fv(maskShader_.GetUniformLocation("gVC"), 1, GL_FALSE, glm::value_ptr(viewProjection));
    const Frustum frustum = Frustum::FromViewProjection(viewProjection);
    const LodSettings lod = LodSettings::FromCamera(camera, 1.0F);
    renderer_.Render(meshes, maskBindings_, frustum, lod, &maskShader_);
    renderer_.RenderGroups(crowds, frustum, lod,
                           [this](const Material&) { return GroupShader{maskShader_, maskBindings_}; });

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDepthMask(GL_FALSE);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    lineShader_.Use();
    const auto location = [this](const char* name) { return lineShader_.GetUniformLocation(name); };
    glBindTextureUnit(0, mask_);
    glBindTextureUnit(1, sceneDepth);
    glUniform1i(location("maskDepth"), 0);
    glUniform1i(location("sceneDepth"), 1);
    glUniform2f(location("planes"), camera.GetZNear(), camera.GetZFar());
    glUniform1f(location("radius"), OutlinePixels(height));
    glUniform1f(location("slack"), kSlack);
    glUniform3fv(location("color"), 1, glm::value_ptr(kOutlineColor));
    glBindVertexArray(corners_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glUseProgram(0);
    glDisable(GL_BLEND);
}

}  // namespace mechapunk
