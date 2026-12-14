#version 300 es
precision mediump float;
in highp vec3 vWorld;
in vec3 vNormal;
in vec2 vUV;
in vec2 vRawUV;
in vec4 vLightPos;
uniform sampler2D uTexture;
uniform float uTerrain;
uniform sampler2D uLayer0,uLayer1,uLayer2,uLayer3;
uniform samplerCube uSkyCube;
uniform samplerCube uPaintCube;
uniform sampler2D uShadowMap;
uniform float uShadowOn;
uniform float uSky;
uniform float uPaint;
uniform float uBuilding;
uniform vec4 uColor;
uniform highp vec3 uEye;
uniform float uCutoff;
uniform float uUnlit;
uniform float uNight;
uniform highp vec3 uHeadPos;
uniform vec3 uHeadDir;
uniform float uHeadOn;
uniform highp vec3 uLampPos[8];
uniform int uLampCount;
out vec4 fragColor;

void main(){
    highp vec3 direction = vWorld - uEye;
    vec3 sunDir = normalize(vec3(-0.42, 0.72, 0.55));
    if(uSky > 0.5){
        vec3 sky = texture(uSkyCube, direction * vec3(1.0, 1.0, -1.0)).rgb;
        if(uNight < 0.5){
            sky = clamp(sky * 1.08 + vec3(0.02, 0.03, 0.04), 0.0, 1.0);
            vec3 viewDir = normalize(direction);
            float sdot = max(dot(viewDir, sunDir), 0.0);
            float disc = smoothstep(0.9978, 0.9994, sdot);
            float halo = pow(sdot, 28.0) * 0.32 + pow(sdot, 160.0) * 0.55;
            sky += vec3(1.0, 0.96, 0.86) * (disc * 1.3 + halo);
        }
        fragColor = vec4(sky, 1.0);
        return;
    }
    vec4 sampled = texture(uTexture, vUV);
    vec4 tex = sampled * uColor;
    vec3 N = normalize(vNormal);
    if(uPaint > 0.5){
        vec3 V = normalize(-direction);
        vec3 reflected = reflect(-V, N);
        float fresnel = 0.28 + 0.72 * pow(1.0 - max(dot(N, V), 0.0), 3.0);
        float refl = mix(0.64, 0.22, uNight) * (0.65 + 0.55 * fresnel);
        vec3 H = normalize(sunDir + V);
        float spec = pow(max(dot(N, H), 0.0), 48.0) * (1.0 - uNight) * 0.52;
        vec3 env = texture(uPaintCube, reflected * vec3(1.0, 1.0, -1.0)).rgb;
        vec3 base_col = vec3(sampled.r * 0.76 + sampled.g * 0.10) + sampled.b * uColor.rgb;
        tex = vec4(base_col + sampled.a * env * refl + vec3(1.0, 0.98, 0.94) * spec, uColor.a);
    }else if(uTerrain > 0.5){
        vec4 weights = texture(uTexture, vRawUV);
        tex = weights.r * texture(uLayer0, vUV) + weights.g * texture(uLayer1, vUV) + weights.b * texture(uLayer2, vUV) + weights.a * texture(uLayer3, vUV);
    }
    if(abs(uCutoff) < 0.0001) tex.a = uColor.a;
    if(tex.a < uCutoff) discard;

    float ndotl = max(dot(N, sunDir), 0.0);
    vec3 hemi = mix(vec3(0.36, 0.38, 0.42), vec3(0.56, 0.61, 0.68), clamp(N.y * 0.5 + 0.5, 0.0, 1.0));
    vec3 day_lit = hemi * 0.74 + vec3(1.12, 1.06, 0.96) * (ndotl * 0.78);

    vec3 lit;
    if(uNight < 0.5){
        lit = day_lit;
    }else{
        float night_diff = abs(dot(N, sunDir));
        vec3 night_lit = vec3(0.11, 0.14, 0.23) + vec3(0.14, 0.18, 0.28) * night_diff;
        // Up to 4 nearest real streetlamps (fast on older mobile GPUs, bright warm pools directly under bulbs)
        if(uLampCount > 0){
            for(int i = 0; i < 4; i++){
                if(i >= uLampCount) break;
                highp vec3 toLamp = uLampPos[i] - vWorld;
                highp float d2 = dot(toLamp, toLamp);
                if(d2 < 1024.0){
                    float dist = sqrt(d2);
                    vec3 L = toLamp / max(dist, 0.001);
                    float ndl = max(dot(N, L), 0.25);
                    float down_cone = smoothstep(-0.08, 0.52, L.y);
                    float atten = clamp(1.0 - dist / 32.0, 0.0, 1.0);
                    atten = atten * atten;
                    night_lit += vec3(1.28, 0.98, 0.58) * (ndl * (0.45 + 1.15 * down_cone) * atten * 1.55);
                }
            }
        }
        lit = night_lit;
    }

    if(uHeadOn > 0.5){
        highp vec3 toFrag = vWorld - uHeadPos;
        highp float d2 = dot(toFrag, toFrag);
        if(d2 < 9025.0){
            float dist = sqrt(d2);
            vec3 dir = toFrag / max(dist, 0.001);
            float d = dot(dir, uHeadDir);
            float beam = smoothstep(0.74, 0.96, d) + 0.38 * smoothstep(0.50, 0.88, d);
            float atten = 1.0 / (1.0 + 0.012 * dist + 0.00085 * dist * dist);
            float fade = clamp(1.0 - dist / 95.0, 0.0, 1.0);
            lit += vec3(1.18, 1.13, 0.96) * beam * atten * fade * mix(0.68, 2.55, uNight);
        }
    }
    vec3 rgb = tex.rgb * mix(lit, vec3(1.0), uUnlit);

    // 100% lit building windows at night:
    // uBuilding == 1.0 (City_01_Atlas): exact original artist-painted window alpha mask (sampled.a)
    // uBuilding == 2.0 (Glass_01 / Glass_02): pure glass window panes
    // Every single building window lights up warmly at night; zero walls, roofs, or trim ever glow!
    if(uNight > 0.5 && uBuilding > 0.5 && abs(N.y) < 0.35){
        float is_win = (uBuilding > 1.5) ? 1.0 : smoothstep(0.20, 0.55, sampled.a);
        if(is_win > 0.05){
            vec2 cell = floor(vec2(vWorld.x * 0.28 + vWorld.z * 0.28, vWorld.y * 0.28));
            float h2 = fract(sin(dot(cell, vec2(269.5, 183.3))) * 43758.5453);
            vec3 win_col = mix(vec3(1.00, 0.85, 0.50), vec3(0.95, 0.97, 1.00), smoothstep(0.62, 0.96, h2));
            rgb = mix(rgb, win_col * (0.84 + 0.22 * h2), is_win * 0.95);
        }
    }

    fragColor = vec4(rgb, tex.a);
}
