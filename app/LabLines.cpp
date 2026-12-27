// The building lab's lines (LabLines.hpp): one draw for all the lines,
// one instanced draw for the depth of all the boxes.

#include "LabLines.hpp"

#include <array>
#include <cstddef>
#include <stdexcept>
#include <string>

#include <glm/gtc/type_ptr.hpp>

namespace mechapunk {
namespace {

constexpr const char* kLineVertex = R"(#version 460 core
layout(location = 0) in vec3 position;
layout(location = 1) in vec3 color;
uniform mat4 viewProjection;
out vec3 lineColor;
void main() {
    lineColor = color;
    gl_Position = viewProjection * vec4(position, 1.0);
})";

constexpr const char* kLineFragment = R"(#version 460 core
in vec3 lineColor;
out vec4 fragColor;
void main() { fragColor = vec4(lineColor, 1.0); })";

// A unit cube's 36 corners picked by gl_VertexID, stretched over the box.
constexpr const char* kDepthVertex = R"(#version 460 core
layout(location = 0) in vec3 boxMinimum;
layout(location = 1) in vec3 boxMaximum;
uniform mat4 viewProjection;
const int kFaces[36] = int[36](0, 2, 3, 0, 3, 1, 4, 5, 7, 4, 7, 6, 0, 1, 5, 0, 5, 4,
                               2, 6, 7, 2, 7, 3, 0, 4, 6, 0, 6, 2, 1, 3, 7, 1, 7, 5);
void main() {
    int corner = kFaces[gl_VertexID];
    vec3 pick = vec3(corner & 1, (corner >> 1) & 1, (corner >> 2) & 1);
    gl_Position = viewProjection * vec4(mix(boxMinimum, boxMaximum, pick), 1.0);
})";

constexpr const char* kDepthFragment = R"(#version 460 core
void main() {})";

GLuint Compile(GLenum type, const char* source) {
    const GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &source, nullptr);
    glCompileShader(shader);
    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (ok == 0) {
        std::array<char, 1024> log{};
        glGetShaderInfoLog(shader, static_cast<GLsizei>(log.size()), nullptr, log.data());
        glDeleteShader(shader);
        throw std::runtime_error(std::string("lab line shader: ") + log.data());
    }
    return shader;
}

GLuint Program(const char* vertex, const char* fragment) {
    const GLuint program = glCreateProgram();
    const GLuint vs = Compile(GL_VERTEX_SHADER, vertex);
    const GLuint fs = Compile(GL_FRAGMENT_SHADER, fragment);
    glAttachShader(program, vs);
    glAttachShader(program, fs);
    glLinkProgram(program);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (ok == 0) {
        glDeleteProgram(program);
        throw std::runtime_error("lab line shader did not link");
    }
    return program;
}

}  // namespace

void AddBoxEdges(const LabBox& box, glm::vec3 color, std::vector<LabVertex>& lines) {
    const auto corner = [&](int index) {
        return glm::vec3{(index & 1) != 0 ? box.maximum.x : box.minimum.x, (index & 2) != 0 ? box.maximum.y : box.minimum.y,
                         (index & 4) != 0 ? box.maximum.z : box.minimum.z};
    };
    static constexpr std::array<std::array<int, 2>, 12> kEdges{
        {{0, 1}, {2, 3}, {4, 5}, {6, 7}, {0, 2}, {1, 3}, {4, 6}, {5, 7}, {0, 4}, {1, 5}, {2, 6}, {3, 7}}};
    for (const auto& [a, b] : kEdges) {
        lines.push_back({corner(a), color});
        lines.push_back({corner(b), color});
    }
}

