#ifdef GL_ES
precision mediump float;
#endif
// Negative values pick sharper mip levels, trading some shimmer for detail.
const float kMipBias = -0.25;
uniform sampler2D uSkin;
varying vec3 vLight;
varying vec2 vUv;
void main() {
    gl_FragColor = vec4(texture2D(uSkin, vUv, kMipBias).rgb * vLight, 1.0);
}
