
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

    float heightScale = 25.0f;
    float gridSize = 0.5f;
    GLuint heightTexture = 0;  // height texture for GPU sampling
    std::vector<float> heights; // keep for getHeight if needed
    GLuint diffuseTexture = 0;  // ground texture

    std::vector<float> vertices;  // includes pos, normal, texcoord
    std::vector<unsigned int> indices;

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

        if(!data)
        {
            std::cout<<"Failed to load heightmap"<<std::endl;
            return;
        }
        // limit size to avoid large buffers
        if(width > 256) width = 256;
        if(height > 256) height = 256;
        heights.resize(width * height);

        // load as texture
        glGenTextures(1, &heightTexture);
        glBindTexture(GL_TEXTURE_2D, heightTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, width, height, 0, GL_RED, GL_UNSIGNED_BYTE, data);
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        for(int z=0; z<height; z++)
        {
            for(int x=0; x<width; x++)
            {
                int index = z * width + x;
                float pixel = data[index] / 255.0f;
                heights[index] = pixel * heightScale;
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
        vertices.clear();
        indices.clear();
        // build a larger mesh for infinite terrain, say 4x4 tiles
        int tiles = 4;
        float tileSize = width * gridSize; // 256 * 1 = 256
        float totalSize = tiles * tileSize; // 2560
        int vertsPerTile = width;
        int totalVertsX = tiles * (width - 1) + 1; // for seamless
        int totalVertsZ = tiles * (height - 1) + 1;
        
        vertices.reserve(totalVertsX * totalVertsZ * 8); // pos3, normal3, tex2
        indices.reserve((totalVertsX - 1) * (totalVertsZ - 1) * 6);
        
        for(int tz = 0; tz < totalVertsZ; tz++)
        {
            for(int tx = 0; tx < totalVertsX; tx++)
            {
                float x = (tx - totalVertsX / 2.0f) * gridSize;
                float z = (tz - totalVertsZ / 2.0f) * gridSize;
                float y = 0.0f; // flat, displaced in shader
                
                vertices.push_back(x);
                vertices.push_back(y);
                vertices.push_back(z);
                
                // normal up for now, can compute later or in shader
                vertices.push_back(0.0f);
                vertices.push_back(1.0f);
                vertices.push_back(0.0f);
                
                // texture coordinates for heightmap tiling
                float u = (float)tx / (float)(totalVertsX - 1) * tiles; // tile u
                float v = 1.0f - (float)tz / (float)(totalVertsZ - 1) * tiles; // flip v
                vertices.push_back(u);
                vertices.push_back(v);
            }
        }
        
        // build indices
        for(int tz = 0; tz < totalVertsZ - 1; tz++)
        {
            for(int tx = 0; tx < totalVertsX - 1; tx++)
            {
                int topLeft = tz * totalVertsX + tx;
                int topRight = topLeft + 1;
                int bottomLeft = (tz + 1) * totalVertsX + tx;
                int bottomRight = bottomLeft + 1;
                
                indices.push_back(topLeft);
                indices.push_back(topRight);
                indices.push_back(bottomLeft);
                
                indices.push_back(topRight);
                indices.push_back(bottomRight);
                indices.push_back(bottomLeft);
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

        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)0);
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
        
        // bind diffuse texture if available
        if(diffuseTexture != 0) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, diffuseTexture);
        }
        
        // bind height texture
        if(heightTexture != 0) {
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, heightTexture);
        }

        glDrawElements(GL_TRIANGLES,
                       indices.size(),
                       GL_UNSIGNED_INT,
                       0);

        glBindVertexArray(0);
    }

};

#endif
