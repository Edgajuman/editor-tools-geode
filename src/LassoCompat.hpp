#pragma once

#include <Geode/Geode.hpp>

namespace picker::compat {
using namespace geode::prelude;

inline CCGLProgram* lassoFallbackProgram() {
    static Ref<CCGLProgram> program;
    if (program) return program.data();

    static constexpr char vertex[] = R"(
attribute vec4 a_position;
void main() {
    gl_Position = CC_MVPMatrix * a_position;
}
)";
    static constexpr char fragment[] = R"(
#ifdef GL_ES
precision lowp float;
#endif
uniform bool u_isOutline;
void main() {
    gl_FragColor = u_isOutline
        ? vec4(0.0, 1.0, 0.0, 1.0)
        : vec4(0.17, 0.77, 0.28, 0.7);
}
)";

    auto candidate = new CCGLProgram;
    if (!candidate->initWithVertexShaderByteArray(vertex, fragment)) {
        candidate->release();
        return nullptr;
    }
    candidate->addAttribute(kCCAttributeNamePosition, kCCVertexAttrib_Position);
    if (!candidate->link()) {
        candidate->release();
        return nullptr;
    }
    candidate->updateUniforms();
    program = Ref<CCGLProgram>(candidate);
    candidate->release();
    return program.data();
}

inline void repairLassoShader(EditorUI* ui) {
    if (!ui) return;
    auto polygon = ui->getChildByID("undefined0.lasso-select/PolygonNode");
    if (!polygon) return;
    if (auto shader = lassoFallbackProgram()) polygon->setShaderProgram(shader);
}
}
