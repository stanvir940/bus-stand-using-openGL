#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <vector>

#include "shader.h"
#include "basic_camera.h"
#include "terrain_heightmap.h"

#include <filesystem>

#include "../Objects/bus.h"
#include "../Objects/road.h"
#include "../Objects/busStop.h"
#include "../Objects/bench.h"
#include "../Objects/tree.h"

using namespace std;

const unsigned int SCR_WIDTH = 1200;
const unsigned int SCR_HEIGHT = 800;

glm::vec3 UP(0,1,0);
BasicCamera camera(0,50,70,0,20,0,UP);

// free camera movement
bool freeCameraMode = false;

float deltaTime = 0;
float lastFrame = 0;

float busPosition = -15;
float busZ = 1.0f;
float busYaw = 0.0f;

// camera modes: 1=static, 2=follow bus, 3=orbit around bus, 4=free
int cameraMode = 4;
float orbitAngle = 0.0f;
float fov = 60.0f;

void processInput(GLFWwindow* window, float dt);

// mouse callback for camera look
void mouse_callback(GLFWwindow* window, double xpos, double ypos);
bool firstMouse = true;
float lastX = SCR_WIDTH / 2.0f;
float lastY = SCR_HEIGHT / 2.0f;
float yaw = -90.0f;
float pitch = -45.0f;

// fallback simple shader sources (used if file-based shader fails)
// shader for textured terrain
const char* simpleVertex = R"GLSL(#version 410 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNormal;
layout(location=2) in vec3 aColor;
layout(location=3) in vec2 aTexCoord;
uniform mat4 model; uniform mat4 view; uniform mat4 projection;
uniform sampler2D heightMap;
uniform float heightScale;
out vec4 vertexColor; out vec3 Normal; out vec2 TexCoord; out vec3 WorldPos;
void main(){ 
  // displace y based on heightmap
  float h = texture(heightMap, aTexCoord).r;
  vec3 pos = aPos;
  pos.y = h * heightScale;
  vertexColor = vec4(aColor,1.0); 
  Normal = aNormal; 
  TexCoord = aTexCoord;
  WorldPos = (model * vec4(pos,1.0)).xyz;
  gl_Position = projection * view * vec4(pos,1.0); 
}
)GLSL";

const char* simpleFragment = R"GLSL(#version 410 core
in vec4 vertexColor; in vec3 Normal; in vec2 TexCoord; in vec3 WorldPos;
out vec4 FragColor; 
uniform vec3 objectColor;
uniform sampler2D diffuse;
uniform vec3 viewPos;
void main(){
  vec3 n = normalize(Normal); 
  vec3 light = normalize(vec3(0.5,1.0,0.3)); 
  float diff = max(dot(n, light), 0.0);
  
  // sample texture if available
  vec4 texColor = texture(diffuse, TexCoord);
  vec3 col = mix(objectColor * vertexColor.rgb, texColor.rgb, 0.7); 
  vec3 color = (0.3 + 0.7*diff) * col; 
  
  // fog
  float dist = length(WorldPos - viewPos);
  float fogFactor = clamp(exp(-dist * 0.001), 0.0, 1.0);
  vec3 fogColor = vec3(0.5, 0.7, 1.0); // sky color
  color = mix(fogColor, color, fogFactor);
  
  FragColor = vec4(color, 1.0); 
}
)GLSL";

// background full-screen quad shader (stored in GPU memory and updated once)
const char* bgVertex = R"GLSL(#version 330 core
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aTexCoords;
out vec2 TexCoords;
void main(){
    TexCoords = aTexCoords;
    gl_Position = vec4(aPos.xy, 0.0, 1.0);
}
)GLSL";

const char* bgFragment = R"GLSL(#version 330 core
in vec2 TexCoords;
out vec4 FragColor;
uniform sampler2D backgroundTexture;
void main(){
    // flip vertically to match image orientation from most loader outputs
    FragColor = texture(backgroundTexture, vec2(TexCoords.x, 1.0 - TexCoords.y));
}
)GLSL";

