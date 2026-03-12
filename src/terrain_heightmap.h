
#ifndef TERRAIN_HEIGHTMAP_H
#define TERRAIN_HEIGHTMAP_H

#include <vector>
#include <iostream>
#include <glad/glad.h>
#include <glm/glm.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

class HeightMapTerrain
{
public:

    unsigned int VAO,VBO,EBO;

    int width;
    int height;

    float heightScale = 10.0f;
    float gridSize = 1.0f;
    unsigned char* heightData; 

    std::vector<float> vertices;  // includes pos, normal, texcoord
    std::vector<unsigned int> indices;
    std::vector<float> heights;
    GLuint diffuseTexture = 0;  // ground texture

    HeightMapTerrain(const char* path)
    {
        loadHeightMap(path);
        buildMesh();
        setupMesh();
    }

    float getHeight(float x,float z)
    {
        int gridX = (int)(x / gridSize + width / 2.0f);
        int gridZ = (int)(z / gridSize + height / 2.0f);

        if(gridX<0 || gridZ<0 || gridX>=width || gridZ>=height)
            return 0;

        int index = gridZ * width + gridX;

        return heights[index];
    }

    void loadHeightMap(const char* path)
    {
        int channels;

        unsigned char* data = stbi_load(path,&width,&height,&channels,1);
        // heightData = stbi_load(path,&width,&height,&channels,1);

        if(!data)
        {
            std::cout<<"Failed to load heightmap"<<std::endl;
            return;
        }
        // limit size to avoid large buffers
        if(width > 256) width = 256;
        if(height > 256) height = 256;
        heights.resize(width * height);
        vertices.reserve(width * height * 6);

        for(int z=0; z<height; z++)
        {
            for(int x=0; x<width; x++)
            {
                int index = z * width + x;

                float pixel = data[index] / 255.0f;

                heights[index] = pixel * heightScale;

                float y = heights[index];

                // center the terrain
                float cx = (x - width / 2.0f) * gridSize;
                float cz = (z - height / 2.0f) * gridSize;

                vertices.push_back(cx);
                vertices.push_back(y);
                vertices.push_back(cz);

                // compute normal
                glm::vec3 normal = computeNormal(x, z);
                vertices.push_back(normal.x);
                vertices.push_back(normal.y);
                vertices.push_back(normal.z);
                
                // texture coordinates (UV tiling)
                float u = (float)x / (float)width;
                float v = (float)z / (float)height;
                vertices.push_back(u * 8.0f);    // 8x tiling for detail
                vertices.push_back(v * 8.0f);
            }
        }

        stbi_image_free(data);
    }

    glm::vec3 computeNormal(int x, int z)
    {
        float h = heights[z * width + x];
        float hl = (x > 0) ? heights[z * width + x - 1] : h;
        float hr = (x < width - 1) ? heights[z * width + x + 1] : h;
        float hu = (z > 0) ? heights[(z - 1) * width + x] : h;
        float hd = (z < height - 1) ? heights[(z + 1) * width + x] : h;

        glm::vec3 tangent(2.0f * gridSize, hr - hl, 0.0f);
        glm::vec3 bitangent(0.0f, hd - hu, 2.0f * gridSize);

        glm::vec3 normal = glm::cross(bitangent, tangent); // note: order for correct orientation
        return glm::normalize(normal);
    }

    void buildMesh()
    {
        indices.reserve((width - 1) * (height - 1) * 6);
        for(int z=0; z<height-1; z++)
        {
            for(int x=0; x<width-1; x++)
            {
                int topLeft = z * width + x;
                int topRight = topLeft + 1;
                int bottomLeft = (z+1) * width + x;
                int bottomRight = bottomLeft + 1;

                indices.push_back(topLeft);
                indices.push_back(bottomLeft);
                indices.push_back(topRight);

                indices.push_back(topRight);
                indices.push_back(bottomLeft);
                indices.push_back(bottomRight);
            }
        }
    }

    void setupMesh()
    {
        glGenVertexArrays(1,&VAO);
        glGenBuffers(1,&VBO);
        glGenBuffers(1,&EBO);

        glBindVertexArray(VAO);

        glBindBuffer(GL_ARRAY_BUFFER,VBO);
        glBufferData(GL_ARRAY_BUFFER,
                     vertices.size()*sizeof(float),
                     &vertices[0],
                     GL_STATIC_DRAW);

        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,EBO);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                     indices.size()*sizeof(unsigned int),
                     &indices[0],
                     GL_STATIC_DRAW);

        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)0);
        glEnableVertexAttribArray(0);

        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(3*sizeof(float)));
        glEnableVertexAttribArray(1);
        
        // texture coordinates
        glVertexAttribPointer(3,2,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(6*sizeof(float)));
        glEnableVertexAttribArray(3);

        // set color to green for terrain
        glVertexAttrib3f(2, 0.2f, 0.8f, 0.2f);

        glBindVertexArray(0);
    }

    void setDiffuseTexture(GLuint tex) { diffuseTexture = tex; }
    
    void draw()
    {
        glBindVertexArray(VAO);
        
        // bind texture if available
        if(diffuseTexture != 0) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, diffuseTexture);
        }

        glDrawElements(GL_TRIANGLES,
                       indices.size(),
                       GL_UNSIGNED_INT,
                       0);

        glBindVertexArray(0);
    }

};

#endif
