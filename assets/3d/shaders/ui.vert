attribute vec2 aPosition;
attribute vec2 aUv;
attribute vec4 aShape;
attribute float aSoftness;
attribute vec4 aColor;
// Clip x and y from a DrawList pixel (y pointing down): x' = dot(uRowX.xy, p) + uRowX.z, and the same with uRowY for y'.
uniform vec3 uRowX;
uniform vec3 uRowY;
varying vec4 vColor;
varying vec2 vUv;
varying vec4 vShape;
varying float vSoftness;
void main() {
    vColor = aColor;
    vUv = aUv;
    vShape = aShape;
    vSoftness = aSoftness;
    gl_Position = vec4(dot(uRowX.xy, aPosition) + uRowX.z, dot(uRowY.xy, aPosition) + uRowY.z, 0.0, 1.0);
}
