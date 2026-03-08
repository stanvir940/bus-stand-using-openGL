#include "tree.h"

extern void drawCube(Shader&,unsigned int,glm::vec3,glm::vec3,glm::vec3,glm::vec3);

void drawTree(Shader& shader,unsigned int VAO,
              glm::vec3 pos,int depth,float size)
{
    // Improved tree: trunk (stacked cubes) + layered canopy
    // Trunk
    float trunkHeight = glm::max(0.6f, size * 1.2f);
    int trunkSegments = 3;
    for(int i=0;i<trunkSegments;i++){
        float h = trunkHeight / trunkSegments;
        glm::vec3 p = pos + glm::vec3(0.0f, h * i + h*0.5f, 0.0f);
        drawCube(shader, VAO, p, {0,0,0}, {size*0.3f, h, size*0.3f}, {0.45f,0.28f,0.15f});
    }

    // Canopy layers: three layered spheres approximated with flattened cubes
    if(depth <= 0) return;
    float canopyBaseY = pos.y + trunkHeight;
    float layerSize = size * 1.2f;
    // top small
    drawCube(shader, VAO, pos + glm::vec3(0.0f, canopyBaseY + layerSize*0.7f, 0.0f), {0,0,0}, {layerSize*0.6f, layerSize*0.6f, layerSize*0.6f}, {0.2f,0.6f,0.25f});
    // middle
    drawCube(shader, VAO, pos + glm::vec3(0.0f, canopyBaseY + layerSize*0.35f, 0.0f), {0,0,0}, {layerSize*0.9f, layerSize*0.9f, layerSize*0.9f}, {0.15f,0.55f,0.2f});
    // lower wide
    drawCube(shader, VAO, pos + glm::vec3(0.0f, canopyBaseY, 0.0f), {0,0,0}, {layerSize*1.4f, layerSize*0.7f, layerSize*1.4f}, {0.1f,0.5f,0.18f});

    // small side buds for variation (recursive smaller trees)
    if(depth>1){
        float offs = layerSize*0.6f;
        drawTree(shader, VAO, pos + glm::vec3(offs, canopyBaseY*0.1f, 0.0f), depth-1, size*0.6f);
        drawTree(shader, VAO, pos + glm::vec3(-offs, canopyBaseY*0.1f, 0.0f), depth-1, size*0.6f);
    }
}