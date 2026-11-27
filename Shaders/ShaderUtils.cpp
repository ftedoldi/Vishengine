#include "ShaderUtils.h"

#include "Core/Log.h"

namespace ShaderUtils{
    void CheckShaderCompileErrors(const unsigned int shader){
        int success;
        char infoLog[1024];
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
        if (!success)
        {
            glGetShaderInfoLog(shader, 1024, nullptr, infoLog);
            Log::Error("Shader compilation failed:{}{}", '\n', infoLog);
        }
    }

    void CheckProgramLinkingErrors(const unsigned int program){
        int success;
        char infoLog[1024];
        glGetProgramiv(program, GL_LINK_STATUS, &success);
        if (!success)
        {
            glGetProgramInfoLog(program, 1024, nullptr, infoLog);
            Log::Error("Shader program linking failed:{}{}", '\n', infoLog);
        }
    }
}
