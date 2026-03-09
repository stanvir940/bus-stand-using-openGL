//
//  shader.h
//  3D Object Drawing
//
//  Created by Nazirul Hasan on 4/9/23.
//

#ifndef SHADER_H
#define SHADER_H

#include <glad/glad.h>
#include <glm/glm.hpp>

#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <iostream>

class Shader
{
public:
    unsigned int ID;
    // default constructor: create empty shader (ID=0) to indicate using current program
    Shader() { ID = 0; }
    // constructor generates the shader on the fly
    // ------------------------------------------------------------------------
    Shader(const char* vertexPath, const char* fragmentPath)
    {
        // 1. retrieve the vertex/fragment source code from filePath
        std::string vertexCode;
        std::string fragmentCode;
        std::ifstream vShaderFile;
        std::ifstream fShaderFile;
        // ensure ifstream objects can throw exceptions:
        vShaderFile.exceptions(std::ifstream::failbit | std::ifstream::badbit);
        fShaderFile.exceptions(std::ifstream::failbit | std::ifstream::badbit);
        auto tryRead = [&](const char* path, std::string &out)->bool{
            std::ifstream file;
            file.exceptions(std::ifstream::badbit);
            file.open(path);
            if(!file.is_open()) return false;
            std::stringstream ss; ss << file.rdbuf(); out = ss.str(); file.close(); return true;
        };

        try {
            // try given paths first
            bool okv = false, okf = false;
            std::vector<std::string> candidatesV = { vertexPath, std::string("../") + vertexPath, std::string("Final_Project/") + vertexPath, std::string("../Final_Project/") + vertexPath };
            std::vector<std::string> candidatesF = { fragmentPath, std::string("../") + fragmentPath, std::string("Final_Project/") + fragmentPath, std::string("../Final_Project/") + fragmentPath };
            for(auto &p: candidatesV){ try{ if(tryRead(p.c_str(), vertexCode)){ okv = true; break; } } catch(...){} }
            for(auto &p: candidatesF){ try{ if(tryRead(p.c_str(), fragmentCode)){ okf = true; break; } } catch(...){} }
            if(!okv || !okf){
                std::cout << "ERROR::SHADER::FILE_NOT_SUCCESSFULLY_READ: tried paths but failed\n";
            }
        } catch (...) {
            std::cout << "ERROR::SHADER::FILE_NOT_SUCCESSFULLY_READ: unknown error\n";
        }
        // Force using embedded minimal shaders to avoid file IO issues
        std::cout << "Forcing embedded shaders\n";
        vertexCode = R"GLSL(#version 330 core
    layout(location=0) in vec3 aPos;
    layout(location=1) in vec3 aNormal;
    layout(location=2) in vec3 aColor;
    uniform mat4 model; uniform mat4 view; uniform mat4 projection;
    out vec3 FragPos; out vec3 Normal; out vec4 vertexColor;
    void main(){ FragPos = vec3(model * vec4(aPos,1.0)); Normal = mat3(transpose(inverse(model))) * aNormal; vertexColor = vec4(aColor,1.0); gl_Position = projection * view * model * vec4(aPos,1.0); }
    )GLSL";
        fragmentCode = R"GLSL(#version 330 core
    in vec3 FragPos; in vec3 Normal; in vec4 vertexColor; out vec4 FragColor; uniform vec3 objectColor; void main(){ vec3 base = objectColor * vertexColor.rgb; vec3 n = normalize(Normal); vec3 light = normalize(vec3(0.5,1.0,0.3)); float diff = max(dot(n, light), 0.0); vec3 color = (0.2 + 0.8*diff) * base; FragColor = vec4(color,1.0); }
    )GLSL";
        const char* vShaderCode = vertexCode.c_str();
        const char* fShaderCode = fragmentCode.c_str();
        // debug: report shader sizes and snippets
        std::cerr << "[SHADER DEBUG] Vertex shader size: " << vertexCode.size() << "\n";
        std::cerr << "[SHADER DEBUG] Fragment shader size: " << fragmentCode.size() << "\n";
        std::cerr << "[SHADER DEBUG] Vertex shader (first 512 chars):\n" << vertexCode.substr(0,512) << "\n---\n";
        std::cerr << "[SHADER DEBUG] Fragment shader (first 512 chars):\n" << fragmentCode.substr(0,512) << "\n---\n";

        // 2. compile shaders with explicit error checking; set ID=0 on failure
        unsigned int vertex = 0, fragment = 0;
        bool compileOk = true;

        vertex = glCreateShader(GL_VERTEX_SHADER);
        std::cerr << "[SHADER DEBUG] Compiling vertex shader...\n";
        glShaderSource(vertex, 1, &vShaderCode, NULL);
        glCompileShader(vertex);
        {
            GLint success = 0;
            glGetShaderiv(vertex, GL_COMPILE_STATUS, &success);
            if (!success) {
                char infoLog[4096]; glGetShaderInfoLog(vertex, 4096, NULL, infoLog);
                std::cerr << "ERROR::SHADER_COMPILATION_ERROR of type: VERTEX\n" << infoLog << "\n -- --------------------------------------------------- -- " << std::endl;
                compileOk = false;
            } else {
                std::cerr << "[SHADER DEBUG] Vertex shader compiled OK.\n";
            }
        }

        fragment = glCreateShader(GL_FRAGMENT_SHADER);
        std::cerr << "[SHADER DEBUG] Compiling fragment shader...\n";
        glShaderSource(fragment, 1, &fShaderCode, NULL);
        glCompileShader(fragment);
        {
            GLint success = 0;
            glGetShaderiv(fragment, GL_COMPILE_STATUS, &success);
            if (!success) {
                char infoLog[4096]; glGetShaderInfoLog(fragment, 4096, NULL, infoLog);
                std::cerr << "ERROR::SHADER_COMPILATION_ERROR of type: FRAGMENT\n" << infoLog << "\n -- --------------------------------------------------- -- " << std::endl;
                compileOk = false;
            } else {
                std::cerr << "[SHADER DEBUG] Fragment shader compiled OK.\n";
            }
        }

        if (!compileOk) {
            if (vertex) glDeleteShader(vertex);
            if (fragment) glDeleteShader(fragment);
            ID = 0;
            return;
        }

        // shader Program
        ID = glCreateProgram();
        glAttachShader(ID, vertex);
        glAttachShader(ID, fragment);
        glLinkProgram(ID);
        {
            GLint success = 0;
            glGetProgramiv(ID, GL_LINK_STATUS, &success);
            if (!success) {
                char infoLog[4096]; glGetProgramInfoLog(ID, 4096, NULL, infoLog);
                std::cerr << "ERROR::PROGRAM_LINKING_ERROR of type: PROGRAM\n" << infoLog << "\n -- --------------------------------------------------- -- " << std::endl;
                glDeleteShader(vertex);
                glDeleteShader(fragment);
                glDeleteProgram(ID);
                ID = 0;
                return;
            } else {
                std::cerr << "[SHADER DEBUG] Program linked OK.\n";
            }
        }

        // delete the shaders as they're linked into our program now and no longer necessary
        glDeleteShader(vertex);
        glDeleteShader(fragment);

    }
    // activate the shader
    // ------------------------------------------------------------------------
    void use() const
    {
        glUseProgram(ID);
    }
    // utility uniform functions
    // ------------------------------------------------------------------------
    void setBool(const std::string& name, bool value) const
    {
        glUniform1i(glGetUniformLocation(ID, name.c_str()), (int)value);
    }
    // ------------------------------------------------------------------------
    void setInt(const std::string& name, int value) const
    {
        glUniform1i(glGetUniformLocation(ID, name.c_str()), value);
    }
    // ------------------------------------------------------------------------
    void setFloat(const std::string& name, float value) const
    {
        glUniform1f(glGetUniformLocation(ID, name.c_str()), value);
    }
    // ------------------------------------------------------------------------
    void setVec2(const std::string& name, const glm::vec2& value) const
    {
        glUniform2fv(glGetUniformLocation(ID, name.c_str()), 1, &value[0]);
    }
    void setVec2(const std::string& name, float x, float y) const
    {
        glUniform2f(glGetUniformLocation(ID, name.c_str()), x, y);
    }
    // ------------------------------------------------------------------------
    void setVec3(const std::string& name, const glm::vec3& value) const
    {
        glUniform3fv(glGetUniformLocation(ID, name.c_str()), 1, &value[0]);
    }
    void setVec3(const std::string& name, float x, float y, float z) const
    {
        glUniform3f(glGetUniformLocation(ID, name.c_str()), x, y, z);
    }
    // ------------------------------------------------------------------------
    void setVec4(const std::string& name, const glm::vec4& value) const
    {
        glUniform4fv(glGetUniformLocation(ID, name.c_str()), 1, &value[0]);
    }
    void setVec4(const std::string& name, float x, float y, float z, float w) const
    {
        glUniform4f(glGetUniformLocation(ID, name.c_str()), x, y, z, w);
    }
    // ------------------------------------------------------------------------
    void setMat2(const std::string& name, const glm::mat2& mat) const
    {
        glUniformMatrix2fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &mat[0][0]);
    }
    // ------------------------------------------------------------------------
    void setMat3(const std::string& name, const glm::mat3& mat) const
    {
        glUniformMatrix3fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &mat[0][0]);
    }
    // ------------------------------------------------------------------------
    void setMat4(const std::string& name, const glm::mat4& mat) const
    {
        glUniformMatrix4fv(glGetUniformLocation(ID, name.c_str()), 1, GL_FALSE, &mat[0][0]);
    }

private:
    // utility function for checking shader compilation/linking errors.
    // ------------------------------------------------------------------------
    void checkCompileErrors(GLuint shader, std::string type)
    {
        GLint success;
        GLchar infoLog[1024];
        if (type != "PROGRAM")
        {
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
            if (!success)
            {
                glGetShaderInfoLog(shader, 1024, NULL, infoLog);
                std::cout << "ERROR::SHADER_COMPILATION_ERROR of type: " << type << "\n" << infoLog << "\n -- --------------------------------------------------- -- " << std::endl;
            }
        }
        else
        {
            glGetProgramiv(shader, GL_LINK_STATUS, &success);
            if (!success)
            {
                glGetProgramInfoLog(shader, 1024, NULL, infoLog);
                std::cout << "ERROR::PROGRAM_LINKING_ERROR of type: " << type << "\n" << infoLog << "\n -- --------------------------------------------------- -- " << std::endl;
            }
        }
    }
};
#endif
#pragma once
