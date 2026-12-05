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
#if defined(CASTER) || defined(RECEIVER)
// Where the shadow map lies on the ground: centre x, centre z, 2 / extent and the size of a texel in map coordinates.
uniform vec4 uMask;
#endif
#ifdef CASTER
// Casters draw into the shadow map instead of the screen: the position is slid along the sun's rays onto the plane at this height.
uniform float uPlane;
varying float vAbove;
#else
varying vec3 vLight;
varying vec2 vUv;
#ifdef RECEIVER
// Two sets of map coordinates, a texel apart, and how much of the floor map and of the table-top map this vertex reads. The offset is added
// here so the fragment shader reads the maps with its varyings as they are, which is the cheap path on a Mali-400.
varying vec4 vShadow;
varying vec2 vReads;
#endif
#endif
void main() {
    vec3 position = aPosition;
#ifndef CASTER
    vec3 shaded = aNormal;
#endif
#ifdef SKINNED
    vec4 source = vec4(aPosition, 1.0);
    position = vec3(0.0);
#ifndef CASTER
    shaded = vec3(0.0);
#endif
    for (int i = 0; i < 4; ++i) {
        int row = int(aJoints[i] + 0.5) * 3;
        vec4 r0 = uBones[row];
        vec4 r1 = uBones[row + 1];
        vec4 r2 = uBones[row + 2];
        float weight = aWeights[i];
        position += weight * vec3(dot(r0, source), dot(r1, source), dot(r2, source));
#ifndef CASTER
        shaded += weight * vec3(dot(r0.xyz, aNormal), dot(r1.xyz, aNormal), dot(r2.xyz, aNormal));
#endif
    }
#endif
    vec4 world = uModel * vec4(position, 1.0);
#ifdef CASTER
    vAbove = world.y - uPlane;
    vec2 ground = world.xz - uSun.xz * (vAbove / uSun.y);
    gl_Position = vec4((ground - uMask.xy) * uMask.z, 0.0, 1.0);
#else
    vec3 normal = normalize((uModel * vec4(shaded, 0.0)).xyz);
    float light = 0.55 + 0.45 * (0.5 + 0.5 * dot(normal, uSun));
    vLight = aColor.rgb * light;
    vUv = aUv;
    gl_Position = uViewProj * world;
#ifdef RECEIVER
    // Only surfaces that face up take a shadow; the table's top reads the second map, everything lower the floor's.
    float receives = clamp(normal.y * 4.0 - 2.0, 0.0, 1.0);
    float onTable = step(0.4, world.y);
    vec2 map = (world.xz - uMask.xy) * (0.5 * uMask.z) + 0.5;
    vec2 spread = vec2(uMask.w, uMask.w * 0.6);
    vShadow = vec4(map + spread, map - spread);
    vReads = vec2((1.0 - onTable) * receives, onTable * receives);
#endif
#endif
}
