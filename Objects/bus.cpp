#include "bus.h"

extern void drawCube(Shader&,unsigned int,glm::vec3,glm::vec3,glm::vec3,glm::vec3);

void drawBus(Shader& shader,unsigned int VAO,glm::vec3 pos)
{
    drawCube(shader,VAO,pos+glm::vec3(0,1,0),
    {0,0,0},{4,2,1.5},{0.8,0.2,0.2});

    drawCube(shader,VAO,pos+glm::vec3(0,2.2,0),
    {0,0,0},{4,0.4,1.5},{0.9,0.9,0.9});

    drawCube(shader,VAO,pos+glm::vec3(-1.5,0.3,0.9),
    {0,0,0},{0.5,0.5,0.5},{0,0,0});

    drawCube(shader,VAO,pos+glm::vec3(1.5,0.3,0.9),
    {0,0,0},{0.5,0.5,0.5},{0,0,0});
}