#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec3 aColor;

out vec3 FragPos;
out vec3 Normal;
out vec4 vertexColor;
out vec3 GouraudColor;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

// lighting / window uniforms (used for Gouraud per-vertex lighting)
uniform vec3 lightDir; // direction TO light
uniform vec3 lightColor;
uniform vec3 viewPos;
uniform bool lightOn;
uniform vec3 objectColor;
uniform bool windowOpen;
uniform int windowCount;
uniform vec3 windowCenters[4];
uniform vec3 windowNormals[4];
uniform vec2 windowSizes[4]; // x = width, y = height
uniform vec3 outsideLightDir; // direction TO outside light
uniform float cutoffCos; // cos(cutoffAngle)
uniform int useGouraud; // 1 -> use Gouraud (vertex lighting)
uniform int dirLightOn;
uniform int pointLightsOn;
uniform int spotLightOn;
uniform int ambientOn;
uniform int diffuseOn;
uniform int specularOn;
uniform float beamRadius;
uniform float beamDecay;
uniform float beamIntensity;

// helper to compute Phong lighting; includes outside light through window
vec3 computeLighting(vec3 pos, vec3 norm)
{
    if (!lightOn) return vec3(0.0);
        vec3 ambient = 0.45 * lightColor * float(ambientOn);

    vec3 n = normalize(norm);
    vec3 ld = normalize(lightDir);
    float diff = max(dot(n, ld), 0.0);
        vec3 diffuse = diff * lightColor * float(diffuseOn) * float(dirLightOn);

    float specularStrength = 0.2;
    vec3 viewDir = normalize(viewPos - pos);
    vec3 reflectDir = reflect(-ld, n);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
        vec3 specular = specularStrength * spec * lightColor * float(specularOn) * float(dirLightOn);

    vec3 result = ambient + diffuse + specular;

    // outside light passing through any open window
    if (windowOpen) {
        for (int i = 0; i < windowCount; ++i) {
            vec3 wc = windowCenters[i];
            vec2 ws = windowSizes[i];
            vec3 wn = windowNormals[i];
            vec3 diffPos = pos - wc;
            // build local axes for the window plane from its normal
            vec3 wn_norm = normalize(wn);
            vec3 tangent = normalize(cross(vec3(0.0, 1.0, 0.0), wn_norm));
            if (length(tangent) < 0.001) tangent = vec3(1.0, 0.0, 0.0);
            vec3 upDir = normalize(cross(wn_norm, tangent));
            float x = dot(diffPos, tangent);
            float y = dot(diffPos, upDir);
            // ensure fragment is on the interior side of the window (facing into room)
            float inFront = dot(diffPos, wn_norm);
            if (abs(x) <= ws.x * 0.5 && abs(y) <= ws.y * 0.5) {
                float ang = dot(normalize(outsideLightDir), -normalize(wn));
                if (ang >= cutoffCos) {
                    vec3 od = normalize(outsideLightDir);
                    float odDiff = max(dot(n, od), 0.0);
                    vec3 odDiffuse = odDiff * lightColor;
                    vec3 odReflect = reflect(-od, n);
                    float odSpec = pow(max(dot(viewDir, odReflect), 0.0), 32.0);
                    vec3 odSpecular = specularStrength * odSpec * lightColor;
                    // amplify outside contribution for visible effect
                        result += 1.6 * (odDiffuse * float(diffuseOn) + odSpecular * float(specularOn));
                    // volumetric beam (Gaussian falloff + distance attenuation)
                    float t = dot(diffPos, -od);
                    if (t > 0.0) {
                        vec3 closest = wc + (-od) * t;
                        float r = length(pos - closest);
                        float beam = exp(- (r*r) / (beamRadius*beamRadius)) * exp(-beamDecay * t);
                        result += beamIntensity * beam * lightColor;
                    }
                }
            }
        }
    }

    return result;
}

void main()
{
    vec4 worldPos = model * vec4(aPos, 1.0);
    FragPos = vec3(worldPos);
    Normal = mat3(transpose(inverse(model))) * aNormal;
    vertexColor = vec4(aColor, 1.0);

    if (useGouraud == 1) {
        vec3 lit = computeLighting(vec3(worldPos), Normal);
        GouraudColor = lit * (objectColor * aColor);
    } else {
        GouraudColor = vec3(0.0);
    }
    gl_Position = projection * view * worldPos;
}