GLuint fallbackProgram = 0;

static GLuint compileProgram(const char* vsSrc, const char* fsSrc){
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs,1,&vsSrc,nullptr);
    glCompileShader(vs);
    GLint ok = GL_FALSE;
    glGetShaderiv(vs, GL_COMPILE_STATUS, &ok);
    if(!ok){
        char buf[4096]; glGetShaderInfoLog(vs,4096,nullptr,buf);
        std::cerr<<"VS compile error:\n"<<buf<<"\n";
        glDeleteShader(vs);
        return 0;
    }

    GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fs,1,&fsSrc,nullptr);
    glCompileShader(fs);
    glGetShaderiv(fs, GL_COMPILE_STATUS, &ok);
    if(!ok){
        char buf[4096]; glGetShaderInfoLog(fs,4096,nullptr,buf);
        std::cerr<<"FS compile error:\n"<<buf<<"\n";
        glDeleteShader(vs); glDeleteShader(fs);
        return 0;
    }

    GLuint p = glCreateProgram(); glAttachShader(p,vs); glAttachShader(p,fs); glLinkProgram(p);
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if(!ok){
        char buf[4096]; glGetProgramInfoLog(p,4096,nullptr,buf);
        std::cerr<<"PROGRAM link error:\n"<<buf<<"\n";
        glDeleteShader(vs); glDeleteShader(fs); glDeleteProgram(p);
        return 0;
    }

    glDeleteShader(vs); glDeleteShader(fs);
    return p;
}

void drawCube(Shader &shader,unsigned int VAO,
              glm::vec3 pos,glm::vec3 rot,
              glm::vec3 scale,glm::vec3 color)
{
    glm::mat4 model = glm::mat4(1);

    model = glm::translate(model,pos);

    model = glm::rotate(model,glm::radians(rot.x),glm::vec3(1,0,0));
    model = glm::rotate(model,glm::radians(rot.y),glm::vec3(0,1,0));
    model = glm::rotate(model,glm::radians(rot.z),glm::vec3(0,0,1));

    model = glm::scale(model,scale);

    // set uniforms on the currently bound program (works for file shader or fallback)
    GLint prog; glGetIntegerv(GL_CURRENT_PROGRAM, &prog);
    if(prog != 0){
        GLint loc = glGetUniformLocation((GLuint)prog, "model"); if(loc>=0) glUniformMatrix4fv(loc,1,GL_FALSE,glm::value_ptr(model));
        loc = glGetUniformLocation((GLuint)prog, "objectColor"); if(loc>=0) glUniform3fv(loc,1,glm::value_ptr(color));
    }
    glBindVertexArray(VAO);
    glDrawArrays(GL_TRIANGLES,0,36);
}

void drawGrassField(Shader& shader, unsigned int VAO)
{
    // Draw ground as a set of strips with slight color variation to simulate shading
    int strips = 20;
    float half = 60.0f;
    for(int i=0;i<strips;i++){
        float t = (float)i / (float)(strips-1);
        float x = -half + t * (2.0f * half);
        float width = (2.0f * half) / strips;
        // vary green slightly by distance
        glm::vec3 color = glm::mix(glm::vec3(0.18f,0.6f,0.18f), glm::vec3(0.08f,0.45f,0.08f), fabs(t-0.5f)*1.2f);
        drawCube(shader, VAO, {x, -0.2f, 0.0f}, {0,0,0}, {width*0.9f, 0.2f, 120.0f}, color);
    }
}

void drawPaddyField(Shader& shader,unsigned int VAO)
{
    drawCube(shader,VAO,
        {40,-0.15,20},
        {0,0,0},
        {30,0.1,30},
        {0.7,0.8,0.2});
}

void drawLake(Shader& shader,unsigned int VAO)
{
    drawCube(shader,VAO,
        {-40,-0.15,25},
        {0,0,0},
        {25,0.05,20},
        {0.2,0.5,0.9});
}

