attribute vec2 aCorner;
uniform mat4 uViewProj;
// Centre of the decal and its radius.
uniform vec4 uBlob;
// Pulls the decal toward the camera so it wins the depth test against the surface it lies on.
const float kDepthBias = 0.0006;
varying vec2 vCorner;
void main() {
    vCorner = aCorner;
    vec4 clip = uViewProj * vec4(uBlob.x + aCorner.x * uBlob.w, uBlob.y, uBlob.z + aCorner.y * uBlob.w, 1.0);
    clip.z -= kDepthBias * clip.w;
    gl_Position = clip;
}
