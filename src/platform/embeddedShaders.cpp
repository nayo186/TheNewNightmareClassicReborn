#include "embeddedShaders.h"

#include <cstring>

// Headers made by bgfx's shaderc while building (build folder, shaders/):
// Direct3D on Windows, Metal on macOS, OpenGL 3.2+ on Linux, Vulkan (SPIR-V)
// everywhere. On Android, OpenGL ES 3.0 and Vulkan made on the PC beforehand
// (platform/shaders/android, tools/makeAndroidShaders.py)

#if defined(_WIN32)
#include "dx11/picture_vs.sc.bin.h"
#include "dx11/picture_ps.sc.bin.h"
#include "dx11/foreground_vs.sc.bin.h"
#include "dx11/foreground_ps.sc.bin.h"
#include "dx11/model_vs.sc.bin.h"
#include "dx11/model_ps.sc.bin.h"
#include "dx11/overlay_vs.sc.bin.h"
#include "dx11/overlay_ps.sc.bin.h"
#include "dx11/beam_vs.sc.bin.h"
#include "dx11/beam_ps.sc.bin.h"
#include "dx11/shadow_vs.sc.bin.h"
#include "dx11/shadow_ps.sc.bin.h"
#include "dx11/grain_vs.sc.bin.h"
#include "dx11/grain_ps.sc.bin.h"
#include "dx11/air_vs.sc.bin.h"
#include "dx11/air_ps.sc.bin.h"
#elif defined(__ANDROID__)
#include "essl/picture_vs.sc.bin.h"
#include "essl/picture_ps.sc.bin.h"
#include "essl/foreground_vs.sc.bin.h"
#include "essl/foreground_ps.sc.bin.h"
#include "essl/model_vs.sc.bin.h"
#include "essl/model_ps.sc.bin.h"
#include "essl/overlay_vs.sc.bin.h"
#include "essl/overlay_ps.sc.bin.h"
#include "essl/beam_vs.sc.bin.h"
#include "essl/beam_ps.sc.bin.h"
#include "essl/shadow_vs.sc.bin.h"
#include "essl/shadow_ps.sc.bin.h"
#include "essl/grain_vs.sc.bin.h"
#include "essl/grain_ps.sc.bin.h"
#include "essl/air_vs.sc.bin.h"
#include "essl/air_ps.sc.bin.h"
#elif defined(__APPLE__)
#include "metal/picture_vs.sc.bin.h"
#include "metal/picture_ps.sc.bin.h"
#include "metal/foreground_vs.sc.bin.h"
#include "metal/foreground_ps.sc.bin.h"
#include "metal/model_vs.sc.bin.h"
#include "metal/model_ps.sc.bin.h"
#include "metal/overlay_vs.sc.bin.h"
#include "metal/overlay_ps.sc.bin.h"
#include "metal/beam_vs.sc.bin.h"
#include "metal/beam_ps.sc.bin.h"
#include "metal/shadow_vs.sc.bin.h"
#include "metal/shadow_ps.sc.bin.h"
#include "metal/grain_vs.sc.bin.h"
#include "metal/grain_ps.sc.bin.h"
#include "metal/air_vs.sc.bin.h"
#include "metal/air_ps.sc.bin.h"
#else
#include "glsl150/picture_vs.sc.bin.h"
#include "glsl150/picture_ps.sc.bin.h"
#include "glsl150/foreground_vs.sc.bin.h"
#include "glsl150/foreground_ps.sc.bin.h"
#include "glsl150/model_vs.sc.bin.h"
#include "glsl150/model_ps.sc.bin.h"
#include "glsl150/overlay_vs.sc.bin.h"
#include "glsl150/overlay_ps.sc.bin.h"
#include "glsl150/beam_vs.sc.bin.h"
#include "glsl150/beam_ps.sc.bin.h"
#include "glsl150/shadow_vs.sc.bin.h"
#include "glsl150/shadow_ps.sc.bin.h"
#include "glsl150/grain_vs.sc.bin.h"
#include "glsl150/grain_ps.sc.bin.h"
#include "glsl150/air_vs.sc.bin.h"
#include "glsl150/air_ps.sc.bin.h"
#endif
#include "spirv/picture_vs.sc.bin.h"
#include "spirv/picture_ps.sc.bin.h"
#include "spirv/foreground_vs.sc.bin.h"
#include "spirv/foreground_ps.sc.bin.h"
#include "spirv/model_vs.sc.bin.h"
#include "spirv/model_ps.sc.bin.h"
#include "spirv/overlay_vs.sc.bin.h"
#include "spirv/overlay_ps.sc.bin.h"
#include "spirv/beam_vs.sc.bin.h"
#include "spirv/beam_ps.sc.bin.h"
#include "spirv/shadow_vs.sc.bin.h"
#include "spirv/shadow_ps.sc.bin.h"
#include "spirv/grain_vs.sc.bin.h"
#include "spirv/grain_ps.sc.bin.h"
#include "spirv/air_vs.sc.bin.h"
#include "spirv/air_ps.sc.bin.h"

namespace {

struct ShaderCode {
    const uint8_t* data;
    uint32_t size;
};

struct ShaderProgram {
    const char* name;
    // Direct3D (Windows), Metal (macOS), OpenGL (Linux) or OpenGL ES
    // (Android), and Vulkan
    ShaderCode vertexOwn, fragmentOwn;
    ShaderCode vertexVulkan, fragmentVulkan;
};

#if defined(_WIN32)
#define OWN_KIND dx11
#elif defined(__ANDROID__)
#define OWN_KIND essl
#elif defined(__APPLE__)
#define OWN_KIND mtl
#else
#define OWN_KIND glsl
#endif
#define JOIN3(a, b, c) a##b##c
#define OWN_CODE(name, part, kind) { JOIN3(name, part, kind), sizeof(JOIN3(name, part, kind)) }
#define SHADER_PROGRAM_OF(name, kind)                                              \
    { #name, OWN_CODE(name, _vs_, kind), OWN_CODE(name, _ps_, kind),               \
      { name##_vs_spv, sizeof(name##_vs_spv) }, { name##_ps_spv, sizeof(name##_ps_spv) } }
#define SHADER_PROGRAM_KIND(name, kind) SHADER_PROGRAM_OF(name, kind)
#define SHADER_PROGRAM(name) SHADER_PROGRAM_KIND(name, OWN_KIND)

const ShaderProgram kPrograms[] = {
    SHADER_PROGRAM(picture),
    SHADER_PROGRAM(foreground),
    SHADER_PROGRAM(model),
    SHADER_PROGRAM(overlay),
    SHADER_PROGRAM(beam),
    SHADER_PROGRAM(shadow),
    SHADER_PROGRAM(grain),
    SHADER_PROGRAM(air),
};

bgfx::ShaderHandle createShader(const ShaderCode& code)
{
    return bgfx::createShader(bgfx::makeRef(code.data, code.size));
}

} // namespace

bgfx::ProgramHandle loadShaderProgram(const char* name)
{
    const bool vulkan = bgfx::getRendererType() == bgfx::RendererType::Vulkan;
    for (const ShaderProgram& program : kPrograms) {
        if (std::strcmp(program.name, name) != 0)
            continue;
        return bgfx::createProgram(createShader(vulkan ? program.vertexVulkan : program.vertexOwn),
                                   createShader(vulkan ? program.fragmentVulkan : program.fragmentOwn), true);
    }
    return BGFX_INVALID_HANDLE;
}
