#include <Geode/Geode.hpp>
#include <Geode/modify/CCNode.hpp>

using namespace geode::prelude;

static const char* VERT = R"(
attribute vec4 a_position;
attribute vec2 a_texCoord;
varying vec2 v_uv;
void main() {
    gl_Position = a_position;
    v_uv = a_texCoord;
}
)";

static const char* FRAG = R"(
varying vec2 v_uv;
uniform vec2 u_px;
uniform float u_bloom;
uniform float u_sat;
void main() {
    vec3 color = texture2D(CC_Texture0, v_uv).rgb;
    vec3 glow = vec3(0.0);
    float total = 0.0;
    for (int x = -2; x <= 2; x++) {
        for (int y = -2; y <= 2; y++) {
            vec2 off = vec2(float(x), float(y));
            float w = exp(-dot(off, off) / 6.0);
            vec3 s = texture2D(CC_Texture0, v_uv + off * u_px * 6.0).rgb;
            glow += max(s - 0.6, 0.0) * w;
            total += w;
        }
    }
    color += glow / total * u_bloom * 2.5;
    float luma = dot(color, vec3(0.299, 0.587, 0.114));
    color = mix(vec3(luma), color, u_sat);
    color = (color - 0.5) * 1.08 + 0.5;
    float d = distance(v_uv, vec2(0.5));
    color *= 1.0 - smoothstep(0.45, 0.85, d) * 0.45;
    gl_FragColor = vec4(clamp(color, 0.0, 1.0), 1.0);
}
)";

static CCGLProgram* s_program = nullptr;
static GLuint s_texture = 0;
static int s_width = 0, s_height = 0;

static bool setup() {
    if (s_program && glIsProgram(s_program->getProgram()) && glIsTexture(s_texture))
        return true;

    auto program = new CCGLProgram();
    if (!program->initWithVertexShaderByteArray(VERT, FRAG)) return false;
    program->addAttribute("a_position", kCCVertexAttrib_Position);
    program->addAttribute("a_texCoord", kCCVertexAttrib_TexCoords);
    if (!program->link()) return false;
    program->updateUniforms();
    s_program = program;

    glGenTextures(1, &s_texture);
    ccGLBindTexture2D(s_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    s_width = s_height = 0;
    return true;
}

static void applyEffect() {
    if (!Mod::get()->getSettingValue<bool>("enabled") || !setup()) return;

    GLint vp[4], buffer;
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &buffer);

    ccGLBindTexture2D(s_texture);
    if (vp[2] != s_width || vp[3] != s_height) {
        s_width = vp[2];
        s_height = vp[3];
        glCopyTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, vp[0], vp[1], s_width, s_height, 0);
    } else {
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, vp[0], vp[1], s_width, s_height);
    }

    s_program->use();
    auto id = s_program->getProgram();
    glUniform2f(glGetUniformLocation(id, "u_px"), 1.f / s_width, 1.f / s_height);
    glUniform1f(glGetUniformLocation(id, "u_bloom"),
        static_cast<float>(Mod::get()->getSettingValue<double>("bloom")));
    glUniform1f(glGetUniformLocation(id, "u_sat"),
        static_cast<float>(Mod::get()->getSettingValue<double>("saturation")));

    static const GLfloat pos[] = { -1,-1,  1,-1,  -1,1,  1,1 };
    static const GLfloat uv[]  = {  0,0,   1,0,    0,1,  1,1 };

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    ccGLEnableVertexAttribs(kCCVertexAttribFlag_Position | kCCVertexAttribFlag_TexCoords);
    glVertexAttribPointer(kCCVertexAttrib_Position, 2, GL_FLOAT, GL_FALSE, 0, pos);
    glVertexAttribPointer(kCCVertexAttrib_TexCoords, 2, GL_FLOAT, GL_FALSE, 0, uv);
    glDisable(GL_BLEND);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glEnable(GL_BLEND);
    glBindBuffer(GL_ARRAY_BUFFER, buffer);
}

class $modify(CCNode) {
    void visit() {
        CCNode::visit();
        if (this == CCDirector::get()->getRunningScene()) applyEffect();
    }
};
