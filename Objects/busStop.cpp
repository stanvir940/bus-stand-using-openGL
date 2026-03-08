#include "busStop.h"

extern void drawCube(Shader&,unsigned int,glm::vec3,glm::vec3,glm::vec3,glm::vec3);

void drawBusStop(Shader& shader,unsigned int VAO)
{
    drawCube(shader,VAO,{0,3,-3},{0,0,0},{6,0.2,2},{0.7,0.1,0.1});
    drawCube(shader,VAO,{-2.5,1.5,-3},{0,0,0},{0.2,3,0.2},{0.4,0.4,0.4});
    drawCube(shader,VAO,{2.5,1.5,-3},{0,0,0},{0.2,3,0.2},{0.4,0.4,0.4});
}