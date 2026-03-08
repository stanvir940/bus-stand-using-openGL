#version 330 core
in vec3 FragPos;
in vec3 Normal;
in vec4 vertexColor;
in vec3 GouraudColor;

out vec4 FragColor;

uniform vec3 lightDir; // direction TO light
uniform vec3 lightColor;
uniform vec3 viewPos;
uniform bool lightOn;
uniform vec3 objectColor;
uniform bool windowOpen;
uniform int windowCount;
uniform vec3 windowCenters[4];
uniform vec3 windowNormals[4];
uniform vec2 windowSizes[4];
uniform vec3 outsideLightDir;
uniform float cutoffCos;
uniform int useGouraud;
uniform int dirLightOn;
uniform int pointLightsOn;
uniform int spotLightOn;
uniform int ambientOn;
uniform int diffuseOn;
uniform int specularOn;

uniform int numPointLights;
uniform vec3 pointLightPositions[8];
uniform vec3 pointLightColors[8];

uniform vec3 spotPos;
uniform vec3 spotDir;
uniform float spotCutoffCos;
uniform float beamRadius;
uniform float beamDecay;
uniform float beamIntensity;

// helper to compute Phong lighting; includes outside light through window
vec3 computeLighting(vec3 pos, vec3 norm)
{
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
            float inFront = dot(diffPos, wn_norm);
            if (inFront >= 0.0 && abs(x) <= ws.x * 0.5 && abs(y) <= ws.y * 0.5) {
                float ang = dot(normalize(outsideLightDir), -wn_norm);
                if (ang >= cutoffCos) {
                    vec3 od = normalize(outsideLightDir);
                    float odDiff = max(dot(n, od), 0.0);
                    vec3 odDiffuse = odDiff * lightColor;
                    vec3 odReflect = reflect(-od, n);
                    float odSpec = pow(max(dot(viewDir, odReflect), 0.0), 32.0);
                    vec3 odSpecular = specularStrength * odSpec * lightColor;
                    // amplify outside contribution for visible effect
                    result += 1.6 * (odDiffuse * float(diffuseOn) + odSpecular * float(specularOn));
                    // volumetric beam (Gaussian falloff from beam axis + distance attenuation)
                    float t = dot(diffPos, -od); // distance along beam into room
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

    // point lights
    if (pointLightsOn == 1) {
        for (int i = 0; i < numPointLights; ++i) {
            vec3 plPos = pointLightPositions[i];
            vec3 plColor = pointLightColors[i];
            vec3 L = normalize(plPos - pos);
            float dist = length(plPos - pos);
            float attenuation = 1.0 / (1.0 + 0.09 * dist + 0.032 * dist * dist);
            float pdiff = max(dot(n, L), 0.0);
            vec3 pdiffuse = pdiff * plColor * float(diffuseOn);
            vec3 preflect = reflect(-L, n);
            float pspec = pow(max(dot(viewDir, preflect), 0.0), 32.0);
            vec3 pspecular = specularStrength * pspec * plColor * float(specularOn);
            result += attenuation * (pdiffuse + pspecular);
        }
    }

    // spotlight
    if (spotLightOn == 1) {
        vec3 Ls = normalize(spotPos - pos);
        float theta = dot(Ls, normalize(-spotDir));
        if (theta >= spotCutoffCos) {
            float sdiff = max(dot(n, Ls), 0.0);
            vec3 sdiffuse = sdiff * lightColor * float(diffuseOn);
            vec3 sreflect = reflect(-Ls, n);
            float ssp = pow(max(dot(viewDir, sreflect), 0.0), 32.0);
            vec3 sspecular = specularStrength * ssp * lightColor * float(specularOn);
            float dist = length(spotPos - pos);
            float attenuation = 1.0 / (1.0 + 0.09 * dist + 0.032 * dist * dist);
            result += attenuation * (sdiffuse + sspecular);
        }
    }

    return result;
}

void main()
{
    vec3 baseColor = objectColor * vertexColor.rgb;
    if (useGouraud == 1) {
        FragColor = vec4(GouraudColor, 1.0);
        return;
    }

    if (!lightOn) {
        FragColor = vec4(baseColor, 1.0);
        return;
    }

    vec3 lit = computeLighting(FragPos, Normal);
    vec3 result = lit * baseColor;
    FragColor = vec4(result, 1.0);
}
