#pragma once

#include "../src/shader.h"
#include <glm/glm.hpp>

void drawTree(Shader& shader,
              unsigned int VAO,
              glm::vec3 pos,
              int depth,
              float size);