LabLines::LabLines()
    : lineProgram_(Program(kLineVertex, kLineFragment)), depthProgram_(Program(kDepthVertex, kDepthFragment)) {
    glCreateBuffers(1, &lineBuffer_);
    glCreateBuffers(1, &boxBuffer_);
    glCreateVertexArrays(1, &lineArray_);
    glVertexArrayVertexBuffer(lineArray_, 0, lineBuffer_, 0, sizeof(LabVertex));
    for (GLuint attribute = 0; attribute < 2; ++attribute) {
        glEnableVertexArrayAttrib(lineArray_, attribute);
        glVertexArrayAttribFormat(lineArray_, attribute, 3, GL_FLOAT, GL_FALSE,
                                  attribute == 0 ? offsetof(LabVertex, position) : offsetof(LabVertex, color));
        glVertexArrayAttribBinding(lineArray_, attribute, 0);
    }
    glCreateVertexArrays(1, &depthArray_);
    glVertexArrayVertexBuffer(depthArray_, 0, boxBuffer_, 0, sizeof(LabBox));
    glVertexArrayBindingDivisor(depthArray_, 0, 1);
    for (GLuint attribute = 0; attribute < 2; ++attribute) {
        glEnableVertexArrayAttrib(depthArray_, attribute);
        glVertexArrayAttribFormat(depthArray_, attribute, 3, GL_FLOAT, GL_FALSE,
                                  attribute == 0 ? offsetof(LabBox, minimum) : offsetof(LabBox, maximum));
        glVertexArrayAttribBinding(depthArray_, attribute, 0);
    }
}

LabLines::~LabLines() {
    glDeleteVertexArrays(1, &lineArray_);
    glDeleteVertexArrays(1, &depthArray_);
    glDeleteBuffers(1, &lineBuffer_);
    glDeleteBuffers(1, &boxBuffer_);
    glDeleteProgram(lineProgram_);
    glDeleteProgram(depthProgram_);
}

void LabLines::Upload(GLuint buffer, GLsizeiptr& capacity, const void* data, GLsizeiptr size) {
    if (size > capacity) {
        capacity = size * 2;
        glNamedBufferData(buffer, capacity, nullptr, GL_DYNAMIC_DRAW);
    }
    glNamedBufferSubData(buffer, 0, size, data);
}

void LabLines::Draw(const glm::mat4& viewProjection, std::span<const LabBox> occluders,
                    std::span<const LabVertex> lines) {
    if (lines.empty()) {
        return;
    }
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    if (!occluders.empty()) {
        // The boxes' depth only, pushed back a little so their own edges win.
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_TRUE);
        glClear(GL_DEPTH_BUFFER_BIT);
        glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        glEnable(GL_POLYGON_OFFSET_FILL);
        glPolygonOffset(1.0F, 2.0F);
        Upload(boxBuffer_, boxCapacity_, occluders.data(), static_cast<GLsizeiptr>(occluders.size_bytes()));
        glUseProgram(depthProgram_);
        glUniformMatrix4fv(glGetUniformLocation(depthProgram_, "viewProjection"), 1, GL_FALSE,
                           glm::value_ptr(viewProjection));
        glBindVertexArray(depthArray_);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 36, static_cast<GLsizei>(occluders.size()));
        glDisable(GL_POLYGON_OFFSET_FILL);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glDepthMask(GL_FALSE);
    } else {
        glDisable(GL_DEPTH_TEST);
    }
    Upload(lineBuffer_, lineCapacity_, lines.data(), static_cast<GLsizeiptr>(lines.size_bytes()));
    glUseProgram(lineProgram_);
    glUniformMatrix4fv(glGetUniformLocation(lineProgram_, "viewProjection"), 1, GL_FALSE, glm::value_ptr(viewProjection));
    glBindVertexArray(lineArray_);
    glDrawArrays(GL_LINES, 0, static_cast<GLsizei>(lines.size()));
    glBindVertexArray(0);
    glUseProgram(0);
    glDisable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
}

int NearestBox(std::span<const LabBox> boxes, glm::vec3 from, glm::vec3 direction) {
    int found = -1;
    float nearest = 2.0F;
    for (std::size_t index = 0; index < boxes.size(); ++index) {
        const LabBox& box = boxes[index];
        float enter = 0.0F;
        float leave = 1.0F;
        for (int axis = 0; axis < 3 && enter <= leave; ++axis) {
            if (std::abs(direction[axis]) < 1e-9F) {
                if (from[axis] < box.minimum[axis] || from[axis] > box.maximum[axis]) {
                    leave = -1.0F;
                }
                continue;
            }
            float t0 = (box.minimum[axis] - from[axis]) / direction[axis];
            float t1 = (box.maximum[axis] - from[axis]) / direction[axis];
            if (t0 > t1) {
                std::swap(t0, t1);
            }
            enter = std::max(enter, t0);
            leave = std::min(leave, t1);
        }
        if (enter <= leave && enter < nearest) {
            nearest = enter;
            found = static_cast<int>(index);
        }
    }
    return found;
}

}  // namespace mechapunk