void drawBranch(Shader& shader,unsigned int VAO,
                glm::vec3 pos,float size,int depth)
{
    if(depth==0) return;

    drawCube(shader,VAO,pos,{0,0,0},
             {0.3,size,0.3},{0.4,0.2,0.1});

    glm::vec3 top = pos + glm::vec3(0,size,0);

    drawBranch(shader,VAO,top + glm::vec3(size,0,0), size*0.7, depth-1);
    drawBranch(shader,VAO,top + glm::vec3(-size,0,0), size*0.7, depth-1);
    drawBranch(shader,VAO,top + glm::vec3(0,0,size), size*0.7, depth-1);
}

void drawBuilding(Shader& shader,unsigned int VAO, glm::vec3 pos)
{
    // Draw a custom polygon-shaped building (converted from old immediate-mode polygon)
    static GLuint polyVAO = 0, polyVBO = 0;
    if(polyVAO == 0){
        // polygon vertices provided by user (in local XY plane)
        std::vector<glm::vec3> pts = {
            {-0.5f,0.5f,0.0f},
            {0.5f,0.5f,0.0f},
            {1.0f,0.0f,0.0f},
            {0.5f,-0.5f,0.0f},
            {-0.5f,-0.5f,0.0f},
            {-1.0f,0.0f,0.0f}
        };
        // center point for fan (average)
        glm::vec3 center(0.0f);
        for(auto &p: pts) center += p;
        center /= (float)pts.size();

        // build vertex list as triangles (center, i, i+1)
        std::vector<float> data;
        for(size_t i=0;i<pts.size();++i){
            glm::vec3 a = center;
            glm::vec3 b = pts[i];
            glm::vec3 c = pts[(i+1)%pts.size()];
            // normal facing +Z for this flat polygon
            glm::vec3 n = glm::vec3(0.0f,0.0f,1.0f);
            auto push = [&](const glm::vec3 &v){ data.push_back(v.x); data.push_back(v.y); data.push_back(v.z); data.push_back(n.x); data.push_back(n.y); data.push_back(n.z); };
            push(a); push(b); push(c);
        }

        glGenVertexArrays(1, &polyVAO);
        glGenBuffers(1, &polyVBO);
        glBindVertexArray(polyVAO);
        glBindBuffer(GL_ARRAY_BUFFER, polyVBO);
        glBufferData(GL_ARRAY_BUFFER, data.size()*sizeof(float), data.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)0); glEnableVertexAttribArray(0);
        glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)(3*sizeof(float))); glEnableVertexAttribArray(1);
    }

    // scale and place the polygon as a facade/ornament
    glm::mat4 model = glm::mat4(1.0f);
    model = glm::translate(model, pos + glm::vec3(0.0f,10.0f,0.0f));
    model = glm::scale(model, glm::vec3(8.0f,20.0f,8.0f));
    shader.setMat4("model", model);
    shader.setVec3("objectColor", glm::vec3(0.0f,0.0f,1.0f));
    glBindVertexArray(polyVAO);
    // there are 6 triangles (pts.size())
    glDrawArrays(GL_TRIANGLES, 0, 6*3);
}

void drawStreetLight(Shader& shader,unsigned int VAO, glm::vec3 pos)
{
    drawCube(shader,VAO,pos,{0,0,0},{0.2,8,0.2},{0.3,0.3,0.3});

    drawCube(shader,VAO,pos+glm::vec3(0,8,0),
             {0,0,0},{1,0.2,0.2},{1,1,0.6});
}

// load 2D texture from file using stb_image
static GLuint loadTexture(const char *path)
{
    int width, height, nrChannels;
    unsigned char *data = stbi_load(path, &width, &height, &nrChannels, 0);
    if (!data) {
        std::cerr << "Failed to load texture: " << path << "\n";
        return 0;
    }
    GLuint tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    GLenum format = (nrChannels == 4) ? GL_RGBA : GL_RGB;
    glTexImage2D(GL_TEXTURE_2D, 0, format, width, height, 0, format, GL_UNSIGNED_BYTE, data);
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    stbi_image_free(data);
    return tex;
}


