attribute vec2 aPosition;
attribute vec2 aUv;
attribute vec4 aShape;
attribute float aSoftness;
attribute vec4 aColor;
// 2 / target width, 2 / target height: DrawList pixels have y pointing down.
uniform vec4 uTarget;
varying vec4 vColor;
varying vec2 vUv;
varying vec4 vShape;
varying float vSoftness;
void main() {
    vColor = aColor;
    vUv = aUv;
    vShape = aShape;
    vSoftness = aSoftness;
    gl_Position = vec4(aPosition.x * uTarget.x - 1.0, 1.0 - aPosition.y * uTarget.y, 0.0, 1.0);
}
