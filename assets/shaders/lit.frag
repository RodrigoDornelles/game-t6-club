#ifdef GL_ES
precision mediump float;
#endif
#ifdef CASTER
// One channel per map, added where shapes overlap and clamped by the framebuffer: a texel is covered or it is not.
uniform vec4 uChannel;
varying float vAbove;
void main() {
    gl_FragColor = uChannel * step(0.0, vAbove);
}
#else
// Negative values pick sharper mip levels, trading some shimmer for detail.
const float kMipBias = -0.25;
uniform sampler2D uSkin;
varying vec3 vLight;
varying vec2 vUv;
#ifdef RECEIVER
// What a fully shadowed surface keeps of its colour: cooler than a plain darkening, as if lit by the sky alone.
const vec3 kShadowKeep = vec3(0.62, 0.66, 0.78);
uniform sampler2D uShadow;
varying vec4 vShadow;
varying vec2 vReads;
#endif
void main() {
    vec3 color = texture2D(uSkin, vUv, kMipBias).rgb * vLight;
#ifdef RECEIVER
    // Two taps, each already bilinear, soften the edge of the map's texels.
    vec4 covered = texture2D(uShadow, vShadow.xy) + texture2D(uShadow, vShadow.zw);
    color *= mix(vec3(1.0), kShadowKeep, 0.5 * dot(covered.rg, vReads));
#endif
    gl_FragColor = vec4(color, 1.0);
}
#endif
