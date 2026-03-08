#include "road.h"

extern void drawCube(Shader&,unsigned int,glm::vec3,glm::vec3,glm::vec3,glm::vec3);

void drawRoad(Shader& shader,unsigned int VAO)
{
    drawCube(shader,VAO,{0,-0.05,0},{0,0,0},{50,0.1,8},{0.2,0.2,0.2});
}