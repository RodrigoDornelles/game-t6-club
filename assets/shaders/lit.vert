attribute vec3 aPosition;
attribute vec3 aNormal;
attribute vec4 aColor;
attribute vec2 aUv;
#ifdef SKINNED
attribute vec4 aJoints;
attribute vec4 aWeights;
// 3 rows of 4 floats per joint: world pose times inverse bind pose.
uniform vec4 uBones[144];
#endif
uniform mat4 uViewProj;
uniform mat4 uModel;
uniform vec3 uSun;
varying vec3 vLight;
varying vec2 vUv;
void main() {
    vec3 position = aPosition;
    vec3 shaded = aNormal;
#ifdef SKINNED
    vec4 source = vec4(aPosition, 1.0);
    position = vec3(0.0);
    shaded = vec3(0.0);
    for (int i = 0; i < 4; ++i) {
        int row = int(aJoints[i] + 0.5) * 3;
        vec4 r0 = uBones[row];
        vec4 r1 = uBones[row + 1];
        vec4 r2 = uBones[row + 2];
        float weight = aWeights[i];
        position += weight * vec3(dot(r0, source), dot(r1, source), dot(r2, source));
        shaded += weight * vec3(dot(r0.xyz, aNormal), dot(r1.xyz, aNormal), dot(r2.xyz, aNormal));
    }
#endif
    vec3 normal = normalize((uModel * vec4(shaded, 0.0)).xyz);
    float light = 0.55 + 0.45 * (0.5 + 0.5 * dot(normal, uSun));
    vLight = aColor.rgb * light;
    vUv = aUv;
    gl_Position = uViewProj * (uModel * vec4(position, 1.0));
}