int main()
{
    glfwInit();

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,1);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(SCR_WIDTH,SCR_HEIGHT,"Bus Stand Scene",NULL,NULL);
    if (!window) {
        std::cerr << "Failed to create GLFW window\n";
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetCursorPosCallback(window, mouse_callback);

    gladLoadGLLoader((GLADloadproc)glfwGetProcAddress);

    glEnable(GL_DEPTH_TEST);

    // debug: show current working directory
    std::cerr << "[MAIN DEBUG] CWD=" << std::filesystem::current_path() << std::endl;
    // shaders are located in the Final_Project root; when binary runs from build/, use ../ paths
    // try file-based Shader first (keeps compatibility); if it fails we'll use fallback
    std::cerr << "[MAIN DEBUG] Skipping file-based Shader; using fallback only.\n";
    Shader shader; // default, ID=0 -> use current program (fallbackProgram)

    float vertices[] = {
    // positions          // normals

    // front
    -0.5,-0.5,0.5, 0,0,1,
     0.5,-0.5,0.5, 0,0,1,
     0.5,0.5,0.5, 0,0,1,
     0.5,0.5,0.5, 0,0,1,
    -0.5,0.5,0.5, 0,0,1,
    -0.5,-0.5,0.5, 0,0,1,

    // back
    -0.5,-0.5,-0.5, 0,0,-1,
     0.5,-0.5,-0.5, 0,0,-1,
     0.5,0.5,-0.5, 0,0,-1,
     0.5,0.5,-0.5, 0,0,-1,
    -0.5,0.5,-0.5, 0,0,-1,
    -0.5,-0.5,-0.5, 0,0,-1,

    // left
    -0.5,0.5,0.5, -1,0,0,
    -0.5,0.5,-0.5, -1,0,0,
    -0.5,-0.5,-0.5, -1,0,0,
    -0.5,-0.5,-0.5, -1,0,0,
    -0.5,-0.5,0.5, -1,0,0,
    -0.5,0.5,0.5, -1,0,0,

    // right
     0.5,0.5,0.5, 1,0,0,
     0.5,0.5,-0.5, 1,0,0,
     0.5,-0.5,-0.5, 1,0,0,
     0.5,-0.5,-0.5, 1,0,0,
     0.5,-0.5,0.5, 1,0,0,
     0.5,0.5,0.5, 1,0,0,

    // bottom
    -0.5,-0.5,-0.5, 0,-1,0,
     0.5,-0.5,-0.5, 0,-1,0,
     0.5,-0.5,0.5, 0,-1,0,
     0.5,-0.5,0.5, 0,-1,0,
    -0.5,-0.5,0.5, 0,-1,0,
    -0.5,-0.5,-0.5, 0,-1,0,

    // top
    -0.5,0.5,-0.5, 0,1,0,
     0.5,0.5,-0.5, 0,1,0,
     0.5,0.5,0.5, 0,1,0,
     0.5,0.5,0.5, 0,1,0,
    -0.5,0.5,0.5, 0,1,0,
    -0.5,0.5,-0.5, 0,1,0
};
    unsigned int VAO,VBO;

    glGenVertexArrays(1,&VAO);
    glGenBuffers(1,&VBO);

    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER,VBO);

    glBufferData(GL_ARRAY_BUFFER,sizeof(vertices),vertices,GL_STATIC_DRAW);

    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,6*sizeof(float),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(1);
    // provide a default per-vertex color (attribute location 2) as white
    glVertexAttrib3f(2, 1.0f, 1.0f, 1.0f);

    // create fallback program (used if file shader fails)
    fallbackProgram = compileProgram(simpleVertex, simpleFragment);
    if(fallbackProgram == 0){
        std::cerr << "FATAL: fallback shader program failed to compile/link. Exiting.\n";
        return -1;
    }

    // create background quad program
    GLuint bgProgram = compileProgram(bgVertex, bgFragment);
    if(bgProgram == 0){
        std::cerr << "Warning: background shader program failed to compile/link. Background will be cleared with color.\n";
    }

    // setup fullscreen quad (NDC coords)
    GLuint bgVAO = 0, bgVBO = 0;
    float bgVertices[] = {
        // positions   // texcoords
        -1.0f, -1.0f,  0.0f, 0.0f,
         1.0f, -1.0f,  1.0f, 0.0f,
        -1.0f,  1.0f,  0.0f, 1.0f,
         1.0f, -1.0f,  1.0f, 0.0f,
         1.0f,  1.0f,  1.0f, 1.0f,
        -1.0f,  1.0f,  0.0f, 1.0f
    };
    glGenVertexArrays(1, &bgVAO);
    glGenBuffers(1, &bgVBO);
    glBindVertexArray(bgVAO);
    glBindBuffer(GL_ARRAY_BUFFER, bgVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(bgVertices), bgVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glBindVertexArray(0);

    // Force using fallback program to avoid file-based shader issues during debugging
    shader.ID = 0;

    // for heightmap terrain (not used in final scene but left here for reference/debugging)
    HeightMapTerrain terrain("public/terrain12.png");
    
    // load ground texture for terrain
    GLuint groundTexture = loadTexture("public/stonyGrass1.jpg");
    if(groundTexture != 0) {
        terrain.setDiffuseTexture(groundTexture);
        std::cerr << "Ground texture loaded successfully\n";
    } else {
        std::cerr << "Warning: ground texture not loaded, using default colors\n";
    }

    // load background image
    GLuint backgroundTexture = loadTexture("public/background.jpg");
    if (backgroundTexture == 0) {
        std::cerr << "Warning: background image not loaded; leaving default clear color.\n";
    }

    // ensure diffuse texture sampler is bound
    glUseProgram(fallbackProgram);
    GLint diffuseLoc = glGetUniformLocation(fallbackProgram, "diffuse");
    if(diffuseLoc >= 0) glUniform1i(diffuseLoc, 0);
    glUseProgram(0);

    // ensure background texture sampler is bound (if available)
    if (bgProgram != 0 && backgroundTexture != 0) {
        glUseProgram(bgProgram);
        GLint bgLoc = glGetUniformLocation(bgProgram, "backgroundTexture");
        if (bgLoc >= 0) glUniform1i(bgLoc, 0);
        glUseProgram(0);
    }


    float busStopX = 0.0f;
    float busStopZ = 0.0f;

    float benchX = 0.0f;
    float benchZ = -2.0f;

    while(!glfwWindowShouldClose(window))
    {
        float current = glfwGetTime();
        deltaTime = current - lastFrame;
        lastFrame = current;

        processInput(window, deltaTime);

        // clear buffers first
        glClearColor(0.5f, 0.7f, 1.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // draw background first, then 3D content
        if (bgProgram != 0 && backgroundTexture != 0) {
            glDisable(GL_DEPTH_TEST);
            glUseProgram(bgProgram);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, backgroundTexture);
            glBindVertexArray(bgVAO);
            glDrawArrays(GL_TRIANGLES, 0, 6);
            glBindVertexArray(0);
            glEnable(GL_DEPTH_TEST);
        }

        // choose program: prefer file-based Shader if linked successfully (ID != 0), else fallback
        GLuint prog = (shader.ID != 0) ? shader.ID : fallbackProgram;
        glUseProgram(prog);
        // set view/projection uniforms for whichever program is active

        // update camera based on mode
        if(cameraMode == 2) {
            // follow behind bus
            camera.eye = glm::vec3(busPosition, 6.0f, busZ + 18.0f);
            camera.lookAt = glm::vec3(busPosition, 1.0f, busZ);
        } else if(cameraMode == 3) {
            // orbit around bus
            orbitAngle += deltaTime * 20.0f; // degrees/sec
            float rad = glm::radians(orbitAngle);
            float r = 20.0f;
            camera.eye = glm::vec3(busPosition + r * sin(rad), 6.0f, busZ + r * cos(rad));
            camera.lookAt = glm::vec3(busPosition, 1.0f, busZ);
        } else if(cameraMode == 5) {
            // top-down view
            camera.eye = glm::vec3(busPosition, 100.0f, busZ);
            camera.lookAt = glm::vec3(busPosition, 0.0f, busZ);
        }

        glm::mat4 projection = glm::perspective(glm::radians(fov), (float)SCR_WIDTH/SCR_HEIGHT, 0.1f, 1000.0f);
        glm::mat4 view = camera.createViewMatrix();
        GLint loc;
        loc = glGetUniformLocation(prog, "projection"); if(loc>=0) glUniformMatrix4fv(loc,1,GL_FALSE,glm::value_ptr(projection));
        loc = glGetUniformLocation(prog, "view"); if(loc>=0) glUniformMatrix4fv(loc,1,GL_FALSE,glm::value_ptr(view));
        loc = glGetUniformLocation(prog, "viewPos"); if(loc>=0) glUniform3fv(loc,1,glm::value_ptr(camera.eye));


        // draw the terrain heightmap (not used in final scene but left here for reference/debugging)
        {
            glm::mat4 model = glm::mat4(1.0f);
            GLint loc = glGetUniformLocation(prog, "model"); if(loc>=0) glUniformMatrix4fv(loc,1,GL_FALSE,glm::value_ptr(model));
            loc = glGetUniformLocation(prog, "objectColor"); if(loc>=0) glUniform3fv(loc,1,glm::value_ptr(glm::vec3(0.2f,0.8f,0.2f)));
            loc = glGetUniformLocation(prog, "heightScale"); if(loc>=0) glUniform1f(loc, terrain.heightScale);
            loc = glGetUniformLocation(prog, "heightMap"); if(loc>=0) glUniform1i(loc, 1); // texture unit 1
            terrain.draw();
        }
        // pass program into draw helpers by setting it active and letting drawCube use uniform locations
        // drawRoad(shader,VAO);
        // drawBusStop(shader,VAO);
        float busStopY = terrain.getHeight(busStopX, busStopZ);
        drawBusStop(shader, VAO, {busStopX, busStopY, busStopZ});
        // drawGrassField(shader,VAO);

        // for(int i=-60;i<60;i+=20)
        // {
        //     drawBuilding(shader,VAO,{i,0,-50});
        // }

        // drawLake(shader,VAO);

        // drawPaddyField(shader,VAO);

        
        float benchY = terrain.getHeight(benchX, benchZ);
        drawBench(shader, VAO, {benchX, benchY, benchZ});

        float busY = terrain.getHeight(busPosition, busZ);
        drawBus(shader, VAO, {busPosition, busY, busZ});

        for(int i=-100;i<100;i+=10)
        {
            float treeY = terrain.getHeight(i, -30);
            drawTree(shader, VAO, {i, treeY, -30}, 5, 2.0);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    glfwTerminate();
}

// mouse callback for camera look
void mouse_callback(GLFWwindow* window, double xpos, double ypos) {
    if (firstMouse) {
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos; // reversed
    lastX = xpos;
    lastY = ypos;

    float sensitivity = 0.1f;
    xoffset *= sensitivity;
    yoffset *= sensitivity;

    yaw += xoffset;
    pitch += yoffset;

    if (pitch > 89.0f) pitch = 89.0f;
    if (pitch < -89.0f) pitch = -89.0f;

    if (cameraMode == 4) {
        glm::vec3 front;
        front.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
        front.y = sin(glm::radians(pitch));
        front.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));
        camera.lookAt = camera.eye + glm::normalize(front);
    }
}

void processInput(GLFWwindow* window, float dt)
{
    float speed = 20 * dt;

    if(glfwGetKey(window,GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);

    // camera mode keys (1‑ground static, 2‑follow bus, 3‑orbit bus, 4‑free, 5‑top-down)
    if(glfwGetKey(window, GLFW_KEY_1) == GLFW_PRESS) cameraMode = 1;
    if(glfwGetKey(window, GLFW_KEY_2) == GLFW_PRESS) cameraMode = 2;
    if(glfwGetKey(window, GLFW_KEY_3) == GLFW_PRESS) cameraMode = 3;
    if(glfwGetKey(window, GLFW_KEY_4) == GLFW_PRESS) cameraMode = 4;
    if(glfwGetKey(window, GLFW_KEY_5) == GLFW_PRESS) cameraMode = 5;
    
    // quick cycle (C key)
    static bool cWasDown = false;
    if(glfwGetKey(window, GLFW_KEY_C) == GLFW_PRESS) {
        if(!cWasDown) {
            cameraMode = cameraMode % 5 + 1;
        }
        cWasDown = true;
    } else {
        cWasDown = false;
    }

    if(cameraMode == 4) {
        // free camera mode - WASD explores terrain
        glm::vec3 forward = glm::normalize(camera.lookAt - camera.eye);
        glm::vec3 right = glm::normalize(glm::cross(forward, camera.V));
        glm::vec3 up_adj = glm::normalize(glm::cross(right, forward));
        
        if(glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) {
            camera.eye += forward * speed;
            camera.lookAt += forward * speed;
        }
        if(glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) {
            camera.eye -= forward * speed;
            camera.lookAt -= forward * speed;
        }
        if(glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) {
            camera.eye -= right * speed;
            camera.lookAt -= right * speed;
        }
        if(glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) {
            camera.eye += right * speed;
            camera.lookAt += right * speed;
        }
        if(glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) {
            camera.eye += up_adj * speed;
            camera.lookAt += up_adj * speed;
        }
        if(glfwGetKey(window, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS) {
            camera.eye -= up_adj * speed;
            camera.lookAt -= up_adj * speed;
        }
    } else {
        // Bus movement: A/D or left/right, W/S or up/down (for other camera modes)
        if(glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_RIGHT) == GLFW_PRESS)
            busPosition += speed;
        if(glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_LEFT) == GLFW_PRESS)
            busPosition -= speed;
        if(glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_UP) == GLFW_PRESS)
            busZ -= speed;
        if(glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_DOWN) == GLFW_PRESS)
            busZ += speed;
    }

    // rotate bus
    if(glfwGetKey(window, GLFW_KEY_Q) == GLFW_PRESS) busYaw += 60.0f * dt;
    if(glfwGetKey(window, GLFW_KEY_E) == GLFW_PRESS) busYaw -= 60.0f * dt;

    // FOV controls
    if(glfwGetKey(window, GLFW_KEY_KP_ADD) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_EQUAL) == GLFW_PRESS) fov = glm::max(20.0f, fov - 30.0f * dt);
    if(glfwGetKey(window, GLFW_KEY_KP_SUBTRACT) == GLFW_PRESS || glfwGetKey(window, GLFW_KEY_MINUS) == GLFW_PRESS) fov = glm::min(90.0f, fov + 30.0f * dt);

    // Reset to initial view
    static bool rWasDown = false;
    if(glfwGetKey(window, GLFW_KEY_R) == GLFW_PRESS) {
        if(!rWasDown) {
            // Reset camera to initial position
            camera.eye = glm::vec3(0, 50, 70);
            camera.lookAt = glm::vec3(0, 20, 0);
            cameraMode = 4;
            busPosition = -15;
            busZ = 1.0f;
            yaw = -90.0f;
            pitch = -45.0f;
            fov = 60.0f;
            std::cout << "Camera reset to initial position\n";
        }
        rWasDown = true;
    } else {
        rWasDown = false;
    }
}