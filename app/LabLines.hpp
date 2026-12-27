#pragma once

// The building lab's lines: the edges of the kit's blocks drawn over the
// lit frame, as a wireframe (seen through everything) or as gizmos hidden
// behind the blocks in front of them. The deferred renderer keeps no depth
// in the window, so the blocks' own depth is drawn first. Needs a current
// OpenGL 4.6 context.

#include <cstdint>
#include <span>
#include <vector>

#include <glad/gl.h>
#include <glm/ext/matrix_float4x4.hpp>
#include <glm/ext/vector_float3.hpp>

#include "LabVertex.hpp"

namespace mechapunk {

// The 12 edges of a box as 24 line vertices.
void AddBoxEdges(const LabBox& box, glm::vec3 color, std::vector<LabVertex>& lines);

// The nearest box the ray from `from` to `from + direction` enters; -1: none.
[[nodiscard]] int NearestBox(std::span<const LabBox> boxes, glm::vec3 from, glm::vec3 direction);

class LabLines {
public:
    LabLines();
    ~LabLines();
    LabLines(const LabLines&) = delete;
    LabLines& operator=(const LabLines&) = delete;
    LabLines(LabLines&&) = delete;
    LabLines& operator=(LabLines&&) = delete;

    // Draws `lines` (pairs of vertices) into the bound framebuffer. With
    // `occluders`, the boxes' depth is laid first, so lines behind a box
    // are hidden; with none, every line shows.
    void Draw(const glm::mat4& viewProjection, std::span<const LabBox> occluders, std::span<const LabVertex> lines);

private:
    void Upload(GLuint buffer, GLsizeiptr& capacity, const void* data, GLsizeiptr size);

    GLuint lineProgram_{};
    GLuint depthProgram_{};
    GLuint lineArray_{};
    GLuint depthArray_{};
    GLuint lineBuffer_{};
    GLuint boxBuffer_{};
    GLsizeiptr lineCapacity_{};
    GLsizeiptr boxCapacity_{};
};

}  // namespace mechapunk
