#include "bench.h"

extern void drawCube(Shader&,unsigned int,glm::vec3,glm::vec3,glm::vec3,glm::vec3);

void drawBench(Shader& shader,unsigned int VAO,glm::vec3 pos)
{
    drawCube(shader,VAO,pos+glm::vec3(0,0.6,0),
    {0,0,0},{2,0.1,0.6},{0.6,0.3,0.1});
}